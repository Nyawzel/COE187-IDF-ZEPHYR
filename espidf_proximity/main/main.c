#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdatomic.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "esp_err.h"

#define TRIG GPIO_NUM_25
#define ECHO GPIO_NUM_26
#define LED  GPIO_NUM_27
#define ECHO_TIMEOUT_US 30000

static atomic_int distance_mm = ATOMIC_VAR_INIT(-1);

static int get_blink_delay(int mm)
{
    if (mm <= 50) return 0;
    if (mm <= 100) return 50;
    if (mm <= 200) return 100;
    if (mm <= 300) return 250;
    if (mm <= 500) return 500;
    return 1000;
}

/* Poll the echo with bounded waits. No echo returns -1. */
static int measure_distance_mm(void)
{
    if (gpio_get_level(ECHO)) return -1;
    gpio_set_level(TRIG, 0);
    esp_rom_delay_us(2);
    gpio_set_level(TRIG, 1);
    esp_rom_delay_us(10);
    gpio_set_level(TRIG, 0);

    int64_t start = esp_timer_get_time();
    while (!gpio_get_level(ECHO)) {
        if (esp_timer_get_time() - start >= ECHO_TIMEOUT_US) return -1;
    }
    int64_t rise = esp_timer_get_time();
    while (gpio_get_level(ECHO)) {
        if (esp_timer_get_time() - rise >= ECHO_TIMEOUT_US) return -1;
    }
    int64_t pulse = esp_timer_get_time() - rise;
    int mm = (int)((pulse * 343 + 1000) / 2000);
    return (mm >= 20 && mm <= 4000) ? mm : -1;
}

static void led_task(void *arg)
{
    (void)arg;
    bool on = false;
    int64_t next_toggle = 0;
    for (;;) {
        int mm = atomic_load(&distance_mm);
        int64_t now = esp_timer_get_time() / 1000;
        if (mm < 0) {
            on = false;
            gpio_set_level(LED, 0);
            next_toggle = now;
        } else if (mm <= 50) {
            on = true;
            gpio_set_level(LED, 1);
            next_toggle = now;
        } else {
            int delay = get_blink_delay(mm);
            if (now >= next_toggle) {
                on = !on;
                gpio_set_level(LED, on);
                next_toggle = now + delay;
            }
            if (next_toggle - now > delay) next_toggle = now + delay;
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void sensor_task(void *arg)
{
    (void)arg;
    for (;;) {
        int mm = measure_distance_mm();
        atomic_store(&distance_mm, mm);
        if (mm < 0) {
            printf("No valid echo\n");
        } else {
            printf("Distance: %d.%d cm | ", mm / 10, mm % 10);
            if (mm <= 50) printf("LED: SOLID ON\n");
            else printf("LED delay: %d ms\n", get_blink_delay(mm));
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void app_main(void)
{
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << TRIG) | (1ULL << LED),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config_t in = {
        .pin_bit_mask = 1ULL << ECHO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&out));
    ESP_ERROR_CHECK(gpio_config(&in));
    ESP_ERROR_CHECK(gpio_set_level(TRIG, 0));
    ESP_ERROR_CHECK(gpio_set_level(LED, 0));
    printf("\nULTRASONIC PROXIMITY SYSTEM\nESP32 + ESP-IDF / FreeRTOS\n");
    if (xTaskCreate(led_task, "led", 3072, NULL, 5, NULL) != pdPASS) {
        printf("LED task creation failed\n");
        return;
    }
    if (xTaskCreate(sensor_task, "sensor", 4096, NULL, 5, NULL) != pdPASS) {
        printf("Sensor task creation failed\n");
    }
}
