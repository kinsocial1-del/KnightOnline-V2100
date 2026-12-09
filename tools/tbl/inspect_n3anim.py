#!/usr/bin/env python3
"""Dump the __AnimData records of a Knight Online .n3anim file.

Format (see Client/N3Base/N3AnimControl.h, __AnimData::Load/Save):
    int32   count
    count * record
    record:
        int32   legacy          (historically the name length; read and ignored)
        float32 fFrmStart
        float32 fFrmEnd
        float32 fFrmPerSec
        float32 fFrmPlugTraceStart
        float32 fFrmPlugTraceEnd
        float32 fFrmSound0
        float32 fFrmSound1
        float32 fTimeBlend
        int32   iBlendFlags
        float32 fFrmStrike0
        float32 fFrmStrike1
        int32   nameLen
        char    name[nameLen]

Usage: python tools/tbl/inspect_n3anim.py <file> [...]
"""
import struct
import sys


def read_record(b, off):
    (legacy,) = struct.unpack_from('<i', b, off)
    off += 4
    floats = struct.unpack_from('<11f', b, off)
    off += 44 * 1 if False else 44
    (name_len,) = struct.unpack_from('<i', b, off)
    off += 4
    name = b[off:off + name_len]
    off += name_len
    rec = {
        'legacy': legacy,
        'fFrmStart': floats[0],
        'fFrmEnd': floats[1],
        'fFrmPerSec': floats[2],
        'fFrmPlugTraceStart': floats[3],
        'fFrmPlugTraceEnd': floats[4],
        'fFrmSound0': floats[5],
        'fFrmSound1': floats[6],
        'fTimeBlend': floats[7],
        'iBlendFlags': struct.unpack_from('<i', b, off - 4 - name_len)[0] if False else None,
        'fFrmStrike0': floats[9],
        'fFrmStrike1': floats[10],
        'nameLen': name_len,
        'name': name,
    }
    return rec, off


def dump(path):
    with open(path, 'rb') as f:
        b = f.read()
    print(f"=== {path}  ({len(b)} bytes) ===")
    if len(b) < 4:
        print("  too small")
        return
    (count,) = struct.unpack_from('<i', b, 0)
    print(f"  count = {count}")
    off = 4
    for i in range(count):
        if off + 52 > len(b):
            print(f"  !! record {i} runs past EOF at {off}")
            return
        rec, off = read_record(b, off)
        print(f"  [{i}] name={rec['name']!r} start={rec['fFrmStart']:.3f} end={rec['fFrmEnd']:.3f} "
              f"fps={rec['fFrmPerSec']:.3f} blend={rec['fTimeBlend']:.3f} legacy={rec['legacy']} "
              f"nameLen={rec['nameLen']}")
    if off == len(b):
        print(f"  parsed cleanly, {len(b)} bytes consumed")
    else:
        print(f"  !! stopped at {off} of {len(b)} bytes ({len(b) - off} trailing)")


if __name__ == '__main__':
    for p in sys.argv[1:]:
        dump(p)
