#include "presto_flash_guard.h"
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::presto_flash_guard {
void PrestoFlashGuard::setup() {
  // RP2 slots are positional: our writable record precedes framework Wi-Fi/PSK reservations.
  preference_=global_preferences->make_preference<Record>(0x50525331);
  Record saved{};
  restored_=preference_.load(&saved) && saved.magic==record_.magic && saved.schema==1 && saved.inverse==~saved.counter;
  if (restored_) record_=saved;
  ESP_LOGI("presto_flash_guard","PERSIST_LOAD value=%u restored=%d schema=1",record_.counter,restored_);
}
bool PrestoFlashGuard::begin_(const char *reason) {
  if (busy_) return false;
  ui_->set_maintenance(true);
  if (!panel_->pause_for_flash(reason)) return false;
  busy_=true;
  ESP_LOGI("presto_flash_guard","FLASH_GUARD reason=%s scanning=%d",reason,panel_->is_scanning());
  return true;
}
bool PrestoFlashGuard::stage_increment() {
  if (busy_) return false;
  Record next=record_; ++next.counter; next.inverse=~next.counter;
  if (!preference_.save(&next)) return false; // RAM only; no erase/program here.
  record_=next;
  ESP_LOGI("presto_flash_guard","PERSIST_STAGED value=%u flash_sync=0",record_.counter);
  return true;
}
bool PrestoFlashGuard::increment_and_save() {
  if (!begin_("preferences")) return false;
  const uint32_t start=micros();
  Record next=record_; ++next.counter; next.inverse=~next.counter;
  bool ok=preference_.save(&next) && global_preferences->sync();
  if (ok) { record_=next; ++commits_; }
  last_commit_us_=micros()-start;
  ESP_LOGI("presto_flash_guard","PERSIST_COMMIT value=%u ok=%d write_us=%u scanning=%d",record_.counter,ok,last_commit_us_,panel_->is_scanning());
  bool resumed=panel_->resume_after_flash();
  busy_=false; ui_->set_maintenance(false);
  return ok && resumed;
}
void PrestoFlashGuard::ota_begin() {
  if (!begin_("ota") || !global_preferences->sync()) {
    ESP_LOGE("presto_flash_guard","FLASH_GUARD refusing OTA before backend begin");
    App.safe_reboot();
    return;
  }
  ota_=true;
  ESP_LOGI("presto_flash_guard","FLASH_OTA_BEGIN preferences_flushed=1 scanning=0");
}
void PrestoFlashGuard::ota_end() {
  ESP_LOGI("presto_flash_guard","FLASH_OTA_END scanning=%d reboot_expected=1",panel_->is_scanning());
  // Keep scanout/touch paused through shutdown and boot-stub installation.
}
void PrestoFlashGuard::ota_error(uint8_t error) {
  ESP_LOGW("presto_flash_guard","FLASH_OTA_ERROR code=%u guarded=%d",error,ota_);
  if (!ota_) return; // Authentication failure never began a flash operation.
  // 6.1.1 Updater::_reset does not close its failed staging File. Never retry in this boot.
  set_timeout("ota-error-reboot",200,[] { App.safe_reboot(); });
}
void PrestoFlashGuard::on_safe_shutdown() {
  if (!busy_) begin_("shutdown");
  // Application calls all on_safe_shutdown hooks before IntervalSyncer's on_shutdown sync.
}
}
