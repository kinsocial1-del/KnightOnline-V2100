#!/usr/bin/env python3
"""Classify .n3anim files against the layout CN3AnimControl expects.

For each file: read count, try to walk `count` __AnimData records, and report
whether the walk lands exactly on EOF with sane values (0 <= start < end, fps > 0,
printable names). Files that fail are not in the loader's expected layout.

Usage: python tools/tbl/audit_n3anim.py <dir> [<dir> ...]
"""
import os
import struct
import sys


def try_parse(b):
    if len(b) < 8:
        return None
    (count,) = struct.unpack_from('<i', b, 0)
    if count <= 0 or count > 4096:
        return {'ok': False, 'reason': f'bad count {count}', 'count': count}
    off = 4
    names = []
    bad = None
    for i in range(count):
        if off + 52 > len(b):
            bad = f'record {i} past EOF'
            break
        off += 4  # legacy
        vals = struct.unpack_from('<11f', b, off)
        off += 44
        (nl,) = struct.unpack_from('<i', b, off)
        off += 4
        if nl < 0 or nl > 128 or off + nl > len(b):
            bad = f'record {i} bad nameLen {nl}'
            break
        name = b[off:off + nl]
        off += nl
        if name and not all(32 <= c < 127 for c in name):
            bad = f'record {i} non-printable name'
            break
        if not (0.0 <= vals[0] <= vals[1] <= 1e6) or not (vals[2] > 0):
            bad = f'record {i} bad frames {vals[0]},{vals[1]} fps {vals[2]}'
            break
        names.append(name.decode('latin1'))
    if bad is None and off != len(b):
        bad = f'walk ended at {off}, file is {len(b)}'
    return {'ok': bad is None, 'reason': bad, 'count': count, 'names': names,
            'consumed': off}


def main(dirs):
    total = ok = 0
    ok_examples = []
    fails = {}
    for d in dirs:
        for root, _, files in os.walk(d):
            for fn in files:
                if not fn.lower().endswith('.n3anim'):
                    continue
                p = os.path.join(root, fn)
                try:
                    with open(p, 'rb') as f:
                        b = f.read()
                except OSError:
                    continue
                total += 1
                r = try_parse(b)
                if r and r['ok']:
                    ok += 1
                    if len(ok_examples) < 12:
                        ok_examples.append((p, r['count'], r['names'][:4]))
                else:
                    key = (r or {}).get('reason', 'too small').split(' ')[0:2]
                    fails.setdefault(' '.join(key), []).append(p)
    print(f'scanned {total} .n3anim files: {ok} match loader layout, {total - ok} do not')
    print('\nclean examples:')
    for p, c, n in ok_examples:
        print(f'  {p}  count={c} names={n}')
    print('\nfailure reasons:')
    for reason, paths in sorted(fails.items(), key=lambda kv: -len(kv[1]))[:12]:
        print(f'  {len(paths):5d}x {reason}   e.g. {paths[0]}')


if __name__ == '__main__':
    main(sys.argv[1:])
