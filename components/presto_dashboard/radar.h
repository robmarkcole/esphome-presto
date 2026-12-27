#pragma once

#include <cstddef>
#include <cstdint>

namespace presto_radar {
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
