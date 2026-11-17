#pragma once
namespace esphome::presto_display {
class MaintenanceUI {
 public:
  virtual void set_maintenance(bool active) = 0;
};
}
