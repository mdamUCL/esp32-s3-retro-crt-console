# ESP32-S3 Mini Retro CRT Console

A pocket-sized, 3D-printed retro CRT TV game console and media player powered by an **ESP32-S3 N16R8**. Built around a 2.01" rounded-corner IPS color screen, an internal 3W Class-D speaker, wireless Bluetooth LE & wired USB HID gamepad support, a cover-art NES game carousel, 5-slot Save States on MicroSD, and an audio-enabled MJPEG video player.

<p align="center">
  <img src="media/preview_v51_assembly.png" alt="ESP32-S3 Mini Retro CRT Enclosure CAD Render (2.01-inch JD9853)" width="46%">
  &nbsp;
  <img src="media/concept_2_01_crt.jpg" alt="Mini Retro CRT Console Concept" width="46%">
</p>

---

## Features

- **NES Emulator (`arduino-nofrendo`)**: Plays `.nes` ROMs fullscreen (`296x240` landscape) with crisp audio, automatic `.sav` battery SRAM persistence, and **5 instant Save State slots (`.ss0`–`.ss4`)** via an in-game pause menu (`Select + Start`).
- **Cover-Art Game Carousel**: Displays `160x144` Baseline JPEG box art next to each game (or generates a retro NES cartridge graphic fallback).
- **Audio + Video Player**: Hardware-accelerated ROM JPEG decoder + I2S PCM audio playback for `296x240` `.avi` / `.mjpeg` clips.
- **Dual Gamepad Support (BLE + USB HID)**: Connects simultaneously to Bluetooth LE gamepads (e.g., iPega `PG-9083S`) and wired USB HID SNES-style controllers via USB-C OTG. Includes an **8-step Button Calibration Wizard** saved to Flash (`Preferences`) plus physical `BOOT` button fallback navigation.
- **USB Mass Storage Mode**: Turn the console into a USB drive (`ESP32-S3 Retro-Console`) directly from the main menu to copy ROMs, cover art, and videos without removing the MicroSD card.
- **0% Support 3D-Printed CRT Enclosure**: Parametric OpenSCAD design (`70.4 x 58.0 x 45.0 mm` excluding angled feet) with internal wire channels, speaker ring, ESP32 cradle, chamfered FPC relief, and dual USB-C cutouts.
- **Included Browser Tools**: Standalone zero-install HTML tools for resizing game covers (`tools/cover_converter.html`) and converting MP4/WebM videos (`tools/video_converter.html`).

---

## Repository Structure

```text
esp32-s3-retro-crt-console/
├── firmware/
│   └── retro_crt_console/      # Arduino sketch (.ino) + display, audio, controller & Nofrendo drivers
├── enclosure/
│   ├── crt_tv_enclosure.scad   # Parametric OpenSCAD enclosure source (0% supports)
│   ├── crt_tv_plate.stl        # Complete build plate (front bezel + knobs + rear shell)
│   ├── crt_front.stl           # Front CRT bezel
│   ├── crt_back.stl            # Rear shell
│   └── crt_tv_MK4_PLA.bgcode   # Pre-sliced file for Original Prusa MK4 (0.4 mm nozzle, PLA)
├── docs/
│   ├── manual_en.pdf / .html   # English User Manual & Hardware Guide
│   └── manual.pdf / .html      # Danish User Manual (Dansk brugermanual)
├── tools/
│   ├── cover_converter.html    # Browser tool: crop/resize box art to 160x144 Baseline JPG
│   └── video_converter.html    # Browser tool: convert video to 296x240 MJPEG + 22050 Hz PCM AVI
├── samples/
│   └── retro_demo.avi          # Ready-to-play sample video for /videos/ on MicroSD
└── media/                      # CAD renders & concept images
```

---

## Bill of Materials (BOM)

| Qty | Component | Specification / Notes |
| :---: | --- | --- |
| 1 | **ESP32-S3 N16R8** | DevKitC-1 with **16 MB Flash, 8 MB PSRAM**, dual USB-C ports |
| 1 | **2.01" IPS Display** | `240x296` px, **JD9853** driver IC, 8-pin SPI, rounded black glass bezel (`50.8 x 35.05 mm` PCB) |
| 1 | **MAX98357A I2S Amp** | 3W Class-D mono I2S DAC & amplifier breakout |
| 1 | **Mini Speaker** | **`Ø40 mm`** round speaker (`4Ω` or `8Ω`, 2–3W) — fits the v5.1 `Ø40.6 mm` inner mounting ring |
| 1 | **MicroSD Module** | Standard SPI MicroSD reader breakout |
| 1 | **MicroSD Card** | `4–32 GB` formatted as **FAT32** (`64 GB+` cards must be reformatted to FAT32) |
| 3 | **Fasteners** | `M2` or `M2.5` self-tapping screws (`10–12 mm`) |
| 1 | **Gamepad** | BLE HID gamepad (e.g., iPega PG-9083S) or USB HID gamepad (+ USB-C OTG adapter) |
| Misc. | **Wiring & Glue** | Thin flexible hookup wire (AWG 28–30), solder, superglue (for knobs & legs) |

