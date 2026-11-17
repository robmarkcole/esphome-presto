#include "presto_voice_ui.h"
#include "esphome/core/log.h"
#include "esphome/components/wifi/wifi_component.h"
#include <Arduino.h>

namespace esphome::presto_voice_ui {
unsigned PrestoVoiceUI::contacts_(const touchscreen::TouchPoints_t &points) {
  unsigned count=0;
  for (const auto &p : points)
    if (p.state==touchscreen::STATE_PRESSED || p.state==touchscreen::STATE_UPDATED) ++count;
  return count;
}
bool PrestoVoiceUI::healthy_() const {
  return panel_->is_scanning() && panel_->get_guards_ok() && !panel_->get_pixel_stalls() &&
         !panel_->get_timing_stalls() && !bus_->get_errors();
}
State PrestoVoiceUI::state_() const {
  return maintenance_ ? State::MAINTENANCE : !healthy_() ? State::FAULT : model_.view();
}
const char *PrestoVoiceUI::get_display_state() const {
  static const char *const names[]={"offline","waiting","ready","listening","thinking","speaking","unknown","unavailable","maintenance","fault"};
  return names[int(state_())];
}
void PrestoVoiceUI::dump_config() { ESP_LOGCONFIG("presto_voice","Read-only Assist status, 240x240 SRAM, release-only local navigation"); }
void PrestoVoiceUI::set_connected(bool connected) {
  if(model_.connected()!=connected) {
    nav_.cancel(); model_.connection(connected);
    ESP_LOGI("presto_voice","VOICE_CONNECTION ms=%u connected=%d state=%s",millis(),connected,get_display_state());
  }
}
void PrestoVoiceUI::import_state(const std::string &state) {
  model_.imported(state.c_str()); last_import_us_=micros();
  ESP_LOGI("presto_voice","VOICE_IMPORT ms=%u state=%s view=%s imports=%u transitions=%u seen=%u",millis(),state.c_str(),get_display_state(),model_.imports,model_.transitions,model_.seen_mask);
}
void PrestoVoiceUI::set_maintenance(bool active) {
  maintenance_=active; release_required_=true; nav_.cancel();
  if(!active) maintenance_end_ms_=millis();
}
void PrestoVoiceUI::loop() {
  if(!maintenance_ && release_required_ && millis()-maintenance_end_ms_>=100 && touch_->get_touches().empty()) release_required_=false;
  if(!get_ready()) nav_.cancel();
}
void PrestoVoiceUI::touch(touchscreen::TouchPoint p) { nav_.down(p.x,p.y,contacts_(touch_->get_touches()),get_ready(),millis()); }
void PrestoVoiceUI::update(const touchscreen::TouchPoints_t &points) {
  for (const auto &p : points)
    if(p.state==touchscreen::STATE_PRESSED || p.state==touchscreen::STATE_UPDATED) nav_.move(p.x,p.y,contacts_(points));
}
void PrestoVoiceUI::release() {
  // A contact present through maintenance cannot become a navigation action.
  const bool ready=get_ready();
  if(!maintenance_) release_required_=false;
  if(nav_.up(ready,millis())) ESP_LOGI("presto_voice","VOICE_NAV ms=%u page=%s count=%u",millis(),nav_.details ? "details":"status",nav_.count);
}
void PrestoVoiceUI::draw() {
  const uint32_t second=millis()/1000;
  if(nav_.details && second!=metrics_second_) {
    // Arduino-Pico mallinfo masks IRQs: avoid doing this on every display tick.
    cached_heap_=rp2040.getFreeHeap(); metrics_second_=second;
  }
  panel_->draw_voice_screen(int(state_()),nav_.details,nav_.armed,get_ready(),model_.connected(),
                            wifi::global_wifi_component->is_connected(),second,cached_heap_,model_.transitions);
  if(rendered_imports_!=model_.imports) {
    const uint32_t latency=micros()-last_import_us_;
    if(latency>max_render_latency_us_) max_render_latency_us_=latency;
    rendered_imports_=model_.imports;
    ESP_LOGI("presto_voice","VOICE_RENDER ms=%u imports=%u view=%s page=%s latency_us=%u",millis(),rendered_imports_,get_display_state(),nav_.details ? "details":"status",latency);
  }
}
}
