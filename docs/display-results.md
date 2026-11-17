# Display hardware results — 17 November 2026

**Result: isolated SRAM display bring-up passed.** A physical Presto displayed
correct colour bars, readable text and a moving magenta square. The user
reported correct orientation and no visible flicker, corruption or tearing,
including after a USB power cycle. These visual results are user observations
of the panel, not camera measurements or an automated colour-calibration test.

## Configuration and resources

| Item | Recorded value |
| --- | --- |
| Device | Same Presto as the baseline: RP2350B, QFN80, silicon revision A4; 16 MiB flash; PCB revision not read |
| Firmware configuration | `presto-display.yaml`, local `presto_display` external component |
| ESPHome / Arduino-Pico / Pico SDK | 2026.10.2 / 6.1.1 / 2.3.0 |
| ARM compiler / platform | GCC 16.1.0; platform commit `5d4561a05e3b212660ac6fdd3fbfb328d1988aa1` |
| Vendor driver source | Pimoroni Presto `b96a8cbe3ff0b22213141e3d3810e8217a288b89`, MIT |
| Logical / physical resolution | 240×240 / 480×480, pixels and lines doubled |
| Framebuffer | One 115,200-byte byte-swapped RGB565 buffer in main SRAM, plus 32 guard bytes |
| Observed framebuffer address | `0x200032f8`; the complete allocation is checked against main SRAM boundaries |
| Static RAM / flash, final build | 12,472 bytes / 74,228 bytes; static RAM excludes the dynamic framebuffer |
| Free heap after warm-up | 395,712 bytes; initial sampled value 395,920 bytes |
| PIO resources | PIO1: timing SM0 and pixel SM1; 5 timing +8 pixel instructions; internal flags 0/1/4 |
| DMA | Pixel channel 0, pointer-reload channel 1; no DMA CPU IRQ |
| CPU IRQ ownership | Shared PIO1 IRQ0/IRQ1 handlers, filtering the display's sources |
| Driver IRQ placement | All five driver ISR/scanout routines mapped into SRAM; see ELF symbol evidence |
| CPU / configured clocks | One application core at 150 MHz; divider 5, 30 MHz PIO and 15 MHz physical pixel clock |
| Networking / PSRAM / OTA | Disabled; board CYW43 initialization skipped in this image |
| Backlight | GPIO45 PWM at half of the vendor PWM range |

See the [resource map](display-resource-map.md), [build instructions](display.md),
[final build metadata](evidence/display-build.json) and
[SRAM IRQ symbol map](evidence/display-irq-ram-map.txt).

## Observed runs

| Run | Observed duration | Scanout | Rendering | FIFO stall windows / guards |
| --- | ---: | ---: | ---: | --- |
| Continuous soak, before power cycle | 335.310 s | 56.831 Hz | 9.997 Hz | 0 pixel, 0 timing; all OK |
| After user-performed USB cold boot | 115.109 s | 56.833 Hz | 9.999 Hz | 0 pixel, 0 timing; all OK |
| Final build reflash check | 115.113 s | 56.831 Hz | 9.999 Hz | 0 pixel, 0 timing; all OK |

The continuous soak advanced 19,056 scanout frames and
3,352 render updates. No unexpected uptime reset or
USB disconnect was recorded during that segment. The only disconnect between
the first two segments was the requested power cycle. Uptime/frame counts
restarted afterward, then progressed normally. The final reflash check also
recorded no disconnect or unexpected reset.

The soak and physical cold-boot checks used UF2 `e2678dc05bb47e67…`.
Final review then scoped error-path cleanup so it clears global PIO flags only
when this instance owns them. Drawing, panel initialization and scanout timing
were unchanged. The final installed UF2 `221fdc963fec3a9c…` received
the separate reflash check shown above. Full hashes are recorded in
[soak build metadata](evidence/display-soak-build.json) and
[final build metadata](evidence/display-build.json).

Maximum measured render wall time, including interrupt preemption and initial
screen drawing, was 13,790 µs in the soak build and 13,811 µs in the final build.
These are maxima from the observed runs, not a hard latency bound. Both runs
settled at the same free-heap value, with intact guards and no observed FIFO
stall windows.

Evidence:

- [Soak/cold-boot telemetry summary](evidence/display-soak-and-cold-boot.json)
  and [sanitized serial log](evidence/display-soak-serial.log).
- [Final reflash summary](evidence/display-release-check.json) and
  [sanitized serial log](evidence/display-release-serial.log).
- [Physical visual-check report](evidence/display-visual-check.json).

## Build, flash and software checks

- Built using `scripts/esphome.sh compile presto-display.yaml` with the pinned
  dependencies. USB writes passed `picotool load -v` verification and booted.
- Returning to BOOTSEL with a 1200-baud USB touch worked while scanout was active.
  The earlier networking-baseline UF2 and original verified MicroPython backup
  were preserved privately before flashing.
- Regenerated PIO headers matched the headers used in the tested build.
- The original baseline YAML still validates. A configuration attempting to add
  Wi-Fi to this isolated display component is rejected before compilation.
- The display image does not define `USE_WIFI` and contains none of the local
  Wi-Fi credentials or native API key. Credentials and baseline recovery
  firmware are excluded from Git.

## Limits and next milestone

A single framebuffer can tear while being modified. No tearing was reported
in the visual checks, but this is not a tear-free guarantee. The hardware stall
counters count sampled TXSTALL latch windows, not every possible visual defect;
they are cleared after the first 40 ms of dark startup.

The five-minute-plus soak and physical cold boot precede the final cleanup-only
guard. The final build received the shorter check above; no resource-exhaustion
or forced-failure cleanup test was performed. Shared-IRQ coexistence with another
PIO consumer was not exercised. The framebuffer guards detect overwritten
boundaries, not every possible invalid read.

Wi-Fi/native API, Home Assistant, touch, LEDs, microSD, PSRAM and OTA were not
run with the display. No flash-write-under-scanout safety or one-hour endurance
claim is made. Next: combine this backend with the known networking baseline,
measure resource/latency effects and run the planned one-hour combined soak.

The Presto is left running the final display-only test image. Its previous
Home Assistant baseline remains unavailable until networking firmware is
reinstalled or display/network coexistence is implemented.
