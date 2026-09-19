#include "storage.h"
#include "bsp_spi.h"
#include "bsp_display.h"
#include <Arduino.h>
#include <vector>
#include <algorithm>

#define GALLERY_DIR "/gallery"
#define SD_SPI_FREQ 20000000

static bool s_littlefs_ok = false;
static bool s_sd_ok = false;
static int s_latest_gallery_idx = 0;

bool storage_has_sd(void) {
  return s_sd_ok;
}

static bool mount_sd(void) {
  if (!bsp_spi_lock(200)) return false;

  bool ok = false;
  if (SD.begin(BSP_PIN_SD_CS, bsp_spi, SD_SPI_FREQ)) {
    if (SD.cardType() != CARD_NONE) {
      if (!SD.exists(GALLERY_DIR)) {
        SD.mkdir(GALLERY_DIR);
      }
      ok = true;
    } else {
      SD.end();
    }
  }

  bsp_spi_unlock();
  return ok;
}

static void scan_gallery(void) {
  s_latest_gallery_idx = 0;
  if (!s_sd_ok) return;

  if (!bsp_spi_lock(200)) return;

  File dir = SD.open(GALLERY_DIR);
  if (dir && dir.isDirectory()) {
    File file = dir.openNextFile();
    while (file) {
      if (!file.isDirectory()) {
        const char *name = file.name();
        // Look for pattern like 0001.json or /gallery/0001.json
        const char *dot = strstr(name, ".json");
        if (dot) {
          const char *p = dot - 1;
          while (p >= name && isdigit((unsigned char)*p)) p--;
          int idx = atoi(p + 1);
          if (idx > s_latest_gallery_idx) {
            s_latest_gallery_idx = idx;
          }
        }
      }
      file = dir.openNextFile();
    }
  }

  bsp_spi_unlock();
  Serial.printf("[SD] Gallery scan complete, latest index: %d\n", s_latest_gallery_idx);
}

bool storage_init(void) {
  // 1) LittleFS
  if (LittleFS.begin(true)) {
    s_littlefs_ok = true;
    Serial.println("[FS] LittleFS mounted successfully");
  } else {
    Serial.println("[FS] LittleFS mount failed");
  }

  // 2) MicroSD card
  s_sd_ok = false;
  for (int attempt = 1; attempt <= 3; attempt++) {
    if (mount_sd()) {
      s_sd_ok = true;
      Serial.printf("[SD] MicroSD mounted (attempt %d/3)\n", attempt);
      break;
    }
    delay(100);
  }

  if (s_sd_ok) {
    scan_gallery();
  } else {
    Serial.println("[SD] MicroSD card not detected or mount failed");
  }

  return s_littlefs_ok;
}

bool storage_save_to_gallery(const char *jsonStr, size_t length) {
  if (!s_sd_ok) return false;

  if (!bsp_spi_lock(500)) return false;

  s_latest_gallery_idx++;
  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, s_latest_gallery_idx);

  File f = SD.open(path, FILE_WRITE);
  bool written = false;
  if (f) {
    size_t w = f.write((const uint8_t *)jsonStr, length);
    f.close();
    written = (w == length);
    Serial.printf("[SD] Saved drawing to %s (%u bytes)\n", path, (unsigned)w);
  } else {
    Serial.printf("[SD] Failed to open %s for writing\n", path);
  }

  bsp_spi_unlock();
  return written;
}

bool storage_load_last_drawing(Drawing &outDrawing) {
  if (!s_sd_ok || s_latest_gallery_idx <= 0) return false;

  if (!bsp_spi_lock(500)) return false;

  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, s_latest_gallery_idx);

  File f = SD.open(path, FILE_READ);
  if (!f) {
    bsp_spi_unlock();
    return false;
  }

  size_t size = f.size();
  std::vector<char> buf(size + 1);
  f.read((uint8_t *)buf.data(), size);
  buf[size] = '\0';
  f.close();
  bsp_spi_unlock();

  ParseResult res = parseDrawingJson(buf.data(), size, outDrawing);
  if (res == ParseResult::OK) {
    Serial.printf("[SD] Restored last drawing from %s (%u strokes)\n", path, (unsigned)outDrawing.strokes.size());
    return true;
  }

  return false;
}

void storage_load_sample_drawing(Drawing &outDrawing) {
  // Sample drawing from index.html
  const char *sampleJson = 
    "{"
    "\"v\":1,\"w\":240,\"h\":320,\"bg\":\"#FFFFFF\",\"wig\":1,\"amp\":1.1,\"fps\":8,\"frames\":3,"
    "\"s\":["
    "{\"c\":\"#FF7EB6\",\"t\":6,\"p\":[70,120,60,104,70,92,86,98,102,90,116,100,108,118,90,132,78,128,70,120]},"
    "{\"c\":\"#FFC93C\",\"t\":6,\"p\":[152,74,160,96,184,98,166,114,172,138,152,124,132,138,138,114,120,98,144,96,152,74]},"
    "{\"c\":\"#7DC242\",\"t\":11,\"p\":[26,258,62,240,96,262,132,238,168,260,206,240,216,246]},"
    "{\"c\":\"#3EA0F0\",\"t\":3,\"p\":[92,176,118,168,146,178,172,170]}"
    "]"
    "}";

  parseDrawingJson(sampleJson, strlen(sampleJson), outDrawing);
}
