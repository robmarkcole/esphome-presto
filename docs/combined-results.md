# Combined display, Wi-Fi and Home Assistant results

Tested on 2026-11-17 on the plugged-in Pimoroni Presto (RP2350B QFN80,
silicon A4, 16 MiB flash; PCB revision not read). The combined image uses the
existing `presto-baseline` identity and encrypted native API pairing.

## Tested image and resource ownership

Configuration: `presto-combined.yaml`. ESPHome 2026.10.2, Arduino-Pico 6.1.1,
Pico SDK 2.3.0, GCC 16.1.0; the platform pin remains the baseline's
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`.

The final build used 82,400 bytes static RAM and 459,556 bytes flash. The
240×240 RGB565 framebuffer occupies 115,200 dynamically allocated SRAM bytes,
plus 32 guard bytes; telemetry placed it at `0x200146e0`. Scanout doubles pixels
and rows onto the 480×480 panel. No PSRAM or core-1 worker is used.

Observed allocations: display PIO1 SM0/1 and DMA0/1; CYW43 PIO2 SM0, with total
DMA claim mask `0xf` (the remaining two channels belong to the radio). PIO0
was unclaimed. See the [resource map](combined-resource-map.md).

The final UF2 SHA-256 is
`adc8e860bed71c606dc8ffb04dfee26f0e5f226a0fea6797ed87c87bcf0104c5`.
It was compiled with `scripts/esphome.sh compile presto-combined.yaml`, flashed
and verified with `picotool load -v -x`. The credential-bearing UF2 and full
USB logs are private. [Build metadata](evidence/combined-build.json) records
the tested versions and sizes. An isolated-display regression build also
passed: `PRESTO_SKIP_WIFI_INIT` remained present only in that configuration,
and its build did not change the tested combined UF2 digest.

## Preflight and visual correction

Home Assistant's real `sun.sun` state and elevation were imported over the native
API. The connected client identified itself as Home Assistant 2026.11.1. The HA
state page independently showed `above_horizon` and elevation 19.49° at the
initial check; the device values agreed. No synthetic source values or production
controls were used.

The first combined preflight revealed periodic text-pane flicker, reported by
the user. Before the timed hour, the overlay was changed to cache formatted
values/status and paint glyph foreground/background together. The user then
confirmed: “Yes, flicker resolved.” The colour bars, moving square and frame
counter remained present. No firmware changes occurred during the timed soak.

A controlled five-second device Wi-Fi disable/re-enable recovered the encrypted
API and a fresh HA import in **20.393 seconds**, with continuous device uptime
and display frames. This includes the intentional off interval and reconnection
wait, and excludes the subsequent stabilization observation. It did not restart
the router. See [preflight evidence](evidence/combined-wifi-preflight.json).

## Real one-hour soak

The monotonic observation lasted **3600.015 seconds**, starting at
**11:28:23 UTC** on 2026-11-17 and completing at approximately **12:28:23 UTC**.
The JSON wall-clock completion stamp is 12:28:22.990; the small wall-clock/monotonic
clock discrepancy does not shorten the measured hour. The host was kept awake
with `caffeinate -i`. This was a continuous physical-device run.

| Measurement | Result |
| --- | --- |
| Encrypted API device-info probes | 360 |
| Largest probe spacing | 11.336 s |
| RPC median / p95 / maximum | 10.630 / 28.706 / 1330.026 ms |
| API-observed free heap range | 321,320–322,000 bytes |
| First / last free heap | 322,000 / 321,320 bytes |
| Maximum published loop time | 25 ms |
| Cumulative maximum render wall time | 26,999 µs, including startup painting |
| Fresh HA elevation imports | 15; counter advanced from 2 to 17 |
| Actual text-pane repaints | 6; counter advanced from 6 to 12 |
| Unexpected API disconnects / reboots | 0 / 0 |
| Guard failures / pixel stalls / timing stalls | 0 / 0 / 0 |

The Home Assistant client stayed connected. Imported Sun elevation changed
naturally through the hour, ending at approximately 19.06°. The Sun state stayed
`above_horizon`. The import counter establishes fresh server imports; the
observer's elevation event list also contains a cached snapshot on reconnect.
Heap decreased by 680 bytes over this run; this is a measured range, not a claim
of indefinite leak freedom.

At elapsed 1805.061 seconds the observer deliberately disconnected and connected
again in **0.399 seconds**, with continuous device uptime. Home Assistant's own
connection remained active. RPC times include host scheduling and network
latency and are not MCU execution-time bounds.

Machine-readable [summary](evidence/combined-hour-summary.json) and
[API samples](evidence/combined-hour-api-samples.csv) preserve the full-hour
measurements. The repeatable observer is `scripts/soak_combined.py`.

## Serial cross-check and cold-boot recovery

The sanitized [USB log](evidence/combined-serial.log) and
[analysis](evidence/combined-serial-summary.json) cover 4271.286 seconds of the
initial boot, including the preflight, timed hour and subsequent observation.
They show 56.831 Hz scanout and 9.998 Hz rendering, with guards intact and zero
observed pixel/timing stalls. This longer serial span is separate from the
precisely timed 3600.015-second API soak.

The user confirmed the post-hour screen was stable and that everything returned
correctly after **both USB cold boots**, without flicker or corruption. This
confirms the requested physical screen/recovery checks for the combined image.
The exact report is preserved in [visual/cold-boot evidence](evidence/combined-cold-boot-visual.json).

These two cold boots are user-observed results. The USB capture ended before
them, so the serial analysis still correctly contains one initial boot segment;
it is not telemetry evidence of the two subsequent boots. A separate encrypted
API observation after the user's report checks current HA imports, display
progress, guards and stall counters without changing the firmware.

That [post-cold-boot API check](evidence/combined-post-cold-boot-api.json) passed
for **60.018 seconds**, from 13:24:33 to 13:25:33 UTC on 2026-11-17. Seven API
probes succeeded (median 10.579 ms, maximum 16.233 ms); HA remained connected,
source age was within the freshness threshold, and display/uptime counters
advanced with zero guard failures, pixel/timing stalls or unexpected resets/
disconnects. Replacing the observer connection took 0.355 seconds. No new HA
elevation import arrived within this short window, which is shorter than the
normal four-minute daytime cadence; the full-hour run established repeated
fresh imports. This check verifies current operation after recovery, not the
time taken by either cold boot.

## Limits

This is one board, one source and one hour at this workload. Physical observations
are user reports at checkpoints, not continuous camera inspection. A single
framebuffer can still tear. Sampled diagnostics and sticky stall observations
cannot prove the absence of every possible visual or timing fault.

The controlled interruption tested device-side Wi-Fi cycling and an observer
API reconnect, not an access-point restart or HA process restart. Touch, LVGL,
PSRAM, OTA and arbitrary flash writes during scanout remain untested. Periodic
preference writes are disabled. Longer runs and other workloads require their
own evidence.
