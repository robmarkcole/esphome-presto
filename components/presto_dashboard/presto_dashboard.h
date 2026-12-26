#pragma once
#include "esphome/core/component.h"
#include "esphome/components/presto_display/presto_display.h"
#include "esphome/components/presto_display/maintenance_ui.h"
#include "model.h"

namespace esphome::presto_dashboard {
class Dashboard : public Component, public presto_display::MaintenanceUI {
 public:
  std::string forecast, departures;
  void set_display(presto_display::PrestoDisplay *panel) { panel_ = panel; }
  void set_maintenance(bool active) override { paused_ = active; }
  void reset_feeds() { forecast.clear(); departures.clear(); }
  void draw(bool connected, int64_t now);

 protected:
  presto_display::PrestoDisplay *panel_{nullptr};
  bool paused_{false};
  Lines previous_{};
};
}
