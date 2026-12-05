#!/usr/bin/env python3
"""Build read-only runtime bootstrap: full name index, selected original payloads."""
import argparse
import hashlib
import json
from pathlib import Path
import struct
from inspect_package import index_package,decoder


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('package',type=Path);ap.add_argument('--decoder',required=True)
    ap.add_argument('--output',type=Path,required=True)
    args=ap.parse_args();data=args.package.read_bytes();entries=index_package(data)[2];decode=decoder(args.decoder)
    resident={'.car','.mapinfo','.roadtypes','.surfaces','.env','.senv','.ent','.font','.cfg','.url','.road'}
    output=bytearray(b'RLR1'+struct.pack('<I',len(entries)));hashes={};count=0
    for e in entries:
        name=e['name'].encode('mac_roman')
        payload=None
        if Path(e['name']).suffix in resident or e['name']=='credits.txt' or e['name'].endswith('.sredlog'):
            payload=decode(data[e['offset']:e['offset']+e['packed']],e['unpacked']);count+=1
            hashes[e['name']]=hashlib.sha256(payload).hexdigest()
        output+=struct.pack('<III',len(name),e['unpacked'],len(payload) if payload is not None else 0xffffffff)+name
        if payload is not None:output+=payload
    args.output.parent.mkdir(parents=True,exist_ok=True);args.output.write_bytes(output)
    args.output.with_suffix('.json').write_text(json.dumps(dict(version=1,indexed=len(entries),resident=count,
        bytes=len(output),package_sha256=hashlib.sha256(data).hexdigest(),asset_hashes=hashes),sort_keys=True,indent=2)+'\n')
    print(f'Runtime bootstrap: {len(entries)} names, {count} original payloads, {len(output):,} bytes')


if __name__=='__main__':main()
