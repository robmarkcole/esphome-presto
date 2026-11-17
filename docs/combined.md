# Presto display, Wi-Fi and native API

`presto-combined.yaml` combines the networking baseline and the 240×240 SRAM
display backend. It retains the already-paired `presto-baseline` identity and
reads the same ignored `secrets.yaml`. The normal scene keeps the colour bars,
frame counter and moving square, with a live Home Assistant Sun state/elevation
in the text pane. Touch, PSRAM, LEDs, microSD and OTA remain disabled.

## Build and USB flash

Use the existing [pinned baseline toolchain](baseline.md). The combined image
uses ESPHome 2026.10.2, Arduino-Pico 6.1.1, Pico SDK 2.3.0 and GCC 16.1.0.

```sh
scripts/esphome.sh compile presto-combined.yaml
# Enter BOOTSEL with BOOT+RESET, or the tested 1200-baud USB touch.
picotool load -v -x .esphome/build/presto-baseline/.pioenvs/presto-baseline/firmware.uf2
```

The build directory uses the device name, so both `presto-baseline.yaml` and
`presto-combined.yaml` use `presto-baseline`. Preserve a known-good baseline UF2
before rebuilding if a direct rollback is wanted. The combined UF2 contains
Wi-Fi credentials and an API key; keep it private and out of Git.

When `wifi:` is present the component leaves the board's CYW43 initialization
enabled. Without `wifi:`, `presto-display.yaml` still builds an isolated image
with `PRESTO_SKIP_WIFI_INIT`. Neither mode uses PSRAM or starts core 1.
See the [combined resource map](combined-resource-map.md) for ownership and
shutdown behavior.

## Home Assistant source and screen behavior

The already-configured ESPHome integration forwards `sun.sun` and its `elevation`
attribute. No production devices are controlled and no fake Sun states are
injected. The imported values are also published as diagnostics so the API
observer can verify them. A missing initial import displays a waiting label;
an absent Home Assistant client displays an offline label.

Sun position updates are adaptive: the inspected Home Assistant 2026.11.1 source
uses four-minute daytime updates and up to twenty-minute nighttime updates.
The freshness ceiling is therefore 25 minutes. Home Assistant client connection
status is monitored independently, rather than waiting 25 minutes to notice a
disconnected client. State age measures time since the last received elevation
import, not the age of the Sun calculation on the server.

Source: [pinned Home Assistant Sun implementation](https://github.com/home-assistant/core/blob/2026.11.1/homeassistant/components/sun/entity.py).
Client identity matching is diagnostic, not a separate authentication boundary;
the existing encrypted native API key supplies authentication.

The overlay caches its formatted text/status and repaints only when those
contents change. Opaque glyph cells paint foreground and background together,
avoiding repeated blank-then-text phases. The animation continues independently
at 100 ms intervals. A single framebuffer can still tear; this is not a general
tear-free rendering guarantee. `Overlay Paints` records the actual text repaints.

## Repeat the checks

Capture USB logs privately while running the tests. They can contain Wi-Fi
identifiers and client addresses; publish only sanitized evidence.

```sh
# Device-side Wi-Fi off/on, then verify display/uptime continuity and a fresh HA import:
uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/soak_combined.py presto-baseline.local --preflight --output /private/path/preflight.json

# One real hour. On macOS, caffeinate prevents idle sleep for this command's lifetime:
caffeinate -i uv run --no-project --python 3.13 --with-requirements requirements.lock python scripts/soak_combined.py presto-baseline.local --seconds 3600 --output /private/path/hour.json
```

The preflight invokes the diagnostic `Reconnect WiFi` button, which disables
only the Presto's Wi-Fi for five seconds. It does not restart the access point
or alter router settings. The recorded recovery time includes the deliberate
off interval and wait until both native API and a fresh Home Assistant import
are ready; a subsequent stabilization observation is excluded from that timing.

The soak waits for valid diagnostics/imports before starting its monotonic
3600-second timer. It probes native API device information about every ten
seconds, records the states and RPC round-trip times, and checks source/client
availability, heap, guards, stall counters and liveness. It deliberately replaces
only the observer API connection halfway through, while Home Assistant stays
connected, and verifies continuous device uptime. Unexpected disconnects, resets,
stale publications, guard failures or FIFO stall observations fail the run.

RPC measurements include the host and network path; they are not internal MCU
latency bounds. Firmware maximum-render telemetry is cumulative since boot and
includes initial painting. The received-elevation event list can include a
cached initial snapshot after the observer reconnect; use the device's `Home
Assistant Import Count` for actual HA-import progression.

After the hour, confirm the physical screen and repeat USB cold boots. Record
actual times, source values, firmware hashes and failures as well as passes in
[combined-results.md](combined-results.md). A short run does not substitute for
the requested hour, and a passed run does not establish OTA or arbitrary
flash-write-under-scanout safety. Periodic preference sync remains disabled.
