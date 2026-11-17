#!/usr/bin/env python3
"""Check the physical five-target touch protocol from sanitized USB telemetry."""
import argparse
import json
from pathlib import Path
import re

EVENT = re.compile(r'TOUCH event=(DOWN|MOVE|UP) ms=(\d+)(?: id=(\d+) raw=(\d+)/(\d+))? xy=(\d+)/(\d+) d=(\d+) m=(\d+) u=(\d+)')
TARGETS = [('TL',16,16),('TR',223,16),('CENTRE',120,120),('BL',16,223),('BR',223,223)]


def analyse(text):
    events=[]; gestures=[]; active=None; errors=[]
    counts={"DOWN":0,"MOVE":0,"UP":0}
    if "Failed to read" in text or "TOUCH_BUS error=" in text:
        errors.append("Touch bus/parser error in capture")
    for match in EVENT.finditer(text):
        e,ms,ident,rx,ry,x,y,d,m,u=match.groups()
        counts[e]+=1
        if [int(d),int(m),int(u)] != [counts['DOWN'],counts['MOVE'],counts['UP']]:
            errors.append('Event counters do not match captured stream')
        row={'event':e,'ms':int(ms),'x':int(x),'y':int(y)}
        if rx is not None:
            row.update(raw_x=int(rx),raw_y=int(ry),id=int(ident))
            if not (0<=row['raw_x']<480 and 0<=row['raw_y']<480):errors.append('Raw point outside physical panel')
            if abs(row['x']-row['raw_x']/2)>1 or abs(row['y']-row['raw_y']/2)>1:errors.append('Unexpected coordinate scaling/transform')
        if not (0<=row['x']<240 and 0<=row['y']<240):errors.append('Logical point outside framebuffer')
        if events and row['ms']<events[-1]['ms']:errors.append('Device reset during touch protocol')
        events.append(row)
        if e=='DOWN':
            if active is not None:errors.append('DOWN without preceding UP')
            active=[row]
        elif e=='MOVE':
            if active is None:errors.append('MOVE outside a gesture')
            else:active.append(row)
        elif active is None:errors.append('UP without DOWN')
        else:
            active.append(row);gestures.append(active);active=None
    if active is not None:errors.append('Touch left pressed at end of capture')
    if len(gestures)<21:errors.append(f'Expected at least 21 gestures, found {len(gestures)}')
    targets=[]
    for label,x,y in TARGETS:
        group=[g for g in gestures if abs(g[0]['x']-x)<=20 and abs(g[0]['y']-y)<=20]
        taps=[g for g in group if g[-1]['ms']-g[0]['ms']<1000 and len(g)==2]
        holds=[g for g in group if g[-1]['ms']-g[0]['ms']>=1000
               and all(abs(e['x']-x)<=25 and abs(e['y']-y)<=25 for e in g)]
        moving_holds=[g for g in holds if len(g)>=4]
        region_moves=[e for e in events if e['event']=='MOVE' and abs(e['x']-x)<=25 and abs(e['y']-y)<=25]
        if len(taps)<3:errors.append(label+': fewer than three short taps')
        if not holds:errors.append(label+': no hold of at least one second')
        if len(region_moves)<2:errors.append(label+': insufficient MOVE events within target region')
        targets.append({'target':label,'expected_xy':[x,y],'tap_down_xy':[[g[0]['x'],g[0]['y']] for g in taps],
                        'holds':[{'ms':g[-1]['ms']-g[0]['ms'],'moves':len(g)-2,'down_xy':[g[0]['x'],g[0]['y']]} for g in holds],
                        'move_events_within_25px':len(region_moves),
                        'held_movement_observed':bool(moving_holds),
                        'passed':len(taps)>=3 and bool(holds) and len(region_moves)>=2})
    routes=[]
    for index,gesture in enumerate(gestures):
        cursor=0;visited=[]
        for label,x,y in [TARGETS[0],TARGETS[1],TARGETS[4],TARGETS[3],TARGETS[2]]:
            found=next((j for j in range(cursor,len(gesture)) if abs(gesture[j]['x']-x)<=25 and abs(gesture[j]['y']-y)<=25),None)
            if found is None:break
            visited.append(label);cursor=found+1
        if len(visited)==5:routes.append({'gesture':index+1,'visited':visited,'moves':len(gesture)-2})
    if not routes:errors.append('No continuous drag visited all five targets in order')
    return {'passed':not errors,'errors':sorted(set(errors)),'gestures':len(gestures),
            'downs':sum(e['event']=='DOWN' for e in events),'moves':sum(e['event']=='MOVE' for e in events),
            'ups':sum(e['event']=='UP' for e in events),'targets':targets,'continuous_drag_routes':routes,
            'events':events}


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('log',type=Path);args=parser.parse_args()
    result=analyse(args.log.read_text());print(json.dumps(result,indent=2))
    if not result['passed']:raise SystemExit(1)


if __name__=='__main__':main()
