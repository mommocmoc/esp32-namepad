#include "storage.h"
#include "bsp_spi.h"
#include "bsp_display.h"
#include <Arduino.h>
#include <vector>
#include <algorithm>

#define GALLERY_DIR "/gallery"
#define MAX_GALLERY_ITEMS 100
#define MIN_FREE_BYTES (500 * 1024) // 500KB reserve
#define SD_SPI_FREQ 20000000

static bool s_littlefs_ok = false;
static bool s_sd_ok = false;
static int s_current_view_idx = 0;

bool storage_has_sd(void) {
  return s_sd_ok;
}

int storage_get_current_index(void) {
  return s_current_view_idx;
}

void storage_set_current_index(int id) {
  s_current_view_idx = id;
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

static std::vector<int> get_sorted_ids(void) {
  std::vector<int> ids;
  if (!s_littlefs_ok) return ids;

  File dir = LittleFS.open(GALLERY_DIR);
  if (!dir || !dir.isDirectory()) return ids;

  File file = dir.openNextFile();
  while (file) {
    if (!file.isDirectory()) {
      const char *name = file.name();
      const char *dot = strstr(name, ".json");
      if (dot) {
        const char *p = dot - 1;
        while (p >= name && isdigit((unsigned char)*p)) p--;
        int idx = atoi(p + 1);
        if (idx > 0) {
          ids.push_back(idx);
        }
      }
    }
    file = dir.openNextFile();
  }
  std::sort(ids.begin(), ids.end());
  return ids;
}

static void enforce_quota(void) {
  if (!s_littlefs_ok) return;

  std::vector<int> ids = get_sorted_ids();

  // 1) Enforce max 100 items (FIFO)
  while (ids.size() >= MAX_GALLERY_ITEMS) {
    int oldest_id = ids.front();
    char path[32];
    snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, oldest_id);
    LittleFS.remove(path);
    Serial.printf("[Storage] FIFO: Removed oldest drawing %s (exceeded %d items)\n", path, MAX_GALLERY_ITEMS);
    ids.erase(ids.begin());
  }

  // 2) Enforce minimum free bytes (500KB)
  size_t freeBytes = LittleFS.totalBytes() - LittleFS.usedBytes();
  while (freeBytes < MIN_FREE_BYTES && !ids.empty()) {
    int oldest_id = ids.front();
    char path[32];
    snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, oldest_id);
    LittleFS.remove(path);
    Serial.printf("[Storage] Free space low: Removed oldest drawing %s\n", path);
    ids.erase(ids.begin());
    freeBytes = LittleFS.totalBytes() - LittleFS.usedBytes();
  }
}

bool storage_init(void) {
  // 1) LittleFS (내장 플래시 7.8MB)
  if (LittleFS.begin(true)) {
    s_littlefs_ok = true;
    if (!LittleFS.exists(GALLERY_DIR)) {
      LittleFS.mkdir(GALLERY_DIR);
    }
    std::vector<int> ids = get_sorted_ids();
    if (!ids.empty()) {
      s_current_view_idx = ids.back();
    }
    size_t total = LittleFS.totalBytes();
    size_t used = LittleFS.usedBytes();
    Serial.printf("[FS] Internal Flash LittleFS mounted: %u KB used / %u KB total (%u drawings)\n",
                  (unsigned)(used / 1024), (unsigned)(total / 1024), (unsigned)ids.size());
  } else {
    Serial.println("[FS] LittleFS mount failed");
  }

  // 2) MicroSD card (선택적 보조 백업)
  s_sd_ok = false;
  for (int attempt = 1; attempt <= 2; attempt++) {
    if (mount_sd()) {
      s_sd_ok = true;
      Serial.println("[SD] MicroSD mounted (optional mirror enabled)");
      break;
    }
    delay(50);
  }

  return s_littlefs_ok;
}

