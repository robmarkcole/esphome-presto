# Presto SRAM display bring-up

`presto-display.yaml` is a display-only test image, separate from the working
Wi-Fi/native-API baseline. It uses one 240×240 RGB565 framebuffer in main SRAM
and doubles pixels/rows onto the physical 480×480 panel. No PSRAM, core 1,
networking, touch, LVGL, LEDs or OTA are enabled. While this image is installed,
the previous Home Assistant baseline device is unavailable.

The test screen shows eight labelled bars (white, yellow, cyan, green, magenta,
red, blue, black), `PRESTO 240X240`, `SRAM RGB565`, corner/orientation markers,
an increasing frame number and a bouncing magenta square. A small bitmap font
is compiled into flash; no font download or second framebuffer is needed.

## Build and flash

Use the same pinned macOS/Python 3.13 toolchain as [the baseline](baseline.md):
ESPHome 2026.10.2, Arduino-Pico 6.1.1, bundled Pico SDK 2.3.0, GCC 16.1.0 and
Raspberry Pi platform commit `5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`.

```sh
scripts/esphome.sh compile presto-display.yaml
# Enter BOOTSEL with BOOT+RESET, or the documented 1200-baud USB touch.
picotool load -v -x .esphome/build/presto-display/.pioenvs/presto-display/firmware.uf2
```

No `secrets.yaml` is read by this image. Generated PIO C++ headers are checked
in beside their `.pio` sources, so a fresh build does not need a custom CMake
step. After editing a PIO source, regenerate with `scripts/generate_pio.sh`
using the pinned framework's installed pioasm tool. `PIOASM` can override the
executable path; `PLATFORMIO_CORE_DIR` can override PlatformIO's directory.

The external component implements ESPHome's `DisplayBuffer` drawing lifecycle,
including normal `it` drawing operations, pages, clipping and software rotation.
The supplied diagnostic lambda calls `id(panel).draw_test_pattern()` and sets
`auto_clear_enabled: false` so the static bars/text stay in place between updates.
The framebuffer stores byte-swapped RGB565, matching the vendor PIO/DMA path.

For this milestone the component rejects a configuration containing `wifi:` and
sets `PRESTO_SKIP_WIFI_INIT`, which suppresses the board variant's radio startup.
The baseline configuration does not set that flag and keeps its existing radio
initialization. Combining display and networking requires the next milestone's
resource/latency and soak checks; removing that validation is not validation of
coexistence.

## Ownership and diagnostics

See the [resource map](display-resource-map.md). The port adapts the vendor's
panel register sequence and RGB565 PIO programs, preserves their MIT notice,
and replaces MicroPython/PicoGraphics dependencies with ESPHome drawing.
It claims two PIO1 state machines, two DMA channels and only the instruction
memory needed for its programs. Shared CPU IRQ handlers filter their own
sources. Cleanup removes only its resources. DMA abort disables both chained
channels first, as required by the pinned SDK's RP2350-E5 precaution.

Driver interrupt routines are explicitly placed in SRAM and checked in the ELF.
The framebuffer allocation is checked against main SRAM boundaries and surrounded
by guard words. The single application core handles display interrupts and
rendering; core 1 is not launched. Periodic preferences writes are disabled.
Flash-write/OTA safety remains untested and must not be inferred from this setup.

USB logging emits `SCAN` records every five seconds: uptime, scanout frames,
render count, scanout rate, buffer guards, pixel/timing FIFO stall observations,
free heap, maximum render wall time, framebuffer address and SM/DMA allocation.
Counters start from boot; FIFO stall latches are cleared after a 40 ms dark
startup period, before the backlight is enabled. The first FPS sample includes
those startup frames; calculate longer-run rates from frame/uptime differences.

A stall counter counts main-loop sampling windows in which the TXSTALL hardware
latch was observed. It is not an exact count of underruns, and zero latches do
not establish an absence of every possible visual artifact. Single-buffer
rendering can tear because drawing and scanout share memory; assess that on
the panel separately from FIFO stalls or framebuffer guard failures.

Validate a captured USB log with:

```sh
python3 scripts/analyse_display_log.py display-serial.log --min-soak-seconds 300
# For a log containing the soak and one deliberately requested cold boot:
python3 scripts/analyse_display_log.py display-serial.log --expected-boots 2
```

The analyser requires continuous frame/render progress, intact guards, SRAM
placement, zero observed stall windows and an appropriate scanout rate. It does
not replace the physical colour/text/orientation/motion check. Record actual
observations, test duration, resets and limitations in [display-results.md](display-results.md).

## Return to the networking baseline

Enter BOOTSEL and flash the previously tested baseline UF2, or rebuild it using
`scripts/esphome.sh compile presto-baseline.yaml` and the [baseline procedure](baseline.md).
The original verified MicroPython full-flash backup remains separate and private.
Neither that image nor the credential-bearing baseline UF2 belongs in Git.
