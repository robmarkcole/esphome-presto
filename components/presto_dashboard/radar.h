#pragma once

#include <cstddef>
#include <cstdint>

namespace presto_radar {
// RGB332, from faint returns to intense cells. These are visual classes,
// not dBZ measurements. The source has already been blended and resampled.
inline constexpr uint8_t scale[] = {
    0x06, 0x0a, 0x0b, 0x0f, 0x13, 0x17, 0x1b, 0x1f,
    0x1e, 0x1c, 0x9c, 0xfc, 0xf4, 0xec, 0xe0};

// RainViewer Universal Blue as composited by Rain Radar Nowcast v1.6.
// Neutral pixels are the grey canvas, text, range rings or motion arrow.
constexpr uint8_t echo(uint16_t pixel) {
  const int r = (pixel >> 8) & 248, g = (pixel >> 3) & 252, b = (pixel & 31) << 3;
  if (b - r >= 24 && g > r) {
    // Pale blue through dark blue. Stronger echoes have less green.
    return scale[g >= 200 ? 3 : g >= 176 ? 4 : g >= 152 ? 5 : g >= 128 ? 6 :
                 g >= 104 ? 7 : g >= 80 ? 8 : 9];
  }
  if (r - b >= 16 && g >= b && r >= g - 4) {
    if (b >= 88 && r - g <= 36) return scale[r - b < 32 ? 0 : r - b < 56 ? 1 : 2];
    if (r - b >= 72) return scale[g >= 224 ? (r < 232 ? 10 : 11) : g >= 160 ? 12 : g >= 72 ? 13 : 14];
  }
  if (r >= 192 && b - g > 32 && r > g) return scale[14];
  return 0;
}

// Only a changed frame renews the lease. HA may keep serving the last
// successful snapshot during an upstream outage.
struct Cycle {
  bool visible{false};
  bool loaded{false};
  bool expired{false};
  uint32_t fingerprint{0};
  uint32_t changed_ms{0};

  void accept(const uint8_t *pixels, size_t bytes, uint32_t now) {
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < bytes; ++i) hash = (hash ^ pixels[i]) * 16777619u;
    if (!loaded || fingerprint != hash) {
      changed_ms = now;
      fingerprint = hash;
      expired = false;
      loaded = true;
    }
  }

  bool show(uint32_t now, uint8_t second, bool ready) {
    if (loaded && now - changed_ms >= 45 * 60000u) expired = true;
    return ready && loaded && !expired && second >= 45;
  }
};
}  // namespace presto_radar
