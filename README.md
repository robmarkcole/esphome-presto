# ESPHome for Pimoroni Presto

A hardware-tested proof of concept for using the [Pimoroni Presto](https://github.com/pimoroni/presto)
as a Home Assistant touchscreen through ESPHome's encrypted native API.

The default 240×240 SRAM image is doubled to fill the display. The experimental
480×480 dashboard uses every pixel for text and hourly weather icons.
Both show the **next six hours of weather** and
**Malden Manor departures towards London Waterloo** on one screen.

## Forecast and departure board

<img src="docs/images/dashboard-480.png" width="480" alt="Sample screen showing rain at noon and three Malden Manor departures to London Waterloo">

*Native 480×480 layout rendered on the host using sample data. [240×240 preview](docs/images/dashboard.png).*

[Set up the dashboard](docs/dashboard.md) with
[`presto-dashboard.yaml`](presto-dashboard.yaml) and the
[Home Assistant package](home_assistant/presto-dashboard.yaml). The screen
highlights the first forecast rain hour and shows the temperature range,
then lists up to three departures with live estimates, cancellations and platforms.
The package reads the existing Home Assistant weather entity and
My Rail Commute summary sensor. It needs no additional rail credentials.
The board flags stale or unavailable feeds independently.

For the experimental full-resolution version, use
[`presto-indexed-480.yaml`](presto-indexed-480.yaml). It drives 480×480
independent pixels from an 8-bit SRAM framebuffer at about 35.5 Hz.
Update the HA package to populate the six hourly icons and temperatures.
See [native display tests and limits](docs/indexed-480.md).

The original hardware milestones below were recorded on **17 November 2026**. The previous
[voice status demo](docs/voice.md) and its [results](docs/voice-results.md)
remain available.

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
  kept separately from the [indexed SRAM trial](docs/indexed-480.md).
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
The dashboard retains that device identity and HA pairing. Configure the
[Home Assistant package and entity IDs](docs/dashboard.md) first.

1. Create the ignored `secrets.yaml` using [`secrets.example.yaml`](secrets.example.yaml).
2. Enter the 2.4 GHz Wi-Fi credentials and native API encryption key.
3. Build using the repository wrapper:

   ```sh
   scripts/esphome.sh compile presto-dashboard.yaml
   ```

4. Install through the documented [guarded OTA or USB recovery workflow](docs/maintenance.md).
5. Pair with Home Assistant if this is a new device, then verify the rain forecast,
   departure times and reconnect behaviour.

The tested toolchain is pinned to **ESPHome 2026.10.2, Arduino-Pico 6.1.1,
Pico SDK 2.3.0 and GCC 16.1.0**, with Raspberry Pi platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`. Keep `secrets.yaml`, firmware images
and device backups out of Git. Sanitized observations are in [`docs/evidence`](docs/evidence).

## Configuration guide

Choose a configuration for the dashboard or an earlier milestone.

| Configuration | Purpose |
| --- | --- |
| [`presto-dashboard.yaml`](presto-dashboard.yaml) | Default 240×240 forecast and Malden Manor demo |
| [`presto-indexed-480.yaml`](presto-indexed-480.yaml) | Native dashboard trial with 256 colours in SRAM |
| [`presto-baseline.yaml`](presto-baseline.yaml) | Minimal Wi-Fi and encrypted API |
| [`presto-display.yaml`](presto-display.yaml) | Display isolation, without Wi-Fi/API |
| [`presto-combined.yaml`](presto-combined.yaml) | Display/network coexistence and HA Sun state |
| [`presto-touch.yaml`](presto-touch.yaml) | Touch targets and diagnostics |
| [`presto-ui.yaml`](presto-ui.yaml) | One virtual HA helper control |
| [`presto-maintenance.yaml`](presto-maintenance.yaml) | Helper UI with guarded persistence and encrypted OTA |
| [`presto-psram.yaml`](presto-psram.yaml) | PSRAM stress test with SRAM scanout; not the daily-use demo |
| [`presto-voice.yaml`](presto-voice.yaml) | Earlier read-only voice status POC, with PSRAM disabled |
| [`presto-wifi-test.yaml`](presto-wifi-test.yaml) | Diagnostic image that deliberately interrupts Wi-Fi |

## Current architecture

```text
Weather + My Rail Commute → Home Assistant package
                                  │ forecast and departure states
                       encrypted ESPHome native API
                                  │ Wi-Fi
                         Presto dashboard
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

## Upstream work

Upstream contribution remains a future step, following the trial and a
human-led design discussion with ESPHome maintainers. The portable driver and
platform work should be reviewed separately from demo UI and experimental PSRAM
code. See ESPHome's [contribution guidance](https://developers.esphome.io/contributing/submitting-your-work/)
and the applicable [AI policy](https://contributors.home-assistant.io/start/ai-policy/).
