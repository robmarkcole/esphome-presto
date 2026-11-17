#!/usr/bin/env python3
"""Exercise guarded persistence/reboots and capture real Presto recovery diagnostics."""
import argparse
import asyncio
from datetime import datetime,timezone
import json
import math
from pathlib import Path
import time
from aioesphomeapi import APIClient
import yaml

NAMES={'Uptime','Free Heap','Loop Time','Display Frames','Display Renders','Display Guards',
       'Pixel Stall Windows','Timing Stall Windows','Touch Bus Errors','Touch Bus Max Time',
       'Home Assistant Connected','UI Test State','UI Ready','UI Pending','UI Requests',
       'UI Acknowledgements','UI Timeouts','UI Cancellations','Persistence Value',
       'Persistence Commits','Last Persistence Write Time','Persistence Restored',
       'Flash Maintenance Active','Maintenance Revision'}

def utc():return datetime.now(timezone.utc).isoformat()

class Device:
    def __init__(self,host):
        self.host=host;self.client=None;self.values={};self.buttons={};self.lost=asyncio.Event()
        self.key=yaml.safe_load((Path(__file__).resolve().parents[1]/'secrets.yaml').read_text())['api_encryption_key']
    async def connect(self):
        deadline=time.monotonic()+120
        while True:
            c=APIClient(self.host,6053,'',noise_psk=self.key,client_info='Presto flash verification')
            async def stopped(expected,current=c):
                if self.client is current:self.lost.set()
            try:
                self.client=c;self.values={};self.lost.clear()
                await asyncio.wait_for(c.connect(on_stop=stopped,login=True,log_errors=False),15)
                info=await c.device_info()
                if info.name!='presto-baseline':raise RuntimeError('Unexpected device')
                entities,_=await c.list_entities_services();names={e.key:e.name for e in entities}
                if not NAMES.issubset(names.values()):raise RuntimeError('Maintenance diagnostics missing')
                self.buttons={e.name:e.key for e in entities if e.name in ('Persistence Increment And Save','Persistence Stage Increment','Restart','Reconnect WiFi')}
                def update(state):
                    name=names.get(state.key)
                    if name not in NAMES:return
                    value=getattr(state,'state',None)
                    if isinstance(value,float) and not math.isfinite(value):value=None
                    self.values[name]=value
                c.subscribe_states(update)
                await self.wait(lambda: NAMES.issubset(self.values) and all(v is not None for v in self.values.values()) and self.values.get('UI Ready') and self.values.get('Home Assistant Connected'),60)
                self.check();return
            except Exception as error:
                await c.disconnect(force=True)
                if isinstance(error,RuntimeError) or time.monotonic()>deadline:raise
                await asyncio.sleep(2)
    async def wait(self,predicate,seconds=30):
        end=time.monotonic()+seconds
        while not predicate():
            if time.monotonic()>end:raise TimeoutError('Expected device state not observed')
            if self.lost.is_set():raise ConnectionError('API lost while awaiting a state')
            await asyncio.sleep(.1)
    def check(self):
        v=self.values
        if self.lost.is_set():raise ConnectionError('Unexpected API loss')
        if not v['Display Guards'] or not v['Home Assistant Connected']:raise RuntimeError('Display/HA health failure')
        if any(v[n] for n in ('Pixel Stall Windows','Timing Stall Windows','Touch Bus Errors')):raise RuntimeError('Display stall or touch bus error')
        if v['Flash Maintenance Active'] or not v['UI Ready']:raise RuntimeError('UI did not leave maintenance')
        if v['UI Pending'] or v['UI Timeouts'] or v['UI Requests']!=v['UI Acknowledgements']:raise RuntimeError('UI request health failure')
    async def snapshot(self):
        self.check();before=time.perf_counter();await asyncio.wait_for(self.client.device_info(),5)
        return {'utc':utc(),'rpc_ms':round((time.perf_counter()-before)*1000,3),**self.values}
    def press(self,name):self.client.button_command(self.buttons[name])
    async def reboot(self):
        self.press('Restart');await asyncio.wait_for(self.lost.wait(),15)
        await self.client.disconnect(force=True);await asyncio.sleep(2);await self.connect()
    async def close(self):
        if self.client:await self.client.disconnect(force=True)

async def run(args):
    d=Device(args.host);result={'test':args.test,'started_utc':utc(),'passed':False,'snapshots':[]}
    async def snap(label):
        r=await d.snapshot();r['phase']=label;result['snapshots'].append(r);return r
    try:
        await d.connect();before=await snap('before')
        if args.test=='persistence':
            initial=before['Persistence Value']
            d.press('Persistence Increment And Save')
            await d.wait(lambda:d.values['Persistence Value']==initial+1 and d.values['Persistence Commits']>=1 and d.values['UI Ready'])
            await asyncio.sleep(2);after=await snap('guarded_runtime_commit')
            if after['Uptime']<before['Uptime']:raise RuntimeError('Runtime commit rebooted device')
            d.press('Persistence Stage Increment');await d.wait(lambda:d.values['Persistence Value']==initial+2)
            await snap('ram_stage_before_safe_restart')
            await d.reboot();await asyncio.sleep(3);after=await snap('after_shutdown_flush')
            if after['Persistence Value']!=initial+2 or not after['Persistence Restored']:raise RuntimeError('Shutdown persistence failed')
            d.press('Persistence Increment And Save');await d.wait(lambda:d.values['Persistence Value']==initial+3 and d.values['UI Ready'])
            await asyncio.sleep(2);await snap('second_runtime_commit')
            await d.reboot();await asyncio.sleep(3);after=await snap('after_second_restart')
            if after['Persistence Value']!=initial+3 or not after['Persistence Restored']:raise RuntimeError('Committed value did not survive reboot')
            result['initial_value']=initial;result['final_value']=after['Persistence Value']
        else:
            if args.expect_revision and before['Maintenance Revision']!=args.expect_revision:raise RuntimeError('Unexpected firmware revision')
            if args.expect_value is not None and before['Persistence Value']!=args.expect_value:raise RuntimeError('Unexpected persisted value')
            await asyncio.sleep(12);after=await snap('after_live_observation')
            if after['Display Frames']<=before['Display Frames'] or after['Display Renders']<=before['Display Renders']:raise RuntimeError('Display not advancing')
        result.update(passed=True,finished_utc=utc())
    except Exception as error:
        result.update(error_type=type(error).__name__,error=str(error));raise
    finally:
        args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_text(json.dumps(result,indent=2,allow_nan=False)+'\n');await d.close()
    print(json.dumps({k:v for k,v in result.items() if k!='snapshots'}),flush=True)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('host');p.add_argument('--test',choices=['persistence','snapshot'],default='snapshot')
    p.add_argument('--expect-revision');p.add_argument('--expect-value',type=int);p.add_argument('--output',type=Path,required=True);args=p.parse_args();asyncio.run(run(args))

if __name__=='__main__':main()
