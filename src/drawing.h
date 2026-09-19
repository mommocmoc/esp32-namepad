#pragma once

#include <stdint.h>
#include <vector>
#include <string>

struct Stroke {
  uint16_t color;           // RGB565
  float thickness;          // 3, 6, 11
  std::vector<float> points;// [x0, y0, x1, y1, ...]
};

struct Drawing {
  int version = 1;
  int width = 240;
  int height = 320;
  uint16_t bg = 0xFFFF;     // RGB565 (#FFFFFF)
  bool wiggle = true;
  float amp = 1.1f;
  int fps = 8;
  int frames = 3;
  std::vector<Stroke> strokes;
};

// Result codes for parsing
enum class ParseResult {
  OK = 200,
  BAD_REQUEST = 400,
  PAYLOAD_TOO_LARGE = 413
};

// Parses JSON string into Drawing struct. Returns ParseResult.
ParseResult parseDrawingJson(const char *jsonStr, size_t length, Drawing &outDrawing);
