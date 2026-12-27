// Small diagnostic glyphs and test artwork; no downloaded font assets.
#include "presto_display.h"
#include <cstdio>
#include <cmath>
#include <cctype>
#include <cstring>

namespace esphome::presto_display {
struct Glyph { char c; uint8_t rows[7]; };
static const Glyph GLYPHS[] = {
  {':',{0,12,12,0,12,12,0}}, {'%',{25,26,2,4,8,11,19}},
  {'.',{0,0,0,0,0,12,12}}, {'-',{0,0,0,31,0,0,0}},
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
void PrestoDisplay::opaque_text_(int x, int y, const char *text, Color color, int scale, int cells) {
  const Color black(0,0,0);
  for (int i = 0; i < cells; ++i, x += 6 * scale) {
    const char c = *text ? *text++ : ' ';
    const uint8_t *rows = nullptr;
    for (const auto &glyph : GLYPHS) if (glyph.c == c) { rows = glyph.rows; break; }
    // Foreground/background are painted together; no clear-then-redraw blank frame.
    for (int row = 0; row < 8; ++row)
      for (int col = 0; col < 6; ++col) {
        const bool lit = rows != nullptr && row < 7 && col < 5 && (rows[row] & (1u << (4-col)));
        filled_rectangle(x + col*scale, y + row*scale, scale, scale, lit ? color : black);
      }
  }
}
void PrestoDisplay::draw_home_assistant_state(const std::string &state, float elevation, bool connected, uint32_t age_ms) {
  const Color white(255,255,255), black(0,0,0), yellow(255,255,0);
  const bool valid = state == "above_horizon" || state == "below_horizon";
  const bool fresh = connected && valid && std::isfinite(elevation) && age_ms <= 1500000;
  const int status = !connected ? 0 : fresh ? 2 : 1;
  char state_text[20] = {}, elevation_text[24] = {};
  if (valid) {
    size_t i = 0;
    for (char c : state) {
      if (i == sizeof(state_text)-1) break;
      state_text[i++] = c == '_' ? ' ' : static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    }
  }
  if (std::isfinite(elevation)) snprintf(elevation_text,sizeof(elevation_text),"ELEVATION %.1f DEG",elevation);
  if (status == overlay_status_ && strcmp(state_text,overlay_state_) == 0 &&
      strcmp(elevation_text,overlay_elevation_) == 0) return;
  if (overlay_status_ < 0) filled_rectangle(1,71,238,41,black);
  const Color text_color = fresh ? white : yellow;
  opaque_text_(12,73,status == 0 ? "HA OFFLINE" : status == 2 ? "HA SUN STATE" : "WAITING FOR HA",text_color,1,20);
  opaque_text_(12,85,state_text,text_color,2,18);
  opaque_text_(12,103,elevation_text,text_color,1,20);
  memcpy(overlay_state_,state_text,sizeof(state_text));
  memcpy(overlay_elevation_,elevation_text,sizeof(elevation_text));
  overlay_status_ = status;
  ++overlay_paints_;
}
// Diagnostic scene: five fixed targets, cached event text and independent animation.
void PrestoDisplay::draw_touch_test(int x, int y, bool pressed, uint32_t downs, uint32_t moves, uint32_t ups) {
  const Color white(255,255,255), black(0,0,0), green(0,255,0), magenta(255,0,255);
  if (old_x_ < 0) {
    fill(black);
    text_(45,39,"TOUCH CORNERS AND CENTRE",white);
    text_(45,53,"240X240 LOGICAL PIXELS",white);
    rectangle(3,154,234,47,white);
  } else {
    filled_rectangle(old_x_,old_y_,12,12,black);
  }
  const int targets[][2] = {{16,16},{223,16},{120,120},{16,223},{223,223}};
  for (const auto &target : targets) {
    const bool hit = pressed && abs(x-target[0]) <= 20 && abs(y-target[1]) <= 20;
    rectangle(target[0]-8,target[1]-8,17,17,hit ? magenta : green);
    line(target[0]-4,target[1],target[0]+4,target[1],white);
    line(target[0],target[1]-4,target[0],target[1]+4,white);
  }
  char value[40];
  snprintf(value,sizeof(value),"%s X%03d Y%03d",pressed ? "DOWN" : "UP  ",x,y);
  if (strcmp(value,touch_text_) != 0) {
    opaque_text_(6,135,value,white,1,36);
    snprintf(touch_text_,sizeof(touch_text_),"%s",value);
  }
  snprintf(value,sizeof(value),"D%u M%u U%u",static_cast<unsigned>(downs),static_cast<unsigned>(moves),static_cast<unsigned>(ups));
  if (strcmp(value,touch_counts_) != 0) {
    opaque_text_(6,204,value,white,1,36);
    snprintf(touch_counts_,sizeof(touch_counts_),"%s",value);
  }
  snprintf(value,sizeof(value),"FRAME %06u",static_cast<unsigned>(renders_));
  opaque_text_(6,145,value,white,1,24);
  const unsigned tx = renders_*3 % 438;
  old_x_ = 4 + (tx <= 219 ? tx : 438-tx);
  old_y_ = 170;
  filled_rectangle(old_x_,old_y_,12,12,magenta);
}
void PrestoDisplay::draw_control_screen(int state, int status, bool pressed, bool ready) {
  const int key=(state+1) | (status<<2) | (pressed<<5) | (ready<<6);
  if (key == control_key_) return;
  const Color black(0,0,0), white(255,255,255), green(0,220,100), grey(90,90,90);
  if (control_key_ < 0) {
    fill(black);
    text_(36,12,"PRESTO UI TEST",white,2);
    text_(72,38,"HOME ASSISTANT",grey);
    text_(66,226,"VIRTUAL TEST ONLY",grey);
  }
  const char *state_text=state < 0 ? "UNKNOWN" : state ? "ON" : "OFF";
  if (control_key_ < 0 || (control_key_ & 3) != (key & 3)) {
    filled_rectangle(12,52,216,36,black);
    text_(120-static_cast<int>(strlen(state_text))*9,56,state_text,state == 1 ? green : white,3);
  }
  const Color button=ready ? (pressed ? Color(40,130,220) : Color(10,60,120)) : Color(35,35,35);
  filled_rectangle(24,108,192,68,button);
  rectangle(24,108,192,68,ready ? white : grey);
  const char *label=status == 3 ? "WAITING" : !ready ? "UNAVAILABLE" : state == 1 ? "TURN OFF" : "TURN ON";
  text_(120-static_cast<int>(strlen(label))*6,134,label,white,2);
  const char *statuses[]={"HA DISCONNECTED","TOUCH ERROR","WAITING FOR STATE","WAITING FOR HA","NO RESPONSE","CONNECTED","RELEASE TOUCH"};
  opaque_text_(12,194,statuses[status],status == 5 ? green : white,1,36);
  control_key_=key;
}
// Single physical pixel stripes prove native addressing rather than 2x scaling.
void PrestoDisplay::draw_resolution_test() {
  if (!psram_480_) return;
  for(int x=0;x<480;++x) {
    const Color c=x&1 ? Color(255,255,255) : Color(0,0,0);
    vertical_line(x,412,16,c);
  }
  const int x=renders_ % 480;
  horizontal_line(0,436,480,Color(0,0,0));
  draw_pixel_at(x,436,Color(255,0,255));
}
void PrestoDisplay::draw_voice_screen(int state, bool details, bool pressed, bool ready,
    bool ha_connected, bool wifi_connected, uint32_t uptime, uint32_t heap, uint32_t transitions) {
  const Color black(0,0,0), white(255,255,255), grey(110,110,110);
  const char *labels[]={"OFFLINE","WAITING","READY","LISTENING","THINKING","SPEAKING","UNKNOWN","UNAVAILABLE","MAINTENANCE","DEVICE ERROR"};
  const Color colors[]={Color(255,120,60),grey,Color(0,220,100),Color(50,160,255),Color(255,190,40),Color(0,220,100),grey,Color(255,120,60),grey,Color(255,60,60)};
  if(state<0 || state>9) state=6;
  const Color color=colors[state];
  if(voice_page_ != int(details)) {
    fill(black);
    text_(details ? 78:42,10,details ? "DETAILS":"ASSIST STATUS",white,2);
    text_(84,37,"OFFICE VOICE",grey);
    voice_page_=details; voice_state_=-1; voice_button_=-1; voice_second_=UINT32_MAX; voice_phase_=-1;
  }
  if(!details && voice_state_!=state) {
    // Paint background and foreground together, avoiding a periodic clear/redraw flash.
    char centered[13];
    memset(centered,' ',12); centered[12]=0;
    memcpy(centered+(12-strlen(labels[state]))/2,labels[state],strlen(labels[state]));
    opaque_text_(12,92,centered,color,3,12);
    opaque_text_(12,139,state==0 ? "HOME ASSISTANT OFFLINE":state==1 ? "WAITING FOR FRESH STATE":state==7 ? "SATELLITE UNAVAILABLE":"LIVE SATELLITE STATE",grey,1,36);
    voice_state_=state;
  }
  if(details && (voice_second_!=uptime || voice_state_!=state)) {
    char line[40];
    snprintf(line,sizeof(line),"STATE %s",labels[state]); opaque_text_(12,62,line,color,1,36);
    snprintf(line,sizeof(line),"HA %s   WIFI %s",ha_connected ? "ONLINE":"OFFLINE",wifi_connected ? "UP":"DOWN"); opaque_text_(12,82,line,white,1,36);
    snprintf(line,sizeof(line),"UPTIME %u SEC",uptime); opaque_text_(12,102,line,white,1,36);
    snprintf(line,sizeof(line),"FREE HEAP %u",heap); opaque_text_(12,122,line,white,1,36);
    snprintf(line,sizeof(line),"STATE CHANGES %u",transitions); opaque_text_(12,142,line,white,1,36);
    opaque_text_(12,162,"240X240 SRAM RGB565",grey,1,36);
    voice_second_=uptime; voice_state_=state;
  }
  const int phase=state>=3 && state<=5 ? (millis()/250)%4 : -1;
  if(!details && phase!=voice_phase_) {
    for(int dot=0;dot<4;++dot) filled_rectangle(89+dot*16,164,10,10,phase==dot ? color:Color(35,35,35));
    voice_phase_=phase;
  }
  const int button=int(pressed) | (int(ready)<<1);
  if(button!=voice_button_) {
    filled_rectangle(24,190,192,40,pressed ? Color(35,95,150):Color(15,40,65));
    rectangle(24,190,192,40,ready ? white:grey);
    text_(details ? 96:78,203,details ? "BACK":"DETAILS",white,2);
    voice_button_=button;
  }
}
}  // namespace esphome::presto_display
