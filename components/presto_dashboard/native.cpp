#include "presto_dashboard.h"

namespace esphome::presto_dashboard {
namespace {
using Align = display::TextAlign;
using Panel = presto_display::PrestoDisplay;
const Color black(0, 0, 0), white(255, 255, 255), muted(153, 186, 215), rule(40, 66, 94);
const Color sky(75, 205, 255), gold(255, 195, 52), mint(95, 235, 178), coral(255, 115, 103);

void weather_icon(Panel &p, int x, int y, const std::string &icon, display::BaseFont *font) {
  auto disc = [&](int dx, int dy, int r, Color c) { p.filled_circle(x + dx, y + dy, r, c); };
  auto stroke = [&](int dx, int dy, int w, Color c) {
    p.filled_rectangle(x + dx, y + dy - 1, w, 3, c);
    disc(dx, dy, 1, c);
    disc(dx + w, dy, 1, c);
  };
  if (icon == "sun" || icon == "part") {
    const int sx = icon == "part" ? 9 : 0, sy = icon == "part" ? -8 : 0;
    const int r = icon == "part" ? 8 : 12;
    disc(sx, sy, r, gold);
    for (int i = -1; i <= 1; ++i) {
      for (int j = -1; j <= 1; ++j) {
        if (!i && !j) continue;
        for (int t = r + 5; t <= r + 9; ++t) {
          const int d = i && j ? (t * 7 + 5) / 10 : t;
          disc(sx + i * d, sy + j * d, 1, gold);
        }
      }
    }
    if (icon == "sun") return;
  } else if (icon == "moon") {
    disc(-2, 0, 17, white);
    disc(6, -7, 15, black);
    disc(14, -10, 2, gold);
    disc(8, -1, 1, gold);
    return;
  } else if (icon == "wind") {
    for (int side : {-1, 1}) {
      const int end = side * 5;
      disc(end, side * 11, 7, sky);
      disc(end, side * 11, 4, black);
      p.filled_rectangle(x + end - 8, y + side * 11 - (side < 0 ? 1 : 7), 8, 8, black);
      stroke(-20, side * 5, end + 20, sky);
    }
    stroke(-14, 0, 35, white);
    return;
  } else if (icon != "cloud" && icon != "fog" && icon != "rain" && icon != "snow" &&
             icon != "sleet" && icon != "storm") {
    p.print(x, y + 8, font, muted, Align::BASELINE_CENTER, "?");
    return;
  }

  const bool plain = icon == "cloud" || icon == "part";
  const int base = plain ? 14 : 5;
  const Color cloud = plain ? white : Color(185, 213, 255);
  disc(-13, base - 9, 9, cloud);
  disc(-3, base - 14, 14, cloud);
  disc(11, base - 10, 10, cloud);
  p.filled_rectangle(x - 13, y + base - 12, 25, 13, cloud);
  if (plain) return;
  if (icon == "fog") {
    stroke(-20, 11, 33, muted);
    stroke(-13, 18, 33, muted);
  } else if (icon == "storm") {
    p.filled_triangle(x + 1, y + 1, x + 9, y + 1, x - 7, y + 15, gold);
    p.filled_triangle(x - 7, y + 15, x + 6, y + 11, x - 4, y + 25, gold);
  } else {
    for (int dx : {-12, 0, 12}) {
      if (icon == "snow" || (icon == "sleet" && dx == 0)) {
        disc(dx, dx ? 13 : 19, 3, white);
      } else {
        for (int t = 0; t < 8; ++t) disc(dx + 2 - t / 2, (dx ? 11 : 15) + t, 2, sky);
      }
    }
  }
}

void train_icon(Panel &p, int x, int y) {
  for (int dx : {-11, 11}) {
    for (int dy : {-12, 10}) p.filled_circle(x + dx, y + dy, 6, gold);
    for (int i = 0; i < 8; ++i) p.filled_circle(x + dx + (dx > 0 ? i : -i), y + 15 + i, 2, gold);
  }
  p.filled_rectangle(x - 11, y - 18, 23, 35, gold);
  p.filled_rectangle(x - 17, y - 12, 35, 23, gold);
  p.filled_rectangle(x - 7, y - 15, 15, 2, black);
  p.filled_rectangle(x - 13, y - 10, 27, 13, black);
  for (int dx : {-10, 10}) p.filled_circle(x + dx, y + 10, 2, black);
}

std::string headline(const std::string &s) {
  if (s == "DRY") return "Staying dry";
  if (s == "SNOW OR HAIL") return "Snow or hail";
  if (s.rfind("RAIN ", 0) == 0) return "Rain at " + s.substr(5);
  if (s.rfind("PRECIP ", 0) == 0) return "Precip. " + s.substr(7);
  if (s == "INCOMPLETE") return "Partial forecast";
  if (s == "STALE DATA") return "Update overdue";
  if (s == "HA OFFLINE") return "Home Assistant offline";
  if (s == "SYNCING CLOCK") return "Setting clock";
  if (s == "NO TRAINS FOUND") return "No trains found";
  return "Unavailable";
}

int width(display::BaseFont *font, const std::string &s) {
  int w, offset, baseline, height;
  font->measure(s.c_str(), &w, &offset, &baseline, &height);
  return w;
}
}  // namespace

void Dashboard::draw_native(bool connected, int64_t now, const std::string &clock, Fonts f) {
  if (paused_) return;
  std::string hours;
  const auto lines = make_lines(connected, now, forecast, departures, &hours);
  auto &p = *panel_;
  auto text = [&](int x, int y, display::BaseFont *font, Color color, const std::string &s,
                  Align align = Align::BASELINE_LEFT) { p.print(x, y, font, color, align, s.c_str()); };
  const bool first = previous_[0].empty();
  if (first) {
    p.fill(black);
    text(22, 32, f.small, sky, "NEXT 6 HOURS");
    p.filled_rectangle(22, 234, 436, 2, rule);
    train_icon(p, 44, 278);
    text(82, 275, f.title, white, "Malden Manor");
    text(82, 302, f.body, muted, "to London Waterloo");
  }
  if (clock != previous_clock_) {
    p.clear_region(220, 8, 240, 31);
    text(458, 32, f.small, muted, clock, Align::BASELINE_RIGHT);
    previous_clock_ = clock;
  }
  if (first || lines[0] != previous_[0] || lines[1] != previous_[1]) {
    p.clear_region(16, 40, 448, 67);
    const auto title = headline(lines[0]);
    const auto peak = lines[1].find(" MAX ");
    auto range = lines[1].substr(0, peak);
    const auto separator = range.find('-', 1);
    if (separator != std::string::npos) range.replace(separator, 1, "–");
    if (!range.empty() && (range.back() == 'C' || range.back() == 'F')) range.insert(range.size() - 1, "°");
    auto *size = width(f.title, range) > 152 ? f.body : f.title;
    const int available = 426 - width(size, range);
    auto *title_font = width(f.hero, title) <= available ? f.hero : f.title;
    text(20, 86, title_font, white, title);
    text(458, peak == std::string::npos ? 84 : 70, size, sky, range, Align::BASELINE_RIGHT);
    if (peak != std::string::npos)
      text(458, 96, f.small, muted, "Max " + lines[1].substr(peak + 5), Align::BASELINE_RIGHT);
  }
  if (first || previous_hours_ != hours) {
    p.clear_region(12, 108, 456, 120);
    size_t start = 0;
    for (int i = 0; i < 6 && start < hours.size(); ++i) {
      const size_t end = hours.find(',', start);
      const Hour h = parse_hour(hours.substr(start, end - start));
      if (!h.time.empty()) {
        const int x = 55 + i * 74;
        text(x, 128, f.small, muted, h.time, Align::BASELINE_CENTER);
        weather_icon(p, x, 165, h.icon, f.body);
        text(x, 218, f.body, white, h.temperature, Align::BASELINE_CENTER);
      }
      if (end == std::string::npos) break;
      start = end + 1;
    }
    previous_hours_ = hours;
  }
  if (first || !std::equal(lines.begin() + 2, lines.end(), previous_.begin() + 2)) {
    p.clear_region(16, 310, 448, 166);
    if (lines[2].size() != 18) {
      text(240, 397, f.title, lines[2] == "NO TRAINS FOUND" ? muted : gold,
           headline(lines[2]), Align::BASELINE_CENTER);
    } else {
      text(22, 336, f.small, gold, "DUE");
      text(165, 336, f.small, gold, "EXPECTED");
      text(458, 336, f.small, gold, "PLAT", Align::BASELINE_RIGHT);
      for (int i = 0; i < 3; ++i) {
        const auto &row = lines[i + 2];
        if (row.size() != 18) continue;
        auto status = row.substr(6, 9);
        status.erase(status.find_last_not_of(' ') + 1);
        const bool on_time = status == "ON TIME", cancelled = status == "CANCELLED";
        const int y = 376 + i * 40;
        text(22, y, f.title, white, row.substr(0, 5));
        text(165, y, f.body, on_time ? mint : cancelled ? coral : gold,
             on_time ? "On time" : cancelled ? "Cancelled" : status == "DELAYED" ? "Delayed" : status);
        text(458, y, f.body, white, row.substr(16), Align::BASELINE_RIGHT);
      }
    }
  }
  previous_ = lines;
}
}  // namespace esphome::presto_dashboard
