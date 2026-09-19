#include "bsp_display.h"
#include "wiggle.h"
#include "bsp_spi.h"
#include <math.h>

LGFX::LGFX(void) {
  // --- SPI bus ---
  {
    auto cfg = _bus_instance.config();
    cfg.spi_host = SPI2_HOST;
    cfg.spi_mode = 0;
    cfg.freq_write = 40000000;
    cfg.freq_read  = 16000000;
    cfg.spi_3wire  = true;
    cfg.use_lock   = true;
    cfg.dma_channel = SPI_DMA_CH_AUTO;
    cfg.pin_sclk = BSP_PIN_SPI_SCLK;
    cfg.pin_mosi = BSP_PIN_SPI_MOSI;
    cfg.pin_miso = BSP_PIN_SPI_MISO;
    cfg.pin_dc   = BSP_PIN_LCD_DC;
    _bus_instance.config(cfg);
    _panel_instance.setBus(&_bus_instance);
  }
  // --- Panel ---
  {
    auto cfg = _panel_instance.config();
    cfg.pin_cs           = BSP_PIN_LCD_CS;
    cfg.pin_rst          = BSP_PIN_LCD_RST;
    cfg.pin_busy         = -1;
    cfg.panel_width      = LCD_WIDTH;
    cfg.panel_height     = LCD_HEIGHT;
    cfg.offset_x         = 0;
    cfg.offset_y         = 0;
    cfg.offset_rotation  = 0;
    cfg.dummy_read_pixel = 8;
    cfg.dummy_read_bits  = 1;
    cfg.readable         = false;
    cfg.invert           = true;  // IPS panel
    cfg.rgb_order        = false;
    cfg.dlen_16bit       = false;
    cfg.bus_shared       = true;  // Shares SPI bus with SD card
    _panel_instance.config(cfg);
  }
  // --- Backlight ---
  {
    auto cfg = _light_instance.config();
    cfg.pin_bl = BSP_PIN_LCD_BL;
    cfg.invert = false;
    cfg.freq   = 5000;
    cfg.pwm_channel = 7;
    _light_instance.config(cfg);
    _panel_instance.setLight(&_light_instance);
  }
  // --- Touch (CST816S via I2C) ---
  {
    auto cfg = _touch_instance.config();
    cfg.i2c_port = 0;
    cfg.i2c_addr = 0x15;
    cfg.pin_sda = BSP_PIN_TP_SDA;
    cfg.pin_scl = BSP_PIN_TP_SCL;
    cfg.pin_int = -1;
    cfg.pin_rst = -1;
    cfg.freq = 400000;
    cfg.x_min = 0;
    cfg.x_max = 239;
    cfg.y_min = 0;
    cfg.y_max = 319;
    cfg.offset_rotation = 0;
    _touch_instance.config(cfg);
    _panel_instance.setTouch(&_touch_instance);
  }
  setPanel(&_panel_instance);
}

LGFX lcd;
LGFX_Sprite canvas(&lcd);

void bsp_display_init(void) {
  // Release hold pins from deep sleep if set
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)BSP_PIN_LCD_BL);

  lcd.init();
  lcd.setRotation(0); // 0 = portrait, 240x320
  lcd.setColorDepth(16);
  lcd.fillScreen(0x0000);

  // Allocate 240x320 16bpp in PSRAM
  canvas.setPsram(true);
  canvas.setColorDepth(16);
  if (!canvas.createSprite(LCD_WIDTH, LCD_HEIGHT)) {
    Serial.println("[LCD] Failed to allocate PSRAM sprite!");
  } else {
    Serial.printf("[LCD] PSRAM sprite allocated: %dx%d (%u bytes)\n",
                  LCD_WIDTH, LCD_HEIGHT, (unsigned)(LCD_WIDTH * LCD_HEIGHT * 2));
  }

  bsp_display_set_backlight(85);
}

void bsp_display_set_backlight(uint8_t percent) {
  if (percent > 100) percent = 100;
  lcd.setBrightness(percent * 255 / 100);
}

