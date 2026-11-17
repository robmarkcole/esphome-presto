#!/usr/bin/env python3
"""Monitor the physical Presto display/API/HA combination; no simulated HA states."""
import argparse
import asyncio
from datetime import datetime, timezone
import json
import math
from pathlib import Path
import statistics
import time

from aioesphomeapi import APIClient
import yaml

NUMERIC = {'Uptime','Free Heap','Loop Time','WiFi Signal','Display Frames','Display Renders',
           'Pixel Stall Windows','Timing Stall Windows','Max Render Time','Overlay Paints',
           'Home Assistant State Age','Home Assistant Import Count','Home Assistant Sun Elevation'}
REQUIRED = NUMERIC | {'API Connected','Home Assistant Connected','Display Guards','Reset Reason','Home Assistant Sun State'}


def utc():
    return datetime.now(timezone.utc).isoformat()


class Monitor:
    def __init__(self, host, output):
        self.host, self.output = host, output
        self.key = yaml.safe_load((Path(__file__).resolve().parents[1]/'secrets.yaml').read_text())['api_encryption_key']
        self.values, self.updated, self.changed, self.entities = {}, {}, {}, []
        self.client = None
        self.lost = asyncio.Event()
        self.samples, self.rpc_ms, self.imports = [], [], []
        self.clock = time.monotonic()
        self.result = {'started_utc':utc(), 'passed':False}

    async def connect(self):
        deadline=time.monotonic()+90
        while True:
            client=APIClient(self.host,6053,'',noise_psk=self.key,client_info='Presto combined verification')
            async def stopped(expected, current=client):
                if not expected and self.client is current:
                    self.lost.set()
            try:
                self.client=client
                self.lost.clear()
                await asyncio.wait_for(client.connect(on_stop=stopped,login=True,log_errors=False),15)
                info=await asyncio.wait_for(client.device_info(),5)
                if info.name!='presto-baseline':
                    raise RuntimeError('Connected to an unexpected device')
                entities,_=await asyncio.wait_for(client.list_entities_services(),5)
                self.entities=entities
                names={e.key:e.name for e in entities}
                if not REQUIRED.issubset(set(names.values())):
                    raise RuntimeError('Combined firmware diagnostics are missing')
                self.values.clear();self.updated.clear();self.changed.clear()
                def state_update(state):
                    name=names.get(state.key)
                    if name not in REQUIRED:return
                    value=getattr(state,'state',None)
                    if isinstance(value,float) and not math.isfinite(value):value=None
                    if name=='Home Assistant Sun Elevation' and value is not None and value!=self.values.get(name):
                        self.imports.append({'utc':utc(),'elapsed_s':round(time.monotonic()-self.clock,3),'elevation':value})
                    if value!=self.values.get(name):self.changed[name]=time.monotonic()
                    self.values[name]=value;self.updated[name]=time.monotonic()
                client.subscribe_states(state_update)
                await self.ready()
                return
            except Exception as error:
                await client.disconnect(force=True)
                if time.monotonic()>=deadline or isinstance(error,RuntimeError):raise
                await asyncio.sleep(2)

    async def ready(self):
        deadline=time.monotonic()+90
        while time.monotonic()<deadline:
            v=self.values
            if REQUIRED.issubset(v) and all(v[n] is not None for n in REQUIRED):
                if v['Home Assistant Sun State'] in ('above_horizon','below_horizon') and v['Home Assistant Import Count']>=1:
                    if v['Home Assistant State Age']<=1500 and v['Home Assistant Connected']:
                        self.check()
                        return
            if self.lost.is_set():raise ConnectionError('API lost while awaiting initial state')
            await asyncio.sleep(.25)
        raise TimeoutError('Home Assistant imports/diagnostics did not become ready')

    def check(self):
        if self.lost.is_set():raise ConnectionError('Unexpected API disconnect')
        v=self.values
        if not REQUIRED.issubset(v) or any(v[n] is None for n in REQUIRED):raise RuntimeError('A diagnostic has no valid state')
        if not v['Display Guards']:raise RuntimeError('Framebuffer guard failure')
        if v['Pixel Stall Windows'] or v['Timing Stall Windows']:raise RuntimeError('Display FIFO stall observed')
        if not v['API Connected']:raise RuntimeError('API connection status is false')
        if not v['Home Assistant Connected']:raise RuntimeError('Home Assistant client disconnected')
        if v['Home Assistant State Age']>1500:raise RuntimeError('Home Assistant source is stale')
        if v['Home Assistant Sun State'] not in ('above_horizon','below_horizon'):raise RuntimeError('Invalid Home Assistant Sun state')
        if v['Free Heap']<=0:raise RuntimeError('Invalid free heap')
        now=time.monotonic()
        for name in ('Uptime','Display Frames','Display Renders'):
            if now-self.changed.get(name,now)>35:raise RuntimeError('Liveness counter stopped: '+name)
        for name in REQUIRED-{'Reset Reason','Home Assistant Sun State','Home Assistant Sun Elevation','Display Guards','API Connected','Home Assistant Connected'}:
            if now-self.updated[name]>35:raise RuntimeError('Diagnostic publication stalled: '+name)

    async def sample(self):
        self.check()
        start=time.perf_counter()
        await asyncio.wait_for(self.client.device_info(),5)
        latency=(time.perf_counter()-start)*1000
        self.rpc_ms.append(latency)
        row={'elapsed_s':round(time.monotonic()-self.clock,3),'rpc_ms':round(latency,3),**self.values}
        if self.samples and row['Uptime']<self.samples[-1]['Uptime']:raise RuntimeError('Unexpected device reboot')
        self.samples.append(row)
        return row

    def save(self):
        self.output.parent.mkdir(parents=True,exist_ok=True)
        data=dict(self.result,finished_utc=utc(),samples=self.samples,ha_elevation_changes=self.imports)
        self.output.write_text(json.dumps(data,indent=2,allow_nan=False)+'\n')

    async def preflight(self):
        await self.connect()
        await asyncio.sleep(12)
        before=await self.sample()
        button=next(e for e in self.entities if e.name=='Reconnect WiFi')
        cycle_started=time.monotonic()
        self.client.button_command(button.key)
        await asyncio.wait_for(self.lost.wait(),20)
        await self.client.disconnect(force=True)
        await asyncio.sleep(7)
        await self.connect()
        deadline=time.monotonic()+90
        while self.values['Home Assistant Import Count']<=before['Home Assistant Import Count']:
            if time.monotonic()>deadline:raise TimeoutError('No fresh Home Assistant import after Wi-Fi rejoin')
            await asyncio.sleep(.5)
        recovery_seconds=time.monotonic()-cycle_started
        await asyncio.sleep(12)
        after=await self.sample()
        if after['Uptime']<=before['Uptime'] or after['Display Frames']<=before['Display Frames']:
            raise RuntimeError('Display/uptime did not advance through Wi-Fi interruption')
        self.result.update(passed=True,test='controlled_wifi_reconnect',recovery_seconds=round(recovery_seconds,3),
                           uptime_continuity=True,fresh_ha_import_after_rejoin=True)

    async def soak(self, seconds):
        await self.connect()
        self.clock=time.monotonic()
        self.samples.clear();self.imports.clear()
        self.result.update(started_utc=utc(),test='combined_continuous_soak',requested_seconds=seconds)
        await self.sample()
        initial=dict(self.values)
        reconnected=False
        last_progress=-60
        end=self.clock+seconds
        while time.monotonic()<end:
            await asyncio.sleep(min(10,max(0,end-time.monotonic())))
            row=await self.sample()
            elapsed=time.monotonic()-self.clock
            if not reconnected and elapsed>=seconds/2:
                before=dict(self.values)
                await self.client.disconnect(force=True)
                started=time.monotonic()
                await self.connect()
                if self.values['Uptime']<before['Uptime']:raise RuntimeError('Device reset across observer reconnect')
                self.result['observer_reconnect']={'elapsed_s':round(elapsed,3),'seconds':round(time.monotonic()-started,3),'uptime_continuity':True}
                reconnected=True
            if elapsed-last_progress>=55:
                print(json.dumps({'elapsed_s':round(elapsed,1),'heap':row['Free Heap'],'frames':row['Display Frames'],
                                  'imports':row['Home Assistant Import Count'],'rpc_ms':row['rpc_ms']}),flush=True)
                self.save();last_progress=elapsed
        elapsed=time.monotonic()-self.clock
        if elapsed<seconds:raise RuntimeError('Observation shorter than requested duration')
        final=self.values
        if final['Display Frames']<=initial['Display Frames'] or final['Display Renders']<=initial['Display Renders']:
            raise RuntimeError('Display counters did not advance')
        if final['Home Assistant Import Count']-initial['Home Assistant Import Count']<2 and seconds>=3600:
            raise RuntimeError('Insufficient repeated Home Assistant imports')
        timings=sorted(self.rpc_ms)
        self.result.update(passed=True,observed_seconds=round(elapsed,3),
            api_rpc_count=len(timings),rpc_median_ms=round(statistics.median(timings),3),
            rpc_p95_ms=round(timings[math.ceil(.95*len(timings))-1],3),rpc_max_ms=round(max(timings),3),
            free_heap_min=min(s['Free Heap'] for s in self.samples),free_heap_max=max(s['Free Heap'] for s in self.samples),
            max_loop_time_ms=max(s['Loop Time'] for s in self.samples),
            max_render_us=max(s['Max Render Time'] for s in self.samples),
            ha_imports_advanced=final['Home Assistant Import Count']-initial['Home Assistant Import Count'],
            unexpected_api_disconnects=0,unexpected_device_reboots=0)


async def run(args):
    monitor=Monitor(args.host,args.output)
    try:
        if args.preflight:await monitor.preflight()
        else:await monitor.soak(args.seconds)
    except Exception as error:
        monitor.result.update(passed=False,error_type=type(error).__name__,error=str(error))
        raise
    finally:
        monitor.save()
        if monitor.client:await monitor.client.disconnect(force=True)
    print(json.dumps(monitor.result),flush=True)


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('host')
    parser.add_argument('--seconds',type=int,default=3600)
    parser.add_argument('--preflight',action='store_true')
    parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args()
    if args.seconds<60:parser.error('Use at least 60 seconds; one-hour validation requires 3600')
    asyncio.run(run(args))


if __name__=='__main__':main()
