# PSRAM investigation and the path to 480×480

This milestone qualifies PSRAM while retaining the accepted **240×240 SRAM
scanout**. Native 480×480 direct PSRAM DMA was tested and **failed**; it must not
replace the working image. See [hardware results](psram-results.md).

## Reproduce

The ESPHome 2026.10.2 / Arduino-Pico 6.1.1 / Pico SDK 2.3.0 / GCC 16.1.0
pins and platform commit remain unchanged. No ordinary allocations are redirected
to PSRAM. The board definition still disables it unless `presto_psram` is present.

```sh
scripts/esphome.sh compile presto-psram.yaml
# Install through the existing encrypted OTA or verified USB workflow.
python scripts/observe_psram.py presto-baseline.local --seconds 180 --output /private/path/psram-api.json
```

`presto-psram.yaml` extends the maintenance/UI image. It enables GP47 PSRAM CS
using Arduino-Pico's runtime initialization, reserves an 8 MiB linker window,
checks detection, and allocates a separate 2 MiB diagnostic block. The test writes
address-dependent 32-bit patterns, verifies every word, and alternates the pattern
on successive passes. Work is split into 1 KiB visits with interrupts enabled.
After each pass it times 480 successive 960-byte copies to a SRAM line buffer.
It runs only while the panel is scanning, so it also stops during guarded flash
maintenance. It keeps its allocation for the lifetime of the application.

Only **2 MiB of the detected 8 MiB** is covered by this test. Neither detection nor
these patterns establish exhaustive memory qualification or a production guarantee.

## Findings that affect safety

1. **Allocation ordering:** pinned `cores/rp2040/malloc-lock.cpp` wraps `pmalloc()`
   in `noInterrupts()/interrupts()`. The first allocation initializes TLSF metadata
   in external memory. Allocating after display startup caused one timing stall.
   The diagnostic now has priority HARDWARE+1, before the panel's HARDWARE setup;
   all external allocations happen before scanout begins. Do not add runtime PSRAM
   allocation/free/realloc while scanning without a separately tested pause.
2. **Cache coherency:** RP2350 has a write-back XIP cache. The initial test wrote
   through cached addresses and checked through uncached addresses; 12 words did
   not yet match external memory. This was a coherency failure, not evidence of
   defective PSRAM. Payloads now use the **uncached 0x15000000 alias for both reads
   and writes**. Extra allocation padding keeps payload and guards away from cached
   allocator metadata. The experimental DMA also reads the uncached alias.
3. **Shared QMI interface:** PSRAM and flash share access resources. Direct PSRAM
   DMA starved the pixel FIFO even with a 6.25 MHz pixel clock. Intact buffer
   guards and an advancing frame counter alone do not establish a good image.
   Zero pixel/timing stall counters and a physical visual check remain required.
4. **Flash writes:** the existing guard disables both display DMA channels and PIO
   sources before preferences/OTA writes. No core 1 is enabled. The diagnostic does
   no work while scanning is paused. SDK 2.3.0 `hardware_flash/flash.c` cleans the
   XIP cache in `flash_save_hardware_state()` and saves/restores QMI CS1 settings;
   cached allocator metadata is therefore covered before erase/program. Existing
   restrictions on unguarded writers, disabled safe mode and USB recovery remain.

## Failed full-resolution reproducer

`presto-480.yaml` is retained solely to reproduce the failure, not as an accepted
configuration. It allocates a guarded 460,800-byte RGB565 PSRAM framebuffer,
uses 480 native rows and 240 DMA words per line, and runs the existing pixel PIO
at twice the timing SM rate. At CPU 150 MHz, timing divider 12 and pixel divider
6 give PCLK 6.25 MHz and nominal 23.68 Hz refresh. The original 240 mode remains
15 MHz / 56.83 Hz. No voltage, CPU overclock, QMI timing or bus priority changes
are made. The panel's permissible minimum pixel clock was not independently
qualified; this trial is not a supported low-refresh panel mode.

The UI retains its physical size by drawing its 240-coordinate layout at 2×;
touch diagnostics use native coordinates, while button hit-testing divides them
by two. A one-native-pixel stripe band and moving dot exercise independent
480-column addressing. UI health rules disable HA commands after FIFO stalls.
Single buffering still permits tearing; no tear-free guarantee is made.

## Indexed SRAM follow-up

The [read-only dashboard](indexed-480.md) now defaults to indexed SRAM after
a [one-hour soak](indexed-480.md#one-hour-soak-test). The PSRAM findings
still apply to direct RGB565 DMA. The interactive examples retain their
existing configurations.

### Original proposal

Keep continuous scanout and all IRQ dependencies in SRAM. A promising next step
is a **480×480 8-bit indexed SRAM framebuffer** with a SRAM palette and a vendor-
style palette expansion DMA/PIO path. It needs 230,400 bytes plus a palette and
small control buffers, rather than RGB565's 460,800 bytes. The measured 240-mode
heap has roughly 313,000 bytes free: replacing its 115,200-byte framebuffer with an
indexed 230,400-byte one suggests about 193 KiB remains before the extra palette,
DMA and application costs. This is a budget estimate, not a successful build.
PSRAM can hold assets or backing data, copied in bounded work outside scanout.

The pinned vendor driver includes `st7701_palette.pio` and a 480-wide indexed
path. Porting it requires a separate audit of PIO instruction space, additional
DMA ownership, palette pointer encoding and byte/colour order alongside CYW43.
A SRAM line/bounce-buffer RGB565 alternative needs explicit buffer ownership and
proven worst-case refill deadlines. A 15 MHz panel line lasts only 35.33 µs;
the measured 960-byte copy maxima exceed that, so a simple ISR `memcpy` is not
an established safe solution. More buffering or a slower clock alone is not proof.

Before changing the interactive examples, verify that scanout DMA and IRQs
avoid PSRAM and that rendering, touch and live API traffic run with zero
FIFO stalls. Check single-pixel patterns, corner and centre mapping, flash
pause and resume, encrypted OTA, USB recovery and cold boots. Repeat the
combined soak with touch enabled and inspect the panel during the test.

## Primary sources

- [Arduino-Pico 6.1.1 PSRAM implementation](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/cores/rp2040/psram.cpp)
  and [allocation wrappers](https://github.com/earlephilhower/arduino-pico/blob/6.1.1/cores/rp2040/malloc-lock.cpp).
- [Pico SDK 2.3.0 cache API](https://github.com/raspberrypi/pico-sdk/blob/2.3.0/src/rp2_common/hardware_xip_cache/include/hardware/xip_cache.h)
  and [flash implementation](https://github.com/raspberrypi/pico-sdk/blob/2.3.0/src/rp2_common/hardware_flash/flash.c).
- [Pinned Pimoroni display driver and palette PIO](https://github.com/pimoroni/presto/tree/b96a8cbe3ff0b22213141e3d3810e8217a288b89/drivers/st7701).
- [Arduino-Pico PSRAM API documentation](https://arduino-pico.readthedocs.io/en/stable/psram.html)
  (moving documentation; local pinned source takes precedence).
