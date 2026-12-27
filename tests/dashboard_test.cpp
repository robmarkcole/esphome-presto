#include "../components/presto_dashboard/model.h"
#include <cassert>

int main() {
  using esphome::presto_dashboard::make_lines;
  const std::string weather = "1800001200|RAIN 10:00|7-11C MAX 80%";
  const std::string rail = "1800000180|09:31 ON TIME    2|09:47 CANCELLED  -";
  auto lines = make_lines(true, 1800000045, weather, rail);
  assert(lines[0] == "RAIN 10:00" && lines[1] == "7-11C MAX 80%");
  assert(lines[2] == "09:31 ON TIME    2" && lines[3] == "09:47 CANCELLED  -" && lines[4].empty());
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
