#!/usr/bin/env python3
"""Validate guarded writer ordering and display recovery in the maintenance USB trace."""
import argparse
import json
from pathlib import Path
import re
from analyse_display_log import analyse as display_analyse


def analyse(text,expected_boots):
    text=re.sub(r'\x1b\[[0-9;]*m','',text)
    display=display_analyse(text,5,expected_boots)
    paused=False;last_uptime=None;pauses=[];commits=[];resumes=[];saves=0;ota_starts=0;ota_ends=0;ota_errors=[];errors=[]
    for line in text.splitlines():
        if 'MONITOR: USB disconnected' in line:paused=False
        m=re.search(r'SCAN uptime_ms=(\d+)',line)
        if m:
            uptime=int(m[1])
            if last_uptime is not None and uptime<last_uptime:paused=False
            if paused:errors.append('Normal scan telemetry ran while flash pause was active')
            last_uptime=uptime
        m=re.search(r'FLASH_DISPLAY_PAUSED reason=(\S+) frames=(\d+) dma_busy=(\d)/(\d)',line)
        if m:
            reason,frames,pixel,reload=m.groups()
            if pixel!='0' or reload!='0':errors.append('Display DMA was not idle before flash')
            paused=True;pauses.append({'reason':reason,'frames':int(frames),'display_dma_idle':pixel==reload=='0'})
        if '[preferences:' in line and 'Saving' in line:
            saves+=1
            if not paused:errors.append('Preference sync without display pause')
        m=re.search(r'PERSIST_COMMIT value=(\d+) ok=(\d) write_us=(\d+) scanning=(\d)',line)
        if m:
            value,ok,micros,scanning=map(int,m.groups())
            if not paused or not ok or scanning:errors.append('Invalid guarded runtime commit')
            commits.append({'value':value,'ok':bool(ok),'write_us':micros,'scanning':bool(scanning)})
        m=re.search(r'FLASH_RESUME_PRIMING latches=0x([0-9a-fA-F]+) frames_advanced=(\d+)',line)
        if m:
            latches=int(m[1],16);frames=int(m[2])
            if latches or frames<2:errors.append('Unexpected resume priming observation')
            resumes.append({'priming_stall_latches':latches,'frames_advanced':frames})
        if 'FLASH_DISPLAY_RESUMED' in line:
            if not paused or 'guards=OK' not in line:errors.append('Invalid display resume')
            paused=False
        if 'FLASH_OTA_BEGIN' in line:
            ota_starts+=1
            if not paused or 'scanning=0' not in line:errors.append('OTA started without display pause')
        if 'FLASH_OTA_END' in line:
            ota_ends+=1
            if not paused or 'scanning=0' not in line:errors.append('OTA completion resumed too early')
        m=re.search(r'FLASH_OTA_ERROR code=(\d+) guarded=(\d)',line)
        if m:
            code,guarded=map(int,m.groups());ota_errors.append({'code':code,'guarded':bool(guarded)})
            if guarded and not paused:errors.append('OTA abort cleanup without display pause')
        if 'Failed to read' in line or 'TOUCH_BUS error=' in line or 'UI_TIMEOUT' in line:
            errors.append('Touch/UI error in maintenance run')
    if not commits or len(commits)!=len(resumes):errors.append('Missing runtime commit/resume pairing')
    if ota_starts!=3 or ota_ends!=2 or not any(e['guarded'] for e in ota_errors):errors.append('Expected two completed OTA transfers and one guarded interruption')
    return {'passed':not errors,'errors':sorted(set(errors)),'display':display,'display_pauses':pauses,
            'preference_sync_log_count':saves,'runtime_commits':commits,'runtime_resumes':resumes,
            'ota_starts':ota_starts,'ota_completions':ota_ends,'ota_errors':ota_errors}


def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('log',type=Path);p.add_argument('--expected-boots',type=int,required=True);args=p.parse_args()
    result=analyse(args.log.read_text(),args.expected_boots);print(json.dumps(result,indent=2))
    if not result['passed']:raise SystemExit(1)


if __name__=='__main__':main()