---

## Pinout (ESP32-S3 N16R8)

The 2.01" display and MicroSD reader share the **FSPI** bus (`4 MHz` SD / `40 MHz` display), while the MAX98357A uses **I2S**:

| Component | Module Pin | ESP32-S3 GPIO | Notes |
| --- | --- | --- | --- |
| **Display (JD9853)** | `GND` | `GND` | Common ground |
| **Display (JD9853)** | `VCC` & `BLK` | **`3.3V`** | **Power from 3.3V only** (5V breaks 3.3V SPI logic detection) |
| **Display (JD9853)** | `SCL` (SCK) | `GPIO 12` | Shared SPI Clock |
| **Display (JD9853)** | `SDA` (MOSI) | `GPIO 11` | Shared SPI Data Out |
| **Display (JD9853)** | `RES` (RST) | `GPIO 4` | Hardware Reset |
| **Display (JD9853)** | `DC` (RS) | `GPIO 8` | Data / Command |
| **Display (JD9853)** | `CS` | `GPIO 10` | Display Chip Select |
| **MicroSD Reader** | `CS` | `GPIO 9` | SD Chip Select |
| **MicroSD Reader** | `SCK` / `MOSI` / `MISO` | `GPIO 12` / `11` / `13` | Internal pull-up enabled on `MISO` (`GPIO 13`) |
| **MicroSD Reader** | `VCC` / `GND` | `5V` (or `3.3V`) / `GND` | Use `5V` if breakout has onboard `AMS1117` regulator, else `3.3V` |
| **MAX98357A I2S** | `Vin` / `GND` | `5V` / `GND` | `5V` gives loudest output |
| **MAX98357A I2S** | `BCLK` | `GPIO 5` | I2S Bit Clock |
| **MAX98357A I2S** | `LRC` | `GPIO 6` | I2S Word Clock (`WCLK`) |
| **MAX98357A I2S** | `DIN` | `GPIO 7` | I2S Digital Audio In (`GAIN` & `SD` left floating) |

---

## Building & Flashing Firmware (Arduino IDE)

### 1. Install Board Support & Libraries
Install **ESP32 by Espressif Systems** via Arduino Boards Manager, and install these libraries via Library Manager:
- `GFX Library for Arduino` (`Arduino_GFX_Library.h`)
- `arduino-nofrendo` (`nofrendo.h`)
- `NimBLE-Arduino` (`NimBLEDevice.h`)
- `EspUsbHost` (`EspUsbHost.h`)

### 2. Arduino IDE Board Settings
Open `firmware/retro_crt_console/retro_crt_console.ino` and configure **Tools**:
- **Board:** `ESP32S3 Dev Module`
- **USB CDC On Boot:** `Disabled`
- **CPU Frequency:** `240MHz (WiFi)`
- **Flash Mode:** `QIO 80MHz`
- **Flash Size:** `16MB (128Mb)`
- **PSRAM:** `QSPI PSRAM`
- **Upload Mode:** `UART0 / Hardware CDC`
- **USB Mode:** `Hardware CDC and JTAG`

Connect your PC to the **COM / UART** USB-C port to flash. (Use the native **USB** port for USB gamepads and USB Mass Storage mode.)

---

## 3D Printing (`enclosure/` — v5.1)

<p align="center">
  <img src="media/preview_v51_front_plate.png" alt="Front Bezel Print Plate (2.01-inch JD9853)" width="31%">
  <img src="media/preview_v51_back_40mm_speaker.png" alt="Rear Shell v5.1 (Ø40.6 mm Speaker Ring)" width="31%">
  <img src="media/preview_v51_plate.png" alt="Complete v5.1 Build Plate (Front + Knobs + Rear Shell)" width="31%">
</p>

