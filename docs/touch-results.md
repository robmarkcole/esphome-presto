# Touch milestone results

Tested on the plugged-in Pimoroni Presto on **2026-11-17**, with the 240×240 SRAM
display, Wi-Fi, encrypted native API and real Home Assistant Sun imports active.
The five-target coordinate/event check and ten-minute coexistence observation
passed. The earlier combined-image one-hour soak is separate historical evidence;
this touch-enabled image was observed for ten minutes, not a new hour.

## Image and bus

`presto-touch.yaml` retains the `presto-baseline` identity/key and pinned
ESPHome 2026.10.2, Arduino-Pico 6.1.1, Pico SDK 2.3.0 and GCC 16.1.0. The board is
the previously identified RP2350B QFN80, silicon A4, 16 MiB flash; PCB revision
was not read.

The final image uses **83,424 bytes static RAM**, **470,392 bytes flash**, and
the existing **115,200-byte SRAM framebuffer plus 32 guard bytes**. Its observed
framebuffer address is `0x20014e10`. UF2 SHA-256:
`d9fdab70a6df147ab45568fe46392b8092171cb08e14a8e9e2ce938014760d19`.
Build: `scripts/esphome.sh compile presto-touch.yaml`; USB flash and verification:
`picotool load -v -x`. Firmware is credential-bearing and remains private.
See [build evidence](evidence/touch-build.json).

The controller identified with **vendor ID 0x11** at address **0x48**. The stock
ESPHome `ft5x06` parser runs over the new dedicated software-I2C bus on GP30/31,
polled every 20 ms. IRQ GP32 and the reported reset GP42 are unused. The software
bus uses open-drain signalling, permits stretching, leaves interrupts enabled,
and has a transaction deadline/error backoff. See [touch guide](touch.md) for
implementation limits and repeatable test commands.

Display ownership remained PIO1 SM0/1 and DMA0/1; CYW43 occupied PIO2 SM0, with
total DMA claim mask `0xf`. PIO0 was unused. Touch adds GPIO work, without new
PIO/DMA claims, PSRAM, a second framebuffer or a core-1 worker.

## Rejected preflight

The initial hardware-I2C adapter at 100 kHz with a 5 ms timeout read vendor ID
0x11, but its startup bus-recovery log reported SDA low and the display later
latched **one timing FIFO stall**. The API observer failed the run before any
physical touch events were captured. The cause was not isolated; this is not
proof of an Arduino-Pico hardware-I2C clock-stretching fault. That image was
replaced before the successful physical test. The independent Zephyr report
motivated evaluating software I2C, but is not treated as proof of our failure's
cause. [Failed preflight evidence](evidence/touch-hardware-i2c-preflight-failed.json).

## Physical coordinate and event checks

Targets are inset corner crosshairs TL (16,16), TR (223,16), BL (16,223),
BR (223,223), and centre (120,120), in logical coordinates. The user performed
repeated taps/holds and drags and confirmed X increases rightwards, Y downwards,
nearby targets highlight, UP returns on release, and the HA pane/moving square
stay stable. No failed or stuck touches were reported.
[Attributed visual report](evidence/touch-visual-check.json).

All **49 DOWN**, **451 MOVE** and **49 UP** records are retained. The capture
contains repeated testing and extra taps/drags, rather than exactly the 21
contacts requested by the initial protocol. Event counts match the device's
counters; contacts have matching releases, with no nested DOWN or orphan MOVE/UP.
All raw/logical positions were within bounds, and all coordinates were within
one logical pixel of raw/2, without swap, mirroring or rotation.

| Target | Representative tap X/Y | Longest local hold | Active MOVE records within 25 pixels |
| --- | --- | --- | --- |
| TL | 8/24, 8/23, 11/22 | 1585 ms | 11 |
| TR | 227/16, 228/24, 227/25 | 1636 ms | 75 |
| Centre | 125/124, 120/124, 123/127 | 1074 ms | 10 |
| BL | 4/223, 8/226, 6/229 | 1619 ms | 24 |
| BR | 232/229, 236/230, 230/220 | 1649 ms | 35 |

Each target had at least three short taps within 20 logical pixels and a local
hold of at least one second without an intervening release. The requested
small wiggles did **not** produce MOVE records during these local holds. MOVE
coverage at all five locations comes from active drags through their regions;
stationary holds are not labelled as movement tests. A complete continuous
TL → TR → BR → BL → centre route contained **180 MOVE records** before its one
release. This provides movement coverage near each corner and centre alongside
the separate down/up and hold checks.

The targets/tolerances accommodate finger placement; this is not precision
calibration or validation of every point on the extreme glass edges. Touch
release coordinates are the last active position. Physical release latency was
not measured with an independent timing instrument.

[Full event analysis](evidence/touch-events.json) and
[sanitized USB capture](evidence/touch-serial.log) preserve the observations.
The analyser also rejected negative variants with missing releases/counter
mismatches, invalid scaling and coordinates outside the framebuffer.

## Simultaneous display/network observation

The frozen final firmware ran for **600.010 seconds**, from
**13:34:44.974 to 13:44:44.981 UTC**. Every recorded touch event falls inside the
API samples' device-uptime interval (23.362–623.362 seconds), so the touch activity
was observed alongside the display/network checks.

| Measurement | Result |
| --- | --- |
| Encrypted API probes | 61 |
| RPC median / p95 / maximum | 10.758 / 38.644 / 151.742 ms |
| API-observed free heap | 319,360–320,024 bytes |
| Maximum published loop time | 27 ms |
| Cumulative maximum render wall time | 23,474 µs, including startup |
| Maximum reported touch-bus transaction | 2204 µs |
| Touch bus/read errors | 0 / 0 |
| Fresh HA elevation imports advanced | 2 |
| Unexpected API disconnects / reboots | 0 / 0 |
| Guard failures / pixel stalls / timing stalls | 0 / 0 / 0 |

The observer deliberately reconnected at elapsed 300.652 seconds in **0.451
seconds**, with continuous uptime and Home Assistant still connected. Source
age remained within the configured freshness ceiling. These RPC timings include
host/network effects and are not internal execution-time bounds.

The separate USB analysis spans **675.985 seconds** of this boot, reporting
**56.831 Hz scanout** and **9.999 Hz rendering**, intact guards and zero stall
observations throughout. This larger serial span is not substituted for the
precisely timed API observation. [Display analysis](evidence/touch-display-summary.json),
[API summary](evidence/touch-api-summary.json), [API samples](evidence/touch-api-samples.csv).

An isolated-display regression build also passed; its radio-isolation flag
remained set, and the tested touch UF2 digest remained unchanged. Python syntax,
diff whitespace and evidence validation passed. No firmware changes occurred
during the successful physical/coexistence test.

## Limits and next steps

This establishes single-finger touch under this board/workload, not exhaustive
controller reliability. No independent electrical/latency measurement, fault
injection, dedicated touch-image cold-boot repetition, multi-touch or palm
rejection test was performed. Software-bus timeout/recovery paths are bounded
in code but have not been proved by hardware fault injection; upstream parser
read errors can synthesize a release, so bus errors fail the reliability check.

The diagnostic scene replaces colour bars with targets while preserving the HA
pane and animation. Touch does not control Home Assistant entities. Touch-driven
controls/LVGL, OTA, arbitrary runtime flash writes, PSRAM and other peripherals
remain separate work. The SRAM display remains single buffered and can tear.
