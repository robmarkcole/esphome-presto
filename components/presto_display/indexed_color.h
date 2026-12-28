#pragma once
#include <cstdint>

namespace esphome::presto_display {
constexpr uint8_t palette_index(uint8_t r, uint8_t g, uint8_t b) {
  return (r & 0xe0) | ((g >> 3) & 0x1c) | (b >> 6);
}

// Match get_pixel() followed by palette_index() without expanding to RGB888.
constexpr uint8_t palette_index_565(uint16_t pixel) {
  return ((pixel >> 8) & 0xe0) | ((pixel >> 6) & 0x1c) | ((pixel >> 3) & 3);
}

// Expand RGB332 across the full RGB565 range. The output SM reverses
// all 32 bits, placing bit 15 of RGB565 on GPIO1 and bit 0 on GPIO16.
constexpr uint32_t palette_word(uint8_t index) {
  const uint32_t red = index >> 5;
  const uint32_t green = (index >> 2) & 7;
  const uint32_t blue = index & 3;
  return ((red * 31 + 3) / 7 << 27) | (green * 9 << 21) | ((blue * 31 + 1) / 3 << 16);
}
}  // namespace esphome::presto_display
