#pragma once

#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline uint32_t wp_hash(uint32_t a, uint32_t b, uint32_t c) {
  uint32_t x = (a * 0x9E3779B1u) ^ (b * 0x85EBCA77u) ^ (c * 0xC2B2AE3Du);
  x ^= x >> 15;
  x *= 0x2545F491u;
  x ^= x >> 13;
  return x;
}

// s = 스트로크 인덱스, i = 점 인덱스, f = 프레임 (0..frames-1)
static inline void wp_jitter(uint32_t s, uint32_t i, uint32_t f,
                             float amp, float *ox, float *oy) {
  uint32_t h = wp_hash(s * 131u + 7u, i, f + 1u);
  *ox = ((float)(h & 1023u)        / 1023.0f - 0.5f) * 2.0f * amp;
  *oy = ((float)((h >> 10) & 1023u) / 1023.0f - 0.5f) * 2.0f * amp;
}

static inline uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

static inline uint16_t hexToRGB565(const char *hex) {
  if (!hex || hex[0] != '#' || strlen(hex) < 7) return 0xFFFF;
  long val = strtol(hex + 1, NULL, 16);
  uint8_t r = (val >> 16) & 0xFF;
  uint8_t g = (val >> 8) & 0xFF;
  uint8_t b = val & 0xFF;
  return rgb565(r, g, b);
}

#ifdef __cplusplus
}
#endif
