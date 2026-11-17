#pragma once
#include "model.h"
#include "esphome/core/component.h"
#include "esphome/components/display/display.h"
#include "esphome/components/touchscreen/touchscreen.h"
#include "esphome/components/presto_display/presto_display.h"
#include "esphome/components/presto_display/maintenance_ui.h"
#include "esphome/components/presto_touch_bus/presto_touch_bus.h"

namespace esphome::presto_voice_ui {
class PrestoVoiceUI : public Component, public touchscreen::TouchListener, public presto_display::MaintenanceUI {
 public:
  void set_display(presto_display::PrestoDisplay *panel) { panel_=panel; }
  void set_touchscreen(touchscreen::Touchscreen *touch) { touch_=touch; }
  void set_bus(presto_touch_bus::PrestoTouchBus *bus) { bus_=bus; }
  void setup() override { touch_->register_listener(this); }
  void loop() override;
  void dump_config() override;
  void set_maintenance(bool active) override;
  void set_connected(bool connected);
  void import_state(const std::string &state);
  void touch(touchscreen::TouchPoint point) override;
  void update(const touchscreen::TouchPoints_t &points) override;
  void release() override;
  void draw();
  uint32_t get_max_render_latency_us() const { return max_render_latency_us_; }
  uint32_t get_imports() const { return model_.imports; }
  uint32_t get_transitions() const { return model_.transitions; }
  uint32_t get_seen_mask() const { return model_.seen_mask; }
  uint32_t get_navigation_count() const { return nav_.count; }
  bool get_details() const { return nav_.details; }
  bool get_ready() const { return healthy_() && !maintenance_ && !release_required_; }
  const char *get_display_state() const;
 protected:
  static unsigned contacts_(const touchscreen::TouchPoints_t &points);
  bool healthy_() const;
  State state_() const;
  uint32_t metrics_second_{UINT32_MAX}, cached_heap_{0};
  uint32_t last_import_us_{0}, rendered_imports_{0}, max_render_latency_us_{0};
  Model model_;
  Navigation nav_;
  bool maintenance_{false}, release_required_{true};
  uint32_t maintenance_end_ms_{0};
  presto_display::PrestoDisplay *panel_{nullptr};
  presto_touch_bus::PrestoTouchBus *bus_{nullptr};
  touchscreen::Touchscreen *touch_{nullptr};
};
}
