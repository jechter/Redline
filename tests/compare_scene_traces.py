#!/usr/bin/env python3
"""Compare controlled stock scenery impacts and original lap-rule fixtures."""
import math
from pathlib import Path
import subprocess
root=Path(__file__).resolve().parents[1]
def traces(command):
    p=subprocess.run(command,cwd=root,capture_output=True,text=True,check=True)
    rows={}
    for line in p.stdout.splitlines():
        if line.startswith(('SCENERY|','RACE|')):
            tag,name,*values=line.split('|');rows[tag,name]=list(map(float,values))
    if len(rows)!=3:raise RuntimeError('Missing scene/session samples')
    return rows
a=traces(['build/native/scene_session_test','build/web/assets/runtime.rlbin','--trace'])
b=traces(['node','build/wasm-tests/scene_session.cjs','/runtime.rlbin','--trace'])
if a.keys()!=b.keys():raise RuntimeError('Sample keys differ')
maximum=0
for key,values in a.items():
    for x,y in zip(values,b[key],strict=True):
        maximum=max(maximum,abs(x-y))
        if not math.isclose(x,y,abs_tol=.003 if key[0]=='SCENERY' else 1e-5,rel_tol=0):
            raise RuntimeError(f'Scene/session mismatch {key}: {x} vs {y}')
print(f'PASS: fixed/movable stock impacts and one-lap timing native/wasm; max field difference {maximum:.6g}')
