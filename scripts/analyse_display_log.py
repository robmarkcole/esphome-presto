#!/usr/bin/env python3
"""Validate the Presto display's USB telemetry and summarize each boot segment."""
import argparse
import json
from pathlib import Path
import re

ANSI = re.compile(r'\x1b\[[0-9;]*m')
SCAN = re.compile(
    r'SCAN uptime_ms=(\d+) frames=(\d+) renders=(\d+) fps=([\d.]+) guards=(\w+) '
    r'pixel_stall_windows=(\d+) timing_stall_windows=(\d+) heap=(\d+) max_render_us=(\d+) '
    r'fb=(0x[0-9a-fA-F]+) sm=(\d+)/(\d+) dma=(\d+)/(\d+)')


def analyse(text, min_soak, expected_boots):
    text = ANSI.sub('', text)
    boots = []
    for match in SCAN.finditer(text):
        x = match.groups()
        sample = dict(zip(('uptime_ms','frames','renders'), map(int,x[:3])))
        sample.update(fps=float(x[3]), guards=x[4], pixel_stall_windows=int(x[5]),
                      timing_stall_windows=int(x[6]), heap_bytes=int(x[7]), max_render_us=int(x[8]),
                      framebuffer=int(x[9],16), timing_sm=int(x[10]), pixel_sm=int(x[11]),
                      pixel_dma=int(x[12]), reload_dma=int(x[13]))
        if not boots or sample['uptime_ms'] < boots[-1][-1]['uptime_ms']:
            boots.append([])
        boots[-1].append(sample)
    if len(boots) != expected_boots:
        raise ValueError(f'Expected {expected_boots} boot segments, found {len(boots)}')
    summaries = []
    for samples in boots:
        if len(samples) < 2:
            raise ValueError('Each boot must have at least two telemetry samples')
        for a,b in zip(samples,samples[1:]):
            if not (b['uptime_ms'] > a['uptime_ms'] and b['frames'] > a['frames'] and b['renders'] > a['renders']):
                raise ValueError('Uptime, scanout or rendering did not advance')
        for x in samples:
            if x['guards'] != 'OK' or x['pixel_stall_windows'] or x['timing_stall_windows']:
                raise ValueError('Buffer guard failure or FIFO stall observed')
            if not 0x20000000 <= x['framebuffer'] <= 0x20080000 - 115200:
                raise ValueError('Framebuffer is outside main SRAM')
        a,b = samples[0],samples[-1]
        seconds=(b['uptime_ms']-a['uptime_ms'])/1000
        scan_hz=(b['frames']-a['frames'])/seconds
        if not 50 <= scan_hz <= 65:
            raise ValueError(f'Unexpected scanout rate: {scan_hz}')
        summaries.append({
            'samples':len(samples),'first_uptime_ms':a['uptime_ms'],'last_uptime_ms':b['uptime_ms'],
            'observed_seconds':seconds,'scan_frames_advanced':b['frames']-a['frames'],
            'render_frames_advanced':b['renders']-a['renders'],
            'scan_rate_hz':round(scan_hz,3),'render_rate_hz':round((b['renders']-a['renders'])/seconds,3),
            'minimum_free_heap_bytes':min(x['heap_bytes'] for x in samples),
            'maximum_free_heap_bytes':max(x['heap_bytes'] for x in samples),
            'maximum_render_wall_time_us':max(x['max_render_us'] for x in samples),
            'all_guards_ok':True,'pixel_stall_windows':0,'timing_stall_windows':0,
            'framebuffer_addresses':sorted({hex(x['framebuffer']) for x in samples}),
            'pio':1,'timing_sm':a['timing_sm'],'pixel_sm':a['pixel_sm'],
            'pixel_dma':a['pixel_dma'],'reload_dma':a['reload_dma']})
    if summaries[0]['observed_seconds'] < min_soak:
        raise ValueError(f'First boot needs at least {min_soak} seconds of observations')
    return {'passed':True,'expected_boot_segments':expected_boots,
            'serial_disconnects':text.count('MONITOR: USB disconnected'),
            'boot_segments':summaries}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path)
    parser.add_argument('--min-soak-seconds',type=float,default=300)
    parser.add_argument('--expected-boots',type=int,default=1)
    args=parser.parse_args()
    try:
        result=analyse(args.log.read_text(),args.min_soak_seconds,args.expected_boots)
    except ValueError as error:
        parser.exit(1,str(error)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':
    main()
