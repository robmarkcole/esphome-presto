#pragma once
#include <cstdint>

namespace esphome::presto_test_ui {
// Hardware-independent interaction rules. Only release can produce a request.
class Gesture {
 public:
  enum class Request { NONE, TURN_ON, TURN_OFF };
  bool connected{false}, healthy{true}, known{false}, state{false};
  bool armed{false}, pending{false}, timed_out{false};
  uint32_t requests{0}, acknowledgements{0}, cancellations{0}, timeouts{0}, last_ack_ms{0};

  static bool inside(int x, int y) { return x >= 24 && x < 216 && y >= 108 && y < 176; }
  bool ready() const { return connected && healthy && known && !pending; }
  void connection(bool value) {
    if (connected == value) return;
    connected=value;
    known=false;
    cancel();
    pending=false;
    timed_out=false;
  }
  void health(bool value) {
    healthy=value;
    if (!value) { cancel(); pending=false; }
  }
  void imported(bool valid, bool value, uint32_t now) {
    if (!connected) return;
    if (!valid || !known || state != value) cancel();
    known=valid;
    state=value;
    if (!valid) { pending=false; return; }
    if (pending && value == desired_) {
      pending=false;
      timed_out=false;
      ++acknowledgements;
      last_ack_ms=now-request_ms_;
    } else if (!pending) {
      timed_out=false;
    }
  }
  void down(int x, int y, unsigned contacts, uint32_t now) {
    cancel();
    if (!ready() || contacts != 1 || !inside(x,y)) return;
    if (has_request_ && now-request_ms_ < 300) return;
    armed=true;
    desired_=!state;
  }
  void move(int x, int y, unsigned contacts) {
    if (armed && (contacts != 1 || !inside(x,y))) cancel();
  }
  Request up(uint32_t now) {
    if (!armed) return Request::NONE;
    armed=false;
    if (!ready() || state == desired_) return Request::NONE;
    request_ms_=now;
    has_request_=true;
    pending=true;
    timed_out=false;
    ++requests;
    return desired_ ? Request::TURN_ON : Request::TURN_OFF;
  }
  void tick(uint32_t now) {
    if (pending && now-request_ms_ >= 3000) {
      pending=false;
      timed_out=true;
      ++timeouts;
    }
  }
  void cancel() { if (armed) { armed=false; ++cancellations; } }

 protected:
  bool desired_{false}, has_request_{false};
  uint32_t request_ms_{0};
};
}
