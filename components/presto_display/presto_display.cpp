// Adapted from Pimoroni Presto ST7701 driver, MIT, Copyright (c) 2024 Pimoroni Ltd.
// Original scanout implementation: Michael Bell and Phil Howard (Gadgetoid).
// Local port: single RGB565 or indexed buffer, ESPHome lifecycle, shared IRQ ownership.
#include "presto_display.h"
#include "indexed_color.h"
#include "st7701_indexed.pio.h"
#include "st7701_parallel.pio.h"
#include "st7701_timing.pio.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "esphome/core/helpers.h"
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <new>
#include <Arduino.h>
#include <cstdlib>

namespace esphome::presto_display {
static const char *const TAG = "presto_display";
static constexpr uint32_t GUARD = 0x5a17c0de;
static constexpr uint DATA0 = 1, HSYNC = 19, VSYNC = 20, DE = 21, PCLK = 22;
static constexpr uint SCK = 26, MOSI = 27, CS = 28, BACKLIGHT = 45;
static constexpr uint V_PULSE = 8, V_BACK = 13, V_DISPLAY = 493, V_TOTAL = 498;
PrestoDisplay *PrestoDisplay::instance_ = nullptr;

static void __isr __not_in_flash_func(timing_irq)() {
  auto *d = PrestoDisplay::instance_;
  if (d != nullptr && (d->pio_->ints1 & (1u << (4 + d->timing_sm_))))
    d->drive_timing_();
}
static void __isr __not_in_flash_func(line_irq)() {
  auto *d = PrestoDisplay::instance_;
  if (d != nullptr && (d->pio_->ints0 & 0x300u))
    d->handle_line_();
}

void __not_in_flash_func(PrestoDisplay::drive_timing_)() {
  while (!pio_sm_is_tx_fifo_full(pio_, timing_sm_)) {
    uint32_t instruction = 0x4000b042u;  // HSYNC high, NOP
    if (timing_row_ >= V_PULSE) instruction |= 0x80000000u;
    switch (timing_phase_) {
      case 0:  // 4 pixel clocks, front porch
        instruction |= (4u - 3) << 16;
        break;
      case 1:  // 16 pixel clocks, sync low
        instruction &= ~0x40000000u;
        instruction |= (16u - 3) << 16;
        break;
      case 2:  // 30 pixel clocks, back porch
        if (timing_row_ >= V_BACK && timing_row_ < V_DISPLAY)
          instruction = (instruction & 0xffff0000u) | 0xd004u;
        instruction |= (30u - 3) << 16;
        break;
      case 3:  // 480 physical pixels
        if (timing_row_ == V_DISPLAY)
          instruction = (instruction & 0xffff0000u) | 0xd001u;
        else if (!indexed_480_ && timing_row_ >= V_BACK - 1 && timing_row_ < V_DISPLAY)
          instruction = (instruction & 0xffff0000u) | 0xd000u;
        instruction |= (480u - 3) << 16;
        if (++timing_row_ >= V_TOTAL) timing_row_ = 0;
        break;
    }
    pio_sm_put(pio_, timing_sm_, instruction);
    timing_phase_ = (timing_phase_ + 1) & 3;
  }
}

void __not_in_flash_func(PrestoDisplay::handle_line_)() {
  if (pio_->irq & 2u) {
    start_frame_();
  } else {
    pio_interrupt_clear(pio_, 0);
    ++display_row_;
    next_line_addr_ = display_row_ >= 480 ? nullptr : pixels_ + (psram_480_ ? 480 * display_row_ : 240 * (display_row_ >> 1));
  }
}

void __not_in_flash_func(PrestoDisplay::start_frame_)() {
  // Both pending CPU flags belong to us. Never clear unrelated PIO flags.
  pio_interrupt_clear(pio_, 0);
  pio_interrupt_clear(pio_, 1);
  if (indexed_480_) {
    // One contiguous DMA transfer per frame, no next-line pointer or line IRQ.
    // At vertical blank both SMs have consumed a whole number of words and
    // the address channel is waiting on the empty palette RX FIFO.
    if (dma_channel_is_busy(pixel_dma_) || dma_channel_is_busy(color_dma_) ||
        !pio_sm_is_tx_fifo_empty(pio_, pixel_sm_) || !pio_sm_is_tx_fifo_empty(pio_, palette_sm_) ||
        !pio_sm_is_rx_fifo_empty(pio_, palette_sm_)) {
      incomplete_frames_ = incomplete_frames_ + 1;
    } else {
      dma_channel_set_read_addr(pixel_dma_, buffer_, true);
    }
    frames_ = frames_ + 1;
    return;
  }
  // RP2350-E5: disable both chained channels before aborting either one.
  hw_clear_bits(&dma_hw->ch[pixel_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  hw_clear_bits(&dma_hw->ch[reload_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  dma_channel_abort(pixel_dma_);
  dma_channel_abort(reload_dma_);
  pio_sm_set_enabled(pio_, pixel_sm_, false);
  pio_sm_clear_fifos(pio_, pixel_sm_);
  pio_sm_restart(pio_, pixel_sm_);  // Y (width loop count) survives restart.
  pio_sm_exec(pio_, pixel_sm_, pio_encode_jmp(pixel_offset_));
  display_row_ = 0;
  next_line_addr_ = pixels_;
  hw_set_bits(&dma_hw->ch[reload_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  hw_set_bits(&dma_hw->ch[pixel_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  dma_channel_set_read_addr(pixel_dma_, pixels_, true);
  pio_sm_set_enabled(pio_, pixel_sm_, true);
  frames_ = frames_ + 1;
}

void PrestoDisplay::configure_indexed_() {
  auto sm = st7701_palette_program_get_default_config(palette_offset_);
  sm_config_set_out_shift(&sm, true, true, 32);
  sm_config_set_in_shift(&sm, true, true, 30);
  pio_sm_init(pio_, palette_sm_, palette_offset_, &sm);
  pio_sm_put(pio_, palette_sm_, reinterpret_cast<uintptr_t>(palette_) >> 10);
  pio_sm_exec_wait_blocking(pio_, palette_sm_, pio_encode_out(pio_x, 32));

  // Four consecutive indices per word, least significant byte first.
  auto input = dma_channel_get_default_config(pixel_dma_);
  channel_config_set_transfer_data_size(&input, DMA_SIZE_32);
  channel_config_set_dreq(&input, pio_get_dreq(pio_, palette_sm_, true));
  dma_channel_configure(pixel_dma_, &input, &pio_->txf[palette_sm_], buffer_, frame_bytes_ / 4, false);

  // A decoded address triggers one colour fetch. Completing the fetch
  // re-arms the address channel, so neither channel outruns its FIFO.
  auto color = dma_channel_get_default_config(color_dma_);
  channel_config_set_transfer_data_size(&color, DMA_SIZE_32);
  channel_config_set_read_increment(&color, false);
  channel_config_set_dreq(&color, pio_get_dreq(pio_, pixel_sm_, true));
  channel_config_set_chain_to(&color, reload_dma_);
  dma_channel_configure(color_dma_, &color, &pio_->txf[pixel_sm_], nullptr, 1, false);

  auto address = dma_channel_get_default_config(reload_dma_);
  channel_config_set_transfer_data_size(&address, DMA_SIZE_32);
  channel_config_set_read_increment(&address, false);
  channel_config_set_dreq(&address, pio_get_dreq(pio_, palette_sm_, false));
  dma_channel_configure(reload_dma_, &address, &dma_hw->ch[color_dma_].al3_read_addr_trig,
                        &pio_->rxf[palette_sm_], 1, false);
}

// Called with display IRQ sources masked. RP2350-E5 requires disabling
// the entire trigger chain before aborting any of its members.
void PrestoDisplay::disable_dma_() {
  const int channels[] = {pixel_dma_, reload_dma_, color_dma_};
  for (int ch : channels)
    if (ch >= 0) hw_clear_bits(&dma_hw->ch[ch].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  for (int ch : channels)
    if (ch >= 0) dma_channel_abort(ch);
}

uint32_t PrestoDisplay::sm_mask_() const {
  return (1u << timing_sm_) | (1u << pixel_sm_) | (indexed_480_ ? 1u << palette_sm_ : 0u);
}

void PrestoDisplay::prime_dma_() {
  hw_set_bits(&dma_hw->ch[reload_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  if (indexed_480_) {
    hw_set_bits(&dma_hw->ch[color_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_channel_start(reload_dma_);
  } else {
    next_line_addr_ = pixels_;
  }
  hw_set_bits(&dma_hw->ch[pixel_dma_].ctrl_trig, DMA_CH0_CTRL_TRIG_EN_BITS);
  dma_channel_set_read_addr(pixel_dma_, buffer_, true);
}

void PrestoDisplay::setup() {
  if (instance_ != nullptr) {
    ESP_LOGE(TAG, "Only one Presto panel is supported");
    mark_failed();
    return;
  }
  gpio_init(BACKLIGHT);
  gpio_set_dir(BACKLIGHT, GPIO_OUT);
  gpio_put(BACKLIGHT, false);
  auto fail = [this](const char *reason) {
    ESP_LOGE(TAG, "%s", reason);
    stop_();
    free(raw_allocation_);
    allocation_ = nullptr; pixels_ = nullptr;
    buffer_ = nullptr;
    mark_failed();
  };
  pixel_count_ = width_ * width_;
  frame_bytes_ = pixel_count_ * (indexed_480_ ? 1 : sizeof(uint16_t));
  // Reserve space after the trailing guard for a 1 KiB aligned lookup table.
  const size_t bytes = frame_bytes_ + 32 + (indexed_480_ ? 1024 + 1023 : 0);
  if (psram_480_) {
#ifdef RP2350_PSRAM_CS
    if (rp2040.getPSRAMSize() != 8388608) return fail("480 mode requires detected 8 MiB PSRAM");
    allocation_ = static_cast<uint32_t *>(pmalloc(bytes + 64));
#else
    return fail("480 mode requires presto_psram configuration");
#endif
  } else allocation_ = static_cast<uint32_t *>(malloc(bytes));
  raw_allocation_ = allocation_;
  if (allocation_ == nullptr) return fail("Framebuffer allocation failed");
  const uintptr_t begin = reinterpret_cast<uintptr_t>(allocation_);
  const uintptr_t low = psram_480_ ? 0x11000000u : 0x20000000u;
  const uintptr_t high = psram_480_ ? 0x11800000u : 0x20080000u;
  if (begin < low || begin + bytes > high) return fail("Framebuffer outside expected memory range");
  if (psram_480_) {
    // Isolate payload from cached allocator metadata; CPU and DMA both use the
    // uncached PSRAM alias. No dirty cache line can hide a drawing update.
    allocation_ = reinterpret_cast<uint32_t *>(((begin + 63u) & ~31u) + 0x04000000u);
  }
  pixels_ = reinterpret_cast<uint16_t *>(allocation_ + 4);
  for (int i=0;i<4;++i) { allocation_[i]=GUARD; allocation_[4+frame_bytes_/4+i]=GUARD; }
  memset(pixels_, 0, frame_bytes_);
  buffer_ = reinterpret_cast<uint8_t *>(pixels_);

  if (indexed_480_) {
    auto *palette = reinterpret_cast<uint32_t *>((begin + frame_bytes_ + 32 + 1023) & ~uintptr_t(1023));
    for (unsigned i = 0; i < 256; ++i) palette[i] = palette_word(i);
    palette_ = palette;
  }

  if (irq_get_exclusive_handler(PIO1_IRQ_0) != nullptr || irq_get_exclusive_handler(PIO1_IRQ_1) != nullptr)
    return fail("PIO1 IRQ has an exclusive owner; refusing to replace it");
  timing_sm_ = pio_claim_unused_sm(pio_, false);
  pixel_sm_ = pio_claim_unused_sm(pio_, false);
  if (timing_sm_ < 0 || pixel_sm_ < 0) return fail("PIO1 needs two free state machines");
  if (!pio_can_add_program(pio_, &st7701_timing_program)) return fail("Timing PIO program does not fit");
  timing_offset_ = pio_add_program(pio_, &st7701_timing_program);
  const auto *pixel_program = indexed_480_ ? &st7701_indexed_program : &st7701_parallel_program;
  if (!pio_can_add_program(pio_, pixel_program)) return fail("Pixel PIO program does not fit");
  pixel_offset_ = pio_add_program(pio_, pixel_program);
  if (indexed_480_) {
    palette_sm_ = pio_claim_unused_sm(pio_, false);
    if (palette_sm_ < 0 || !pio_can_add_program(pio_, &st7701_palette_program))
      return fail("Indexed 480 needs a third PIO1 SM and palette program space");
    palette_offset_ = pio_add_program(pio_, &st7701_palette_program);
    color_dma_ = dma_claim_unused_channel(false);
    if (color_dma_ < 0) return fail("No DMA channel for palette lookup");
  }
  pixel_dma_ = dma_claim_unused_channel(false);
  reload_dma_ = dma_claim_unused_channel(false);
  if (pixel_dma_ < 0 || reload_dma_ < 0) return fail("Two free DMA channels are required");

  spi_init(spi1, 8000000);
  gpio_init(CS);
  gpio_set_dir(CS, GPIO_OUT);
  gpio_put(CS, true);
  gpio_set_function(SCK, GPIO_FUNC_SPI);
  gpio_set_function(MOSI, GPIO_FUNC_SPI);
  spi_set_format(spi1, 9, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
  auto pwm = pwm_get_default_config();
  pwm_config_set_wrap(&pwm, 6200);
  pwm_init(pwm_gpio_to_slice_num(BACKLIGHT), &pwm, true);
  pwm_set_gpio_level(BACKLIGHT, 0);
  gpio_set_function(BACKLIGHT, GPIO_FUNC_PWM);
  panel_init_();

  for (uint pin = DATA0; pin <= PCLK; ++pin) {
    if (pin == 17 || pin == 18) {
      gpio_init(pin); gpio_set_dir(pin, GPIO_OUT); gpio_put(pin, false);
    } else {
      pio_gpio_init(pio_, pin);
    }
  }
  pio_sm_set_consecutive_pindirs(pio_, pixel_sm_, DATA0, 16, true);
  pio_sm_set_consecutive_pindirs(pio_, pixel_sm_, HSYNC, 4, true);
  // Indexed: 16 system clocks per lookup at 9.375 MHz PCLK (35.52 Hz).
  // No QMI timing override or CPU overclock. Pixel SM runs twice the timing rate.
  const uint divider = psram_480_ ? 12 : indexed_480_ ? 8 : (clock_get_hz(clk_sys) + 33999999u) / 34000000u;
  auto config = indexed_480_ ? st7701_indexed_program_get_default_config(pixel_offset_)
                             : st7701_parallel_program_get_default_config(pixel_offset_);
  sm_config_set_out_pins(&config, DATA0, 16);
  sm_config_set_sideset_pins(&config, DE);
  sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
  sm_config_set_out_shift(&config, true, true, 32);
  sm_config_set_in_shift(&config, false, false, 32);
  sm_config_set_clkdiv(&config, width_ == 480 ? divider / 2 : divider);
  pio_sm_init(pio_, pixel_sm_, pixel_offset_, &config);
  pio_sm_put(pio_, pixel_sm_, (indexed_480_ ? width_ : width_ / 2) - 1);
  pio_sm_exec_wait_blocking(pio_, pixel_sm_, pio_encode_out(pio_y, 32));

  config = st7701_timing_program_get_default_config(timing_offset_);
  sm_config_set_out_pins(&config, HSYNC, 2);
  sm_config_set_sideset_pins(&config, PCLK);
  sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
  sm_config_set_out_shift(&config, false, true, 32);
  sm_config_set_clkdiv(&config, divider);
  pio_sm_init(pio_, timing_sm_, timing_offset_, &config);
  if (indexed_480_) {
    configure_indexed_();
  } else {
    auto dma_config = dma_channel_get_default_config(pixel_dma_);
    channel_config_set_transfer_data_size(&dma_config, DMA_SIZE_32);
    channel_config_set_dreq(&dma_config, pio_get_dreq(pio_, pixel_sm_, true));
    channel_config_set_bswap(&dma_config, true);
    channel_config_set_chain_to(&dma_config, reload_dma_);
    dma_channel_configure(pixel_dma_, &dma_config, &pio_->txf[pixel_sm_], nullptr, width_ / 2, false);
    dma_config = dma_channel_get_default_config(reload_dma_);
    channel_config_set_transfer_data_size(&dma_config, DMA_SIZE_32);
    channel_config_set_read_increment(&dma_config, false);
    dma_channel_configure(reload_dma_, &dma_config, &dma_hw->ch[pixel_dma_].al3_read_addr_trig,
                          &next_line_addr_, 1, false);
  }

  instance_ = this;
  drive_timing_();  // Prefill while the timing state machine is disabled.
  pio_interrupt_clear(pio_, 0);
  pio_interrupt_clear(pio_, 1);
  pio_interrupt_clear(pio_, 4);
  irq_add_shared_handler(PIO1_IRQ_0, line_irq, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
  irq_add_shared_handler(PIO1_IRQ_1, timing_irq, PICO_SHARED_IRQ_HANDLER_DEFAULT_ORDER_PRIORITY);
  handlers_installed_ = true;
  irq_set_priority(PIO1_IRQ_0, 0x40);
  irq_set_priority(PIO1_IRQ_1, 0x40);
  pio_set_irq0_source_enabled(pio_, pis_interrupt0, true);
  pio_set_irq0_source_enabled(pio_, pis_interrupt1, true);
  pio_set_irq1_source_enabled(pio_, static_cast<pio_interrupt_source_t>(pis_sm0_tx_fifo_not_full + timing_sm_), true);
  irq_set_enabled(PIO1_IRQ_0, true);
  irq_set_enabled(PIO1_IRQ_1, true);
  prime_dma_();
  running_ = true;
  pio_enable_sm_mask_in_sync(pio_, sm_mask_());
  delay(indexed_480_ ? 65 : 40);  // Prime scanout before enabling the backlight.
  const uint32_t stall_mask = (1u << (24 + pixel_sm_)) | (1u << (24 + timing_sm_));
  ESP_LOGI(TAG, "Startup FIFO stall latches=0x%08x", static_cast<unsigned>(pio_->fdebug & stall_mask));
  pio_->fdebug = stall_mask;
  pwm_set_gpio_level(BACKLIGHT, 3100);
  ESP_LOGI(TAG, "Framebuffer=%p guards=32, PIO1 timing_sm=%d pixel_sm=%d offsets=%d/%d DMA=%d/%d divider=%u",
           pixels_, timing_sm_, pixel_sm_, timing_offset_, pixel_offset_, pixel_dma_, reload_dma_, divider);
  if (indexed_480_)
    ESP_LOGI(TAG, "Indexed SRAM bytes=%u palette=%p sm=%d offset=%d color_dma=%d", frame_bytes_,
             palette_, palette_sm_, palette_offset_, color_dma_);
  last_report_ms_ = millis();
}

void PrestoDisplay::dump_config() {
  ESP_LOGCONFIG(TAG, "Presto %dx%d %s framebuffer, no core1", width_, width_,
                indexed_480_ ? "indexed SRAM" : psram_480_ ? "RGB565 PSRAM experimental" : "RGB565 SRAM");
#ifdef USE_WIFI
  ESP_LOGCONFIG(TAG, "Wi-Fi enabled; display and CYW43 claim their own PIO/DMA resources");
#else
  ESP_LOGCONFIG(TAG, "Display isolation: CYW43 initialization skipped");
#endif
}
void PrestoDisplay::update() {
  if (!running_ || flash_paused_) return;
  const uint32_t start = micros();
  do_update_();
  max_render_us_ = std::max(max_render_us_, static_cast<uint32_t>(micros() - start));
  ++renders_;
}
void PrestoDisplay::fill(Color color) {
  if (pixels_ == nullptr) return;
  if (indexed_480_) {
    memset(buffer_, palette_index(color.r, color.g, color.b), frame_bytes_);
    return;
  }
  const uint16_t rgb = ((color.r & 0xf8u) << 8) | ((color.g & 0xfcu) << 3) | (color.b >> 3);
  std::fill_n(pixels_, pixel_count_, __builtin_bswap16(rgb));
}
// Clearing large dashboard sections pixel by pixel can block the ESPHome loop
// for several frames. Only use byte fills for untransformed indexed pixels.
void PrestoDisplay::clear_region(int x, int y, int w, int h) {
  if (pixels_ == nullptr || w <= 0 || h <= 0) return;
  if (!indexed_480_ || render_scale_ != 1 || get_rotation() != display::DISPLAY_ROTATION_0_DEGREES ||
      is_clipping() || x < 0 || y < 0 || x > width_ - w || y > width_ - h) {
    filled_rectangle(x, y, w, h, Color(0, 0, 0));
    return;
  }
  for (int row = y; row < y + h; ++row) memset(buffer_ + row * width_ + x, 0, w);
}
// Double the image directly in the scanout buffer. Only untransformed,
// fully in-bounds images can use this path.
bool PrestoDisplay::draw_rgb565_le_2x(int x, int y, int w, int h, const uint8_t *source) {
  if (!indexed_480_ || !buffer_ || !source || render_scale_ != 1 ||
      get_rotation() != display::DISPLAY_ROTATION_0_DEGREES || is_clipping() ||
      x < 0 || y < 0 || w <= 0 || h <= 0 || w > width_ / 2 || h > width_ / 2 ||
      x > width_ - 2 * w || y > width_ - 2 * h) return false;
  for (int row = 0; row < h; ++row) {
    auto *dest = buffer_ + (y + 2 * row) * width_ + x;
    for (int col = 0; col < w; ++col, source += 2) {
      const auto index = palette_index_565(source[0] | (source[1] << 8));
      dest[2 * col] = dest[2 * col + 1] = index;
    }
    memcpy(dest + width_, dest, 2 * w);
  }
  return true;
}

void PrestoDisplay::draw_absolute_pixel_internal(int x, int y, Color color) {
  if (pixels_ == nullptr || x < 0 || y < 0 || x*render_scale_ >= width_ || y*render_scale_ >= width_) return;
  if (indexed_480_) {
    const uint8_t index = palette_index(color.r, color.g, color.b);
    for (int dy = 0; dy < render_scale_; ++dy)
      for (int dx = 0; dx < render_scale_; ++dx)
        buffer_[(y * render_scale_ + dy) * width_ + x * render_scale_ + dx] = index;
    return;
  }
  const uint16_t rgb = __builtin_bswap16(((color.r & 0xf8u) << 8) | ((color.g & 0xfcu) << 3) | (color.b >> 3));
  for (int dy=0;dy<render_scale_;++dy)
    for (int dx=0;dx<render_scale_;++dx)
      pixels_[(y*render_scale_+dy)*width_+x*render_scale_+dx] = rgb;
}
bool PrestoDisplay::guards_ok_() const {
  for (int i=0;i<4;++i)
    if (allocation_[i]!=GUARD || allocation_[4+frame_bytes_/4+i]!=GUARD) return false;
  return true;
}

void PrestoDisplay::loop() {
  if (!running_ || flash_paused_) return;
  // Count sampling windows with a latched TX stall, not individual events.
  const uint32_t pixel_bit = 1u << (24 + pixel_sm_);
  const uint32_t timing_bit = 1u << (24 + timing_sm_);
  const uint32_t debug = pio_->fdebug & (pixel_bit | timing_bit);
  if (debug & pixel_bit) ++pixel_stall_windows_;
  if (debug & timing_bit) ++timing_stall_windows_;
  pio_->fdebug = debug;
  const uint32_t now = millis();
  if (now - last_report_ms_ < 5000) return;
  const uint32_t frames = frames_;
  uint32_t pio_masks[3] = {}, dma_mask = 0;
  PIO blocks[] = {pio0, pio1, pio2};
  for (uint block = 0; block < 3; ++block)
    for (uint sm = 0; sm < 4; ++sm)
      if (pio_sm_is_claimed(blocks[block], sm)) pio_masks[block] |= 1u << sm;
  for (uint channel = 0; channel < NUM_DMA_CHANNELS; ++channel)
    if (dma_channel_is_claimed(channel)) dma_mask |= 1u << channel;
  ESP_LOGI(TAG, "SCAN uptime_ms=%u frames=%u renders=%u fps=%.2f guards=%s pixel_stall_windows=%u timing_stall_windows=%u heap=%u max_render_us=%u fb=%p sm=%d/%d dma=%d/%d pio_claims=%x/%x/%x dma_claims=%x overlay_paints=%u",
           now, frames, renders_, (frames - last_frames_) * 1000.0f / (now - last_report_ms_),
           guards_ok_() ? "OK" : "BAD", pixel_stall_windows_, timing_stall_windows_,
           RAMAllocator<uint8_t>().get_free_heap_size(), max_render_us_, pixels_,
           timing_sm_, pixel_sm_, pixel_dma_, reload_dma_, pio_masks[0], pio_masks[1], pio_masks[2], dma_mask, overlay_paints_);
  if (!guards_ok_()) { stop_(); mark_failed(); }
  last_frames_ = frames;
  last_report_ms_ = now;
}
bool PrestoDisplay::pause_for_flash(const char *reason) {
  if (!running_ || instance_ != this) return false;
  if (flash_paused_) return true;
  pwm_set_gpio_level(BACKLIGHT,0);
  {
    InterruptLock lock;
    // Preserve any pre-existing fault before intentional shutdown creates latches.
    const uint32_t debug=pio_->fdebug;
    if (debug & (1u << (24+pixel_sm_))) ++pixel_stall_windows_;
    if (debug & (1u << (24+timing_sm_))) ++timing_stall_windows_;
    pio_set_irq0_source_enabled(pio_,pis_interrupt0,false);
    pio_set_irq0_source_enabled(pio_,pis_interrupt1,false);
    pio_set_irq1_source_enabled(pio_,static_cast<pio_interrupt_source_t>(pis_sm0_tx_fifo_not_full+timing_sm_),false);
    pio_sm_set_enabled(pio_,pixel_sm_,false);
    pio_sm_set_enabled(pio_,timing_sm_,false);
    if (indexed_480_) pio_sm_set_enabled(pio_, palette_sm_, false);
    disable_dma_();
    pio_interrupt_clear(pio_,0); pio_interrupt_clear(pio_,1); pio_interrupt_clear(pio_,4);
    flash_paused_=true;
  }
  ESP_LOGI(TAG, "FLASH_DISPLAY_PAUSED reason=%s frames=%u dma_busy=%d/%d color_busy=%d", reason, frames_,
           dma_channel_is_busy(pixel_dma_), dma_channel_is_busy(reload_dma_),
           indexed_480_ && dma_channel_is_busy(color_dma_));
  return true;
}
bool PrestoDisplay::resume_after_flash() {
  if (!running_ || !flash_paused_ || !guards_ok_()) return false;
  const uint32_t before=frames_;
  {
    InterruptLock lock;
    pio_sm_clear_fifos(pio_,pixel_sm_); pio_sm_clear_fifos(pio_,timing_sm_);
    pio_sm_restart(pio_,pixel_sm_); pio_sm_restart(pio_,timing_sm_);
    pio_sm_exec(pio_,pixel_sm_,pio_encode_jmp(pixel_offset_));
    pio_sm_put(pio_,pixel_sm_,(indexed_480_ ? width_ : width_ / 2) - 1);
    pio_sm_exec_wait_blocking(pio_,pixel_sm_,pio_encode_out(pio_y,32));
    if (indexed_480_) {
      // Discard both FIFOs and partial indices. X retains the palette base.
      pio_sm_clear_fifos(pio_, palette_sm_);
      pio_sm_restart(pio_, palette_sm_);
      pio_sm_exec(pio_, palette_sm_, pio_encode_jmp(palette_offset_));
    }
    pio_sm_exec(pio_,timing_sm_,pio_encode_jmp(timing_offset_));
    timing_row_=0; timing_phase_=0; display_row_=0;
    pio_interrupt_clear(pio_,0); pio_interrupt_clear(pio_,1); pio_interrupt_clear(pio_,4);
    drive_timing_();
    pio_set_irq0_source_enabled(pio_,pis_interrupt0,true);
    pio_set_irq0_source_enabled(pio_,pis_interrupt1,true);
    pio_set_irq1_source_enabled(pio_,static_cast<pio_interrupt_source_t>(pis_sm0_tx_fifo_not_full+timing_sm_),true);
    prime_dma_();
    flash_paused_=false;
    pio_enable_sm_mask_in_sync(pio_, sm_mask_());
  }
  delay(indexed_480_ ? 65 : 40);
  const uint32_t mask=(1u<<(24+pixel_sm_)) | (1u<<(24+timing_sm_));
  ESP_LOGI(TAG,"FLASH_RESUME_PRIMING latches=0x%08x frames_advanced=%u",static_cast<unsigned>(pio_->fdebug & mask),frames_-before);
  pio_->fdebug=mask;
  if (frames_ == before || !guards_ok_()) { stop_(); mark_failed(); return false; }
  pwm_set_gpio_level(BACKLIGHT,3100);
  // Restart the telemetry rate window so an intentional blank is not a low-FPS fault.
  last_frames_=frames_; last_report_ms_=millis();
  ESP_LOGI(TAG,"FLASH_DISPLAY_RESUMED frames=%u guards=OK",frames_);
  return true;
}
void PrestoDisplay::stop_() {
  pwm_set_gpio_level(BACKLIGHT, 0);
  if (timing_sm_ >= 0) pio_set_irq1_source_enabled(pio_, static_cast<pio_interrupt_source_t>(pis_sm0_tx_fifo_not_full + timing_sm_), false);
  if (handlers_installed_) {
    pio_set_irq0_source_enabled(pio_, pis_interrupt0, false);
    pio_set_irq0_source_enabled(pio_, pis_interrupt1, false);
    irq_remove_handler(PIO1_IRQ_0, line_irq);
    irq_remove_handler(PIO1_IRQ_1, timing_irq);
    handlers_installed_ = false;
  }
  if (pixel_sm_ >= 0) pio_sm_set_enabled(pio_, pixel_sm_, false);
  if (timing_sm_ >= 0) pio_sm_set_enabled(pio_, timing_sm_, false);
  if (palette_sm_ >= 0) pio_sm_set_enabled(pio_, palette_sm_, false);
  disable_dma_();
  if (pixel_dma_ >= 0) { dma_channel_unclaim(pixel_dma_); pixel_dma_ = -1; }
  if (reload_dma_ >= 0) { dma_channel_unclaim(reload_dma_); reload_dma_ = -1; }
  if (color_dma_ >= 0) { dma_channel_unclaim(color_dma_); color_dma_ = -1; }
  if (palette_sm_ >= 0) { pio_sm_clear_fifos(pio_, palette_sm_); pio_sm_unclaim(pio_, palette_sm_); palette_sm_ = -1; }
  if (palette_offset_ >= 0) { pio_remove_program(pio_, &st7701_palette_program, palette_offset_); palette_offset_ = -1; }
  if (pixel_sm_ >= 0) { pio_sm_clear_fifos(pio_, pixel_sm_); pio_sm_unclaim(pio_, pixel_sm_); pixel_sm_ = -1; }
  if (timing_sm_ >= 0) { pio_sm_clear_fifos(pio_, timing_sm_); pio_sm_unclaim(pio_, timing_sm_); timing_sm_ = -1; }
  if (pixel_offset_ >= 0) {
    pio_remove_program(pio_, indexed_480_ ? &st7701_indexed_program : &st7701_parallel_program, pixel_offset_);
    pixel_offset_ = -1;
  }
  if (timing_offset_ >= 0) { pio_remove_program(pio_, &st7701_timing_program, timing_offset_); timing_offset_ = -1; }
  // Failed setup may not have claimed these global PIO IRQ flags at all.
  if (instance_ == this) {
    pio_interrupt_clear(pio_, 0);
    pio_interrupt_clear(pio_, 1);
    pio_interrupt_clear(pio_, 4);
    instance_ = nullptr;
  }
  running_ = false;
  flash_paused_ = false;
}
void PrestoDisplay::on_shutdown() { stop_(); }
}  // namespace esphome::presto_display
