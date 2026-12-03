#!/usr/bin/env python3
"""Short AI/car-impact regression plus full-lap acceptance, not lockstep replay."""
import math
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
def traces(command):
    p=subprocess.run(command,cwd=root,capture_output=True,text=True,check=True)
    samples={};laps={}
    for line in p.stdout.splitlines():
        tag,*parts=line.split('|')
        if tag in ('AI','CARIMPACT'):
            name,tick,*values=parts;samples[tag,name,tick]=list(map(float,values))
        elif tag=='LAP':
            name,*values=parts;laps[name]=list(map(float,values))
    if len(samples)!=21 or len(laps)!=14:raise RuntimeError('Missing AI samples')
    return samples,laps
a,al=traces(['build/native/ai_runtime_test','build/web/assets/runtime.rlbin','--trace'])
b,bl=traces(['node','build/wasm-tests/ai_runtime.cjs','/runtime.rlbin','--trace'])
if a.keys()!=b.keys() or al.keys()!=bl.keys():raise RuntimeError('AI sample keys differ')
maximum=0
for key,values in a.items():
    for field,(x,y) in enumerate(zip(values,b[key],strict=True)):
        maximum=max(maximum,abs(x-y))
        absolute=(.25 if field<9 else .15) if key[0]=='AI' and field>=6 else .003
        if not math.isclose(x,y,abs_tol=absolute,rel_tol=0):raise RuntimeError(f'AI sample mismatch {key} field {field}: {x} vs {y}')
# Full laps are separate acceptance runs. Their controllers are threshold-driven;
# do not imply crash/long-race lockstep from passing short traces.
max_time=0
for key,values in al.items():
    x,y=values,bl[key]
    if x[-1]!=0 or y[-1]!=0:raise RuntimeError('Unexpected recovery in full-lap fixture')
    max_time=max(max_time,abs(x[1]-y[1]))
    if abs(x[1]-y[1])>5:raise RuntimeError(f'Full-lap time regression {key}: {x[1]} vs {y[1]}')
print(f'PASS: 20 two-car AI snapshots + car impact native/wasm, max component difference {maximum:.6g}; 14 full-lap/soak fixtures, max total-time difference {max_time:.6g} s')
