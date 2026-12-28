# ESPHome for Pimoroni Presto

The [Pimoroni Presto](https://github.com/pimoroni/presto) shows **when rain is
forecast in the next six hours** and **up to three trains from Malden Manor
to London Waterloo**. Home Assistant supplies both feeds over ESPHome’s
encrypted native API.

<img src="docs/images/dashboard-480.png" width="480" alt="Native dashboard showing rain at noon, six hourly forecasts and three Malden Manor departures including a cancellation">

*Host-rendered 480×480 preview with sample data.*

The dashboard highlights the first wet hour and shows scheduled and expected
departures, cancellations and platforms. **No trains found** means the rail
integration returned an empty list for its current search window.

## Animated rain radar

The optional screensaver loops the last hour of rain over southern England.
The 50 km ring is centred on Malden Manor. **Tap anywhere** to show the
weather and train dashboard for 60 seconds after the last tap.

<img src="docs/images/radar-480.gif" width="480" alt="Seven radar scans showing rain moving over southern England, with Malden Manor marked in gold">

*Host-rendered 480×480 preview using Home Assistant observations from
06:40 to 07:40 on 28 December 2026. The gold bar follows the scan time.*

The cyan time is the observation time. The white clock shows local time.
You can also press **Show Dashboard** in Home Assistant.

## Hardware and requirements

- Pimoroni Presto with its 480×480 touchscreen, a USB data cable and 2.4 GHz Wi-Fi
- Home Assistant with an hourly weather entity and My Rail Commute
- Python 3.13 and `uv` for the [pinned ESPHome toolchain](docs/baseline.md#reproduce-the-build)

## Home Assistant setup

1. Install the [dashboard package](home_assistant/presto-dashboard.yaml).
   The [setup guide](docs/dashboard.md#home-assistant) covers entity IDs,
   the Malden Manor to Waterloo route and the Europe/London time zone.
2. Check `sensor.presto_forecast` and `sensor.presto_departures` in Developer Tools.
   The Presto receives both feeds and the clock over the encrypted native API.
3. For animated radar, follow the [radar setup guide](docs/radar.md#home-assistant).
   Rain Radar Nowcast supplies the camera loop. Home Assistant packs seven
   observations into a PNG that the Presto fetches every five minutes over
   local HTTP. **Anyone who can reach Home Assistant can read the file under
   `/local/`.** Use the public station location that matches the bundled map.

## Building and flashing

Follow the [initial setup and backup guide](docs/baseline.md) to prepare
`secrets.yaml` with your Wi-Fi details and API key. Keep the existing key
for a paired device. **Save rollback images before building.** All builds
share one output directory. Keep secrets, firmware and backups out of Git.

Choose one build and run its command from the repository root.

| Build | Command |
| --- | --- |
| [480×480 dashboard](presto-dashboard.yaml) · default | `scripts/esphome.sh compile presto-dashboard.yaml` |
| [480×480 dashboard with animated radar](presto-radar.yaml) | `scripts/esphome.sh compile presto-radar.yaml` |
| [240×240 fallback](presto-dashboard-240.yaml) · [doubled layout](docs/images/dashboard.png) | `scripts/esphome.sh compile presto-dashboard-240.yaml` |

Follow the [USB installation and guarded OTA guide](docs/maintenance.md)
with your chosen build. Pair a new device with Home Assistant and
[check the display against the sensors](docs/dashboard.md#reading-and-checking-the-screen).

## Performance and limitations

The [native display driver](docs/indexed-480.md#data-path) uses one byte per
pixel in internal SRAM and a 256-colour palette. The panel is single-buffered,
so tearing is possible. Guarded flash writes pause display and touch updates.

| Hardware test | Panel refresh | Result |
| --- | --- | --- |
| [Default dashboard, one hour](docs/indexed-480.md#one-hour-soak-test) | 35.52 Hz | No stalls, incomplete frames or HA disconnects. Stable median free heap of 199,944 bytes. |
| [Animated radar, 165 seconds](docs/radar.md#animation-trial-on-28-december-2026) | 35.53 Hz | No stalls or incomplete frames. The HA button revealed the dashboard for 60.1 seconds. |

The radar test verified the shared wake action through Home Assistant.
Physical taps and long-term stability across radar downloads still need testing.

## Further reading and credits

- [Hardware experiments and test results](docs/experiments.md)
- [Flash safety audit](docs/flash-audit.md) and [upstream contribution notes](docs/upstream.md)
- [Radar data and map credits](docs/radar.md#rendering-and-limitations)
- [Vendor notices](NOTICE) and [DM Sans](fonts/README.md) under the [SIL Open Font License](fonts/OFL.txt)
