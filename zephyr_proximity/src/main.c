#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/printk.h>

#define TRIG_NODE DT_NODELABEL(ultrasonic)
#define LED_NODE  DT_NODELABEL(proximity_led)

#define TRIG_PIN GPIO_DT_SPEC_GET(TRIG_NODE, trig_gpios)
#define ECHO_PIN GPIO_DT_SPEC_GET(TRIG_NODE, echo_gpios)
#define LED_PIN  GPIO_DT_SPEC_GET(LED_NODE, gpios)

#define SENSOR_TIMEOUT_US 30000
#define MEASURE_INTERVAL_MS 100

static const struct gpio_dt_spec trig = TRIG_PIN;
static const struct gpio_dt_spec echo = ECHO_PIN;
static const struct gpio_dt_spec led = LED_PIN;

static atomic_t distance_mm = ATOMIC_INIT(-1);

/* Wait for an echo pin state with timeout */
static int wait_for_echo(int state, uint32_t timeout_us)
{
    uint32_t start = k_cyc_to_us_floor32(k_cycle_get_32());

    while (gpio_pin_get_dt(&echo) != state) {
        uint32_t now = k_cyc_to_us_floor32(k_cycle_get_32());

        if ((now - start) >= timeout_us) {
            return -1;
        }
    }

    return 0;
}

/* Measure distance using HC-SR04 */
static int measure_distance(void)
{
    uint32_t start;
    uint32_t end;
    uint32_t duration_us;

    /* Ensure trigger is LOW */
    gpio_pin_set_dt(&trig, 0);
    k_busy_wait(2);

    /* Send 10 us trigger pulse */
    gpio_pin_set_dt(&trig, 1);
    k_busy_wait(10);
    gpio_pin_set_dt(&trig, 0);

    /* Wait for echo pulse to begin */
    if (wait_for_echo(1, SENSOR_TIMEOUT_US) < 0) {
        return -1;
    }

    start = k_cyc_to_us_floor32(k_cycle_get_32());

    /* Wait for echo pulse to end */
    if (wait_for_echo(0, SENSOR_TIMEOUT_US) < 0) {
        return -1;
    }

    end = k_cyc_to_us_floor32(k_cycle_get_32());

    duration_us = end - start;

    /* Sound speed: approximately 343 m/s */
    return (duration_us * 343) / 2000;
}

/* LED behavior based on measured distance */
static void led_thread(void)
{
    while (1) {
        int distance = atomic_get(&distance_mm);

        if (distance >= 0 && distance <= 50) {
            gpio_pin_set_dt(&led, 1);
            k_sleep(K_MSEC(50));
        }
        else if (distance <= 100 && distance >= 0) {
            gpio_pin_toggle_dt(&led);
            k_sleep(K_MSEC(50));
        }
        else if (distance <= 200 && distance >= 0) {
            gpio_pin_toggle_dt(&led);
            k_sleep(K_MSEC(100));
        }
        else if (distance <= 300 && distance >= 0) {
            gpio_pin_toggle_dt(&led);
            k_sleep(K_MSEC(250));
        }
        else if (distance <= 500 && distance >= 0) {
            gpio_pin_toggle_dt(&led);
            k_sleep(K_MSEC(500));
        }
        else {
            gpio_pin_toggle_dt(&led);
            k_sleep(K_MSEC(1000));
        }
    }
}

K_THREAD_DEFINE(
    led_thread_id,
    1024,
    led_thread,
    NULL,
    NULL,
    NULL,
    5,
    0,
    0
);

int main(void)
{
    int ret;

    printk("HC-SR04 Zephyr Proximity System\n");
    printk("ESP32-WROOM-32 | Zephyr 4.2.1\n");

    if (!gpio_is_ready_dt(&trig) ||
        !gpio_is_ready_dt(&echo) ||
        !gpio_is_ready_dt(&led)) {
        printk("GPIO device not ready\n");
        return -1;
    }

    ret = gpio_pin_configure_dt(&trig, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        printk("Failed to configure TRIG\n");
        return ret;
    }

    ret = gpio_pin_configure_dt(&echo, GPIO_INPUT);
    if (ret < 0) {
        printk("Failed to configure ECHO\n");
        return ret;
    }

    ret = gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE);
    if (ret < 0) {
        printk("Failed to configure LED\n");
        return ret;
    }

    printk("System initialized\n");

    while (1) {
        int distance = measure_distance();

        if (distance >= 0) {
            atomic_set(&distance_mm, distance);

            printk("Distance: %d mm\n", distance);
        }
        else {
            atomic_set(&distance_mm, -1);

            printk("No echo detected\n");
        }

        k_sleep(K_MSEC(MEASURE_INTERVAL_MS));
    }

    return 0;
}
