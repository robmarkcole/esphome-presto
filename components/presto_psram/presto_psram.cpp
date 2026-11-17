#include "presto_psram.h"
#include "esphome/core/log.h"
#include <Arduino.h>
#include <cstring>

namespace esphome::presto_psram {
static constexpr uint32_t BYTES = 2 * 1024 * 1024;
static uint32_t pattern(uint32_t i, uint32_t pass) {
  return (i * 2654435761u) ^ (pass & 1 ? 0xaaaaaaaa : 0x55555555);
}
void PrestoPSRAM::setup() {
  size_ = rp2040.getPSRAMSize();
  if (size_ != 8388608) { ESP_LOGE("presto_psram", "PSRAM size=%u expected=8388608",size_); mark_failed(); return; }
  data_ = static_cast<uint32_t *>(pmalloc(BYTES + 64));
  const uintptr_t address = reinterpret_cast<uintptr_t>(data_);
  if (!data_ || address < 0x11000000u || address + BYTES > 0x11800000u) {
    ESP_LOGE("presto_psram", "PSRAM allocation/range failure"); mark_failed(); return;
  }
  // Keep payload in complete cache lines separate from allocator metadata.
  // Both reads AND writes use the uncached alias: RP2350 has a write-back cache.
  data_ = reinterpret_cast<uint32_t *>(((address + 63u) & ~31u) + 0x04000000u);
  ESP_LOGI("presto_psram", "PSRAM_BEGIN size=%u allocation=%p bytes=%u CPU_MHz=%u",size_,data_,BYTES,F_CPU/1000000);
}
void PrestoPSRAM::loop() {
  if (is_failed() || !panel_->is_scanning() || millis() - last_ms_ < 2) return;
  last_ms_ = millis();
  const uint32_t start = micros(), count = 256; // 1 KiB per scheduler visit; interrupts stay enabled.
  // Bypass the XIP cache when checking: a cached read must not mask a bad external write.
  auto *uncached = reinterpret_cast<volatile uint32_t *>(reinterpret_cast<uintptr_t>(data_));
  for (uint32_t j=0; j<count; ++j) {
    const uint32_t i=offset_+j;
    if (reading_) { if (uncached[i] != pattern(i,passes_)) ++errors_; }
    else data_[i]=pattern(i,passes_);
  }
  const uint32_t elapsed=micros()-start;
  if (elapsed>max_chunk_us_) max_chunk_us_=elapsed;
  offset_ += count;
  if (offset_ != BYTES/4) return;
  offset_=0;
  if (!reading_) { reading_=true; return; }
  reading_=false; ++passes_;
  uint32_t min_us=0xffffffff, max_us=0, sum=0;
  for (uint32_t row=0;row<480;++row) {
    const uint32_t t=micros();
    memcpy(line_,reinterpret_cast<const uint8_t *>(data_)+row*960,960);
    asm volatile("" : : "r"(line_) : "memory");
    const uint32_t us=micros()-t;
    if (us<min_us) min_us=us;
    if (us>max_us) max_us=us;
    sum+=us;
  }
  ESP_LOGI("presto_psram","PSRAM_PASS passes=%u errors=%u bytes=%u max_chunk_us=%u copy960_min_us=%u copy960_max_us=%u copy480rows_us=%u",passes_,errors_,BYTES,max_chunk_us_,min_us,max_us,sum);
  if(errors_) mark_failed();
}
}
