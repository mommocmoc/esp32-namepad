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
  const char *sampleJson = R"rawjson({"v":1,"w":320,"h":240,"bg":"#FFFFFF","wig":1,"amp":1.1,"fps":8,"frames":3,"s":[{"c":"#E8384F","t":6.0,"p":[62.5,42.0,68.8,88.0,75.0,58.1,81.2,88.0,87.5,42.0]},{"c":"#FF8A3D","t":6.0,"p":[94.0,70.5,109.6,70.5,108.4,56.7,102.0,53.5,95.6,60.4,94.0,71.9,96.4,85.7,105.0,88.0,110.0,82.5]},{"c":"#FFC93C","t":6.0,"p":[121.5,42.0,121.5,83.4,124.2,88.0]},{"c":"#7DC242","t":6.0,"p":[149.0,59.5,143.0,53.5,136.0,59.5,134.0,71.9,136.0,84.3,143.0,88.0,149.0,84.3]},{"c":"#17A398","t":6.0,"p":[166.5,53.5,160.5,59.5,158.5,71.9,160.5,84.3,166.5,88.0,172.5,84.3,174.5,71.9,172.5,59.5,166.5,53.5]},{"c":"#3EA0F0","t":6.0,"p":[184.0,58.1,184.0,88.0]},{"c":"#3EA0F0","t":6.0,"p":[184.0,67.3,188.5,54.9,193.5,64.1,193.5,88.0]},{"c":"#3EA0F0","t":6.0,"p":[193.5,67.3,198.5,54.9,203.0,64.1,203.0,88.0]},{"c":"#3B4EDB","t":6.0,"p":[212.5,70.5,228.1,70.5,226.9,56.7,220.5,53.5,214.1,60.4,212.5,71.9,214.9,85.7,223.5,88.0,228.5,82.5]},{"c":"#9B5DE5","t":6.0,"p":[239.9,84.3,241.1,90.3,238.8,99.5]},{"c":"#7DC242","t":6.0,"p":[39.0,125.0,45.9,125.0]},{"c":"#7DC242","t":6.0,"p":[42.5,125.0,42.5,169.0]},{"c":"#7DC242","t":6.0,"p":[39.0,169.0,45.9,169.0]},{"c":"#17A398","t":6.0,"p":[56.9,125.0,58.3,130.3,55.4,137.3]},{"c":"#3EA0F0","t":6.0,"p":[69.0,140.4,69.0,169.0]},{"c":"#3EA0F0","t":6.0,"p":[69.0,149.2,73.0,137.3,77.5,146.1,77.5,169.0]},{"c":"#3EA0F0","t":6.0,"p":[77.5,149.2,82.0,137.3,86.1,146.1,86.1,169.0]},{"c":"#3B4EDB","t":6.0,"p":[109.5,125.0,109.5,169.0]},{"c":"#3B4EDB","t":6.0,"p":[109.5,125.0,119.0,125.0,123.0,134.7,119.4,146.1,109.5,146.1]},{"c":"#3B4EDB","t":6.0,"p":[115.8,146.1,122.6,169.0]},{"c":"#9B5DE5","t":6.0,"p":[138.3,136.0,132.9,141.7,131.1,153.6,132.9,165.5,138.3,169.0,143.7,165.5,145.5,153.6,143.7,141.7,138.3,136.0]},{"c":"#FF7EB6","t":6.0,"p":[166.6,144.8,161.7,137.3,155.4,142.6,153.6,153.6,155.8,166.8,163.0,169.0,166.6,162.4]},{"c":"#FF7EB6","t":6.0,"p":[166.6,139.1,166.6,169.0]},{"c":"#E8384F","t":6.0,"p":[177.0,125.0,177.0,169.0]},{"c":"#E8384F","t":6.0,"p":[177.0,125.0,187.3,125.0,190.9,136.0,187.3,147.9,177.0,147.9]},{"c":"#FF8A3D","t":6.0,"p":[211.6,144.8,206.7,137.3,200.4,142.6,198.6,153.6,200.8,166.8,208.0,169.0,211.6,162.4]},{"c":"#FF8A3D","t":6.0,"p":[211.6,139.1,211.6,169.0]},{"c":"#FFC93C","t":6.0,"p":[234.1,125.0,234.1,169.0]},{"c":"#FFC93C","t":6.0,"p":[234.1,162.4,230.5,169.0,223.3,166.8,221.1,153.6,222.9,142.6,229.2,137.3,234.1,144.8]},{"c":"#7DC242","t":7.0,"p":[260.2,142.6]},{"c":"#7DC242","t":7.0,"p":[260.2,158.0]},{"c":"#17A398","t":6.0,"p":[272.2,127.2,276.4,139.1,277.4,147.9,276.4,158.0,272.2,169.9]},{"c":"#FFC93C","t":6,"p":[30,42,38,42]},{"c":"#FFC93C","t":6,"p":[34,36,34,48]},{"c":"#FF7EB6","t":6,"p":[282,45,290,45]},{"c":"#FF7EB6","t":6,"p":[286,39,286,51]},{"c":"#7DC242","t":6,"p":[35,195,41,202,48,198]},{"c":"#3EA0F0","t":6,"p":[278,195,286,195]},{"c":"#3EA0F0","t":6,"p":[282,189,282,201]}]})rawjson";
  parseDrawingJson(sampleJson, strlen(sampleJson), outDrawing);
}
