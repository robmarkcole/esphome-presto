#pragma once

#include "esphome/components/display/display_buffer.h"
#include "hardware/pio.h"

namespace esphome::presto_display {

class PrestoDisplay : public display::DisplayBuffer {
 public:
  void setup() override;
  void dump_config() override;
  void update() override;
  void loop() override;
  void on_shutdown() override;
  float get_setup_priority() const override { return setup_priority::HARDWARE; }
  display::DisplayType get_display_type() override { return display::DisplayType::DISPLAY_TYPE_COLOR; }
  void fill(Color color) override;
  void draw_test_pattern();

  // Called only by the registered SRAM-resident interrupt handlers.
  void drive_timing_();
  void handle_line_();
  static PrestoDisplay *instance_;
  PIO pio_{pio1};
  int timing_sm_{-1};

 protected:
  int get_width_internal() override { return 240; }
  int get_height_internal() override { return 240; }
  void draw_absolute_pixel_internal(int x, int y, Color color) override;
  void command_(uint8_t command, size_t length = 0, const char *data = nullptr);
  void panel_init_();
  void start_frame_();
  void stop_();
  bool guards_ok_() const;
  void text_(int x, int y, const char *text, Color color, int scale = 1);

  struct alignas(4) Framebuffer {
    uint32_t before[4];
    uint16_t pixels[240 * 240];
    uint32_t after[4];
  };
  Framebuffer *storage_{nullptr};
  int pixel_sm_{-1};
  int timing_offset_{-1};
  int pixel_offset_{-1};
  int pixel_dma_{-1};
  int reload_dma_{-1};
  bool handlers_installed_{false};
  bool running_{false};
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
  int old_x_{-1};
  int old_y_{-1};
};

}  // namespace esphome::presto_display
