#include "../components/presto_dashboard/radar.h"
#include <cassert>

int main() {
  // Quantised neutral camera decorations must never produce echoes.
  using presto_radar::echo;
  using presto_radar::scale;
  auto rgb565 = [](int r, int g, int b) { return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3); };
  for (int grey = 0; grey < 256; ++grey)
    assert(echo(rgb565(grey, grey, grey)) == 0);
  assert(echo(rgb565(216, 208, 176)) == scale[1]);
  assert(echo(rgb565(136, 221, 238)) == scale[3]);
  assert(echo(rgb565(0, 119, 170)) == scale[7]);
  assert(echo(rgb565(255, 238, 0)) == scale[11]);
  assert(echo(rgb565(255, 68, 0)) == scale[14]);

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
