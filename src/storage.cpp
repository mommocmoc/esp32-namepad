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
  const char *sampleJson = R"rawjson({"v":1,"w":320,"h":240,"bg":"#FFFFFF","wig":1,"amp":1.1,"fps":8,"frames":3,"s":[{"c":"#E8384F","t":5.5,"p":[77.5,26.0,82.8,64.0,88.1,39.3,93.4,64.0,98.8,26.0]},{"c":"#FF8A3D","t":5.5,"p":[103.7,49.6,116.9,49.6,115.9,38.2,110.5,35.5,105.0,41.2,103.7,50.7,105.7,62.1,113.0,64.0,117.2,59.4]},{"c":"#FFC93C","t":5.5,"p":[126.4,26.0,126.4,60.2,128.7,64.0]},{"c":"#7DC242","t":5.5,"p":[149.2,40.4,144.1,35.5,138.1,40.4,136.4,50.7,138.1,61.0,144.1,64.0,149.2,61.0]},{"c":"#17A398","t":5.5,"p":[163.4,35.5,158.3,40.4,156.6,50.7,158.3,61.0,163.4,64.0,168.5,61.0,170.2,50.7,168.5,40.4,163.4,35.5]},{"c":"#3EA0F0","t":5.5,"p":[177.7,39.3,177.7,64.0]},{"c":"#3EA0F0","t":5.5,"p":[177.7,46.9,181.5,36.6,185.7,44.2,185.7,64.0]},{"c":"#3EA0F0","t":5.5,"p":[185.7,46.9,190.0,36.6,193.8,44.2,193.8,64.0]},{"c":"#3B4EDB","t":5.5,"p":[201.2,49.6,214.5,49.6,213.5,38.2,208.0,35.5,202.6,41.2,201.2,50.7,203.3,62.1,210.6,64.0,214.8,59.4]},{"c":"#9B5DE5","t":5.5,"p":[224.0,61.0,224.9,65.9,223.0,73.5]},{"c":"#7DC242","t":5.5,"p":[53.8,88.0,60.0,88.0]},{"c":"#7DC242","t":5.5,"p":[56.9,88.0,56.9,124.0]},{"c":"#7DC242","t":5.5,"p":[53.8,124.0,60.0,124.0]},{"c":"#17A398","t":5.5,"p":[68.9,88.0,70.2,92.3,67.6,98.1]},{"c":"#3EA0F0","t":5.5,"p":[78.9,100.6,78.9,124.0]},{"c":"#3EA0F0","t":5.5,"p":[78.9,107.8,82.5,98.1,86.5,105.3,86.5,124.0]},{"c":"#3EA0F0","t":5.5,"p":[86.5,107.8,90.5,98.1,94.1,105.3,94.1,124.0]},{"c":"#3B4EDB","t":5.5,"p":[113.3,88.0,113.3,124.0]},{"c":"#3B4EDB","t":5.5,"p":[113.3,88.0,121.8,88.0,125.3,95.9,122.1,105.3,113.3,105.3]},{"c":"#3B4EDB","t":5.5,"p":[118.9,105.3,125.0,124.0]},{"c":"#9B5DE5","t":5.5,"p":[138.1,97.0,133.3,101.7,131.7,111.4,133.3,121.1,138.1,124.0,142.9,121.1,144.5,111.4,142.9,101.7,138.1,97.0]},{"c":"#FF7EB6","t":5.5,"p":[162.4,104.2,158.1,98.1,152.5,102.4,150.9,111.4,152.8,122.2,159.2,124.0,162.4,118.6]},{"c":"#FF7EB6","t":5.5,"p":[162.4,99.5,162.4,124.0]},{"c":"#E8384F","t":5.5,"p":[170.9,88.0,170.9,124.0]},{"c":"#E8384F","t":5.5,"p":[170.9,88.0,180.0,88.0,183.2,97.0,180.0,106.7,170.9,106.7]},{"c":"#FF8A3D","t":5.5,"p":[200.8,104.2,196.5,98.1,190.9,102.4,189.3,111.4,191.2,122.2,197.6,124.0,200.8,118.6]},{"c":"#FF8A3D","t":5.5,"p":[200.8,99.5,200.8,124.0]},{"c":"#FFC93C","t":5.5,"p":[220.0,88.0,220.0,124.0]},{"c":"#FFC93C","t":5.5,"p":[220.0,118.6,216.8,124.0,210.4,122.2,208.5,111.4,210.1,102.4,215.7,98.1,220.0,104.2]},{"c":"#7DC242","t":6.7,"p":[241.7,102.4]},{"c":"#7DC242","t":6.7,"p":[241.7,115.0]},{"c":"#17A398","t":5.5,"p":[251.5,89.8,255.3,99.5,256.2,106.7,255.3,115.0,251.5,124.7]},{"c":"#17A398","t":3.5,"p":[41.9,169.5,39.0,164.0,36.2,170.2,36.0,179.8,39.0,186.0,41.9,180.5]},{"c":"#3EA0F0","t":3.5,"p":[50.5,169.5,48.0,172.4,47.1,178.3,48.0,184.2,50.5,186.0,53.1,184.2,53.9,178.3,53.1,172.4,50.5,169.5]},{"c":"#3B4EDB","t":3.5,"p":[59.2,171.7,59.2,186.0]},{"c":"#3B4EDB","t":3.5,"p":[59.2,176.1,61.8,170.2,65.2,175.0,65.2,186.0]},{"c":"#9B5DE5","t":3.5,"p":[71.0,171.7,71.0,186.0]},{"c":"#9B5DE5","t":3.5,"p":[71.0,176.1,73.5,170.2,76.9,175.0,76.9,186.0]},{"c":"#FF7EB6","t":3.5,"p":[82.2,177.6,88.9,177.6,88.3,171.0,85.6,169.5,82.9,172.8,82.2,178.3,83.2,184.9,86.9,186.0,89.0,183.4]},{"c":"#E8384F","t":3.5,"p":[100.3,172.4,97.8,169.5,94.8,172.4,93.9,178.3,94.8,184.2,97.8,186.0,100.3,184.2]},{"c":"#FF8A3D","t":3.5,"p":[106.9,166.2,106.9,183.8,108.3,186.0]},{"c":"#FF8A3D","t":3.5,"p":[105.5,171.7,108.3,171.7]},{"c":"#FFC93C","t":3.5,"p":[118.6,164.0,121.3,186.0,123.9,171.7,126.6,186.0,129.2,164.0]},{"c":"#7DC242","t":4.7,"p":[134.8,167.3]},{"c":"#7DC242","t":3.5,"p":[134.8,172.4,134.8,186.0]},{"c":"#17A398","t":3.5,"p":[141.2,176.1,144.0,176.1]},{"c":"#3EA0F0","t":3.5,"p":[149.8,164.0,149.8,186.0]},{"c":"#3EA0F0","t":3.5,"p":[149.8,164.0,155.0,164.0]},{"c":"#3EA0F0","t":3.5,"p":[149.8,173.9,153.8,173.9]},{"c":"#3B4EDB","t":4.7,"p":[161.8,167.3]},{"c":"#3B4EDB","t":3.5,"p":[161.8,172.4,161.8,186.0]},{"c":"#9B5DE5","t":4.7,"p":[169.7,172.8]},{"c":"#9B5DE5","t":4.7,"p":[169.7,180.5]},{"c":"#FF7EB6","t":3.5,"p":[182.8,171.7,182.8,186.0]},{"c":"#FF7EB6","t":3.5,"p":[182.8,176.1,185.4,170.6,188.0,172.4]},{"c":"#E8384F","t":3.5,"p":[197.1,169.5,194.5,172.4,193.7,178.3,194.5,184.2,197.1,186.0,199.7,184.2,200.5,178.3,199.7,172.4,197.1,169.5]},{"c":"#FF8A3D","t":3.5,"p":[211.5,173.9,209.2,170.2,206.2,172.8,205.4,178.3,206.4,184.9,209.8,186.0,211.5,182.7]},{"c":"#FF8A3D","t":3.5,"p":[211.5,171.0,211.5,186.0]},{"c":"#FFC93C","t":3.5,"p":[217.5,171.7,217.5,192.2]},{"c":"#FFC93C","t":3.5,"p":[217.5,173.9,220.9,170.2,223.5,175.0,223.5,182.7,220.9,186.0,217.5,182.7]},{"c":"#7DC242","t":3.5,"p":[234.9,173.9,232.6,170.2,229.6,172.8,228.8,178.3,229.8,184.9,233.2,186.0,234.9,182.7]},{"c":"#7DC242","t":3.5,"p":[234.9,171.0,234.9,186.0]},{"c":"#17A398","t":3.5,"p":[246.6,164.0,246.6,186.0]},{"c":"#17A398","t":3.5,"p":[246.6,182.7,244.9,186.0,241.5,184.9,240.5,178.3,241.3,172.8,244.3,170.2,246.6,173.9]},{"c":"#3EA0F0","t":3.5,"p":[252.3,176.1,255.1,176.1]},{"c":"#3B4EDB","t":3.5,"p":[266.0,172.8,263.5,170.2,260.9,173.2,263.5,178.3,266.0,183.4,263.5,186.0,260.8,183.4]},{"c":"#9B5DE5","t":3.5,"p":[271.8,177.6,278.4,177.6,277.9,171.0,275.2,169.5,272.5,172.8,271.8,178.3,272.8,184.9,276.4,186.0,278.6,183.4]},{"c":"#FF7EB6","t":3.5,"p":[284.7,166.2,284.7,183.8,286.1,186.0]},{"c":"#FF7EB6","t":3.5,"p":[283.3,171.7,286.1,171.7]},{"c":"#E8384F","t":3.5,"p":[291.8,171.7,291.8,182.7,294.7,186.0,297.5,182.7]},{"c":"#E8384F","t":3.5,"p":[297.5,171.7,297.5,186.0]},{"c":"#FF8A3D","t":3.5,"p":[303.5,171.7,303.5,192.2]},{"c":"#FF8A3D","t":3.5,"p":[303.5,173.9,306.9,170.2,309.4,175.0,309.4,182.7,306.9,186.0,303.5,182.7]},{"c":"#FFC93C","t":4.5,"p":[36,32,44,32]},{"c":"#FFC93C","t":4.5,"p":[40,26,40,38]},{"c":"#FF7EB6","t":4.5,"p":[276,34,284,34]},{"c":"#FF7EB6","t":4.5,"p":[280,28,280,40]},{"c":"#4de2d6","t":4.0,"p":[26,172,32,172]},{"c":"#4de2d6","t":4.0,"p":[29,168,29,176]},{"c":"#ffd154","t":4.0,"p":[290,172,296,172]},{"c":"#ffd154","t":4.0,"p":[293,168,293,176]}]})rawjson";
  parseDrawingJson(sampleJson, strlen(sampleJson), outDrawing);
}
