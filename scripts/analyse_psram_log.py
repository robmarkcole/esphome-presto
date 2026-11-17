#!/usr/bin/env python3
"""Summarise SRAM/PSRAM scanout evidence without copying raw network logs."""
import argparse
import json
from pathlib import Path
import re

def analyse(path):
    segments = []
    passes = []
    for raw in path.read_text(errors='replace').splitlines():
        line = re.sub(r'\x1b\[[0-9;]*m', '', raw)
        if 'PSRAM_PASS ' in line:
            passes.append({k: int(v) for k, v in re.findall(r'(\w+)=(\d+)', line)})
        if 'SCAN uptime_ms=' not in line:
            continue
        fields = dict(re.findall(r'(\w+)=([^ ]+)', line))
        sample = {k: int(fields[k]) for k in ('uptime_ms', 'frames', 'renders', 'pixel_stall_windows', 'timing_stall_windows', 'heap', 'max_render_us')}
        sample.update(fps=float(fields['fps']), guards=fields['guards'], fb=fields['fb'])
        if not segments or sample['uptime_ms'] <= segments[-1][-1]['uptime_ms'] or sample['fb'] != segments[-1][-1]['fb']:
            segments.append([])
        segments[-1].append(sample)
    summaries = []
    for samples in segments:
        summaries.append({
            'first': samples[0], 'last': samples[-1], 'samples': len(samples),
            'seconds_between_reports': (samples[-1]['uptime_ms'] - samples[0]['uptime_ms']) / 1000,
            'min_heap': min(s['heap'] for s in samples),
            'min_fps': min(s['fps'] for s in samples[1:] or samples),
            'max_fps': max(s['fps'] for s in samples[1:] or samples),
            'guards_always_ok': all(s['guards'] == 'OK' for s in samples),
            'frames_always_advance': all(b['frames'] > a['frames'] for a, b in zip(samples, samples[1:])),
            'renders_always_advance': all(b['renders'] > a['renders'] for a, b in zip(samples, samples[1:])),
        })
    if not summaries:
        raise ValueError('No SCAN reports found')
    return {'segments': summaries, 'psram_pass_reports': passes}

if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    args.output.write_text(json.dumps(analyse(args.log), indent=2) + '\n')
