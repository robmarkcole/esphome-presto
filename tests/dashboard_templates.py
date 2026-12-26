"""Exercise the actual HA package templates offline with deterministic UTC times."""
from datetime import datetime, timezone
from pathlib import Path

import jinja2
import yaml

package = Path(__file__).parents[1] / "home_assistant/presto-dashboard.yaml"
config = yaml.safe_load(package.read_text().replace("!secret presto_rdm_key", "dummy"))
env = jinja2.Environment(undefined=jinja2.StrictUndefined)
env.filters["timestamp_custom"] = lambda t, fmt, local: datetime.fromtimestamp(t, timezone.utc).strftime(fmt)
env.globals.update(now=lambda: 1800000000, as_timestamp=lambda t, default=0: t or default,
                   state_attr=lambda *args: "°C")
weather = env.from_string(config["template"][0]["sensor"][0]["state"])
rail = env.from_string(config["sensor"][0]["value_template"])


def forecast(hours):
    return weather.render(provider="home", outlook={"home": {"forecast": hours}}).strip()


hours = [dict(datetime=1800000000 + i * 3600, temperature=8 + i, condition="cloudy") for i in range(6)]
assert forecast(hours) == "1800000000|DRY|8-13C"
assert "INCOMPLETE" in forecast(hours[:2])
assert "INCOMPLETE" in forecast([])
assert "DRY" in forecast([dict(h, datetime=h["datetime"] + 3600) for h in hours])
hours[2].update(precipitation_probability=75)
assert "PRECIP 75%" in forecast(hours)
hours[2].update(precipitation=0.3)
assert forecast(hours) == "1800000000|RAIN 10:00|8-13C MAX 75%"
hours[1].update(condition="rainy")
assert "RAIN 09:00" in forecast(hours)
board = dict(generatedAt=1800000000, crs="WCP", trainServices=[
    dict(std="09:31", etd="On time", platform="2"),
    dict(std="09:47", isCancelled=True),
    dict(std="10:01", etd="10:06", platform="1")])
assert rail.render(value_json=board).strip() == (
    "1800000000|09:31 ON TIME    2|09:47 CANCELLED  -|10:01 10:06      1")
board["trainServices"] = None
assert "NONE IN NEXT 2H" in rail.render(value_json=board)
assert rail.render(value_json={}).strip() == "unavailable"
