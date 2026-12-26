#include "presto_dashboard.h"

namespace esphome::presto_dashboard {
void Dashboard::draw(bool connected, int64_t now) {
  if (paused_) return;
  const auto lines = make_lines(connected, now, forecast, departures);
  const Color blue(84, 204, 255), gold(255, 191, 66), white(241, 246, 255), green(90, 230, 166);
  if (previous_[0].empty()) {
    panel_->fill(Color(0, 0, 0));
    panel_->opaque_text_(12, 10, "NEXT 6 HOURS", blue, 2, 12);
    panel_->filled_rectangle(12, 81, 216, 2, blue);
    panel_->opaque_text_(12, 94, "WORCESTER PARK", gold, 2, 14);
    panel_->opaque_text_(12, 116, "TO LONDON WATERLOO", white, 1, 18);
    panel_->opaque_text_(12, 135, "DUE         EXPECTED            PLAT", gold, 1, 36);
  }
  constexpr int y[] = {34, 56, 152, 181, 210};
  for (size_t i = 0; i < lines.size(); ++i) {
    if (lines[i] == previous_[i]) continue;
    auto color = white;
    if (lines[i].find("RAIN") != std::string::npos) color = blue;
    if (lines[i].find("ON TIME") != std::string::npos || lines[i] == "DRY") color = green;
    if (lines[i].find("CANCEL") != std::string::npos || lines[i].find("DELAY") != std::string::npos ||
        lines[i] == "STALE DATA" || lines[i] == "UNAVAILABLE") color = gold;
    panel_->opaque_text_(12, y[i], lines[i].c_str(), color, 2, 18);
  }
  previous_ = lines;
}
}
