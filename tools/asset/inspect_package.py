#!/usr/bin/env python3
"""Validate/index a Redline package; optionally decode/hash all entries.

Uses an explicitly supplied shared library built from lzrw3a.cpp. Does not
extract game assets or embed copyrighted payloads in the report.
"""
import argparse
import collections
import ctypes
import hashlib
import json
from pathlib import Path
import struct


def index_package(data):
    if len(data) < 24 or data[:8] != b'R3Dl1n3\0':
        raise ValueError('invalid package header')
    count, replace, _, _ = struct.unpack_from('>4I', data, 8)
    end = 24 + count * 268
    if end > len(data):
        raise ValueError('truncated entry table')
    entries, seen, ranges = [], set(), []
    for i in range(count):
        offset, unpacked, packed, raw = struct.unpack_from('>III256s', data, 24 + i * 268)
        if not any(raw) and offset == unpacked == packed == 0:
            continue
        if b'\0' not in raw:
            raise ValueError(f'entry {i}: unterminated name')
        name = raw.split(b'\0', 1)[0].decode('mac_roman')
        if not name or len(name) > 31 or '/' in name or '\\' in name or name in ('.', '..'):
            raise ValueError(f'entry {i}: invalid name')
        key = name.lower()
        if key in seen:
            raise ValueError(f'duplicate name: {name}')
        seen.add(key)
        if offset < end or packed < 4 or offset + packed > len(data):
            raise ValueError(f'{name}: invalid payload range')
        ranges.append((offset, offset + packed))
        entries.append(dict(name=name, offset=offset, unpacked=unpacked, packed=packed))
    ranges.sort()
    if any(a[1] > b[0] for a, b in zip(ranges, ranges[1:])):
        raise ValueError('overlapping payloads')
    return count, replace, entries


def decoder(library):
    lib = ctypes.CDLL(str(Path(library).resolve()))
    fn = lib.redline_decode
    fn.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
    fn.restype = ctypes.c_int

    def decode(payload, expected):
        out = ctypes.create_string_buffer(max(1, expected))
        rc = fn(payload, len(payload), out, expected)
        if rc:
            raise ValueError(f'LZRW3-A decode failed (code {rc})')
        return out.raw[:expected]
    return decode


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('package', type=Path)
    ap.add_argument('--decoder', help='shared decoder library; enables full verification')
    ap.add_argument('--manifest', type=Path)
    ap.add_argument('--max-entry-mib', type=int, default=128)
    args = ap.parse_args()
    data = args.package.read_bytes()
    slots, replace, entries = index_package(data)
    decode = decoder(args.decoder) if args.decoder else None
    for entry in entries:
        if decode:
            if entry['unpacked'] > args.max_entry_mib * 1024 * 1024:
                raise ValueError(f"{entry['name']}: decoded allocation exceeds limit")
            start = entry['offset']
            try:
                decoded = decode(data[start:start + entry['packed']], entry['unpacked'])
            except ValueError as exc:
                raise ValueError(f"{entry['name']}: {exc}") from exc
            entry['sha256'] = hashlib.sha256(decoded).hexdigest()
    report = dict(package_sha256=hashlib.sha256(data).hexdigest(), bytes=len(data),
                  slots=slots, unused_slots=slots-len(entries), replace_flag=replace,
                  decoded=bool(decode), unpacked_bytes=sum(e['unpacked'] for e in entries),
                  types=dict(sorted(collections.Counter(Path(e['name']).suffix for e in entries).items())),
                  entries=entries)
    if args.manifest:
        args.manifest.parent.mkdir(parents=True, exist_ok=True)
        args.manifest.write_text(json.dumps(report, indent=2, sort_keys=True) + '\n')
    print(f"Validated {len(entries)} entries ({slots-len(entries)} unused slots), "
          f"{report['unpacked_bytes']} unpacked bytes; decoded={bool(decode)}")


if __name__ == '__main__':
    main()
