#include "drawing.h"
#include "wiggle.h"
#include <ArduinoJson.h>
#include <algorithm>

ParseResult parseDrawingJson(const char *jsonStr, size_t length, Drawing &outDrawing) {
  if (length > 128 * 1024) {
    return ParseResult::PAYLOAD_TOO_LARGE;
  }

  JsonDocument doc;
  DeserializationError err = deserializeJson(doc, jsonStr, length);
  if (err) {
    return ParseResult::BAD_REQUEST;
  }

  int version = doc["v"] | 0;
  if (version != 1) {
    return ParseResult::BAD_REQUEST;
  }

  int w = doc["w"] | 0;
  int h = doc["h"] | 0;
  // Support both portrait (240x320) and landscape (320x240)
  if (!((w == 240 && h == 320) || (w == 320 && h == 240))) {
    return ParseResult::BAD_REQUEST;
  }

  outDrawing.version = version;
  outDrawing.width = w;
  outDrawing.height = h;

  const char *bgStr = doc["bg"] | "#FFFFFF";
  outDrawing.bg = hexToRGB565(bgStr);

  outDrawing.wiggle = (doc["wig"] | 1) != 0;
  outDrawing.amp = doc["amp"] | 1.1f;
  outDrawing.fps = doc["fps"] | 8;
  if (outDrawing.fps <= 0) outDrawing.fps = 8;
  outDrawing.frames = doc["frames"] | 3;
  if (outDrawing.frames <= 0) outDrawing.frames = 3;

  outDrawing.strokes.clear();
  JsonArray sArr = doc["s"].as<JsonArray>();
  if (sArr.isNull()) {
    return ParseResult::OK;
  }

  size_t strokeCount = sArr.size();
  if (strokeCount > 400) {
    return ParseResult::BAD_REQUEST;
  }

  size_t totalPoints = 0;
  outDrawing.strokes.reserve(strokeCount);

  for (JsonObject stObj : sArr) {
    Stroke stroke;
    const char *colStr = stObj["c"] | "#1A1A1A";
    stroke.color = hexToRGB565(colStr);
    stroke.thickness = stObj["t"] | 6.0f;
    if (stroke.thickness < 3.0f) stroke.thickness = 3.0f;

    JsonArray pArr = stObj["p"].as<JsonArray>();
    size_t numCoords = pArr.size();
    if (numCoords < 2 || (numCoords % 2) != 0) {
      continue;
    }

    size_t pts = numCoords / 2;
    totalPoints += pts;
    if (totalPoints > 9000) {
      return ParseResult::BAD_REQUEST;
    }

    stroke.points.reserve(numCoords);
    for (size_t i = 0; i < numCoords; i += 2) {
      float x = pArr[i].as<float>();
      float y = pArr[i + 1].as<float>();
      x = std::max(0.0f, std::min((float)w, x));
      y = std::max(0.0f, std::min((float)h, y));
      stroke.points.push_back(x);
      stroke.points.push_back(y);
    }
    outDrawing.strokes.push_back(std::move(stroke));
  }

  return ParseResult::OK;
}
