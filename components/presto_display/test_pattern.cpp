// Small diagnostic glyphs and test artwork; no downloaded font assets.
#include "presto_display.h"
#include <cstdio>

namespace esphome::presto_display {
struct Glyph { char c; uint8_t rows[7]; };
static const Glyph GLYPHS[] = {
  {'0',{14,17,19,21,25,17,14}}, {'1',{4,12,4,4,4,4,14}},
  {'2',{14,17,1,2,4,8,31}}, {'3',{30,1,1,14,1,1,30}},
  {'4',{2,6,10,18,31,2,2}}, {'5',{31,16,16,30,1,1,30}},
  {'6',{14,16,16,30,17,17,14}}, {'7',{31,1,2,4,8,8,8}},
  {'8',{14,17,17,14,17,17,14}}, {'9',{14,17,17,15,1,1,14}},
  {'A',{14,17,17,31,17,17,17}}, {'B',{30,17,17,30,17,17,30}},
  {'C',{14,17,16,16,16,17,14}}, {'D',{30,17,17,17,17,17,30}},
  {'E',{31,16,16,30,16,16,31}}, {'F',{31,16,16,30,16,16,16}},
  {'G',{14,17,16,23,17,17,15}}, {'H',{17,17,17,31,17,17,17}},
  {'I',{14,4,4,4,4,4,14}}, {'J',{7,2,2,2,18,18,12}},
  {'K',{17,18,20,24,20,18,17}}, {'L',{16,16,16,16,16,16,31}},
  {'M',{17,27,21,21,17,17,17}}, {'N',{17,25,21,19,17,17,17}},
  {'O',{14,17,17,17,17,17,14}}, {'P',{30,17,17,30,16,16,16}},
  {'Q',{14,17,17,17,21,18,13}}, {'R',{30,17,17,30,20,18,17}},
  {'S',{15,16,16,14,1,1,30}}, {'T',{31,4,4,4,4,4,4}},
  {'U',{17,17,17,17,17,17,14}}, {'V',{17,17,17,17,17,10,4}},
  {'W',{17,17,17,21,21,27,17}}, {'X',{17,17,10,4,10,17,17}},
  {'Y',{17,17,10,4,4,4,4}}, {'Z',{31,1,2,4,8,16,31}},
};
void PrestoDisplay::text_(int x, int y, const char *text, Color color, int scale) {
  for (; *text; ++text, x += 6 * scale) {
    for (const auto &glyph : GLYPHS) {
      if (glyph.c != *text) continue;
      for (int row = 0; row < 7; ++row)
        for (int col = 0; col < 5; ++col)
          if (glyph.rows[row] & (1u << (4 - col)))
            filled_rectangle(x + col * scale, y + row * scale, scale, scale, color);
      break;
    }
  }
}
void PrestoDisplay::draw_test_pattern() {
  const Color white(255,255,255), black(0,0,0), magenta(255,0,255);
  if (old_x_ < 0) {
    fill(black);
    rectangle(0,0,240,240,white);
    text_(3,4,"TL",white); text_(225,4,"TR",white); text_(108,4,"TOP",white);
    text_(3,229,"BL",white); text_(225,229,"BR",white); text_(108,229,"BTM",white);
    const Color bars[] = {white, Color(255,255,0), Color(0,255,255), Color(0,255,0),
                          magenta, Color(255,0,0), Color(0,0,255), black};
    const char *labels[] = {"W","Y","C","G","M","R","B","K"};
    for (int i = 0; i < 8; ++i) {
      const int left = 1 + i * 238 / 8, right = 1 + (i + 1) * 238 / 8;
      filled_rectangle(left,22,right-left,40,bars[i]);
      text_(left+11,38,labels[i], i == 6 || i == 7 ? white : black);
    }
    text_(36,75,"PRESTO 240X240",white,2);
    text_(54,95,"SRAM RGB565",white,2);
    rectangle(3,130,234,88,white);
  } else {
    filled_rectangle(old_x_,old_y_,16,16,black);
  }
  filled_rectangle(6,113,228,9,black);
  char count[24];
  snprintf(count,sizeof(count),"FRAME %06u",static_cast<unsigned>(renders_));
  text_(6,113,count,white);
  const unsigned tx = (renders_ * 3) % 430, ty = (renders_ * 2) % 130;
  old_x_ = 4 + (tx <= 215 ? tx : 430-tx);
  old_y_ = 132 + (ty <= 65 ? ty : 130-ty);
  filled_rectangle(old_x_,old_y_,16,16,magenta);
}
}  // namespace esphome::presto_display
