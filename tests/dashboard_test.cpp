#include "../components/presto_dashboard/model.h"
#include <cassert>

int main() {
  using esphome::presto_dashboard::make_lines;
  const std::string weather = "1800001200|RAIN 10:00|7-11C MAX 80%";
  using esphome::presto_dashboard::parse_hour;
  const std::string details = "09:00/part/-3,10:00/rain/1";
  std::string hours;
  const std::string rail = "1800000180|09:31 ON TIME    2|09:47 CANCELLED  -";
  auto lines = make_lines(true, 1800000045, weather, rail);
  assert(lines[0] == "RAIN 10:00" && lines[1] == "7-11C MAX 80%");
  assert(lines[2] == "09:31 ON TIME    2" && lines[3] == "09:47 CANCELLED  -" && lines[4].empty());
  const auto full = weather + "|" + details;
  assert(make_lines(true, 1800000045, full, rail, &hours) == lines && hours == details);
  assert(make_lines(true, 1800000045, "1800001200|DRY||09:00/sun/-", rail, &hours)[1].empty());
  assert(hours == "09:00/sun/-");
  make_lines(true, 1800001201, full, rail, &hours);
  assert(hours.empty());
  make_lines(false, 1800000000, full, rail, &hours);
  assert(hours.empty());
  make_lines(true, 1800000000, weather, rail, &hours);
  assert(hours.empty());
  const auto h = parse_hour("09:00/part/-3");
  assert(h.time == "09:00" && h.icon == "part" && h.temperature == "-3°");
  assert(parse_hour("10:00/rain/-").temperature == "–");
  for (auto malformed : {"", "20:05", "24:00/sun/3", "02:60/sun/3", "02:00//4", "12:00/sun/3a"})
    assert(parse_hour(malformed).time.empty());
  // My Rail Commute also polls every five minutes off peak and 15 minutes overnight.
  assert(make_lines(true, 1800000300, weather, "1800000360|NO TRAINS")[2] == "NO TRAINS");
  assert(make_lines(true, 1800000000, weather, "1800000960|NO TRAINS")[2] == "NO TRAINS");
  lines = make_lines(true, 1800000181, weather, rail);
  assert(lines[0] == "RAIN 10:00" && lines[2] == "STALE DATA" && lines[3].empty());
  assert(make_lines(true, 1800001201, weather, rail)[0] == "STALE DATA");
  assert(make_lines(false, 1800000000, weather, rail)[2] == "HA OFFLINE");
  assert(make_lines(true, 0, weather, rail)[0] == "SYNCING CLOCK");
  assert(make_lines(true, 1800000000, "unknown", "unavailable")[0] == "UNAVAILABLE");
  assert(make_lines(true, 1800000000, weather, "1800000000|1234567890123456789")[2].size() == 18);
}
