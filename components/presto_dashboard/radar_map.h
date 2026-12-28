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

// Draw the centre strip of the square scan without changing its aspect ratio.
// Only a single output row and one row of rain intensities live on the stack.
inline bool draw(PrestoDisplay &panel, const uint8_t *base, const uint8_t *scan,
                 BaseFont *place, BaseFont *small, BaseFont *body, BaseFont *heading,
                 BaseFont *clock, BaseFont *credit, const char *date, const char *time) {
  if (!base || !scan) return false;
  const Color black(0, 0, 0), white(255, 255, 255), gold(255, 211, 0);
  const Color ice(183, 223, 255), aqua(0, 255, 255);
  panel.fill(black);
  uint8_t row[480], echoes[200];
  int previous = -1;
  for (int y = 56; y < 424; ++y) {
    const int sy = (y * 5 + 2) / 12;
    if (sy != previous) {
      auto src = scan + 400 * sy;
      for (int x = 0; x < 200; ++x, src += 2) {
        // The camera decorates the centre with a red dot.
        echoes[x] = (x >= 97 && x <= 102 && sy >= 97 && sy <= 102)
                        ? 0 : echo(src[0] | (src[1] << 8));
      }
      previous = sy;
    }
    for (int x = 0; x < 480; ++x, base += 2) {
      auto rain = echoes[(x * 5 + 2) / 12];
      row[x] = rain ? rain : palette_index_565(base[0] | (base[1] << 8));
    }
    if (!panel.write_indexed_row(y, row, 480)) return false;
  }

  auto label = [&](int x, int y, BaseFont *font, Color color, const char *name) {
    for (int dx : {-1, 1})
      for (int dy : {-1, 1})
        panel.print(x + dx, y + dy, font, black, TextAlign::BASELINE_LEFT, name);
    panel.print(x, y, font, color, TextAlign::BASELINE_LEFT, name);
  };
  struct Town { int x, y, dx, dy; const char *name; };
  static constexpr Town towns[] = {
      {76,143,-25,-8,"Oxford"}, {215,109,9,5,"Luton"}, {361,147,8,-4,"Chelmsford"},
      {123,221,-33,21,"Reading"}, {176,277,-51,20,"Guildford"}, {369,269,8,6,"Maidstone"},
      {253,312,8,6,"Crawley"}, {67,325,-42,21,"Winchester"}, {260,388,8,14,"Brighton"},
      {379,379,8,15,"Hastings"}};
  for (const auto &t : towns) {
    panel.filled_circle(t.x, t.y, 5, black);
    panel.filled_circle(t.x, t.y, 2, ice);
    label(t.x + t.dx, t.y + t.dy, place, white, t.name);
  }
  label(144, 145, place, ice, "50 km");
  panel.filled_circle(262, 208, 6, black);
  panel.filled_circle(262, 208, 3, ice);
  label(272, 214, body, white, "London");
  panel.filled_circle(240, 240, 11, black);
  panel.filled_circle(240, 240, 9, gold);
  panel.filled_circle(240, 240, 7, black);
  panel.filled_circle(240, 240, 4, gold);
  label(254, 246, small, gold, "Malden Manor");

  panel.circle(28, 27, 13, aqua);
  panel.circle(28, 27, 12, aqua);
  panel.circle(28, 27, 7, aqua);
  panel.filled_circle(28, 27, 2, aqua);
  panel.line(28, 27, 39, 16, aqua);
  panel.line(29, 27, 39, 17, aqua);
  panel.print(51, 36, heading, white, TextAlign::BASELINE_LEFT, "Rain radar");
  panel.print(369, 36, small, ice, TextAlign::BASELINE_RIGHT, date);
  panel.print(465, 37, clock, white, TextAlign::BASELINE_RIGHT, time);
  panel.filled_rectangle(0, 55, 480, 1, Color(0, 66, 75));
  for (int i = 0; i < 7; ++i)
    panel.filled_rectangle(16 + 65*i, 427, 59, 4, i == 0 ? aqua : i == 1 ? gold : Color(0, 64, 70));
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
