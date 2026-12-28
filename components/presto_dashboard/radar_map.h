#pragma once

#include "radar.h"
#include "esphome/components/presto_display/indexed_color.h"
#include "esphome/components/presto_display/presto_display.h"

namespace presto_radar {
using esphome::display::BaseFont;
using esphome::display::TextAlign;
using esphome::presto_display::PrestoDisplay;
using esphome::presto_display::palette_index_565;
using esphome::Color;

// Crop two rows from each side of the 480x372 layer. The label mask
// keeps the towns and marker legible without repainting text on every step.
inline bool draw(PrestoDisplay &panel, const uint8_t *base, const uint8_t *mask, const uint8_t *loop,
                 const Cycle &cycle, BaseFont *place, BaseFont *small, BaseFont *heading,
                 BaseFont *clock, BaseFont *credit, const char *date, const char *time, const char *scan_time) {
  if (!base || !mask || !loop || cycle.frame < 0 || cycle.frame >= COUNT) return false;
  const Color black(0, 0, 0), white(255, 255, 255), gold(255, 211, 0);
  const Color ice(183, 223, 255), aqua(0, 255, 255);
  if (!cycle.visible) panel.fill(black);
  const auto *scan = loop + STRIDE + cycle.frame * FRAME_BYTES;
  uint8_t row[480];
  for (int y = 0; y < 368; ++y) {
    const auto *src = scan + ((y + 2) / 3) * STRIDE;
    for (int x = 0; x < 480; ++x, base += 2) {
      const auto level = intensity(src, x / 3);
      const bool label = mask[x / 8] & (128 >> (x & 7));
      row[x] = level && !label ? scale[level - 1] : palette_index_565(base[0] | (base[1] << 8));
    }
    if (!panel.write_indexed_row(y + 56, row, 480)) return false;
    mask += 60;
  }

  panel.clear_region(175, 0, 305, 54);
  panel.print(235, 35, small, aqua, TextAlign::BASELINE_CENTER, scan_time);
  panel.print(369, 36, small, ice, TextAlign::BASELINE_RIGHT, date);
  panel.print(465, 37, clock, white, TextAlign::BASELINE_RIGHT, time);
  for (int i = 0; i < COUNT; ++i) {
    const Color color = i == cycle.frame ? gold : i < cycle.frame ? aqua : Color(0, 64, 70);
    panel.filled_rectangle(16 + 65 * i, 427, 59, 4, color);
  }
  if (cycle.visible) return true;

  panel.circle(28, 27, 13, aqua);
  panel.circle(28, 27, 12, aqua);
  panel.circle(28, 27, 7, aqua);
  panel.filled_circle(28, 27, 2, aqua);
  panel.line(28, 27, 39, 16, aqua);
  panel.line(29, 27, 39, 17, aqua);
  panel.print(51, 36, heading, white, TextAlign::BASELINE_LEFT, "Rain radar");
  panel.filled_rectangle(0, 55, 480, 1, Color(0, 66, 75));
  panel.print(15, 452, place, ice, TextAlign::BASELINE_LEFT, "RainViewer.com");
  panel.print(213, 452, place, white, TextAlign::BASELINE_RIGHT, "Weak");
  for (int i = 0; i < 15; ++i) {
    const auto c = scale[i];
    panel.filled_rectangle(222 + 12*i, 440, 12, 12, Color(c & 224, (c & 28) << 3, (c & 3) << 6));
  }
  panel.print(464, 452, place, white, TextAlign::BASELINE_RIGHT, "Strong");
  panel.print(240, 473, credit, Color(129, 161, 194), TextAlign::BASELINE_CENTER,
              "OpenFreeMap / (c) OpenMapTiles / (c) OpenStreetMap contributors");
  return true;
}
}  // namespace presto_radar
