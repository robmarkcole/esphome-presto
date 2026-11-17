#pragma once
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/presto_display/presto_display.h"
#include "esphome/components/presto_display/maintenance_ui.h"

namespace esphome::presto_flash_guard {
class PrestoFlashGuard : public Component {
 public:
  void set_display(presto_display::PrestoDisplay *panel) { panel_=panel; }
  void set_ui(presto_display::MaintenanceUI *ui) { ui_=ui; }
  void setup() override;
  void on_safe_shutdown() override;
  bool increment_and_save();
  bool stage_increment();
  void ota_begin();
  void ota_end();
  void ota_error(uint8_t error);
  uint32_t get_value() const { return record_.counter; }
  uint32_t get_commits() const { return commits_; }
  uint32_t get_last_commit_us() const { return last_commit_us_; }
  bool get_busy() const { return busy_; }
  bool get_restored() const { return restored_; }
 protected:
  bool begin_(const char *reason);
  struct Record { uint32_t magic, schema, counter, inverse; };
  Record record_{0x50525331,1,0,0xffffffff};
  ESPPreferenceObject preference_;
  presto_display::PrestoDisplay *panel_{nullptr};
  presto_display::MaintenanceUI *ui_{nullptr};
  bool busy_{false}, ota_{false}, restored_{false};
  uint32_t commits_{0},last_commit_us_{0};
};
}
