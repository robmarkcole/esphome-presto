#!/usr/bin/env python3
"""Observe the real Presto UI and HA round trips; emits no control requests."""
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

HEALTH={'Uptime','Free Heap','Loop Time','Display Frames','Display Renders','Display Guards',
        'Pixel Stall Windows','Timing Stall Windows','Touch Bus Errors','Touch Bus Max Time',
        'Home Assistant Connected','Home Assistant Sun State','Home Assistant Sun Elevation',
        'UI Test State','UI Requests','UI Acknowledgements','UI Timeouts','UI Cancellations',
        'UI Last Ack Time','UI Ready','UI Pending'}
WATCH={'UI Test State','UI Requests','UI Acknowledgements','UI Timeouts','UI Cancellations',
       'UI Last Ack Time','UI Ready','UI Pending','UI Test Action','Home Assistant Connected'}

def utc():return datetime.now(timezone.utc).isoformat()

async def run(args):
    key=yaml.safe_load((Path(__file__).resolve().parents[1]/'secrets.yaml').read_text())['api_encryption_key']
    client=APIClient(args.host,6053,'',noise_psk=key,client_info='Presto UI verification')
    start=time.monotonic();values={};events=[];samples=[];lost=asyncio.Event()
    result={'started_utc':utc(),'passed':False,'test':'physical_ui_bidirectional_observation'}
    def save():
        args.output.parent.mkdir(parents=True,exist_ok=True)
        args.output.write_text(json.dumps(dict(result,finished_utc=utc(),samples=samples,events=events),indent=2,allow_nan=False)+'\n')
    async def stopped(expected):
        if not expected:lost.set()
    try:
        await client.connect(on_stop=stopped,login=True,log_errors=False)
        info=await client.device_info()
        if info.name!='presto-baseline':raise RuntimeError('Unexpected device')
        entities,_=await client.list_entities_services();names={e.key:e.name for e in entities}
        if not HEALTH.issubset(names.values()):raise RuntimeError('UI diagnostics missing')
        def update(state):
            name=names.get(state.key)
            if name not in HEALTH|WATCH:return
            value=getattr(state,'state',getattr(state,'event_type',None))
            if isinstance(value,float) and not math.isfinite(value):value=None
            changed=value!=values.get(name) or name=='UI Test Action'
            values[name]=value
            if changed and name in WATCH:events.append({'utc':utc(),'elapsed_s':round(time.monotonic()-start,3),'name':name,'value':value})
        client.subscribe_states(update)
        deadline=time.monotonic()+90
        while not HEALTH.issubset(values) or values.get('UI Test State') not in ('on','off'):
            if lost.is_set() or time.monotonic()>deadline:raise RuntimeError('UI state not ready')
            await asyncio.sleep(.25)
        while not args.stop_file.exists():
            if time.monotonic()-start>args.max_seconds:raise TimeoutError('Observation stop file not received')
            if lost.is_set():raise ConnectionError('Unexpected API disconnect')
            if not values['Display Guards'] or not values['Home Assistant Connected']:raise RuntimeError('Display/HA health failed')
            if any(values[n] for n in ('Pixel Stall Windows','Timing Stall Windows','Touch Bus Errors')):raise RuntimeError('Display stall or touch bus error')
            before=time.perf_counter();await asyncio.wait_for(client.device_info(),5)
            row={'elapsed_s':round(time.monotonic()-start,3),'rpc_ms':round((time.perf_counter()-before)*1000,3),**values}
            if samples and row['Uptime']<samples[-1]['Uptime']:raise RuntimeError('Device reboot')
            if len(samples)>=7 and row['Display Frames']<=samples[-7]['Display Frames']:raise RuntimeError('Display stopped')
            samples.append(row);save();await asyncio.sleep(2)
        if len(samples)<30:raise RuntimeError('Need at least 60 seconds of observation')
        if values['UI Requests']<2:raise RuntimeError('Need at least two real touch requests')
        event_types={e['value'] for e in events if e['name']=='UI Test Action'}
        if not {'turn_on','turn_off'}.issubset(event_types):raise RuntimeError('Both native UI request types must be observed')
        if values['UI Pending'] or values['UI Requests']!=values['UI Acknowledgements']:raise RuntimeError('A touch request was not acknowledged')
        if values['UI Timeouts']:raise RuntimeError('UI response timeout observed')
        result.update(passed=True,observed_seconds=round(time.monotonic()-start,3),api_probes=len(samples),
                      rpc_median_ms=round(statistics.median(s['rpc_ms'] for s in samples),3),
                      rpc_max_ms=max(s['rpc_ms'] for s in samples),free_heap_min=min(s['Free Heap'] for s in samples),
                      ui_requests=values['UI Requests'],ui_acknowledgements=values['UI Acknowledgements'],
                      ui_cancellations=values['UI Cancellations'],ui_timeouts=values['UI Timeouts'])
    except Exception as error:
        result.update(error_type=type(error).__name__,error=str(error));raise
    finally:
        save();await client.disconnect(force=True)
    print(json.dumps(result),flush=True)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('host');p.add_argument('--output',type=Path,required=True)
    p.add_argument('--stop-file',type=Path,required=True);p.add_argument('--max-seconds',type=int,default=1800)
    args=p.parse_args()
    if args.stop_file.exists():p.error('Choose a stop file that does not already exist')
    asyncio.run(run(args))

if __name__=='__main__':main()
