#include "../components/presto_dashboard/radar.h"
#include <cassert>

int main() {
  using namespace presto_radar;
  constexpr uint32_t latest = 1798443000;
  uint8_t loop[LOOP_BYTES] = {};
  Cycle cycle;
  assert(!cycle.accept(loop, sizeof(loop)));
  std::memcpy(loop, "PR01", 4);
  std::memcpy(loop + 4, &latest, 4);
  assert(!cycle.accept(loop, sizeof(loop) - 1));
  assert(cycle.accept(loop, sizeof(loop)));
  assert(!cycle.show(0, latest, false));
  assert(!cycle.show(0, latest - 1, true));
  assert(!cycle.show(0, latest + 2700, true));
  assert(cycle.show(0, latest, true));
  assert(cycle.advance(0, 15));
  cycle.visible = true;
  assert(cycle.frame == 6 && cycle.observation() == latest);
  assert(!cycle.advance(HOLD_MS - 1, 15));
  for (int i = 0; i < COUNT; ++i) {
    assert(cycle.advance(HOLD_MS + i * STEP_MS, 15));
    assert(cycle.frame == i);
    assert(cycle.observation() == latest - (6 - i) * 600);
  }
  assert(cycle.advance(6000, 16));  // Clock change within final hold.
  assert(cycle.frame == 6);
  assert(cycle.show(75000, latest + 75, true));  // No periodic page switch.
  cycle.wake(75100);
  assert(!cycle.show(75100, latest + 75, true));
  cycle.visible = false;
  cycle.wake(125000);
  assert(!cycle.show(184999, latest + 185, true));
  assert(cycle.show(185000, latest + 185, true));
  assert(cycle.advance(185000, 18) && cycle.frame == 6);
  cycle.wake(UINT32_MAX - 10000);
  assert(!cycle.show(49998, latest + 180, true));
  assert(cycle.show(49999, latest + 180, true));

  uint8_t packed[] = {0xa0, 0x1f};
  assert(intensity(packed, 0) == 0 && intensity(packed, 1) == 10);
  assert(intensity(packed, 2) == 15 && intensity(packed, 3) == 1);
}
