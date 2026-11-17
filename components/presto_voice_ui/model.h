#pragma once
#include <cstdint>
#include <cstring>

namespace esphome::presto_voice_ui {
enum class State { OFFLINE, WAITING, READY, LISTENING, THINKING, SPEAKING, UNKNOWN, UNAVAILABLE, MAINTENANCE, FAULT };

// No state-age timeout: a satellite can legitimately remain idle for days.
class Model {
 public:
  void connection(bool connected) {
    if (connected_ == connected) return;
    connected_ = connected;
    fresh_ = false;
  }
  void imported(const char *value) {
    if (!connected_) return;
    State next = State::UNKNOWN;
    if (!strcmp(value, "idle")) next = State::READY;
    else if (!strcmp(value, "listening")) next = State::LISTENING;
    else if (!strcmp(value, "processing")) next = State::THINKING;
    else if (!strcmp(value, "responding")) next = State::SPEAKING;
    else if (!strcmp(value, "unavailable")) next = State::UNAVAILABLE;
    ++imports;
    if (!fresh_ || state_ != next) ++transitions;
    state_ = next;
    fresh_ = true;
    if (next >= State::READY && next <= State::SPEAKING) seen_mask |= 1u << (int(next)-int(State::READY));
  }
  State view() const { return !connected_ ? State::OFFLINE : !fresh_ ? State::WAITING : state_; }
  bool connected() const { return connected_; }
  uint32_t imports{0}, transitions{0}, seen_mask{0};
 protected:
  bool connected_{false}, fresh_{false};
  State state_{State::UNKNOWN};
};

class Navigation {
 public:
  static bool inside(int x, int y) { return x >= 24 && x < 216 && y >= 190 && y < 230; }
  void down(int x, int y, unsigned contacts, bool enabled, uint32_t now) {
    armed = enabled && contacts == 1 && inside(x,y) && (!has_navigation_ || now-last_ms_ >= 300);
  }
  void move(int x, int y, unsigned contacts) { if (contacts != 1 || !inside(x,y)) armed=false; }
  void cancel() { armed=false; }
  bool up(bool enabled, uint32_t now) {
    const bool accept=armed && enabled;
    armed=false;
    if (!accept) return false;
    details=!details; ++count; last_ms_=now; has_navigation_=true;
    return true;
  }
  bool details{false}, armed{false};
  uint32_t count{0};
 protected:
  bool has_navigation_{false};
  uint32_t last_ms_{0};
};
}
