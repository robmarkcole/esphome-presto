#!/usr/bin/env python3
"""Observe real encrypted API state during PSRAM/display qualification; no HA injection."""
import argparse
import asyncio
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import time
import yaml
from aioesphomeapi import APIClient
from test_maintenance import NAMES

async def run(args):
    key = yaml.safe_load((Path(__file__).resolve().parents[1] / 'secrets.yaml').read_text())['api_encryption_key']
    client = APIClient(args.host, 6053, '', noise_psk=key, client_info='Presto PSRAM qualification')
    values, snapshots = {}, []
    result = {'started_utc': datetime.now(timezone.utc).isoformat(), 'passed': False, 'snapshots': snapshots}
    lost = asyncio.Event()
    async def stopped(expected):
        lost.set()
    try:
        await client.connect(on_stop=stopped, login=True)
        entities, _ = await client.list_entities_services()
        names = {e.key: e.name for e in entities}
        selected = NAMES | {'PSRAM Size', 'PSRAM Errors', 'PSRAM Passes', 'Touch Downs', 'Touch Moves', 'Touch Ups', 'Touch X', 'Touch Y', 'Touch Pressed'}
        if not selected.issubset(names.values()):
            raise RuntimeError('Required qualification diagnostics missing')
        def update(state):
            name = names.get(state.key)
            if name not in selected:
                return
            value = getattr(state, 'state', None)
            values[name] = None if isinstance(value, float) and not math.isfinite(value) else value
        client.subscribe_states(update)
        end = time.monotonic() + args.seconds
        while time.monotonic() < end:
            await asyncio.sleep(min(10, max(0, end - time.monotonic())))
            if lost.is_set():
                raise RuntimeError('Unexpected native API disconnect')
            start = time.perf_counter()
            await asyncio.wait_for(client.device_info(), 5)
            snapshots.append({'utc': datetime.now(timezone.utc).isoformat(), 'rpc_ms': round((time.perf_counter() - start) * 1000, 3), **values})
        if len(snapshots) < 2 or not selected.issubset(values) or any(v is None for v in values.values()):
            raise RuntimeError('Incomplete observations')
        for sample in snapshots:
            if any(sample.get(n) for n in ('PSRAM Errors', 'Pixel Stall Windows', 'Timing Stall Windows', 'Touch Bus Errors', 'UI Timeouts')):
                raise RuntimeError('Memory/display/touch/UI error observed')
            if not all(sample.get(n) for n in ('Display Guards', 'Home Assistant Connected', 'UI Ready', 'Persistence Restored')):
                raise RuntimeError('Display/HA/UI/persistence health failure')
        if values['PSRAM Size'] != 8388608 or values['PSRAM Passes'] < 1:
            raise RuntimeError('PSRAM not qualified')
        if values['Display Frames'] <= snapshots[0]['Display Frames'] or values['Display Renders'] <= snapshots[0]['Display Renders']:
            raise RuntimeError('Scanout/rendering did not advance')
        if values['UI Requests'] != values['UI Acknowledgements'] or values['UI Pending']:
            raise RuntimeError('Unacknowledged UI request')
        result['passed'] = True
    except Exception as error:
        result.update(error_type=type(error).__name__, error=str(error))
        raise
    finally:
        result['finished_utc'] = datetime.now(timezone.utc).isoformat()
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n')
        await client.disconnect(force=True)
    print(json.dumps({'passed': True, 'samples': len(snapshots), 'PSRAM passes': values['PSRAM Passes'], 'max_rpc_ms': max(s['rpc_ms'] for s in snapshots)}))

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host')
    parser.add_argument('--seconds', type=int, default=300)
    parser.add_argument('--output', type=Path, required=True)
    asyncio.run(run(parser.parse_args()))