bool storage_save_to_gallery(const char *jsonStr, size_t length) {
  if (!s_littlefs_ok) return false;

  enforce_quota();

  std::vector<int> ids = get_sorted_ids();
  int next_id = ids.empty() ? 1 : (ids.back() + 1);
  s_current_view_idx = next_id;

  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, next_id);

  // 1) 내장 플래시 LittleFS에 저장
  File f = LittleFS.open(path, FILE_WRITE);
  bool written = false;
  if (f) {
    size_t w = f.write((const uint8_t *)jsonStr, length);
    f.close();
    written = (w == length);
    Serial.printf("[Storage] Saved to Internal Flash %s (%u bytes)\n", path, (unsigned)w);
  } else {
    Serial.printf("[Storage] Failed to open %s in LittleFS\n", path);
  }

  // 2) SD 카드가 꽂혀 있으면 보조 미러링 복사
  if (s_sd_ok && bsp_spi_lock(200)) {
    File sdf = SD.open(path, FILE_WRITE);
    if (sdf) {
      sdf.write((const uint8_t *)jsonStr, length);
      sdf.close();
      Serial.printf("[Storage] Mirrored to SD %s\n", path);
    }
    bsp_spi_unlock();
  }

  return written;
}

bool storage_load_last_drawing(Drawing &outDrawing) {
  std::vector<int> ids = get_sorted_ids();
  if (ids.empty()) return false;
  return storage_load_drawing_by_id(ids.back(), outDrawing);
}

bool storage_load_drawing_by_id(int id, Drawing &outDrawing) {
  if (!s_littlefs_ok || id <= 0) return false;

  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, id);

  File f = LittleFS.open(path, FILE_READ);
  if (!f) return false;

  size_t size = f.size();
  std::vector<char> buf(size + 1);
  f.read((uint8_t *)buf.data(), size);
  buf[size] = '\0';
  f.close();

  ParseResult res = parseDrawingJson(buf.data(), size, outDrawing);
  if (res == ParseResult::OK) {
    s_current_view_idx = id;
    Serial.printf("[Storage] Loaded drawing %s (%u strokes)\n", path, (unsigned)outDrawing.strokes.size());
    return true;
  }
  return false;
}

bool storage_get_raw_json_by_id(int id, std::string &outJson) {
  if (!s_littlefs_ok || id <= 0) return false;

  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, id);

  File f = LittleFS.open(path, FILE_READ);
  if (!f) return false;

  size_t size = f.size();
  outJson.resize(size);
  f.read((uint8_t *)&outJson[0], size);
  f.close();
  return true;
}

bool storage_delete_drawing_by_id(int id) {
  if (!s_littlefs_ok || id <= 0) return false;

  char path[32];
  snprintf(path, sizeof(path), "%s/%04d.json", GALLERY_DIR, id);

  bool removed = LittleFS.remove(path);
  if (removed) {
    Serial.printf("[Storage] Deleted drawing %s\n", path);
  }
  if (s_sd_ok && bsp_spi_lock(200)) {
    SD.remove(path);
    bsp_spi_unlock();
  }
  return removed;
}

bool storage_prev_drawing(Drawing &outDrawing) {
  std::vector<int> ids = get_sorted_ids();
  if (ids.empty()) return false;

  // Find index smaller than s_current_view_idx
  int target = -1;
  for (int i = (int)ids.size() - 1; i >= 0; i--) {
    if (ids[i] < s_current_view_idx) {
      target = ids[i];
      break;
    }
  }
  // Wrap around to latest if reached start
  if (target == -1) target = ids.back();

  return storage_load_drawing_by_id(target, outDrawing);
}

bool storage_next_drawing(Drawing &outDrawing) {
  std::vector<int> ids = get_sorted_ids();
  if (ids.empty()) return false;

  // Find index larger than s_current_view_idx
  int target = -1;
  for (size_t i = 0; i < ids.size(); i++) {
    if (ids[i] > s_current_view_idx) {
      target = ids[i];
      break;
    }
  }
  // Wrap around to first if reached end
  if (target == -1) target = ids.front();

  return storage_load_drawing_by_id(target, outDrawing);
}

std::vector<GalleryItem> storage_get_gallery_items(void) {
  std::vector<GalleryItem> items;
  std::vector<int> ids = get_sorted_ids();

  for (int id : ids) {
    Drawing d;
    if (storage_load_drawing_by_id(id, d)) {
      GalleryItem item;
      item.id = id;
      item.strokeCount = d.strokes.size();
      item.bg = d.bg;
      char fn[16];
      snprintf(fn, sizeof(fn), "%04d.json", id);
      item.filename = fn;
      items.push_back(item);
    }
  }
  return items;
}

void storage_load_sample_drawing(Drawing &outDrawing) {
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
