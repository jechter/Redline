#!/usr/bin/env python3
"""Compare native/wasm original road/contact results, not bitwise determinism."""
import math
from pathlib import Path
import subprocess

root=Path(__file__).resolve().parents[1]

def traces(command):
    result=subprocess.run(command,cwd=root,capture_output=True,text=True)
    if result.returncode:
        print(result.stdout);print(result.stderr)
        raise RuntimeError(f'Trace command failed: {command[0]}')
    rows={}
    for line in result.stdout.splitlines():
        if line.startswith('TRACE|'):
            parts=line.split('|');rows[(parts[1],parts[2])]=list(map(float,parts[3:]))
    if not rows:raise RuntimeError('No road traces produced')
    return rows

native=traces(['build/native/road_runtime_test','build/web/assets/runtime.rlbin','--trace'])
wasm=traces(['node','build/wasm-tests/road_runtime.cjs','/runtime.rlbin','--trace'])
if native.keys()!=wasm.keys():raise RuntimeError('Road trace key mismatch')
maximum=0
for key,values in native.items():
    for a,b in zip(values,wasm[key],strict=True):
        if not math.isclose(a,b,abs_tol=1e-3,rel_tol=1e-4):
            raise RuntimeError(f'Native/wasm mismatch at {key}: {a} versus {b}')
        maximum=max(maximum,abs(a-b))
print(f'PASS: {len(native)} native/wasm road-contact/racing-line/speed samples; max absolute difference {maximum:.6g}')
