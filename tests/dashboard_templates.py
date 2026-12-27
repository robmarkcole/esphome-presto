"""Exercise the actual HA package templates offline with deterministic UTC times."""
from datetime import datetime, timezone
from pathlib import Path

import jinja2
import yaml

package = Path(__file__).parents[1] / "home_assistant/presto-dashboard.yaml"
config = yaml.safe_load(package.read_text())
env = jinja2.Environment(undefined=jinja2.StrictUndefined)
env.filters["timestamp_custom"] = lambda t, fmt, local: datetime.fromtimestamp(t, timezone.utc).strftime(fmt)


def timestamp(value, default=0):
    if isinstance(value, str):
        return datetime.fromisoformat(value).timestamp()
    return value or default


env.globals.update(now=lambda: 1800000000, as_timestamp=timestamp,
                   state_attr=lambda *args: "°C")
weather = env.from_string(config["template"][0]["sensor"][0]["state"])
rail = env.from_string(config["template"][1]["sensor"][0]["state"])


def forecast(hours):
    return weather.render(provider="home", outlook={"home": {"forecast": hours}}).strip()


hours = [dict(datetime=1800000000 + i * 3600, temperature=8 + i, condition="cloudy") for i in range(6)]
assert forecast(hours) == ("1800001200|DRY|8-13C|08:00/cloud/8,09:00/cloud/9,10:00/cloud/10,"
                           "11:00/cloud/11,12:00/cloud/12,13:00/cloud/13")
assert "08:00/moon/-" in forecast([dict(datetime=1800000000, condition="clear-night")])
for condition, icon in [
    ("sunny", "sun"), ("partlycloudy", "part"), ("fog", "fog"), ("windy-variant", "wind"),
    ("pouring", "rain"), ("lightning-rainy", "storm"), ("snowy-rainy", "sleet"),
    ("hail", "snow"), ("snowy", "snow"), ("exceptional", "unknown"),
]:
    slot = dict(hours[0], condition=condition, temperature=-2)
    assert forecast([slot]).endswith(f"|08:00/{icon}/-2")
assert forecast(hours * 4) == forecast(hours)
assert len(forecast(hours)) < 255
assert "INCOMPLETE" in forecast(hours[:2])
assert "INCOMPLETE" in forecast([])
assert "DRY" in forecast([dict(h, datetime=h["datetime"] + 3600) for h in hours])
hours[2].update(precipitation_probability=75)
assert "PRECIP 75%" in forecast(hours)
hours[2].update(precipitation=0.3)
assert forecast(hours).startswith("1800001200|RAIN 10:00|8-13C MAX 75%|")
assert "10:00/rain/10" in forecast(hours)
hours[1].update(condition="rainy")
assert "RAIN 09:00" in forecast(hours)


def departures(available=True, **changes):
    attrs = dict(origin="MAL", destination="WAT", last_updated=1800000000,
                 next_update=1800000120, all_trains=[])
    attrs.update(changes)
    return rail.render(
        has_value=lambda entity: available and entity == "sensor.malden_manor_to_london_waterloo_summary",
        state_attr=lambda entity, key: attrs.get(key),
    ).strip()


trains = [
    dict(scheduled_departure="09:31", expected_departure="09:31", status="on_time", platform="2"),
    dict(scheduled_departure="09:47", expected_departure="09:47", is_cancelled=True),
    dict(scheduled_departure="10:01", expected_departure="10:06", status="delayed", platform="1"),
    dict(scheduled_departure="10:14", status="delayed"),
]
assert departures(all_trains=trains) == (
    "1800000180|09:31 ON TIME    2|09:47 CANCELLED  -|10:01 10:06      1")
assert departures(all_trains=trains[3:]) == "1800000180|10:14 DELAYED    -"
assert departures() == "1800000180|NO TRAINS FOUND"
assert departures(last_updated="2026-12-27T07:30:59.522347+00:00",
                  next_update="2026-12-27T07:32:59.522426+00:00") == (
    str(int(timestamp("2026-12-27T07:33:59+00:00"))) + "|NO TRAINS FOUND")
assert departures(next_update=1800000300) == "1800000360|NO TRAINS FOUND"
assert departures(next_update=1800003600) == "1800000960|NO TRAINS FOUND"
for invalid in [dict(available=False), dict(origin="XXX"), dict(destination="XXX"),
                dict(all_trains=None), dict(next_update=None), dict(last_updated=None)]:
    assert departures(**invalid) == "unavailable"
