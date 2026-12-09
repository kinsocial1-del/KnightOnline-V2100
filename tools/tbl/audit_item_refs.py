#!/usr/bin/env python3
"""Resolve every file reference made by the Item/*.n3cpart descriptors.

CN3CPart::Load reads (Client/N3Base/N3Chr.cpp):

    base:     int32 nameLen, char name[nameLen]
    reserved: uint32
    material: __Material (92 bytes)
    texture:  int32 len, char path[len]      e.g. "item\\upc_el_la_lower01.dxt"
    skins:    int32 len, char path[len]      e.g. "item\\upc_el_ba_u_lower.n3cskins"

The client opens both paths through CreateFile, so a descriptor whose target is
not on disk loads as an invisible item.  This reports those, and for each missing
target says whether a file with the same basename exists anywhere else under
bin/Client (i.e. whether it can be repaired by copying it into Item/).

Usage: python tools/tbl/audit_item_refs.py [--repair]
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
CLIENT = os.path.join(ROOT, 'bin', 'Client')
ITEM = os.path.join(CLIENT, 'Item')
MATERIAL_SIZE = 92


def read_descriptor(path):
    with open(path, 'rb') as f:
        b = f.read()
    off = 0

    (n,) = struct.unpack_from('<i', b, off)
    off += 4 + n
    off += 4                 # reserved
    off += MATERIAL_SIZE
    refs = []
    for _ in range(2):
        (n,) = struct.unpack_from('<i', b, off)
        off += 4
        if n <= 0:
            refs.append(None)
            continue
        refs.append(b[off:off + n].decode('latin1'))
        off += n
    if off != len(b):
        raise ValueError(f'{os.path.basename(path)}: {off} of {len(b)} bytes parsed')
    return refs


def resolve(ref):
    """Map 'item\\x.dxt' onto an existing file under bin/Client (case-insensitive)."""
    rel = ref.replace('\\', '/')
    direct = os.path.join(CLIENT, rel)
    if os.path.exists(direct):
        return direct
    # Case-insensitive walk of the referenced directory only.
    folder = os.path.dirname(rel)
    base = os.path.basename(rel).lower()
    d = os.path.join(CLIENT, folder)
    if os.path.isdir(d):
        for fn in os.listdir(d):
            if fn.lower() == base:
                return os.path.join(d, fn)
    return None


def find_elsewhere(basename):
    target = basename.lower()
    hits = []
    for root, _, files in os.walk(CLIENT):
        for fn in files:
            if fn.lower() == target:
                hits.append(os.path.join(root, fn))
    return hits


def main(argv):
    repair = '--repair' in argv
    descriptors = sorted(f for f in os.listdir(ITEM) if f.lower().endswith('.n3cpart'))
    missing = {}
    broken_descriptors = set()
    for fn in descriptors:
        try:
            refs = read_descriptor(os.path.join(ITEM, fn))
        except Exception as e:
            print(f'  unreadable descriptor: {e}')
            continue
        for ref in refs:
            if not ref:
                continue
            if resolve(ref) is None:
                missing.setdefault(ref, []).append(fn)
                broken_descriptors.add(fn)

    print(f'{len(descriptors)} descriptors, {len(broken_descriptors)} reference a missing file, '
          f'{len(missing)} distinct missing targets')

    repairable = 0
    unrepairable = 0
    for ref in sorted(missing):
        base = os.path.basename(ref.replace('\\', '/'))
        hits = find_elsewhere(base)
        users = len(missing[ref])
        if hits:
            repairable += 1
            print(f'  REPAIRABLE {ref}  ({users} descriptor(s))  <- {os.path.relpath(hits[0], CLIENT)}'
                  + (f' and {len(hits) - 1} more' if len(hits) > 1 else ''))
            if repair:
                dest = os.path.join(CLIENT, ref.replace('\\', '/'))
                os.makedirs(os.path.dirname(dest), exist_ok=True)
                shutil.copy2(hits[0], dest)
                print(f'             copied to {os.path.relpath(dest, CLIENT)}')
        else:
            unrepairable += 1
            print(f'  MISSING    {ref}  ({users} descriptor(s))  no copy anywhere under bin/Client')

    print(f'\n{repairable} repairable, {unrepairable} with no source on disk')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
