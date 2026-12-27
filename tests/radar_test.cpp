#include "../components/presto_dashboard/radar.h"
#include <cassert>

int main() {
  presto_radar::Cycle cycle;
  uint8_t image[] = {0, 4, 91, 62};
  assert(!cycle.show(45000, 45, true));
  cycle.accept(image, sizeof(image), 0);
  assert(!cycle.show(44999, 44, true));
  assert(cycle.show(45000, 45, true));
  assert(!cycle.show(50000, 50, false));
  assert(cycle.show(59999, 59, true));
  assert(!cycle.show(60000, 0, true));
  cycle.accept(image, sizeof(image), 44 * 60000);
  assert(!cycle.show(45 * 60000 + 45000, 45, true));
  ++image[1];
  cycle.accept(image, sizeof(image), 45 * 60000 + 45000);
  assert(cycle.show(45 * 60000 + 45000, 45, true));
  ++image[2];
  cycle.accept(image, sizeof(image), UINT32_MAX - 30000);
  assert(cycle.show(45000, 45, true));
  assert(!cycle.show(45 * 60000 + 45000, 45, true));
}
