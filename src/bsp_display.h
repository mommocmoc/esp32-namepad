#pragma once

#include <Arduino.h>
#define LGFX_USE_V1
#include <LovyanGFX.hpp>
#include "drawing.h"

// Hardware Pin Definitions for Waveshare ESP32-S3-Touch-LCD-2
#define BSP_PIN_LCD_DC    42
#define BSP_PIN_LCD_CS    45
#define BSP_PIN_LCD_RST   (-1)
#define BSP_PIN_LCD_BL    1

#define BSP_PIN_SPI_SCLK  39
#define BSP_PIN_SPI_MOSI  38
#define BSP_PIN_SPI_MISO  40
#define BSP_PIN_SD_CS     41

#define BSP_PIN_TP_SDA    48
#define BSP_PIN_TP_SCL    47

#define LCD_WIDTH         240
#define LCD_HEIGHT        320

enum class TouchGesture {
  NONE,
  SWIPE_LEFT,
  SWIPE_RIGHT,
  TAP
};

class LGFX : public lgfx::LGFX_Device {
  lgfx::Panel_ST7789  _panel_instance;
  lgfx::Bus_SPI       _bus_instance;
  lgfx::Light_PWM     _light_instance;
  lgfx::Touch_CST816S _touch_instance;

public:
  LGFX(void);
};

extern LGFX lcd;
extern LGFX_Sprite canvas;

void bsp_display_init(void);
void bsp_display_set_backlight(uint8_t percent);
void render_drawing_frame(const Drawing &drawing, int frame);
TouchGesture bsp_display_poll_touch(void);
