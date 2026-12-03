#!/usr/bin/env python3
"""Audit stock asset references using the file fields declared by parser.cpp.

This is a static reference closure, not proof that all runtime-generated names
are present. Records optional variants separately; never contacts asset URLs.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
from build_preview import Bundle
from formats import model,road


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('package',type=Path);ap.add_argument('--decoder',required=True)
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args()
    # Bundle's in-memory reader is shared with the preview, but no assets are written.
    b=Bundle(args.package,args.decoder,args.output.parent)
    parser=(Path(__file__).resolve().parents[2]/'source/parser.cpp').read_text()
    file_fields={x.lower() for x in re.findall(r'TestForFile\("([^"]+)"',parser)}
    roots=['500gt.car','city2.mapinfo','highspeed.mapinfo','sunset.env','test.font']
    pending=list(roots);seen=set();missing=[];edges=[]
    while pending:
        requested=pending.pop()
        try:name=b.resolve(requested)
        except ValueError:
            missing.append(requested);continue
        if name in seen:continue
        seen.add(name);data=b.get(name);refs=[]
        if name.endswith('.mdl'):
            refs=[x['texture'] for x in model(data)['materials'] if x['texture']]
        elif Path(name).suffix in {'.car','.mapinfo','.env','.senv','.ent','.font','.roadtypes','.surfaces','.url','.cfg'}:
            for line in data.decode('mac_roman').splitlines():
                line=line.split(';',1)[0].strip()
                parts=line.split(None,1)
                if len(parts)!=2 or parts[0].lower() not in file_fields:continue
                match=re.match(r'"([^"]*)"',parts[1])
                if match and match[1]:refs.append(match[1])
        elif name.endswith('.road'):road(data)
        for ref in sorted(set(refs)):
            edges.append(dict(source=name,requested=ref))
            pending.append(ref)
    report=dict(roots=roots,package_sha256=hashlib.sha256(b.data).hexdigest(),
                resolved_assets=len(seen),unpacked_bytes=sum(b.entries[n.lower()]['unpacked'] for n in seen),
                missing=sorted(set(missing)),references=edges,asset_hashes=b.used,
                limitations=['Runtime-generated names and indexed texture variants require separate checks.',
                             'Unused stale references may be reported; no stock data is modified.'])
    args.output.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    print(f'Static closure: {len(seen)} assets; missing references: {report["missing"]}')


if __name__=='__main__':main()
