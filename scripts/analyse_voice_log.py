#!/usr/bin/env python3
"""Summarise real Assist imports, display paints and release-only navigation."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re
import statistics

def analyse(path):
    boots=[]
    current=None
    for raw in path.read_text(errors='replace').splitlines():
        line=re.sub(r'\x1b\[[0-9;]*m','',raw)
        match=re.search(r'VOICE_(IMPORT|RENDER|NAV|CONNECTION) ms=(\d+) (.*)',line)
        if not match:continue
        kind,ms,tail=match.groups();ms=int(ms)
        if current is None or ms<current['last_ms']:
            current={'imports':[],'renders':[],'navigation':[],'connections':[],'last_ms':0};boots.append(current)
        current['last_ms']=ms
        row=dict(re.findall(r'(\w+)=([^ ]+)',tail));row['ms']=ms
        for key in ('imports','transitions','seen','count','latency_us','connected'):
            if key in row:row[key]=int(row[key])
        current[{'IMPORT':'imports','RENDER':'renders','NAV':'navigation','CONNECTION':'connections'}[kind]].append(row)
    for boot in boots:
        boot['state_counts']=dict(Counter(r['state'] for r in boot['imports']))
        boot['rendered_state_counts']=dict(Counter(r['view'] for r in boot['renders']))
        latencies=[r['latency_us'] for r in boot['renders']]
        boot['max_import_to_render_us']=max(latencies,default=None)
        boot['median_import_to_render_us']=statistics.median(latencies) if latencies else None
        rendered={r['imports'] for r in boot['renders']}
        boot['imports_without_own_render']=[r['imports'] for r in boot['imports'] if r['imports'] not in rendered]
        sessions=complete=0;phases=set()
        for row in boot['imports']:
            state=row['state']
            if state=='listening':phases={'listening'}
            elif state in ('processing','responding') and phases:phases.add(state)
            elif state=='idle' and phases:
                sessions+=1
                if phases=={'listening','processing','responding'}:complete+=1
                phases=set()
        boot['listening_to_idle_sessions']=sessions
        boot['sessions_with_all_pipeline_states']=complete
    if not boots:raise ValueError('No voice records found')
    return {'boots':boots,'latency_scope':'ESPHome state-import callback to completed display drawing; excludes HA/network and physical scanout delay'}

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('log',type=Path);parser.add_argument('--output',type=Path,required=True)
    args=parser.parse_args();args.output.write_text(json.dumps(analyse(args.log),indent=2)+'\n')
