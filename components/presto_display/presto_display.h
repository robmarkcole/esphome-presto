#pragma once

#include "esphome/components/display/display_buffer.h"
#include "hardware/pio.h"

namespace esphome::presto_display {

class PrestoDisplay : public display::DisplayBuffer {
 public:
  void setup() override;
  void set_psram_480(bool value) { psram_480_ = value; width_ = value ? 480 : 240; }
  void set_indexed_480() { indexed_480_ = true; width_ = 480; }
  void set_render_scale(int value) { render_scale_ = value; }
  int touch_divisor() const { return width_ / 240; }
  void opaque_text_(int x, int y, const char *text, Color color, int scale, int cells);
  void draw_resolution_test();
  void draw_voice_screen(int state, bool details, bool pressed, bool ready, bool ha_connected,
                         bool wifi_connected, uint32_t uptime, uint32_t heap, uint32_t transitions);
  void dump_config() override;
  void update() override;
  void loop() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  display::DisplayType get_display_type() override { return display::DisplayType::DISPLAY_TYPE_COLOR; }
  void fill(Color color) override;
  bool draw_rgb565_le_2x(int x, int y, int w, int h, const uint8_t *source);
  void clear_region(int x, int y, int w, int h);
  bool pause_for_flash(const char *reason);
  bool resume_after_flash();
  bool is_scanning() const { return running_ && !flash_paused_; }
  void draw_test_pattern();
  void draw_control_screen(int state, int status, bool pressed, bool ready);
  void draw_touch_test(int x, int y, bool pressed, uint32_t downs, uint32_t moves, uint32_t ups);
  void draw_home_assistant_state(const std::string &state, float elevation, bool connected, uint32_t age_ms);
  uint32_t get_frames() const { return frames_; }
  uint32_t get_renders() const { return renders_; }
  uint32_t get_overlay_paints() const { return overlay_paints_; }
  uint32_t get_incomplete_frames() const { return incomplete_frames_; }
  uint32_t get_pixel_stalls() const { return pixel_stall_windows_; }
  uint32_t get_timing_stalls() const { return timing_stall_windows_; }
  uint32_t get_max_render_us() const { return max_render_us_; }
  bool get_guards_ok() const { return pixels_ != nullptr && guards_ok_(); }

  // Called only by the registered SRAM-resident interrupt handlers.
  void drive_timing_();
  void handle_line_();
  static PrestoDisplay *instance_;
  PIO pio_{pio1};
  int timing_sm_{-1};

 protected:
  int get_width_internal() override { return width_; }
  int get_height_internal() override { return width_; }
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  void command_(uint8_t command, size_t length = 0, const char *data = nullptr);
  void panel_init_();
  void start_frame_();
  void stop_();
  void disable_dma_();
  void prime_dma_();
  uint32_t sm_mask_() const;
  void configure_indexed_();
  bool guards_ok_() const;
  void text_(int x, int y, const char *text, Color color, int scale = 1);

  void *raw_allocation_{nullptr};
  uint32_t *allocation_{nullptr};
  uint16_t *pixels_{nullptr};
  uint32_t pixel_count_{240 * 240};
  int width_{240}, render_scale_{1};
  bool indexed_480_{false};
  const uint32_t *palette_{nullptr};
  int palette_sm_{-1}, palette_offset_{-1}, color_dma_{-1};
  uint32_t frame_bytes_{0};
  volatile uint32_t incomplete_frames_{0};
  bool psram_480_{false};
  int pixel_sm_{-1};
  int timing_offset_{-1};
  int pixel_offset_{-1};
  int pixel_dma_{-1};
  int reload_dma_{-1};
  bool handlers_installed_{false};
  bool running_{false};
  bool flash_paused_{false};
  uint16_t timing_row_{0};
  uint16_t timing_phase_{0};
  uint16_t display_row_{0};
  uint16_t *volatile next_line_addr_{nullptr};
  volatile uint32_t frames_{0};
  uint32_t renders_{0};
  uint32_t max_render_us_{0};
  uint32_t last_report_ms_{0};
  uint32_t last_frames_{0};
  uint32_t pixel_stall_windows_{0};
  uint32_t timing_stall_windows_{0};
  uint32_t overlay_paints_{0};
  int overlay_status_{-1};
  char overlay_state_[20] = {};
  char overlay_elevation_[24] = {};
  char touch_text_[40] = {};
  char touch_counts_[40] = {};
  int control_key_{-1};
  int voice_page_{-1}, voice_state_{-1}, voice_button_{-1}, voice_phase_{-1};
  uint32_t voice_second_{UINT32_MAX};
  int old_x_{-1};
  int old_y_{-1};
};

}  // namespace esphome::presto_display
