#include "presto_touch_bus.h"
#include "esphome/core/log.h"
#include "hardware/gpio.h"
#include "pico/time.h"
#include <algorithm>

namespace esphome::presto_touch_bus {
static constexpr uint SDA = 30, SCL = 31;
// Open drain: output latch is always zero; high means release to the pull-up.
static void low(uint pin) { gpio_set_dir(pin, GPIO_OUT); }
static void release(uint pin) { gpio_set_dir(pin, GPIO_IN); }
static void half_period() { busy_wait_us_32(5); }
static uint32_t now_us() { return time_us_32(); }

bool PrestoTouchBus::clock_high_() {
  release(SCL);
  while (!gpio_get(SCL)) {
    if (static_cast<int32_t>(now_us()-deadline_) >= 0) { timed_out_=true; return false; }
  }
  half_period();
  if (static_cast<int32_t>(now_us()-deadline_) >= 0) { timed_out_=true; return false; }
  return true;
}
bool PrestoTouchBus::start_() {
  release(SDA);
  if (!clock_high_() || !gpio_get(SDA)) return false;
  low(SDA); half_period(); low(SCL); half_period();
  return true;
}
bool PrestoTouchBus::stop_() {
  low(SCL); low(SDA); half_period();
  bool ok=clock_high_();
  release(SDA); half_period();
  return ok;
}
bool PrestoTouchBus::write_byte_(uint8_t value) {
  for (int bit=7; bit>=0; --bit) {
    if (value & (1u<<bit)) release(SDA); else low(SDA);
    half_period(); if (!clock_high_()) return false;
    low(SCL); half_period();
  }
  release(SDA); half_period(); if (!clock_high_()) return false;
  bool ack=!gpio_get(SDA); low(SCL); half_period();
  return ack;
}
bool PrestoTouchBus::read_byte_(uint8_t &value, bool ack) {
  value=0; release(SDA);
  for (int bit=7; bit>=0; --bit) {
    half_period(); if (!clock_high_()) return false;
    if (gpio_get(SDA)) value|=1u<<bit;
    low(SCL); half_period();
  }
  if (ack) low(SDA); else release(SDA);
  half_period(); if (!clock_high_()) return false;
  low(SCL); half_period(); release(SDA);
  return true;
}
bool PrestoTouchBus::recover_() {
  release(SDA);
  for (int i=0; i<9 && !gpio_get(SDA); ++i) {
    low(SCL); half_period(); if (!clock_high_()) return false;
  }
  return stop_() && gpio_get(SDA);
}
void PrestoTouchBus::setup() {
  for (uint pin : {SDA,SCL}) { gpio_init(pin); gpio_put(pin,0); gpio_pull_up(pin); release(pin); }
  // Controller can be busy at startup; normal transactions retry after setup.
}
void PrestoTouchBus::dump_config() {
  ESP_LOGCONFIG("presto_touch_bus", "Software I2C: SDA30 SCL31, open drain, IRQs enabled, 5ms transaction deadline, 100ms error backoff");
}
i2c::ErrorCode PrestoTouchBus::write_readv(uint8_t address, const uint8_t *tx, size_t tx_len, uint8_t *rx, size_t rx_len) {
  if (address!=0x48 || tx_len>32 || rx_len>32 || (tx_len && !tx) || (rx_len && !rx)) return i2c::ERROR_INVALID_ARGUMENT;
  uint32_t start=now_us();
  if (backoff_ && static_cast<int32_t>(start-retry_after_)<0) return i2c::ERROR_TIMEOUT;
  backoff_=false;
  deadline_=start+5000; timed_out_=false;
  bool ok=true;
  if (!gpio_get(SDA) || !gpio_get(SCL)) ok=recover_();
  if (ok && (tx_len || !rx_len)) {
    ok=start_() && write_byte_(address<<1);
    for (size_t i=0; ok && i<tx_len; ++i) ok=write_byte_(tx[i]);
  }
  if (ok && rx_len) {
    ok=start_() && write_byte_((address<<1)|1);
    for (size_t i=0; ok && i<rx_len; ++i) ok=read_byte_(rx[i],i+1<rx_len);
  }
  if (!stop_()) ok=false;
  release(SDA); release(SCL);
  max_us_=std::max(max_us_,now_us()-start);
  if (!ok) {
    ++errors_; retry_after_=now_us()+100000; backoff_=true;
    ESP_LOGW("presto_touch_bus", "TOUCH_BUS error=%s count=%u max_us=%u",timed_out_ ? "timeout" : "nack/busy",errors_,max_us_);
    return timed_out_ ? i2c::ERROR_TIMEOUT : i2c::ERROR_NOT_ACKNOWLEDGED;
  }
  return i2c::ERROR_OK;
}
}
