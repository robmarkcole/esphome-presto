// Panel initialization adapted from Pimoroni Presto; MIT, Copyright (c) 2024 Pimoroni Ltd.
#include "presto_display.h"
#include "hardware/spi.h"
#include "pico/time.h"
namespace esphome::presto_display {
  // Command1
  enum cmd {
    SWRESET = 0x01, // Software Reset
    SLPOUT = 0x11,  // Sleep Out
    PTLON = 0x12,   // Partial Display Mode On
    NORON = 0x13,   // Normal Display Mode On
    INVOFF = 0x20,  // Display Inversion Off
    INVON = 0x21,   // Display Inversion On
    ALLPOFF = 0x22, // All Pixels Off
    ALLPON = 0x23,  // All Pixels On
    GAMSET = 0x26,  // Gamma Set
    DISPOFF = 0x28, // Display Off
    DISPON = 0x29,  // Display On
    TEOFF = 0x34,   // Tearing Effect Line Off (kinda vsync)
    TEON = 0x35,    // Tearing Effect Line On (kinda vsync)
    MADCTL = 0x36,  // Display data access control
    IDMOFF = 0x38,  // Idle Mode Off
    IDMON = 0x39,   // Idle Mode On
    COLMOD = 0x3A,  // Interface Pixel Format
    GSL = 0x45,     // Get Scan Line
    CND2BKxSEL = 0xFF, // Select which command2 banks are enabled
  };

  // Command2_BK0
  enum bk0 {
    PVGAMCTRL = 0xB0,  // Positive Voltage Gamma Control
    NVGAMCTRL = 0xB1,  // Negative Voltage Gamma Control
    DGMEN = 0xB8,   // Digital Gamma Enable
    DGMLUTR = 0xB9, // Digital Gamma LUT for Red
    DGMLUTB = 0xBA, // Digital Gamma Lut for Blue
    LNESET = 0xC0,  // Display Line Setting
    PORCTRL = 0xC1, // Porch Control
    INVSET = 0xC2,  // Inversion Selection & Frame Rate Control
    RGBCTRL = 0xC3, // RGB Control
    PARCTRL = 0xC5, // Partial Mode Control
    SDIR = 0xC7,    // X-direction Control
    PDOSET = 0xC8,  // Pseudo-Dot Inversion Diving Settign
    COLCTRL = 0xCD, // Colour Control
    SRECTRL = 0xE0, // Sunlight Readable Enhancement
    NRCTRL = 0xE1,  // Noise Reduce Control
    SECTRL = 0xE2,  // Sharpness Control
    CCCTRL = 0xE3,  // Color Calibration Control
    SKCTRL = 0xE4,  // Skin Tone Preservation Control
  };

  // Command2_BK1
  enum bk1 {
    VHRS = 0xB0,    // Vop amplitude
    VCOMS = 0xB1,   // VCOM amplitude
    VGHSS = 0xB2,   // VGH voltage
    TESTCMD = 0xB3, // TEST command
    VGLS = 0xB5,    // VGL voltage
    VRHDV = 0xB6,   // VRH_DV voltage
    PWCTRL1 = 0xB7, // Power Control 1
    PWCTRL2 = 0xB8, // Power Control 2
    PCLKS1 = 0xBA,  // Power pumping clock selection 1
    PCLKS2 = 0xBC,  // Power pumping clock selection 2
    PDR1 = 0xC1,    // Source pre_drive timing set 1
    PDR2 = 0xC2,    // Source pre_drive timing set 2
  };

  // Command2_BK3
  enum bk3 {
    NVMEN = 0xC8,    // NVM enable
    NVMSET = 0xCA,   // NVM manual control
    PROMACT = 0xCC,  // NVM program active
  };

