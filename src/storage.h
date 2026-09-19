#pragma once

#include "drawing.h"
#include <FS.h>
#include <LittleFS.h>
#include <SD.h>

bool storage_init(void);
bool storage_has_sd(void);
bool storage_save_to_gallery(const char *jsonStr, size_t length);
bool storage_load_last_drawing(Drawing &outDrawing);
void storage_load_sample_drawing(Drawing &outDrawing);
