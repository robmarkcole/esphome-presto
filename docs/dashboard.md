# Forecast and Worcester Park departures

The single screen uses the qualified 240×240 SRAM path. The dashboard itself
still needs a live hardware check. It has no touch controls. The original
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

2. Set `provider` in the package to your local weather entity. Check
   [weather.get_forecasts](https://www.home-assistant.io/integrations/weather/)
   with type `hourly` in Developer Tools. Use Europe/London as HA's time zone
   for local rain times.
3. Add `presto_rdm_key` to **Home Assistant's** `secrets.yaml` with the consumer
   key for [Rail Data Marketplace](https://raildata.org.uk/) Live Departure Board
   REST/JSON (Darwin). The package uses the 20220120 endpoint and a one-minute
   polling interval. Check the endpoint and quota against your subscription.
   Only HA needs this key. The WCP origin, WAT filter and screen labels are
   paired. Change both the query and labels if changing route.
4. Check configuration and restart HA. Verify `sensor.presto_forecast` and
   `sensor.presto_departures` in Developer Tools → States. Example states with
   illustrative Unix timestamps follow.

   ```text
   1800000000|RAIN 10:00|8-13C MAX 75%
   1800000000|09:31 ON TIME    2|09:47 CANCELLED  -|10:01 10:06      1
   ```

## Firmware

Follow [baseline setup](baseline.md) for Wi-Fi and the existing encrypted
API key in the repository's local `secrets.yaml`. Update entity substitutions
in [presto-dashboard.yaml](../presto-dashboard.yaml) if HA assigned different IDs.
Run `scripts/esphome.sh compile presto-dashboard.yaml` and follow the
[guarded installation instructions](maintenance.md). The dashboard reuses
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
- Compare the next three scheduled times, expected times or cancellations and
  platforms against Worcester Park departures towards London Waterloo. A dash
  means an unknown platform. An empty board covers the next two hours.
- Stop one feed and check that its rows clear independently. The train board
  expires after three minutes from Darwin generation, the forecast after
  twenty minutes from the HA query. Disconnect HA and check for HA OFFLINE.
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
It does not validate a live subscription or HA configuration.
