#pragma once
#include "esphome/core/component.h"
#include "esphome/components/i2c/i2c_bus.h"

namespace esphome::presto_touch_bus {
class PrestoTouchBus : public i2c::I2CBus, public Component {
 public:
  void setup() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::BUS; }
  i2c::ErrorCode write_readv(uint8_t address, const uint8_t *tx, size_t tx_len, uint8_t *rx, size_t rx_len) override;
  uint32_t get_errors() const { return errors_; }
  uint32_t get_max_transaction_us() const { return max_us_; }
 protected:
  bool clock_high_();
  bool start_();
  bool stop_();
  bool write_byte_(uint8_t value);
  bool read_byte_(uint8_t &value, bool ack);
  bool recover_();
  uint32_t deadline_{0}, retry_after_{0}, errors_{0}, max_us_{0};
  bool timed_out_{false}, backoff_{false};
};
}
