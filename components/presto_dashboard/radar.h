#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace presto_radar {
// RGB332, from faint returns to intense cells. Index 0 in the layer is clear.
inline constexpr uint8_t scale[] = {
    0x06, 0x0a, 0x0b, 0x0f, 0x13, 0x17, 0x1b, 0x1f,
    0x1e, 0x1c, 0x9c, 0xfc, 0xf4, 0xec, 0xe0};

inline constexpr int COUNT = 7, WIDTH = 160, HEIGHT = 124;
inline constexpr int STRIDE = WIDTH / 2, FRAME_BYTES = STRIDE * HEIGHT;
inline constexpr int LOOP_BYTES = STRIDE + COUNT * FRAME_BYTES;
inline constexpr uint32_t STEP_MS = 650, HOLD_MS = 2000, IDLE_MS = 60000;

struct Cycle {
  bool visible{false};
  bool awake{false};
  uint32_t tapped{0}, latest{0}, changed{0};
  int frame{-1};
  int minute{-1};

  void wake(uint32_t now) {
    tapped = now;
    awake = true;
  }

  bool accept(const uint8_t *pixels, size_t bytes) {
    latest = 0;
    frame = -1;
    if (!pixels || bytes != LOOP_BYTES || std::memcmp(pixels, "PR01", 4) != 0) return false;
    // The Presto and the RGB565 buffer both use little endian.
    std::memcpy(&latest, pixels + 4, sizeof(latest));
    return latest != 0;
  }

  bool show(uint32_t now, int64_t epoch, bool ready) {
    if (awake && now - tapped >= IDLE_MS) awake = false;
    const int64_t age = epoch - latest;
    return ready && !awake && latest != 0 && age >= 0 && age < 45 * 60;
  }

  bool advance(uint32_t now, int current_minute) {
    const bool first = !visible || frame < 0;
    const bool due = now - changed >= (frame == COUNT - 1 ? HOLD_MS : STEP_MS);
    if (!first && !due && minute == current_minute) return false;
    if (first || due) {
      frame = first ? COUNT - 1 : (frame + 1) % COUNT;
      changed = now;
    }
    minute = current_minute;
    return true;
  }

  uint32_t observation() const { return latest - (COUNT - 1 - frame) * 600; }
};

inline uint8_t intensity(const uint8_t *line, int x) {
  return (line[x / 2] >> ((x & 1) * 4)) & 15;
}
}  // namespace presto_radar
