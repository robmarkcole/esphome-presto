# Forecast and Malden Manor departures

The [default 480×480 dashboard](../presto-dashboard.yaml) uses an
[indexed framebuffer in SRAM](indexed-480.md). The [240×240 fallback](../presto-dashboard-240.yaml)
uses the same two HA sensors. Both are read-only. The original
[voice example](voice.md) is available separately.

## Home Assistant

1. Copy [the package](../home_assistant/presto-dashboard.yaml) into the HA
   configuration directory as `packages/presto_dashboard.yaml`. If needed,
   merge the following into the existing `homeassistant` section of
   `configuration.yaml`. Skip this step if packages are already enabled.

   ```yaml
   homeassistant:
     packages: !include_dir_named packages
   ```

2. The package uses `weather.forecast_home` (Met.no). If necessary, set
   `provider` to another local weather entity supporting hourly
   [weather.get_forecasts](https://www.home-assistant.io/integrations/weather/).
   Use Europe/London as HA's time zone for local rain times.
3. Check `sensor.malden_manor_to_london_waterloo_summary` in Developer Tools →
   States. The existing [My Rail Commute](https://github.com/adamf83/my-rail-commute/tree/V1.2.0)
   integration supplies the `all_trains`, `last_updated` and `next_update`
   attributes. If the entity was renamed, edit `route` in the package. The
   template verifies origin MAL and destination WAT against the screen labels.
   It follows the existing service's refresh schedule without making extra
   rail requests or requiring a separate rail API key.
4. Check configuration and restart HA. Verify `sensor.presto_forecast` and
   `sensor.presto_departures` in Developer Tools → States. Example states with
   illustrative Unix expiry timestamps follow.

   ```text
   1800001200|RAIN 10:00|8-13C MAX 75%|08:00/cloud/8,09:00/cloud/9,10:00/rain/10,11:00/part/11,12:00/sun/12,13:00/sun/13
   1800000180|09:31 ON TIME    2|09:47 CANCELLED  -|10:01 10:06      1
   ```

For an existing installation, replace the package in place, check the
configuration and reload **Template entities** in Developer Tools → YAML.
The forecast now includes up to six comma-separated entries after the
summary. Each gives the local hour, condition and temperature. The 240×240
dashboard ignores this extra field. The native dashboard shows just the
summary until HA supplies hourly data.

## Firmware

Follow [baseline setup](baseline.md) for Wi-Fi and the existing encrypted
API key in the repository's local `secrets.yaml`. If HA assigned different IDs,
update `forecast_entity` and `departures_entity` in the
[shared dashboard package](../packages/presto-dashboard-core.yaml).

- `scripts/esphome.sh compile presto-dashboard.yaml` now builds native 480×480.
  The earlier `presto-indexed-480.yaml` filename remains an alias.
- `scripts/esphome.sh compile presto-dashboard-240.yaml` builds the previous
  240×240 layout. Switch to this filename to keep that resolution.

Both builds use the same output directory. Save any rollback images first.
Follow the [guarded installation instructions](maintenance.md). The dashboard reuses
the paired node identity. It reads HA states and time over the native API.
No HA action permission is needed.

## Reading and checking the screen

- Every ten minutes HA checks six hourly slots starting with the current hour
  or the next hour if the provider starts there.
  RAIN gives the first wet slot, including mixed rain and snow. A positive
  precipitation amount counts unless the condition is snow or hail. MAX
  gives the highest precipitation probability across the window when available.
  PRECIP alone means a chance without an explicit wet prediction. DRY requires
  six usable slots. INCOMPLETE indicates missing coverage. The range uses the
  provider's temperature unit.
- The native layout uses [DM Sans](../fonts/README.md) in four sizes, a
  local clock and one icon per supplied hour. A question mark indicates
  an unknown condition. A dash indicates a missing temperature. The hour
  labels follow HA local time. The firmware clock uses Europe/London.
- Compare the next three scheduled times, expected times or cancellations and
  platforms against Malden Manor departures towards London Waterloo. A dash
  means an unknown platform. NO TRAINS FOUND means the integration returned an
  empty list for its configured window (currently 60 minutes).
- Stop one feed and check that its rows clear independently. The train board
  expires one minute after the next expected refresh, capped at 16 minutes
  from the last update. The forecast expires 20 minutes after the HA query.
  Disconnect HA and check for HA OFFLINE.
  Reconnect and check that both feeds return. Check a cold boot as well.

## Offline checks

From the repository root, run the following with a C++17 compiler and uv.

```sh
mkdir -p .esphome
c++ -std=c++17 tests/dashboard_test.cpp -o .esphome/dashboard-test
.esphome/dashboard-test
uv run --with jinja2 --with pyyaml python tests/dashboard_templates.py
```

The Python test renders the package templates with simulated HA functions.
It does not validate a live HA installation.
