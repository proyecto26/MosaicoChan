# Firmware

ESP-IDF firmware for the ESP-Mosaico (ESP32-S31), ported from [M5Stack StackChan](https://github.com/m5stack/StackChan) (MIT).

It runs the reflexes (blink, breath, idle motion, head pet), drives the two SCS0009 servos on the right-slot UART, reads the touch, gesture and NFC sensors, and exposes the robot's body as device MCP tools. No language model runs on the device.

Work starts with the ESP32-S31 build spike in #6. See [docs/prd.md](../docs/prd.md), section 4.
