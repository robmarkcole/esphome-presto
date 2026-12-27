#include "presto_dashboard.h"

namespace esphome::presto_dashboard {
void Dashboard::draw(bool connected, int64_t now) {
  if (paused_) return;
  const auto lines = make_lines(connected, now, forecast, departures);
  const Color blue(84, 204, 255), gold(255, 191, 66), white(241, 246, 255), green(90, 230, 166);
  const bool native = panel_->get_width() == 480;
  const int scale = native ? 2 : 1;
  if (previous_[0].empty()) {
    panel_->fill(Color(0, 0, 0));
    auto label = [&](int y, const char *text, Color color, int size, int cells) {
      panel_->opaque_text_(12 * scale, y * scale, text, color, size, cells);
    };
    label(10, "NEXT 6 HOURS", blue, native ? 3 : 2, 12);
    panel_->filled_rectangle(12 * scale, 81 * scale, 216 * scale, native ? 1 : 2, blue);
    label(94, "MALDEN MANOR", gold, 2 * scale, 12);
    label(116, "TO LONDON WATERLOO", white, native ? 3 : 1, 18);
    label(135, "DUE         EXPECTED            PLAT", gold, scale, 36);
    if (native) {
      panel_->opaque_text_(330, 20, "480X480", white, 3, 7);
      // Native-resolution reference strip: RGB, columns, rows and checkerboard.
      const Color bars[] = {Color(255, 0, 0), Color(0, 255, 0), Color(0, 0, 255)};
      for (int i = 0; i < 3; ++i) panel_->filled_rectangle(24 + 36 * i, 458, 36, 12, bars[i]);
      for (int x = 108; x < 432; ++x) {
        for (int y = 0; y < 12; ++y) {
          const int pattern = x < 216 ? x : x < 324 ? y : x ^ y;
          if (pattern & 1) panel_->draw_pixel_at(24 + x, 458 + y, white);
        }
      }
    }
  }
  constexpr int y[] = {34, 56, 152, 181, 210};
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i] == previous_[i]) continue;
    auto color = white;
    if (lines[i].rfind("RAIN ", 0) == 0) color = blue;
    if (lines[i].find("ON TIME") != std::string::npos || lines[i] == "DRY") color = green;
    if (lines[i].find("CANCEL") != std::string::npos || lines[i].find("DELAY") != std::string::npos ||
        lines[i] == "STALE DATA" || lines[i] == "UNAVAILABLE") color = gold;
    panel_->opaque_text_(12 * scale, y[i] * scale, lines[i].c_str(), color, 2 * scale, 18);
  }
  previous_ = lines;
}
}
