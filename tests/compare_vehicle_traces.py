#!/usr/bin/env python3
"""Bounded straight-line native/wasm vehicle trajectory regression, not lockstep."""
import math
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]

def traces(command):
    p=subprocess.run(command,cwd=root,capture_output=True,text=True)
    if p.returncode:
        print(p.stdout);print(p.stderr);raise RuntimeError('Vehicle trace run failed')
    rows={}
    for line in p.stdout.splitlines():
        if line.startswith('VEHICLE|'):
            v=line.split('|');rows[(v[1],v[2])]=list(map(float,v[3:]))
    if not rows:raise RuntimeError('No vehicle samples')
    return rows

a=traces(['build/native/vehicle_runtime_test','build/web/assets/runtime.rlbin','--trace'])
b=traces(['node','build/wasm-tests/vehicle_runtime.cjs','/runtime.rlbin','--trace'])
if a.keys()!=b.keys():raise RuntimeError('Vehicle sample keys differ')
maxima=[0.0]*12
for key,values in a.items():
    for i,(x,y) in enumerate(zip(values,b[key],strict=True)):
        maxima[i]=max(maxima[i],abs(x-y))
        # RPM/wheel spin amplify small force differences; bound them separately.
        absolute=.1 if i in (6,9) else .003
        if not math.isclose(x,y,abs_tol=absolute,rel_tol=.0005):
            raise RuntimeError(f'Native/wasm vehicle mismatch {key} field {i}: {x} vs {y}')
print(f'PASS: {len(a)} vehicle snapshots across 3 stock cars; max position difference {max(maxima[:3]):.6g} m, max speed-component difference {max(maxima[3:6]):.6g} m/s')
