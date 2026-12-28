#include "../components/presto_display/indexed_color.h"
#include <cassert>

int main() {
  using namespace esphome::presto_display;
  static_assert(palette_word(palette_index(0, 0, 0)) == 0);
  static_assert(palette_word(palette_index(255, 0, 0)) == 0xf8000000u);
  static_assert(palette_word(palette_index(0, 255, 0)) == 0x07e00000u);
  static_assert(palette_word(palette_index(0, 0, 255)) == 0x001f0000u);
  static_assert(palette_word(palette_index(255, 255, 255)) == 0xffff0000u);
  for (unsigned p = 0; p <= 0xffff; ++p) {
    assert(palette_index_565(p) == palette_index((p >> 8) & 0xf8, (p >> 3) & 0xfc, (p << 3) & 0xf8));
  }
  for (unsigned i = 0; i < 256; ++i) {
    const uint32_t word = palette_word(i);
    assert((word & 0xffff) == 0);
    assert(palette_index(word >> 24, (word >> 19) & 0xfc, (word >> 13) & 0xf8) == i);
  }
}
