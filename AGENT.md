# AGENT.md - wiggle-pad (esp32-namepad) Development & Operations Guide

This guide enables AI coding agents and autonomous developer tools to understand, set up, build, test, and flash this ESP32-S3 interactive drawing and animation project.

---

## 1. Project Overview

**wiggle-pad (esp32-namepad)** is a dedicated hardware appliance for kids (designed for a 5-year-old).
* Drawings created on an iPad/smartphone web app are sent over Wi-Fi to a Waveshare ESP32-S3 Touch LCD (2.0-inch) board.
* The device runs a deterministic vector wiggle/jitter algorithm to animate strokes in real time.
* Supports **Landscape (320×240, default)** and **Portrait (240×320)** canvas modes.
* Touch gestures on the LCD screen allow browsing drawings (Swipe Left: Next, Swipe Right: Prev).
* On first boot the device starts an open setup SoftAP (`roapad-setup`) where the user configures their own WPA2 password (8+ chars, saved to LittleFS `/config.json`); thereafter it boots into the WPA2-protected SoftAP (`roapad`) with DNS Captive Portal serving the single-file web app directly from internal LittleFS flash.
* Built-in 100-item FIFO rotation safeguards internal flash memory.

---

## 2. Hardware Specifications

| Component | Specification / Setting | Notes |
|---|---|---|
| **Board** | Waveshare ESP32-S3-Touch-LCD-2 | 16MB Flash, 8MB OPI PSRAM |
| **MCU** | ESP32-S3 (Dual-core Xtensa LX7, 240MHz) | Native USB CDC on boot enabled |
| **LCD** | 2.0" IPS 320×240 (ST7789T3, SPI) | FSPI shared with MicroSD |
| **Touch IC** | CST816S (I2C addr: `0x15`, SDA: 4, SCL: 5) | Polled for touch / swipe events |
| **Storage** | LittleFS (3.5MB partition) + MicroSD | LittleFS stores webapp & gallery |

---

## 3. Environment Setup

### Prerequisites
* Python 3 with PlatformIO CLI installed (`python3 -m pip install platformio` or `pio`)
* `esptool.py` (managed automatically by PlatformIO)
* `gzip` (macOS/Linux built-in for packing web assets)

### Tool Paths & Invocations
On macOS / Linux environments where `pio` may not be directly on global PATH:
```bash
# Use python3 -m platformio
python3 -m platformio --version
```

---

## 4. Build, Pack, and Flash Commands

### A. Web App Asset Packaging (LittleFS)
Whenever `data/index.html` is modified, regenerate the gzipped binary:
```bash
bash tools/pack.sh
```
*Input: `data/index.html` -> Output: `data/index.html.gz`*

### B. Compile Firmware
```bash
python3 -m platformio run
```

### C. Upload Firmware to ESP32-S3
Connect the board via USB-C (USB CDC / JTAG port):
```bash
python3 -m platformio run -t upload
```

### D. Upload LittleFS Web App Filesystem
Uploads `data/` (`index.html`, `index.html.gz`) to the board's internal flash:
```bash
python3 -m platformio run -t uploadfs
```

### E. Run Unit / Deterministic Algorithm Tests
Runs host-side native tests (validating deterministic jitter hash math):
```bash
python3 -m platformio test -e native
```

### F. Serial Monitor
```bash
python3 -m platformio device monitor -b 115200
```

---

## 5. Critical Architecture Rules & Constraints (DO NOT BREAK)

1. **Deterministic Wiggle Algorithm**:
   - `wp_hash()` and `wp_jitter()` in `src/wiggle.h` MUST exactly match JavaScript `hash()` and `jitter()` in `data/index.html`.
   - Never use random generators (`rand()` / `Math.random()`). Jitter is a deterministic function of `(stroke_index, point_index, frame)`.
2. **Vector Strokes Contract**:
   - Payloads are vector paths, never bitmaps.
   - Body format: `POST /draw` with JSON `{ v: 1, w, h, bg, wig, amp, fps, frames, s: [...] }`.
   - Allowed resolutions: `320x240` (Landscape) and `240x320` (Portrait).
3. **FSPI Mutex Lock**:
   - ST7789 LCD and SD Card share FSPI (MOSI 38, SCLK 39, MISO 40).
   - Any LCD sprite push or SD file operation must be wrapped with `bsp_spi_lock()` / `bsp_spi_unlock()`.
4. **Single-File Web App**:
   - `data/index.html` is self-contained (HTML, CSS, JS, SVG) for zero external CDN dependencies in standalone car/outdoor battery operation.
