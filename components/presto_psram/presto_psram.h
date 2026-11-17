#pragma once
#include "esphome/core/component.h"
#include "esphome/components/presto_display/presto_display.h"
#include <cstdint>

namespace esphome::presto_psram {
// Diagnostic allocation only: ordinary heap and display stay in SRAM.
class PrestoPSRAM : public Component {
 public:
  void setup() override;
  void set_panel(presto_display::PrestoDisplay *panel) { panel_=panel; }
  void loop() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE + 1; }
  uint32_t get_errors() const { return errors_; }
  uint32_t get_passes() const { return passes_; }
  uint32_t get_size() const { return size_; }
 protected:
  presto_display::PrestoDisplay *panel_{nullptr};
  uint32_t *data_{nullptr};
  uint32_t size_{0}, offset_{0}, passes_{0}, errors_{0};
  bool reading_{false};
  uint32_t last_ms_{0}, max_chunk_us_{0};
  alignas(4) uint8_t line_[960];
};
}
