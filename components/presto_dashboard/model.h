#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace esphome::presto_dashboard {
using Lines = std::array<std::string, 5>;

struct Hour {
  std::string time, icon, temperature;
};

// Each optional field is HH:MM/condition/degrees. A dash means no temperature.
inline Hour parse_hour(const std::string &field) {
  const auto slash = field.find('/', 6);
  if (field.size() < 9 || field[2] != ':' || field[5] != '/' || slash == std::string::npos ||
      slash == 6 || field.substr(0, 2).find_first_not_of("0123456789") != std::string::npos ||
      field.substr(3, 2).find_first_not_of("0123456789") != std::string::npos ||
      field.compare(0, 2, "23") > 0 || field[3] > '5') return {};
  const auto temp = field.substr(slash + 1);
  if (temp.empty() || temp.size() > 4 || temp.find_first_not_of("0123456789", temp[0] == '-' ? 1 : 0) != std::string::npos)
    return {};
  return {field.substr(0, 5), field.substr(6, slash - 6), temp == "-" ? "–" : temp + "°"};
}

// HA sends absolute expiry times so a reconnect cannot make old data fresh.
inline void read_feed(const std::string &feed, int64_t now, int max_ttl, std::string *lines, int count,
                      std::string *hourly = nullptr) {
  lines[0] = "UNAVAILABLE";
  if (feed.size() < 12 || feed[10] != '|' || feed.find_first_not_of("0123456789") != 10) return;
  const int64_t ttl = std::stoll(feed.substr(0, 10)) - now;
  if (ttl < 0 || ttl > max_ttl + 60) {
    lines[0] = "STALE DATA";
    return;
  }
  size_t start = 11;
  for (int i = 0; i < count && start < feed.size(); ++i) {
    const size_t end = feed.find('|', start);
    if (end == start && !i) break;
    lines[i] = feed.substr(start, std::min<size_t>(18, end - start));
    if (end == std::string::npos) break;
    start = end + 1;
    if (hourly && i == count - 1) *hourly = feed.substr(start, 128);
  }
}

inline Lines make_lines(bool connected, int64_t now, const std::string &forecast, const std::string &departures,
                        std::string *hourly = nullptr) {
  if (hourly) hourly->clear();
  Lines lines{};
  if (!connected || !now) {
    lines[0] = lines[2] = connected ? "SYNCING CLOCK" : "HA OFFLINE";
  } else {
    read_feed(forecast, now, 1200, lines.data(), 2, hourly);
    read_feed(departures, now, 960, lines.data() + 2, 3);
  }
  return lines;
}
}
