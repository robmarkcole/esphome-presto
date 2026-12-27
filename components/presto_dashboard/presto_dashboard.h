#pragma once
#include "esphome/core/component.h"
#include "esphome/components/presto_display/presto_display.h"
#include "esphome/components/presto_display/maintenance_ui.h"
#include "model.h"

namespace esphome::presto_dashboard {
struct Fonts {
  display::BaseFont *small, *body, *title, *hero;
};

class Dashboard : public Component, public presto_display::MaintenanceUI {
 public:
  std::string forecast, departures;
  void set_display(presto_display::PrestoDisplay *panel) { panel_ = panel; }
  void set_maintenance(bool active) override { paused_ = active; }
  void reset_feeds() { forecast.clear(); departures.clear(); }
  void invalidate() {
    previous_ = {};
    previous_clock_.clear();
    previous_hours_.clear();
  }
  void draw(bool connected, int64_t now);
  void draw_native(bool connected, int64_t now, const std::string &clock, Fonts fonts);

 protected:
  presto_display::PrestoDisplay *panel_{nullptr};
  bool paused_{false};
  Lines previous_{};
  std::string previous_clock_, previous_hours_;
};
}
