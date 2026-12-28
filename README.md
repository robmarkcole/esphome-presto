# ESPHome for Pimoroni Presto

The [Pimoroni Presto](https://github.com/pimoroni/presto) shows **when rain is
forecast in the next six hours** and **up to three trains from Malden Manor
to London Waterloo**. Home Assistant supplies both feeds over ESPHome’s
encrypted native API.

<img src="docs/images/dashboard-480.png" width="480" alt="Native dashboard showing rain at noon, six hourly forecasts and three Malden Manor departures including a cancellation">

*Host-rendered 480×480 preview with sample data. [View the 240×240 layout](docs/images/dashboard.png).*

## Choose a dashboard

| Firmware | What appears on the 480×480 panel | Display refresh |
| --- | --- | --- |
| [Native 480×480](presto-dashboard.yaml) · default | Clock, six hourly weather icons and temperatures, [DM Sans](fonts/README.md) text and colour-coded departures | 35.5 Hz |
| [240×240](presto-dashboard-240.yaml) · fallback | Forecast summary and departures with each pixel doubled in both directions | 56.8 Hz |

Both dashboards are read-only. They show the first wet hour, temperature
range, scheduled and expected departure times, cancellations and platforms.
Each feed expires independently. **No trains found** means the rail integration
returned an empty list for its current search window.

**Upgrading from the earlier dashboard?** Building `presto-dashboard.yaml`
now selects native 480×480. Use `presto-dashboard-240.yaml` to keep the
doubled layout. Existing `presto-indexed-480.yaml` commands still work.

## Animated rain radar

The optional screensaver loops the last hour of rain over southern England.
The 50 km ring is centred on Malden Manor. **Tap anywhere** to show the
weather and train dashboard for 60 seconds after the last tap.

<img src="docs/images/radar-480.gif" width="480" alt="Seven radar scans showing rain moving over southern England, with Malden Manor marked in gold">

*Host-rendered 480×480 preview using Home Assistant observations from
06:40 to 07:40 on 28 December 2026. The gold bar follows the scan time.*

[Set up the radar screensaver](docs/radar.md) with Rain Radar Nowcast in
Home Assistant, the [camera package](home_assistant/presto-radar.yaml),
the [frame encoder](home_assistant/presto_radar_loop.py) and the
[radar firmware](presto-radar.yaml).

## One-hour 480×480 soak test

On 27 December 2026, a Presto running `INDEX-4` received live Home Assistant
data for an hour. The [indexed display driver](docs/indexed-480.md) uses one
byte per pixel and a 256-colour palette in internal SRAM.

| Measurement | Result |
| --- | --- |
| Panel refresh | **35.52 Hz** over 127,870 frames |
| Display faults | **0** pixel stalls, **0** timing stalls, **0** incomplete frames |
| Memory | Framebuffer guards intact. Median free heap was **199,944 bytes** in all six ten-minute intervals. |
| Connectivity | No reboots or Home Assistant disconnects |
| Live updates | 6 forecast updates with six hours each and 20 valid rail updates with no trains listed |

One API request took 4.53 seconds. USB readings showed that the display
continued refreshing during the delay. The forecast stayed dry and no trains
were listed, so the preview uses sample data for rain and populated rows.
See the [test method and limits](docs/indexed-480.md#one-hour-soak-test)
and [recorded results](docs/evidence/indexed/soak-1h.json).

## Build and use

1. Follow the [baseline guide](docs/baseline.md) for the toolchain, backup and
   local `secrets.yaml`. Keep the existing encryption key for a paired device.
2. [Install the Home Assistant package](docs/dashboard.md) using the existing
   hourly weather entity and My Rail Commute summary. No additional rail
   credentials are needed. If your forecast sensor only provides a summary,
   update the package and reload **Template entities** to enable hourly icons.
3. Check `sensor.presto_forecast` and `sensor.presto_departures` in Home Assistant.
   Choose **one** build command. Both configurations share the same output
   directory, so save any rollback images before building.

   ```sh
   # Default native 480×480 dashboard
   scripts/esphome.sh compile presto-dashboard.yaml
   ```

   ```sh
   # Optional 240×240 fallback
   scripts/esphome.sh compile presto-dashboard-240.yaml
   ```

4. Follow the [guarded installation and recovery guide](docs/maintenance.md).
   Pair a new device with Home Assistant, then compare the display with the two
   sensor states. The [native dashboard checks](docs/indexed-480.md#run-and-check)
   cover refresh rate, stalls and the Home Assistant connection.

The tested toolchain is pinned to **ESPHome 2026.10.2, Arduino-Pico 6.1.1,
Pico SDK 2.3.0 and GCC 16.1.0**, with Raspberry Pi platform commit
`5d4561a05e3b212660ac6fdd3fbfb328d1988aa1`. Keep `secrets.yaml`, firmware images
and device backups out of Git. Sanitized observations are in [`docs/evidence`](docs/evidence).

## What has been achieved

| Milestone | Hardware-tested result | Evidence |
| --- | --- | --- |
| Board and networking | Pinned RP2350B build, Wi-Fi, encrypted native API, HA pairing and a verified original firmware backup | [Baseline](docs/hardware-results.md) |
| Display | 240×240 RGB565 framebuffer in SRAM with correct colour bars, text, animation and cold-boot recovery | [Display](docs/display-results.md) |
| Display + Wi-Fi + HA | Live HA Sun state on screen, a one-hour combined test and two confirmed cold boots | [Combined](docs/combined-results.md) |
| Touch | Corner/centre mapping and reliable down/move/up events while display/networking run | [Touch](docs/touch-results.md) |
| Touch control | Virtual HA helper control, release-only actions, cancellation and real bidirectional state updates | [UI](docs/ui-results.md) |
| Flash safety and recovery | Guarded persistence, encrypted OTA, interrupted staging recovery and physical USB BOOTSEL recovery | [Maintenance](docs/maintenance-results.md) |
| PSRAM investigation | 8 MiB detected. Three checks of a 2 MiB allocation ran alongside the display and networking. Cache and allocation-order hazards remain. | [PSRAM](docs/psram-results.md) |
| Voice status POC | Six initial voice cycles, one more after a cold boot, touch navigation, encrypted OTA and Wi-Fi/API recovery | [Voice](docs/voice-results.md) |
| Native dashboard | 480×480 indexed SRAM scanout, live HA forecasts and guarded OTA on the Presto | [Native display](docs/indexed-480.md) |

## Working limits

- **Use internal SRAM for display output.** The separate
  [`presto-480.yaml`](presto-480.yaml) reproduces the failed direct RGB565
  PSRAM experiment, which caused FIFO stalls and visible corruption.
- **The display is single-buffered.** General tear-free rendering is not
  guaranteed. The native dashboard checks for changes once a second and
  redraws only the affected regions.
- **Flash writes need the audited guard.** Display scanout and touch navigation
  pause during maintenance. Periodic preference sync and safe mode are disabled
  in the guarded examples. This does not establish safety for arbitrary extra
  flash writers, power-loss-atomic preferences or A/B firmware rollback.
- **The new default applies to the read-only dashboard.** Native cold boots,
  touch mapping and overnight stability still need testing. The interactive
  examples keep their existing display configurations.

## Configuration guide

The [voice status demo](docs/voice.md) and earlier hardware tests remain available.

| Configuration | Purpose |
| --- | --- |
| [`presto-dashboard.yaml`](presto-dashboard.yaml) | Default 480×480 forecast and Malden Manor dashboard |
| [`presto-radar.yaml`](presto-radar.yaml) | Animated [rain radar screensaver](docs/radar.md) with tap-to-wake dashboard |
| [`presto-dashboard-240.yaml`](presto-dashboard-240.yaml) | 240×240 fallback with doubled pixels |
| [`presto-indexed-480.yaml`](presto-indexed-480.yaml) | Compatibility alias for the default dashboard |
| [`presto-baseline.yaml`](presto-baseline.yaml) | Minimal Wi-Fi and encrypted API |
| [`presto-display.yaml`](presto-display.yaml) | Display isolation, without Wi-Fi/API |
| [`presto-combined.yaml`](presto-combined.yaml) | Display/network coexistence and HA Sun state |
| [`presto-touch.yaml`](presto-touch.yaml) | Touch targets and diagnostics |
| [`presto-ui.yaml`](presto-ui.yaml) | One virtual HA helper control |
| [`presto-maintenance.yaml`](presto-maintenance.yaml) | Helper UI with guarded persistence and encrypted OTA |
| [`presto-psram.yaml`](presto-psram.yaml) | PSRAM stress test with SRAM scanout |
| [`presto-voice.yaml`](presto-voice.yaml) | Earlier read-only voice status POC, with PSRAM disabled |
| [`presto-wifi-test.yaml`](presto-wifi-test.yaml) | Diagnostic image that deliberately interrupts Wi-Fi |

## Current architecture

```text
Weather + My Rail Commute
            │
     Home Assistant package
            │ encrypted ESPHome native API over Wi-Fi
     Presto dashboard
            ├── 240×240 RGB565 in SRAM → PIO/DMA pixel and row doubling
            └── 480×480 indexed SRAM   → PIO/DMA palette lookup
                                         ↓
                                480×480 ST7701 panel
```

ESPHome handles networking and entity subscriptions. Local components
manage display timing, touch in the interactive examples and pauses for
flash writes. See the [240×240 resource map](docs/combined-resource-map.md),
[480×480 data path](docs/indexed-480.md#data-path) and
[flash audit](docs/flash-audit.md). Vendor-derived code retains its notices in
[`NOTICE`](NOTICE) and the component license. DM Sans is bundled under the
[SIL Open Font License](fonts/OFL.txt).

## Upstream work

Upstream contribution remains a future step, following the trial and a
human-led design discussion with ESPHome maintainers. The portable driver and
platform work should be reviewed separately from demo UI and experimental PSRAM
code. See ESPHome's [contribution guidance](https://developers.esphome.io/contributing/submitting-your-work/)
and the applicable [AI policy](https://contributors.home-assistant.io/start/ai-policy/).
