#pragma once

#include "drawing.h"
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>
#include <vector>
#include <string>

struct GalleryItem {
  int id;
  size_t strokeCount;
  uint16_t bg;
  std::string filename;
};

bool storage_init(void);
bool storage_has_sd(void);
bool storage_save_to_gallery(const char *jsonStr, size_t length);
bool storage_load_last_drawing(Drawing &outDrawing);
void storage_load_sample_drawing(Drawing &outDrawing);

// Gallery management APIs
std::vector<GalleryItem> storage_get_gallery_items(void);
bool storage_load_drawing_by_id(int id, Drawing &outDrawing);
bool storage_get_raw_json_by_id(int id, std::string &outJson);
bool storage_delete_drawing_by_id(int id);
bool storage_prev_drawing(Drawing &outDrawing);
bool storage_next_drawing(Drawing &outDrawing);
int storage_get_current_index(void);
void storage_set_current_index(int id);
