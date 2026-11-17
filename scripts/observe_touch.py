#!/usr/bin/env python3
"""Observe real touch diagnostics alongside display/Wi-Fi/encrypted API health."""
import argparse
import asyncio
import json
from pathlib import Path
from soak_combined import Monitor, REQUIRED

REQUIRED.update({'Touch Downs','Touch Moves','Touch Ups','Touch X','Touch Y','Touch Bus Errors','Touch Bus Max Time'})


class TouchMonitor(Monitor):
    def check(self):
        super().check()
        if self.values['Touch Bus Errors']:
            raise RuntimeError('Touch I2C bus error observed')


async def run(args):
    monitor=TouchMonitor(args.host,args.output)
    try:
        await monitor.soak(args.seconds)
        monitor.result['test']='touch_display_network_observation'
        monitor.result['touch_counts_last']={name:monitor.values[name] for name in ('Touch Downs','Touch Moves','Touch Ups')}
        monitor.result['touch_bus_errors']=monitor.values['Touch Bus Errors']
        monitor.result['touch_bus_max_us']=max(row['Touch Bus Max Time'] for row in monitor.samples)
    except Exception as error:
        monitor.result.update(passed=False,error_type=type(error).__name__,error=str(error))
        raise
    finally:
        monitor.save()
        if monitor.client:await monitor.client.disconnect(force=True)
    print(json.dumps(monitor.result),flush=True)


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('host');p.add_argument('--seconds',type=int,default=600)
    p.add_argument('--output',type=Path,required=True);args=p.parse_args()
    if args.seconds<60:p.error('Observe for at least 60 seconds')
    asyncio.run(run(args))


if __name__=='__main__':main()
