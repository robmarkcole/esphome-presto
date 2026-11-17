# Presto Assist status POC

`presto-voice.yaml` is a read-only companion screen for one real Home Assistant
Assist satellite. It uses the accepted 240×240 RGB565 SRAM framebuffer, doubled
onto the physical 480×480 panel, with the existing touch, Wi-Fi and encrypted
native API. PSRAM, microphone, speaker and wake-word processing are not enabled
on the Presto. The satellite performs the voice interaction.

## Configuration

The entity discovered in this installation is
`assist_satellite.home_assistant_voice_09482b_assist_satellite`, belonging to
**Home Assistant Voice 09482b** in **Office**. Set the `voice_entity` substitution
to use another satellite. The example screen title is `OFFICE VOICE`.

```sh
scripts/esphome.sh compile presto-voice.yaml
```

The existing API identity and encryption key are retained. Keep `secrets.yaml`,
firmware images and device backups private. Install using the existing guarded
encrypted OTA or verified USB workflow. Toolchain pins are unchanged: ESPHome
2026.10.2, Arduino-Pico 6.1.1, Pico SDK 2.3.0, GCC 16.1.0 and platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`.

## Display and navigation

| Real source state | Main screen |
| --- | --- |
| `idle` | READY, green |
| `listening` | LISTENING, blue animation |
| `processing` | THINKING, amber animation |
| `responding` | SPEAKING, green animation |
| `unavailable` | UNAVAILABLE |
| `unknown` / an unrecognised state | UNKNOWN |
| Home Assistant disconnected | OFFLINE |
| HA connected, no fresh import yet | WAITING |

The DETAILS button occupies logical X24–215/Y190–229; BACK returns to status.
Navigation occurs on release only. A hold changes nothing until release; a drag
outside, a contact beginning outside, multiple contacts or a maintenance pause
cancel the gesture. Debounce is 300 ms. Navigation remains available offline
when display/touch hardware is healthy. Heap measurement is limited to once per second while details are visible.
The details page shows actual state,
HA/Wi-Fi connectivity, uptime, free heap, state-change count and framebuffer mode.
No tap sends a Home Assistant action. The earlier helper-toggle event and its
UI component are not instantiated by this configuration.

Idle is allowed to remain unchanged indefinitely. On HA disconnect the display
invalidates the cached source state; reconnect shows WAITING until a new import
arrives. It does not reconstruct a guessed voice phase from elapsed time. Fast
phases can be superseded before the next draw; the evidence distinguishes
imports from rendered states.

Static artwork is cached. Status text is painted foreground/background together;
only active-phase dots animate. Details counters update using opaque text cells,
without clearing the entire page every second. The display lambda runs at 50 ms
while physical scanout remains about 56.83 Hz. API batching is disabled for this
example to avoid unnecessarily coalescing brief source states. Single buffering
still allows tearing; it is not a general tear-free guarantee.

## Maintenance and isolation

The shared `packages/presto-maintenance-core.yaml` retains the existing explicit
write guard, persistent record and encrypted OTA callbacks. `MaintenanceUI` is a
small non-owning interface used by the guard to inhibit either the old helper UI
or this status UI. No display timing, DMA shutdown or flash-write sequence was
changed. Safe mode remains disabled and periodic preferences sync remains `never`.
The voice UI cancels armed navigation and requires release after maintenance.
The persistence/OTA diagnostic buttons remain native API entities; they are not
on-screen voice controls.

## Verification

Run the host state/navigation tests:

```sh
c++ -std=c++20 -Wall -Wextra -pedantic -I . tests/voice_model_test.cpp -o /tmp/voice-model-test
/tmp/voice-model-test
```

Record real imports and hardware diagnostics (choose a new, initially absent
stop file and a private output directory):

```sh
python scripts/observe_voice.py presto-baseline.local --require-live \
  --stop-file /private/path/live.stop --output /private/path/live-api.json
# Perform the physical navigation and real satellite tests, then create live.stop.
python scripts/analyse_voice_log.py /private/path/serial.log --output /private/path/voice-analysis.json
```

The observer never injects HA states or triggers voice actions. It requires at
least 60 seconds of advancing scanout, intact guards, zero FIFO/touch-bus faults,
real idle/listening/processing/responding imports and navigation in both
directions when `--require-live` is used. It records failures rather than treating
missing phases as passed. The serial analyser separately counts rendered phases,
complete listening-to-idle sessions and import-to-draw latency. That latency
excludes HA processing, network transport and the panel's scanout delay.

See [the recorded hardware results](voice-results.md). The POC's functional tests
do not establish the proposed 24-hour endurance qualification for upstreaming.

## Primary references

- [Assist satellite states](https://contributors.home-assistant.io/core/entities/assist-satellite/#states)
- [ESPHome Home Assistant text sensor](https://esphome.io/components/text_sensor/homeassistant/)
