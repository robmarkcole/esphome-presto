#pragma once
#include "gesture.h"
#include "esphome/components/presto_display/maintenance_ui.h"
#include "esphome/core/component.h"
#include "esphome/core/automation.h"
#include "esphome/components/touchscreen/touchscreen.h"
#include "esphome/components/presto_display/presto_display.h"
#include "esphome/components/presto_touch_bus/presto_touch_bus.h"

namespace esphome::presto_test_ui {
class PrestoTestUI : public Component, public touchscreen::TouchListener, public presto_display::MaintenanceUI {
 public:
  void set_display(presto_display::PrestoDisplay *panel) { panel_=panel; }
  void set_touchscreen(touchscreen::Touchscreen *touch) { touch_=touch; }
  void set_bus(presto_touch_bus::PrestoTouchBus *bus) { bus_=bus; }
  Trigger<bool> *get_request_trigger() { return &request_trigger_; }
  void setup() override { touch_->register_listener(this); }
  void loop() override;
  void set_maintenance(bool active) override;
  void set_connected(bool connected) { model_.connection(connected); }
  void import_state(const std::string &state);
  void touch(touchscreen::TouchPoint point) override;
  void update(const touchscreen::TouchPoints_t &points) override;
  void release() override;
  void draw();
  uint32_t get_requests() const { return model_.requests; }
  uint32_t get_acknowledgements() const { return model_.acknowledgements; }
  uint32_t get_timeouts() const { return model_.timeouts; }
  uint32_t get_cancellations() const { return model_.cancellations; }
  uint32_t get_last_ack_ms() const { return model_.last_ack_ms; }
  bool get_ready() const { return model_.ready(); }
  bool get_pending() const { return model_.pending; }
 protected:
  void check_health_();
  Gesture model_;
  bool maintenance_{false}, release_required_{false};
  uint32_t maintenance_end_ms_{0};
  Trigger<bool> request_trigger_;
  presto_display::PrestoDisplay *panel_{nullptr};
  presto_touch_bus::PrestoTouchBus *bus_{nullptr};
  touchscreen::Touchscreen *touch_{nullptr};
};
}
