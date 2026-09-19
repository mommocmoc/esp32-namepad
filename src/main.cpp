#include <Arduino.h>
#include "bsp_display.h"
#include "bsp_spi.h"
#include "storage.h"
#include "net.h"
#include "drawing.h"

static Drawing g_drawing;
static SemaphoreHandle_t g_drawingMux = NULL;
static volatile bool g_needsRedraw = true;
static int g_lastFrame = -1;

void onDrawingReceived(const Drawing &newDrawing, const char *rawJson, size_t length) {
  if (xSemaphoreTake(g_drawingMux, pdMS_TO_TICKS(500)) == pdTRUE) {
    g_drawing = newDrawing;
    g_needsRedraw = true;
    g_lastFrame = -1;
    xSemaphoreGive(g_drawingMux);

    // Save to LittleFS internal storage
    storage_save_to_gallery(rawJson, length);
    Serial.printf("[APP] New drawing received: %u strokes, wig=%d, fps=%d, frames=%d\n",
                  (unsigned)g_drawing.strokes.size(), g_drawing.wiggle, g_drawing.fps, g_drawing.frames);
  }
}

void onDrawingSelected(const Drawing &selectedDrawing) {
  if (xSemaphoreTake(g_drawingMux, pdMS_TO_TICKS(500)) == pdTRUE) {
    g_drawing = selectedDrawing;
    g_needsRedraw = true;
    g_lastFrame = -1;
    xSemaphoreGive(g_drawingMux);
    Serial.printf("[APP] Drawing selected: %u strokes\n", (unsigned)g_drawing.strokes.size());
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\n==================================");
  Serial.println("  꼬물꼬물 그림판 (wiggle-pad)");
  Serial.println("==================================");

  g_drawingMux = xSemaphoreCreateMutex();

  // 1) LCD Display & PSRAM Sprite
  bsp_display_init();

  // 2) Shared SPI bus for SD Card
  bsp_spi_init();

  // 3) Storage (LittleFS + SD Card)
  storage_init();

  // 4) Load last drawing or sample drawing
  if (!storage_load_last_drawing(g_drawing)) {
    Serial.println("[APP] Loading default sample drawing");
    storage_load_sample_drawing(g_drawing);
  }
  g_needsRedraw = true;

  // 5) Network, SoftAP & Captive Portal
  net_init(onDrawingReceived, onDrawingSelected);

  Serial.printf("[APP] Setup complete. Free heap: %u, Free PSRAM: %u\n",
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
}

void loop() {
  net_poll();

  // 1) Poll touch gestures on the 2-inch LCD
  TouchGesture gesture = bsp_display_poll_touch();
  if (gesture == TouchGesture::SWIPE_LEFT) {
    // Next drawing
    if (xSemaphoreTake(g_drawingMux, pdMS_TO_TICKS(200)) == pdTRUE) {
      if (storage_next_drawing(g_drawing)) {
        g_needsRedraw = true;
        g_lastFrame = -1;
      }
      xSemaphoreGive(g_drawingMux);
    }
  } else if (gesture == TouchGesture::SWIPE_RIGHT) {
    // Previous drawing
    if (xSemaphoreTake(g_drawingMux, pdMS_TO_TICKS(200)) == pdTRUE) {
      if (storage_prev_drawing(g_drawing)) {
        g_needsRedraw = true;
        g_lastFrame = -1;
      }
      xSemaphoreGive(g_drawingMux);
    }
  }

  // 2) Render loop
  if (xSemaphoreTake(g_drawingMux, pdMS_TO_TICKS(20)) == pdTRUE) {
    bool wig = g_drawing.wiggle;
    int fps = g_drawing.fps > 0 ? g_drawing.fps : 8;
    int frames = g_drawing.frames > 0 ? g_drawing.frames : 3;

    if (wig) {
      uint32_t interval = 1000 / fps;
      int currentFrame = (millis() / interval) % frames;

      if (currentFrame != g_lastFrame || g_needsRedraw) {
        g_lastFrame = currentFrame;
        g_needsRedraw = false;
        render_drawing_frame(g_drawing, currentFrame);
      }
    } else {
      if (g_needsRedraw) {
        g_needsRedraw = false;
        g_lastFrame = 0;
        render_drawing_frame(g_drawing, 0);
      }
    }

    xSemaphoreGive(g_drawingMux);
  }

  vTaskDelay(pdMS_TO_TICKS(5));
}
