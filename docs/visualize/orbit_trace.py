"""Extract D3 from archived stderr, validating matched Race blocks and scores."""
from pathlib import Path
import re

def read_trace(seed, days):
    trace=[]
    d=dict(rounds=[],race=[[],[]],anchors=[],winners=[])
    for line in (Path(__file__).resolve().parents[1]/'D1'/f'traces/{seed}.txt').read_text().splitlines():
        fields=dict(re.findall(r'(\w+)=([^ ]+)',line))
        if line.startswith('mixture '):
            d=dict(trust=list(map(float,fields['trust'].strip(',').split(','))), rounds=[],race=[[],[]],anchors=[],winners=[])
        if line.startswith('rollout candidate='):
            d['anchors'].append([int(fields['candidate']),int(fields['forecast']),float(fields['robust2'])])
        if line.startswith('wanchor '):
            d['anchor']=int(fields['projected2'])
        if line.startswith('wchain round='):
            jobs=[list(map(int,x)) for x in re.findall(r'(\d+)/(\d+)@(\d+)',line)]
            assert len(jobs)==20 and len(d['rounds'])==int(fields['round'])
            d['rounds'].append(dict(k=int(fields['starts']),start=int(fields['from'].split('/')[0]),jobs=jobs))
        if line.startswith('wchain total'):
            d['ops']=[list(map(int,x.split('/'))) for x in line.split('attempts/accepted/best ')[1].split()][:15]
            d.update({k:int(fields[k]) for k in ('iter','accepted','rescued','to')})
            assert sum(row[0] for row in d['ops'])==d['iter']
            assert sum(row[1] for row in d['ops'])==d['accepted']
        if line.startswith('wtrial '):
            samples=[list(map(int,x.split('/'))) for x in fields['samples'].strip(',').split(',')]
            d['race'][int(fields['phase'])-1].append(dict(id=int(fields['id']),samples=samples))
        if line.startswith('wrace '):
            d['winners'].append(int(fields['chosen']))
        if line.startswith('window day='):
            ix=len(trace)
            assert ix==int(fields['day']) and len(d['rounds'])==2
            d.update({k:int(fields[k]) for k in ('forecast1','projected','winner','roots')})
            assert int(fields['today'])+int(fields['tc2_before'])==days[ix]['scores'][0][1]
            assert len(d['winners'])==(0 if ix==6 else 2)
            for group,actual in zip(d['race'],d['winners']):
                models=[s[0] for s in group[0]['samples']]
                assert models[:3]==[0,1,2] and len(models)*len(group)==20
                for row in group:
                    assert models==[s[0] for s in row['samples']]
                    row['key']=[sum(s[1]>=d['forecast1'] for s in row['samples'])]+[
                        sum(s[i] for s in row['samples'] if s[0] not in (1,2)) for i in (2,3)]
                assert max(group,key=lambda x:x['key'])['id']==actual
            assert not d['winners'] or d['winners'][-1]==d['winner']
            trace.append(d)
            d=dict(rounds=[],race=[[],[]],anchors=[],winners=[])
    assert len(trace)==7
    return trace
