#!/usr/bin/env python3
"""Check native SRAM scanout over the encrypted API, optionally testing a brief pause."""
import argparse
import asyncio
import json
import time
from pathlib import Path

from aioesphomeapi import APIClient
import yaml


FIELDS = {
    "Display Frames", "Display Renders", "Display Guards", "Free Heap", "Uptime",
    "Incomplete Frames", "Pixel Stall Windows", "Timing Stall Windows",
    "Home Assistant Connected", "Maintenance Revision", "Persistence Value",
}


async def check(args):
    secrets = yaml.safe_load((Path(__file__).resolve().parents[1] / "secrets.yaml").read_text())
    client = APIClient(args.host, 6053, "", noise_psk=secrets["api_encryption_key"],
                       client_info="Presto indexed display verification")
    await client.connect(login=True)
    try:
        if (await client.device_info()).name != "presto-baseline":
            raise RuntimeError("Unexpected device identity")
        entities, _ = await client.list_entities_services()
        names = {entity.key: entity.name for entity in entities}
        values = {}
        lost = asyncio.Event()

        def on_state(state):
            name = names.get(state.key)
            if name in FIELDS:
                values[name] = state.state
                if name in {"Display Guards", "Home Assistant Connected"} and not state.state:
                    lost.set()

        client.subscribe_states(on_state)
        for _ in range(150):
            if values.keys() == FIELDS:
                break
            await asyncio.sleep(0.1)
        if values.keys() != FIELDS or not values["Maintenance Revision"].startswith("INDEX-"):
            raise RuntimeError("Indexed firmware required, missing " + str(FIELDS - values.keys()))
        before = dict(values)
        start = time.monotonic()
        if args.pause:
            button = next(e for e in entities if e.name == "Test Display Resume")
            client.button_command(button.key)
        await asyncio.sleep(args.seconds)
        elapsed = time.monotonic() - start
        # The frame and uptime sensors publish every 10 seconds. Check the
        # reported slope rather than dividing by a partial sampling interval.
        uptime = values["Uptime"] - before["Uptime"]
        frames = values["Display Frames"] - before["Display Frames"]
        fps = frames / uptime if uptime > 0 else 0
        passed = (not lost.is_set() and abs(uptime - elapsed) < 11 and 34 < fps < 37
                  and values["Display Renders"] > before["Display Renders"]
                  and values["Persistence Value"] == before["Persistence Value"]
                  and all(values[n] == 0 for n in ("Incomplete Frames", "Pixel Stall Windows",
                                                   "Timing Stall Windows")))
        print(json.dumps(dict(before=before, after=values, fps=round(fps, 2),
                              pause_requested=args.pause, passed=passed), indent=2, allow_nan=False))
        if not passed:
            raise SystemExit(1)
    finally:
        await client.disconnect()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host")
    parser.add_argument("--seconds", type=int, default=60)
    parser.add_argument("--pause", action="store_true", help="Briefly blank and restart display scanout")
    options = parser.parse_args()
    if options.seconds < 30:
        parser.error("Observe for at least 30 seconds")
    asyncio.run(check(options))
