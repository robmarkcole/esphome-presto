# ESPHome for Pimoroni Presto

A hardware-tested proof of concept for using the [Pimoroni Presto](https://github.com/pimoroni/presto)
as a Home Assistant touchscreen through ESPHome's encrypted native API.

**The working configuration combines a 240×240 SRAM display, touch, Wi-Fi and
Home Assistant state updates.** The logical image is doubled to fill the physical
480×480 panel. The current demo shows the live status of an existing Home Assistant
voice satellite, with touch navigation between status and device details.

This is an experimental external-component project. The installed **VOICE-2**
firmware is entering a user-run trial over several days; those endurance results
are not available yet. Hardware results below were recorded on **17 November 2026**.

## Voice assistant status POC

<img src="docs/images/presto-voice-status.jpg" alt="Pimoroni Presto running the Assist status POC, showing OFFICE VOICE, READY and the DETAILS button" width="640">

*Photo of the running POC: 240×240 SRAM output doubled onto the physical panel.*

Use [`presto-voice.yaml`](presto-voice.yaml) with an existing HA Assist satellite.
The tested device is **Home Assistant Voice 09482b** in **Office**. The Presto
imports its real state through the native API:

| Satellite state | Presto screen |
| --- | --- |
| `idle` | READY |
| `listening` | LISTENING, blue animation |
| `processing` | THINKING, amber animation |
| `responding` | SPEAKING, green animation |
| Unavailable, unknown or disconnected | Explicit unavailable, unknown or offline state |

Tap **DETAILS** to see state, connectivity, uptime, free heap and state-change
count; **BACK** returns to status. Navigation happens on release, with hold,
drag-out, outside-start and multiple-contact handling. Reconnection waits for a
fresh HA state, while a legitimately unchanged idle state remains valid.

The Presto is a **read-only companion display** for this demo. Its touch buttons
only navigate locally. The existing voice satellite handles the microphone,
wake word, speech recognition and spoken response; no audio processing runs on
the Presto, and no new HA control permission is required.

See the [setup and implementation guide](docs/voice.md) and
[detailed POC results](docs/voice-results.md).

## What has been achieved

| Milestone | Hardware-tested result | Evidence |
| --- | --- | --- |
| Board and networking | Pinned RP2350B board build; Wi-Fi, encrypted native API and HA pairing; verified original firmware backup | [Baseline](docs/hardware-results.md) |
| Display | 240×240 RGB565 framebuffer in SRAM; correct colour bars, text, animation and cold-boot recovery | [Display](docs/display-results.md) |
| Display + Wi-Fi + HA | Real HA Sun state on screen; one-hour combined soak and two confirmed cold boots | [Combined](docs/combined-results.md) |
| Touch | Corner/centre mapping and reliable down/move/up events while display/networking run | [Touch](docs/touch-results.md) |
| Touch control | Virtual HA helper control, release-only actions, cancellation and real bidirectional state updates | [UI](docs/ui-results.md) |
| Flash safety and recovery | Guarded persistence, encrypted OTA, interrupted staging recovery and physical USB BOOTSEL recovery | [Maintenance](docs/maintenance-results.md) |
| PSRAM investigation | 8 MiB detected; three complete checks of a 2 MiB allocation alongside SRAM display/networking; cache and allocation-order hazards identified | [PSRAM](docs/psram-results.md) |
| Voice status POC | Six initial real voice cycles, plus one final-firmware cycle after a cold boot; touch navigation, encrypted OTA and Wi-Fi/API recovery | [Voice](docs/voice-results.md) |

The initial voice observation ran for **517 seconds**, with no display FIFO
stalls, touch-bus errors or unexpected API disconnects. The final cold-boot voice
cycle drew all four phases, and the closing API health check also passed.
These are separate functional observations: the earlier one-hour combined soak
was **not** a voice-demo endurance test.

## Working limits

- **240×240 SRAM scanout is the accepted path.** Direct 480×480 RGB565 DMA from
  PSRAM produced FIFO stalls and visible corruption, even at a reduced pixel
  clock. [`presto-480.yaml`](presto-480.yaml) is a failed-experiment reproducer,
  not an accepted operating configuration. A possible indexed-SRAM path remains
  [unimplemented](docs/psram.md).
- **The display is single-buffered.** General tear-free rendering is not
  guaranteed. Brief voice phases can finish before the next draw; the display
  follows the latest real state instead of replaying an expired phase.
- **Flash writes need the audited guard.** Display scanout and touch navigation
  pause during maintenance. Periodic preference sync and safe mode are disabled
  in the guarded examples. This does not establish safety for arbitrary extra
  flash writers, power-loss-atomic preferences or A/B firmware rollback.
- **Further qualification remains.** The twenty-request target and multi-day
  endurance run are not complete. LVGL, on-device voice/audio, production-device
  touch controls and optional peripherals are outside the tested POC.

## Build and use

Start with the [baseline setup, backup and recovery instructions](docs/baseline.md).
The voice demo retains that device identity and HA pairing. Set the `voice_entity`
substitution in `presto-voice.yaml` to the Assist satellite you want to display.
The sample screen title is `OFFICE VOICE`.

1. Create the ignored `secrets.yaml` using [`secrets.example.yaml`](secrets.example.yaml).
2. Enter the 2.4 GHz Wi-Fi credentials and native API encryption key.
3. Build using the repository wrapper:

   ```sh
   scripts/esphome.sh compile presto-voice.yaml
   ```

4. Install through the documented [guarded OTA or USB recovery workflow](docs/maintenance.md).
5. Pair with Home Assistant if this is a new device, then verify real satellite
   state updates and DETAILS/BACK navigation.

The tested toolchain is pinned to **ESPHome 2026.10.2, Arduino-Pico 6.1.1,
Pico SDK 2.3.0 and GCC 16.1.0**, with Raspberry Pi platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`. Keep `secrets.yaml`, firmware images
and device backups out of Git. Sanitized observations are in [`docs/evidence`](docs/evidence).

## Configuration guide

Each example isolates a tested milestone; choose the one matching your purpose.

| Configuration | Purpose |
| --- | --- |
| [`presto-baseline.yaml`](presto-baseline.yaml) | Minimal Wi-Fi and encrypted API |
| [`presto-display.yaml`](presto-display.yaml) | Display isolation, without Wi-Fi/API |
| [`presto-combined.yaml`](presto-combined.yaml) | Display/network coexistence and HA Sun state |
| [`presto-touch.yaml`](presto-touch.yaml) | Touch targets and diagnostics |
| [`presto-ui.yaml`](presto-ui.yaml) | One virtual HA helper control |
| [`presto-maintenance.yaml`](presto-maintenance.yaml) | Helper UI with guarded persistence and encrypted OTA |
| [`presto-psram.yaml`](presto-psram.yaml) | PSRAM stress test with SRAM scanout; not the daily-use demo |
| [`presto-voice.yaml`](presto-voice.yaml) | Current read-only voice status POC, with PSRAM disabled |
| [`presto-wifi-test.yaml`](presto-wifi-test.yaml) | Diagnostic image that deliberately interrupts Wi-Fi |

## Current architecture

```text
Existing voice satellite ↔ Home Assistant Assist
                                  │ real satellite state
                       encrypted ESPHome native API
                                  │ Wi-Fi
                         Presto status UI + touch
                                  │
                   240×240 RGB565 SRAM framebuffer
                                  │ PIO/DMA pixel/row doubling
                        480×480 ST7701 panel
```

ESPHome handles networking, entities and HA subscriptions. Local components
provide the Presto-specific board/display/touch integration and maintenance
inhibit. Display and CYW43 resources are tracked in the
[resource map](docs/combined-resource-map.md); flash handling is documented in
the [audit](docs/flash-audit.md). Vendor-derived code retains its notices in
[`NOTICE`](NOTICE) and the component license.

## Multi-day trial and next decision

The current firmware is being left on the Presto for normal use. Useful things
to note during the trial are unexpected reboots, a voice status that stays stuck,
missed/incorrect navigation, flicker or corruption, and failure to recover when
HA or Wi-Fi reconnects. The details page shows uptime and free heap. Record the trial results
before choosing the next milestone.

Upstream contribution remains a future step, following the trial and a
human-led design discussion with ESPHome maintainers. The portable driver and
platform work should be reviewed separately from demo UI and experimental PSRAM
code. See ESPHome's [contribution guidance](https://developers.esphome.io/contributing/submitting-your-work/)
and the applicable [AI policy](https://contributors.home-assistant.io/start/ai-policy/).