  // Disable all command banks
  const char CN2BKxDIS[] = {0x77, 0x01, 0x00, 0x00, 0x00};
  // Enable BK0
  const char CN2BK0SEL[] = {0x77, 0x01, 0x00, 0x00, 0x10};
  // Enable BK1
  const char CN2BK1SEL[] = {0x77, 0x01, 0x00, 0x00, 0x11};
  // Enable BK3
  const char CN2BK3SEL[] = {0x77, 0x01, 0x00, 0x00, 0x13};



void PrestoDisplay::panel_init_() {
    command_(cmd::SWRESET);

    sleep_ms(150);

    // Commmand 2 BK0 - kinda a page select
    command_(cmd::CND2BKxSEL, 5, CN2BK0SEL);

    { // Panel-specific settings remain at physical 480x480 resolution.
        command_(bk0::LNESET, 2, "\x3b\x00");   // (59 + 1) * 8 = 480 lines
      command_(bk0::PORCTRL, 2, "\x0d\x02");  // Display porch settings: 13 VBP, 2 VFP (these should not be changed)
      command_(bk0::INVSET, 2, "\x31\x01");
      command_(bk0::COLCTRL, 1, "\x08");      // LED polarity reversed
      command_(bk0::PVGAMCTRL, 16, "\x00\x11\x18\x0e\x11\x06\x07\x08\x07\x22\x04\x12\x0f\xaa\x31\x18");
      command_(bk0::NVGAMCTRL, 16, "\x00\x11\x19\x0e\x12\x07\x08\x08\x08\x22\x04\x11\x11\xa9\x32\x18");
      command_(bk0::RGBCTRL, 3, "\x80\x2e\x0e");  // HV mode, H and V back porch + sync
    }

    // Command 2 BK1 - Voltages and power and stuff
    command_(cmd::CND2BKxSEL, 5, CN2BK1SEL);
    command_(bk1::VHRS, 1, "\x60");    // 4.7375v
    command_(bk1::VCOMS, 1, "\x32");   // 0.725v
    command_(bk1::VGHSS, 1, "\x07");   // 15v
    command_(bk1::TESTCMD, 1, "\x80");
    command_(bk1::VGLS, 1, "\x49");    // -10.17v
    command_(bk1::PWCTRL1, 1, "\x85"); // Middle/Min/Min bias
    command_(bk1::PWCTRL2, 1, "\x21"); // 6.6 / -4.6
    command_(bk1::PDR1, 1, "\x78");    // 1.6uS
    command_(bk1::PDR2, 1, "\x78");    // 6.4uS

    // Panel-specific vendor gate timings (not part of the generic ST7701 register set).
    // This sequence is probably specific to TL040WVS03CT15-H1263A.
    // It is not documented in the ST7701s datasheet.
    // Display does not work when removing those
    command_(0xE0, 3, "\x00\x1b\x02");
    command_(0xE1, 11, "\x08\xa0\x00\x00\x07\xa0\x00\x00\x00\x44\x44");
    command_(0xE2, 12, "\x11\x11\x44\x44\xed\xa0\x00\x00\xec\xa0\x00\x00");
    command_(0xE3, 4, "\x00\x00\x11\x11");
    command_(0xE4, 2, "\x44\x44");
    command_(0xE5, 16, "\x0a\xe9\xd8\xa0\x0c\xeb\xd8\xa0\x0e\xed\xd8\xa0\x10\xef\xd8\xa0");
    command_(0xE6, 4, "\x00\x00\x11\x11");
    command_(0xE7, 2, "\x44\x44");
    command_(0xE8, 16, "\x09\xe8\xd8\xa0\x0b\xea\xd8\xa0\x0d\xec\xd8\xa0\x0f\xee\xd8\xa0");
    command_(0xEB, 7, "\x02\x00\xe4\xe4\x88\x00\x40");
    command_(0xEC, 2, "\x3c\x00");
    command_(0xED, 16, "\xab\x89\x76\x54\x02\xff\xff\xff\xff\xff\xff\x20\x45\x67\x98\xba");
    command_(0x36, 1, "\x00");

    // Command 2 BK3
    command_(cmd::CND2BKxSEL, 5, CN2BK3SEL);
    command_(0xE5, 1, "\xe4");


    // Disable all Command 2 banks
    command_(cmd::CND2BKxSEL, 5, CN2BKxDIS);
    command_(cmd::COLMOD, 1, "\x66");    // 18 bits per pixel...

    command_(cmd::MADCTL, 1, "\x00");
    command_(cmd::CND2BKxSEL, 5, CN2BK0SEL);
    command_(bk0::SDIR, 1, "\x00");
    command_(cmd::CND2BKxSEL, 5, CN2BKxDIS);

    command_(cmd::INVON);
    sleep_ms(1);
    command_(cmd::SLPOUT);
    sleep_ms(120);
    command_(cmd::DISPON);
    sleep_ms(50);

}

void PrestoDisplay::command_(uint8_t command, size_t length, const char *data) {
  uint16_t words[20];
  if (length > 20) return;
  uint16_t cmd = command;
  gpio_put(28, false);
  spi_write16_blocking(spi1, &cmd, 1);
  for (size_t i = 0; i < length; ++i) words[i] = 0x100 | static_cast<uint8_t>(data[i]);
  if (length) spi_write16_blocking(spi1, words, length);
  gpio_put(28, true);
}
}  // namespace esphome::presto_display
