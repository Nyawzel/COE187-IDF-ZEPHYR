# ESP32 ultrasonic proximity system (ESP-IDF)
Intended for ESP-IDF 5.x and ESP32-WROOM-32.

## Wiring (disconnect power first)
TRIG GPIO25, ECHO GPIO26 through a voltage divider, LED GPIO27 through 220–330 ohms, common GND. HC-SR04 VCC to a verified 5 V supply. Never connect 5 V ECHO directly to ESP32. Divider: ECHO -> 1 kΩ -> GPIO26 junction -> 2 kΩ -> GND. LED cathode to GND.

## Build and run
Open an ESP-IDF terminal, cd into this directory, then:
```
idf.py set-target esp32
idf.py build
idf.py -p COM17 -b 115200 flash monitor
```
Exit monitor with Ctrl+].

## Behavior
Sensor and LED run in separate FreeRTOS tasks with an atomic shared distance. LED half-periods: <=5 cm solid, <=10 cm 50 ms, <=20 cm 100 ms, <=30 cm 250 ms, <=50 cm 500 ms, otherwise 1000 ms. Invalid echo turns LED off. Echo measurement uses bounded GPIO polling, nominal sound speed 343 m/s, 2–400 cm validity range and 30 ms timeout per edge. Scheduling can introduce measurement jitter; hardware capture is preferable for precision. Sensor waits 100 ms after each measurement. Not compiled or hardware-tested in this environment.
