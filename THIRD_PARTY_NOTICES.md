# Third-Party Notices & Credits

This project (`esp32-s3-retro-crt-console`) incorporates and depends on the following open-source software and libraries. All rights and credit belong to their respective authors and contributors.

---

## 1. Firmware Attribution & Adapted Source Code

### Nofrendo NES Emulator & `arduino-nofrendo`
- **Original Author:** Matthew Conte (Nofrendo NES Emulator)
- **Arduino Port:** Chen Liang (`moononournation`) — https://github.com/moononournation/arduino-nofrendo
- **Used For:** Core NES CPU, PPU, APU emulation and SRAM/Save State (`nesstate`) support.
- **License:** GNU Lesser General Public License v2.1 (LGPL-2.1)

### `espressif/esp32-nesemu`
- **Author:** Espressif Systems — https://github.com/espressif/esp32-nesemu
- **Used For:** Starting base for `firmware/retro_crt_console/osd.c` (ESP32 FreeRTOS timers, memory allocation, and Nofrendo OSD wrapper).

### `moononournation/esp_8_bit`
- **Author:** Chen Liang (`moononournation`) — https://github.com/moononournation/esp_8_bit
- **Used For:** Starting base for the I2S audio output driver in `firmware/retro_crt_console/sound.c`.
- **License:** MIT License

---

## 2. Required Arduino Libraries & Platform SDKs

### `Arduino_GFX`
- **Author:** Chen Liang (`moononournation`) — https://github.com/moononournation/Arduino_GFX
- **Used For:** High-speed shared FSPI bus communication and graphics rendering on the 2.01" JD9853 / ST7789 IPS display (`display.cpp` & UI).
- **License:** MIT License

### `NimBLE-Arduino`
- **Author:** Ryan Powell (`h2zero`) — https://github.com/h2zero/NimBLE-Arduino
- **Upstream:** Apache Mynewt NimBLE (Apache Software Foundation)
- **Used For:** Bluetooth Low Energy (BLE) HID gamepad scanning, pairing, and input notifications (`controller.cpp`).
- **License:** Apache License 2.0

### `EspUsbHost`
- **Author:** Masayuki Tanaka (`tanakamasayuki`) — https://github.com/tanakamasayuki/EspUsbHost
- **Used For:** ESP32-S3 native USB-OTG Host HID support for wired USB gamepads (`controller.cpp`).
- **License:** MIT License

### `arduino-esp32`
- **Author:** Espressif Systems — https://github.com/espressif/arduino-esp32
- **Used For:** ESP32-S3 Arduino Core, `SD`, `SPI`, `Preferences` (NVS Flash), `USB`, and `USBMSC` Mass Storage driver.
- **License:** GNU Lesser General Public License v2.1 (LGPL-2.1)

### `TJpgDec` (Tiny JPEG Decompressor)
- **Author:** ChaN — http://elm-chan.org/fsw/tjpgd/00index.html
- **Used For:** ESP32-S3 ROM JPEG decompression (`tjpgd.h`) used for game box art thumbnails and MJPEG video frames.
- **License:** ChaN Permissive / BSD-style Free Software License

---

## 3. Hardware Design, Documentation & Tools

- **3D Enclosure (`enclosure/crt_tv_enclosure.scad`):** Original parametric OpenSCAD design for ESP32-S3 N16R8 + 2.01" JD9853 IPS display + MAX98357A + speaker (MIT License).
- **Cover & Video Converters (`tools/*.html`):** Original standalone HTML5 Canvas / Web Audio tools using zero external JavaScript libraries (MIT License).
- **User Manuals (`docs/*.html`, `docs/*.pdf`):** Original documentation (MIT License).