All enclosure parts are designed in [`enclosure/crt_tv_enclosure.scad`](enclosure/crt_tv_enclosure.scad) (v5.1) for **0% support material**:
- **Latest v5.1 design:** Sized for the **2.01" JD9853** curved-corner IPS display (`R8.2` bezel), **Ø40.0 mm** speaker (`Ø40.6 mm` inner mounting ring with 3 wide `16 mm` wire cutouts), `28.8 × 48.6 mm` ESP32-S3 drop-in cradle with `2.8 mm` stop barrier, and `10.8 mm` dual USB-C spacing with outer plug recess.
- **Nozzle / Layer height:** `0.4 mm` nozzle, `0.20 mm` Structural PLA
- **Infill:** `15–20%`
- **Supports:** **None (`0%`)**
- Ready-to-slice plate: [`enclosure/crt_tv_plate.stl`](enclosure/crt_tv_plate.stl)
- Pre-sliced Prusa MK4 file (updated for v5.1): [`enclosure/crt_tv_MK4_PLA.bgcode`](enclosure/crt_tv_MK4_PLA.bgcode)

---

## MicroSD Setup, Controls & Manuals

Format your MicroSD card as **FAT32**. The console automatically creates:
- `/roms/` — `.nes` ROMs, automatic `.sav` SRAM files, and Save States (`.ss0`–`.ss4`)
- `/covers/` — Matching `160x144` Baseline `.jpg` covers (use [`tools/cover_converter.html`](tools/cover_converter.html))
- `/videos/` — `296x240` MJPEG + `22050 Hz` PCM `.avi` / `.mjpeg` files (use [`tools/video_converter.html`](tools/video_converter.html) or test with [`samples/retro_demo.avi`](samples/retro_demo.avi))

### Quick In-Game Controls
| Combo | Action |
| --- | --- |
| `Select + Start` | Open In-Game Pause Menu (Save State / Load State / Volume / Exit) |
| `Start + X` / `Up` | Volume Up (+10%) |
| `Start + Y` / `Down` | Volume Down (-10%) |
| `Start + A` (hold 0.2s) | Exit game to main menu |

### Full Documentation
- **English User Manual:** [manual_en.pdf](docs/manual_en.pdf) | [manual_en.html](docs/manual_en.html)
- **Danish User Manual (Dansk):** [manual.pdf](docs/manual.pdf) | [manual.html](docs/manual.html)

---

## Credits, Acknowledgments & Licenses

This project builds upon several outstanding open-source projects and hardware libraries. Full attribution and license details are documented in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md):

| Component / Project | Author / Maintainer | Role in This Project | License |
| --- | --- | --- | --- |
| [**Nofrendo**](https://github.com/moononournation/arduino-nofrendo) | **Matthew Conte** (original) & **Chen Liang (`moononournation`)** (Arduino port) | Core NES CPU/PPU/APU emulator & Save State engine | LGPL-2.1 |
| [**esp32-nesemu**](https://github.com/espressif/esp32-nesemu) | **Espressif Systems** | Base OS/SD/Nofrendo glue code (`osd.c` rewrite base) | Nofrendo / MIT |
| [**esp_8_bit**](https://github.com/moononournation/esp_8_bit) | **Chen Liang (`moononournation`)** | I2S audio driver architecture (`sound.c` rewrite base) | MIT |
| [**Arduino_GFX**](https://github.com/moononournation/Arduino_GFX) | **Chen Liang (`moononournation`)** | High-speed SPI display rendering (`JD9853` / `ST7789`) | MIT |
| [**NimBLE-Arduino**](https://github.com/h2zero/NimBLE-Arduino) | **Ryan Powell (`h2zero`)** / **Apache Mynewt** | Bluetooth Low Energy (BLE) HID gamepad stack | Apache-2.0 |
| [**EspUsbHost**](https://github.com/tanakamasayuki/EspUsbHost) | **Masayuki Tanaka (`tanakamasayuki`)** | ESP32-S3 USB Host HID driver for wired gamepads | MIT |
| [**arduino-esp32**](https://github.com/espressif/arduino-esp32) | **Espressif Systems** | ESP32-S3 core, `SD`, `SPI`, `Preferences`, `USBMSC` | LGPL-2.1 |
| [**TJpgDec**](http://elm-chan.org/fsw/tjpgd/00index.html) | **ChaN** | ROM-embedded JPEG decoder (`tjpgd.h`) for covers & MJPEG video | Free / BSD-style |

Original code in this repository (custom CRT UI, Save State menu, controller calibrator, video player, OpenSCAD enclosure, manuals, and HTML converter tools) is released under the [MIT License](LICENSE). Third-party libraries and Nofrendo-derived components remain under their respective licenses ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
