#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace esphome::presto_dashboard {
using Lines = std::array<std::string, 5>;

// HA sends absolute expiry times so a reconnect cannot make old data fresh.
inline void read_feed(const std::string &feed, int64_t now, int max_ttl, std::string *lines, int count) {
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
    if (end == start) break;
    lines[i] = feed.substr(start, std::min<size_t>(18, end - start));
    if (end == std::string::npos) break;
    start = end + 1;
  }
}

inline Lines make_lines(bool connected, int64_t now, const std::string &forecast, const std::string &departures) {
  Lines lines{};
  if (!connected || !now) {
    lines[0] = lines[2] = connected ? "SYNCING CLOCK" : "HA OFFLINE";
  } else {
    read_feed(forecast, now, 1200, lines.data(), 2);
    read_feed(departures, now, 960, lines.data() + 2, 3);
  }
  return lines;
}
}
