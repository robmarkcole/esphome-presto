#include "presto_test_ui.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::presto_test_ui {
static unsigned contacts(const touchscreen::TouchPoints_t &points) {
  unsigned count=0;
  for (const auto &point : points)
    if (point.state == touchscreen::STATE_PRESSED || point.state == touchscreen::STATE_UPDATED) ++count;
  return count;
}
void PrestoTestUI::check_health_() {
  model_.health(!maintenance_ && !release_required_ && panel_->is_scanning() && bus_->get_errors() == 0 && panel_->get_guards_ok() &&
                panel_->get_pixel_stalls() == 0 && panel_->get_timing_stalls() == 0);
}
void PrestoTestUI::set_maintenance(bool active) {
  maintenance_=active;
  release_required_=true;
  if (!active) maintenance_end_ms_=millis();
  model_.health(false); // Cancel any armed contact before flash; never emit a command.
}
void PrestoTestUI::loop() {
  if (!maintenance_ && release_required_ && millis()-maintenance_end_ms_ >= 100 && touch_->get_touches().empty())
    release_required_=false;
  check_health_();
  const auto before=model_.timeouts;
  model_.tick(millis());
  if (model_.timeouts != before) ESP_LOGW("presto_test_ui","UI_TIMEOUT ms=%u count=%u",millis(),model_.timeouts);
}
void PrestoTestUI::import_state(const std::string &state) {
  const auto before=model_.acknowledgements;
  model_.imported(state == "on" || state == "off",state == "on",millis());
  ESP_LOGI("presto_test_ui","UI_STATE ms=%u state=%s known=%d pending=%d requests=%u acks=%u ack_ms=%u",
           millis(),state.c_str(),model_.known,model_.pending,model_.requests,model_.acknowledgements,model_.last_ack_ms);
  if (model_.acknowledgements != before)
    ESP_LOGI("presto_test_ui","UI_ACK ms=%u count=%u latency_ms=%u",millis(),model_.acknowledgements,model_.last_ack_ms);
}
void PrestoTestUI::touch(touchscreen::TouchPoint point) {
  check_health_();
  model_.down(point.x/panel_->touch_divisor(),point.y/panel_->touch_divisor(),contacts(touch_->get_touches()),millis());
  ESP_LOGI("presto_test_ui","UI_DOWN ms=%u xy=%u/%u armed=%d",millis(),point.x,point.y,model_.armed);
}
void PrestoTestUI::update(const touchscreen::TouchPoints_t &points) {
  unsigned count=contacts(points);
  for (const auto &point : points)
    if (point.state == touchscreen::STATE_PRESSED || point.state == touchscreen::STATE_UPDATED)
      model_.move(point.x/panel_->touch_divisor(),point.y/panel_->touch_divisor(),count);
}
void PrestoTestUI::release() {
  if (!maintenance_) release_required_=false;
  check_health_();
  auto request=model_.up(millis());
  ESP_LOGI("presto_test_ui","UI_UP ms=%u requests=%u cancels=%u",millis(),model_.requests,model_.cancellations);
  if (request != Gesture::Request::NONE) {
    bool turn_on=request == Gesture::Request::TURN_ON;
    ESP_LOGI("presto_test_ui","UI_REQUEST ms=%u target=%s count=%u",millis(),turn_on ? "on" : "off",model_.requests);
    request_trigger_.trigger(turn_on);
  }
}
void PrestoTestUI::draw() {
  int status=(maintenance_ || release_required_) ? 6 : !model_.connected ? 0 : !model_.healthy ? 1 : !model_.known ? 2 :
             model_.pending ? 3 : model_.timed_out ? 4 : 5;
  panel_->set_render_scale(panel_->touch_divisor());
  panel_->draw_control_screen(model_.known ? (model_.state ? 1 : 0) : -1,status,model_.armed,model_.ready());
  panel_->set_render_scale(1);
}
}
