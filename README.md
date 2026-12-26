# wiggle-pad (esp32-namepad)

A small drawing device for kids. Draw on a phone or tablet web app, and the drawing appears on a 2-inch ESP32-S3 touch screen, where the strokes gently wiggle and animate.

## Features

- Drawings made in a web app on an iPad or smartphone are sent over Wi-Fi to a Waveshare ESP32-S3 Touch LCD (2.0-inch) board.
- A deterministic vector wiggle algorithm animates the strokes in real time.
- Landscape (320×240, default) and portrait (240×320) canvas modes.
- Swipe on the touch screen to browse saved drawings (left: next, right: previous).
- The board hosts its own Wi-Fi access point with a captive portal and serves the single-file web app from internal flash, so it works without an external network.
- A 100-item FIFO rotation keeps internal flash usage bounded.

## Hardware

| Component | Specification |
|---|---|
| Board | Waveshare ESP32-S3-Touch-LCD-2, 16MB flash, 8MB OPI PSRAM |
| MCU | ESP32-S3, dual-core Xtensa LX7, 240MHz |
| LCD | 2.0" IPS 320×240 (ST7789T3, SPI), shares FSPI with MicroSD |
| Touch | CST816S (I2C) |
| Storage | LittleFS (web app and gallery) + MicroSD |

## Build and flash

Requires Python 3 with the PlatformIO CLI (`python3 -m pip install platformio`).

```bash
# Pack the web app after editing data/index.html
bash tools/pack.sh

# Build firmware
python3 -m platformio run

# Upload firmware over USB-C
python3 -m platformio run -t upload

# Upload the web app filesystem (data/)
python3 -m platformio run -t uploadfs

# Host-side tests for the deterministic wiggle math
python3 -m platformio test -e native

# Serial monitor
python3 -m platformio device monitor -b 115200
```

Copy `secrets.h.example` to your own secrets file and fill in your Wi-Fi details before building.

## Design notes

- The wiggle is deterministic: `wp_hash()` and `wp_jitter()` in `src/wiggle.h` must match `hash()` and `jitter()` in `data/index.html`. No random generators are used.
- Drawings are sent as vector strokes (`POST /draw`), never bitmaps.
- The LCD and SD card share the FSPI bus, so display and SD operations are serialized with `bsp_spi_lock()` / `bsp_spi_unlock()`.
- `data/index.html` is self-contained, with no external CDN dependencies.

See [AGENT.md](AGENT.md) for the full development guide.

A project by [Studio Cowcowwow](https://cowcowwow.kr).
