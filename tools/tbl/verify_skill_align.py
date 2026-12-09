#!/usr/bin/env python3
"""Assert the patched _TB_TABLE_UPC_SKILL reads real values from the table.

Column map after the patch (see GameDef.h / patch_skillstruct.py):
    20 dwNeedItem   21 dwExhaustItem  22 iCastTime   23 fReCastTime
    27 iPercentSuccess  28 dw1stTableType  29 dw2ndTableType  30 iValidDist
"""
import json
import os
import struct
import sys

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LAYOUTS = json.load(open(os.path.join(ROOT, "tools", "tbl", "node", "layouts.json")))


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def rows(path, layout):
    dec = decrypt(open(path, "rb").read())
    ncol = struct.unpack_from("<i", dec, 0)[0]
    types = list(struct.unpack_from("<%di" % ncol, dec, 4))
    nrow = struct.unpack_from("<i", dec, 4 + 4 * ncol)[0]
    off = 8 + 4 * ncol
    total = 0
    out = {}
    for _ in range(nrow):
        v = []
        start = off
        for t in types:
            if t == 7:
                ln = struct.unpack_from("<i", dec, off)[0]
                off += 4
                v.append(dec[off:off + ln].decode("cp949", "replace"))
                off += ln
            elif t in (1, 2):
                v.append(dec[off]); off += 1
            elif t in (3, 4):
                v.append(struct.unpack_from("<h", dec, off)[0]); off += 2
            elif t in (5, 6):
                v.append(struct.unpack_from("<i", dec, off)[0]); off += 4
            elif t == 8:
                v.append(struct.unpack_from("<f", dec, off)[0]); off += 4
            else:
                v.append(struct.unpack_from("<d", dec, off)[0]); off += 8
        total = max(total, off - start)
        out[v[0]] = v
    return out, total, ncol


tbl, row_bytes, ncol = rows(os.path.join(ROOT, "bin", "Client", "Data", "skill_magic_main_us.tbl"), "skill_magic_main")
print("columns: %d, row size %.1f bytes" % (ncol, row_bytes))

checks = [
    # id,     needItem, exhaustItem, 1stType, success, dist
    (500053, 9, 800078000, 4, 100, 25),
    (500034, 9, 800014000, 4, 100, 0),
    (500035, 9, 800015000, 4, 100, 0),
    (500067, 9, 810080000, 4, 100, 0),
]
bad = 0
for mid, need, exh, t1, succ, dist in checks:
    r = tbl.get(mid)
    if not r:
        print("%d MISSING from table" % mid); bad += 1; continue
    got = (r[20], r[21], r[28], r[27], r[30])
    ok = got == (need, exh, t1, succ, dist)
    bad += 0 if ok else 1
    print("%d %-24s need=%d exhaust=%d type=%d success=%d dist=%d  %s"
          % (mid, r[2], got[0], got[1], got[2], got[3], got[4], "OK" if ok else "MISMATCH"))

# A skill row too, to prove the type fields are real for more than consumables.
s = tbl.get(103002)
print("103002 %-24s need=%d exhaust=%d type=%d success=%d dist=%d cast=%d recast=%.1f"
      % (s[2], s[20], s[21], s[28], s[27], s[30], s[22], s[23]))

sys.exit(1 if bad else 0)