static inline void draw_thick_segment(LGFX_Sprite &spr, float x0, float y0, float x1, float y1, float r, uint16_t color) {
  float dx = x1 - x0;
  float dy = y1 - y0;
  float len = sqrtf(dx * dx + dy * dy);

  if (len < 0.1f) {
    spr.fillCircle((int32_t)roundf(x0), (int32_t)roundf(y0), (int32_t)roundf(r), color);
    return;
  }

  float nx = -dy / len * r;
  float ny = dx / len * r;

  int32_t p0x = (int32_t)roundf(x0 + nx);
  int32_t p0y = (int32_t)roundf(y0 + ny);
  int32_t p1x = (int32_t)roundf(x0 - nx);
  int32_t p1y = (int32_t)roundf(y0 - ny);
  int32_t p2x = (int32_t)roundf(x1 - nx);
  int32_t p2y = (int32_t)roundf(y1 - ny);
  int32_t p3x = (int32_t)roundf(x1 + nx);
  int32_t p3y = (int32_t)roundf(y1 + ny);

  spr.fillTriangle(p0x, p0y, p1x, p1y, p2x, p2y, color);
  spr.fillTriangle(p0x, p0y, p2x, p2y, p3x, p3y, color);
  spr.fillCircle((int32_t)roundf(x0), (int32_t)roundf(y0), (int32_t)roundf(r), color);
  spr.fillCircle((int32_t)roundf(x1), (int32_t)roundf(y1), (int32_t)roundf(r), color);
}

void render_drawing_frame(const Drawing &drawing, int frame) {
  if (!bsp_spi_lock(50)) return;

  // Adapt display rotation & sprite size to drawing dimensions
  // Landscape: 320x240 (rotation 1), Portrait: 240x320 (rotation 0)
  uint8_t targetRotation = (drawing.width == 320 && drawing.height == 240) ? 1 : 0;
  if (lcd.getRotation() != targetRotation) {
    lcd.setRotation(targetRotation);
    canvas.deleteSprite();
    canvas.setPsram(true);
    canvas.setColorDepth(16);
    canvas.createSprite(drawing.width, drawing.height);
  }

  canvas.fillScreen(drawing.bg);

  for (size_t s = 0; s < drawing.strokes.size(); s++) {
    const auto &st = drawing.strokes[s];
    size_t n = st.points.size() / 2;
    if (n == 0) continue;

    float r = st.thickness * 0.5f;

    if (n == 1) {
      float x = st.points[0];
      float y = st.points[1];
      if (drawing.wiggle) {
        float ox = 0, oy = 0;
        wp_jitter(s, 0, frame, drawing.amp, &ox, &oy);
        x += ox;
        y += oy;
      }
      canvas.fillCircle((int32_t)roundf(x), (int32_t)roundf(y), (int32_t)roundf(r), st.color);
      continue;
    }

    float prev_x = st.points[0];
    float prev_y = st.points[1];
    if (drawing.wiggle) {
      float ox = 0, oy = 0;
      wp_jitter(s, 0, frame, drawing.amp, &ox, &oy);
      prev_x += ox;
      prev_y += oy;
    }

    for (size_t i = 1; i < n; i++) {
      float cur_x = st.points[i * 2];
      float cur_y = st.points[i * 2 + 1];
      if (drawing.wiggle) {
        float ox = 0, oy = 0;
        wp_jitter(s, i, frame, drawing.amp, &ox, &oy);
        cur_x += ox;
        cur_y += oy;
      }

      draw_thick_segment(canvas, prev_x, prev_y, cur_x, cur_y, r, st.color);
      prev_x = cur_x;
      prev_y = cur_y;
    }
  }

  canvas.pushSprite(0, 0);
  bsp_spi_unlock();
}

static bool s_is_touching = false;
static int32_t s_touch_start_x = 0;
static int32_t s_touch_start_y = 0;
static int32_t s_touch_last_x = 0;
static int32_t s_touch_last_y = 0;
static uint32_t s_touch_start_time = 0;

TouchGesture bsp_display_poll_touch(void) {
  int32_t tx = 0, ty = 0;
  bool touched = lcd.getTouch(&tx, &ty);

  if (touched) {
    if (!s_is_touching) {
      s_is_touching = true;
      s_touch_start_x = tx;
      s_touch_start_y = ty;
      s_touch_start_time = millis();
    }
    s_touch_last_x = tx;
    s_touch_last_y = ty;
    return TouchGesture::NONE;
  } else if (s_is_touching) {
    s_is_touching = false;
    uint32_t dt = millis() - s_touch_start_time;
    int32_t dx = s_touch_last_x - s_touch_start_x;
    int32_t dy = s_touch_last_y - s_touch_start_y;

    if (dt < 1000) {
      bool isLandscape = (lcd.getRotation() == 1);
      // In landscape (rotation 1), swipe left/right is along the screen's horizontal axis
      if (dx < -35) {
        Serial.println("[Touch] Swipe Left -> Next");
        return TouchGesture::SWIPE_LEFT;
      } else if (dx > 35) {
        Serial.println("[Touch] Swipe Right -> Prev");
        return TouchGesture::SWIPE_RIGHT;
      } else if (abs(dx) < 25 && abs(dy) < 25) {
        Serial.println("[Touch] Tap");
        return TouchGesture::TAP;
      }
    }
  }
  return TouchGesture::NONE;
}
