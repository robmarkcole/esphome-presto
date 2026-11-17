#!/usr/bin/env python3
"""Validate physical UI releases, native requests and HA state acknowledgements."""
import argparse
import json
from pathlib import Path
import re
import statistics


def analyse(text):
    text=re.sub(r'\x1b\[[0-9;]*m','',text)
    contacts=[];requests=[];acks=[];states=[];active=None;last_up=None;errors=[]
    if 'UI_TIMEOUT' in text or 'TOUCH_BUS error=' in text or 'Failed to read' in text:
        errors.append('UI timeout or touch bus/parser error')
    for line in text.splitlines():
        m=re.search(r'UI_DOWN ms=(\d+) xy=(\d+)/(\d+) armed=(\d+)',line)
        if m:
            if active is not None:errors.append('Nested contact')
            ms,x,y,armed=map(int,m.groups());active={'down_ms':ms,'xy':[x,y],'armed':bool(armed)}
        m=re.search(r'UI_UP ms=(\d+) requests=(\d+) cancels=(\d+)',line)
        if m:
            if active is None:errors.append('Release without contact');continue
            ms,req,cancel=map(int,m.groups());active.update(up_ms=ms,duration_ms=ms-active['down_ms'],requests_after=req,cancellations_after=cancel)
            contacts.append(active);last_up=active;active=None
        m=re.search(r'UI_REQUEST ms=(\d+) target=(on|off) count=(\d+)',line)
        if m:
            ms,target,count=m.groups();ms=int(ms);count=int(count)
            if active is not None:errors.append('Request emitted before release')
            if not last_up or not last_up['armed'] or not 0<=ms-last_up['up_ms']<=10:
                errors.append('Request not associated with an armed release')
            if count!=len(requests)+1:errors.append('Request counter gap or duplicate')
            row={'ms':ms,'target':target,'count':count,'contact':len(contacts)}
            if last_up is not None:
                if 'request_count' in last_up:errors.append('Multiple requests from one contact')
                last_up['request_count']=count
            requests.append(row)
        m=re.search(r'UI_STATE ms=(\d+) state=(\S+) known=(\d+) pending=(\d+) requests=(\d+) acks=(\d+) ack_ms=(\d+)',line)
        if m:
            ms,state,known,pending,req,ack,latency=m.groups()
            states.append({'ms':int(ms),'state':state,'known':bool(int(known)),'pending':bool(int(pending)),'requests':int(req),'acks':int(ack),'ack_ms':int(latency)})
        m=re.search(r'UI_ACK ms=(\d+) count=(\d+) latency_ms=(\d+)',line)
        if m:
            ms,count,latency=map(int,m.groups())
            if count!=len(acks)+1 or count>len(requests):errors.append('Acknowledgement counter gap/duplicate')
            else:
                req=requests[count-1]
                if abs((ms-req['ms'])-latency)>3:errors.append('ACK latency mismatch')
                if not states or states[-1]['state']!=req['target'] or states[-1]['acks']!=count or states[-1]['pending']:
                    errors.append('ACK lacks matching actual HA state')
            acks.append({'ms':ms,'count':count,'latency_ms':latency})
    if active is not None:errors.append('Contact still active at capture end')
    if not requests or len(requests)!=len(acks):errors.append('Unacknowledged or missing request')
    held=[c for c in contacts if c['duration_ms']>=2000 and 'request_count' in c]
    ignored=[c for c in contacts if 'request_count' not in c]
    if not held:errors.append('No held contact with release-only action captured')
    if not any(c['armed'] for c in ignored):errors.append('No cancelled armed drag captured')
    if not any(not c['armed'] for c in ignored):errors.append('No outside-start ignored contact captured')
    latencies=[a['latency_ms'] for a in acks]
    return {'passed':not errors,'errors':sorted(set(errors)),'contacts':contacts,'requests':requests,'acknowledgements':acks,
            'ha_state_imports':states,'request_count':len(requests),'acknowledgement_count':len(acks),
            'ignored_or_cancelled_contacts':len(ignored),'held_release_only_actions':len(held),
            'ack_median_ms':statistics.median(latencies) if latencies else None,
            'ack_min_ms':min(latencies) if latencies else None,'ack_max_ms':max(latencies) if latencies else None}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);args=p.parse_args()
    result=analyse(args.log.read_text());print(json.dumps(result,indent=2))
    if not result['passed']:raise SystemExit(1)


if __name__=='__main__':main()
