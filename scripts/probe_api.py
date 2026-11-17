#!/usr/bin/env python3
"""Exercise a Presto's encrypted native API without printing its key."""
import argparse
import asyncio
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import time

from aioesphomeapi import APIClient
import yaml


async def probe(args):
    secrets = yaml.safe_load((Path(__file__).resolve().parents[1] / 'secrets.yaml').read_text())
    key = secrets['api_encryption_key']
    result = {'started_utc': datetime.now(timezone.utc).isoformat(), 'sessions': []}
    for session in range(args.reboot_count + 2):
        # Each attempt gets a new client because a failed connection is not reusable.
        deadline = time.monotonic() + 60
        while True:
            client = APIClient(args.host, 6053, '', noise_psk=key, client_info='Presto baseline verification')
            try:
                await asyncio.wait_for(client.connect(login=True), 15)
                break
            except Exception:
                await client.disconnect(force=True)
                if time.monotonic() >= deadline:
                    raise RuntimeError('Encrypted API connection failed within 60 seconds') from None
                await asyncio.sleep(2)
        try:
            info = await client.device_info()
            if info.name != 'presto-baseline':
                raise RuntimeError(f'Unexpected device name: {info.name}')
            entities, _ = await client.list_entities_services()
            names = {e.key: e.name for e in entities}
            entry = {'session': session, 'name': info.name, 'esphome_version': info.esphome_version,
                     'model': info.model, 'entities': sorted(names.values()), 'states': []}
            result['sessions'].append(entry)
            def on_state(state):
                value = getattr(state, 'state', None)
                if isinstance(value, float) and not math.isfinite(value):
                    value = None
                sample = {'entity': names.get(state.key, 'unknown'), 'value': value,
                          'elapsed_s': round(time.monotonic() - start, 2)}
                entry['states'].append(sample)
            start = time.monotonic()
            client.subscribe_states(on_state)
            # The first session is the main observation; others verify reconnection.
            await asyncio.sleep(args.seconds if session == 0 else 12)
            received = {s['entity'] for s in entry['states']}
            expected = {'Uptime', 'WiFi Signal', 'Free Heap', 'Loop Time', 'Reset Reason', 'API Connected'}
            if not expected.issubset(received):
                raise RuntimeError(f'Missing state updates: {sorted(expected - received)}')
            if not all(any(s['entity'] == name and s['value'] is not None for s in entry['states']) for name in expected):
                raise RuntimeError('An entity did not publish a valid value')
            if session and result['sessions'][-2].get('restart_requested'):
                previous = [s['value'] for s in result['sessions'][-2]['states'] if s['entity'] == 'Uptime']
                current = [s['value'] for s in entry['states'] if s['entity'] == 'Uptime']
                if not current[0] < previous[-1]:
                    raise RuntimeError('Uptime did not reset after requested restart')
                entry['uptime_reset_verified'] = True
            if session and not result['sessions'][-2].get('restart_requested'):
                previous = [s['value'] for s in result['sessions'][-2]['states'] if s['entity'] == 'Uptime' and s['value'] is not None]
                current = [s['value'] for s in entry['states'] if s['entity'] == 'Uptime' and s['value'] is not None]
                if current[0] < previous[-1]:
                    raise RuntimeError('Unexpected reboot between API sessions')
                entry['uptime_continuity_verified'] = True
            if session == 0:
                uptime = [s['value'] for s in entry['states'] if s['entity'] == 'Uptime' and s['value'] is not None]
                if len(uptime) < 2 or uptime[-1] <= uptime[0]:
                    raise RuntimeError('Uptime did not advance during observation')
            if session < args.reboot_count:
                restart = next(e for e in entities if e.name == 'Restart')
                client.button_command(restart.key)
                entry['restart_requested'] = True
                await asyncio.sleep(2)
        finally:
            await client.disconnect(force=True)
        if session < args.reboot_count:
            await asyncio.sleep(5)
    result['finished_utc'] = datetime.now(timezone.utc).isoformat()
    result['passed'] = True
    print(json.dumps(result, indent=2, allow_nan=False))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host')
    parser.add_argument('--seconds', type=int, default=60)
    parser.add_argument('--reboot-count', type=int, default=0,
                        help='Reboot this test device between API sessions')
    args = parser.parse_args()
    if args.seconds < 12 or args.reboot_count < 0:
        parser.error('seconds must be >=12 and reboot-count >=0')
    asyncio.run(probe(args))


if __name__ == '__main__':
    main()
