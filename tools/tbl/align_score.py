#!/usr/bin/env python3
"""Which client-table column holds which MAGIC column? Score every offset."""
import json
import os
import struct
import subprocess

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
LAYOUTS = json.load(open(os.path.join(ROOT, "tools", "tbl", "node", "layouts.json")))
SQLCMD = r"C:\Program Files\Microsoft SQL Server\Client SDK\ODBC\170\Tools\Binn\sqlcmd.exe"


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def read_rows(path, layout):
    dec = decrypt(open(path, "rb").read())
    ncol = struct.unpack_from("<i", dec, 0)[0]
    types = list(struct.unpack_from("<%di" % ncol, dec, 4))
    nrow = struct.unpack_from("<i", dec, 4 + 4 * ncol)[0]
    off = 8 + 4 * ncol
    rows = {}
    for _ in range(nrow):
        vals = []
        for t in types:
            if t == 7:
                ln = struct.unpack_from("<i", dec, off)[0]
                off += 4
                vals.append(dec[off:off + ln].decode("cp949", "replace"))
                off += ln
            elif t == 1:
                vals.append(struct.unpack_from("<b", dec, off)[0]); off += 1
            elif t == 2:
                vals.append(dec[off]); off += 1
            elif t in (3, 4):
                vals.append(struct.unpack_from("<h", dec, off)[0]); off += 2
            elif t in (5, 6):
                vals.append(struct.unpack_from("<i", dec, off)[0]); off += 4
            elif t == 8:
                vals.append(struct.unpack_from("<f", dec, off)[0]); off += 4
            else:
                vals.append(struct.unpack_from("<d", dec, off)[0]); off += 8
        rows[vals[0]] = vals
    return rows


def q(sql):
    p = subprocess.run([SQLCMD, "-S", r".\SQLEXPRESS", "-d", "KN_online", "-E",
                        "-h-1", "-W", "-s", "|", "-Q", sql], capture_output=True)
    return [l for l in p.stdout.decode("cp949", "replace").splitlines() if l.strip()]


tbl = read_rows(os.path.join(ROOT, "bin", "Client", "Data", "skill_magic_main_us.tbl"), "skill_magic_main")

cols = ["ItemGroup", "UseItem", "CastTime", "ReCastTime", "SuccessRate", "Type1", "Type2", "Range", "Msp", "HP", "Skill", "SkillLevel"]
ids = [int(x.split("|")[0]) for x in q(
    "SET NOCOUNT ON; SELECT MagicNum FROM MAGIC WHERE Type1 IN (1,2,3) AND MagicNum < 200000 ORDER BY MagicNum;")]
db = {}
for line in q("SET NOCOUNT ON; SELECT MagicNum,%s FROM MAGIC WHERE Type1 IN (1,2,3) AND MagicNum < 200000;" % ",".join(cols)):
    f = line.split("|")
    db[int(f[0])] = f[1:]

hits = {c: {} for c in cols}
n = 0
for mid in ids:
    r = tbl.get(mid)
    if not r or mid not in db:
        continue
    vals = db[mid]
    if all(v == "0" for v in vals):
        continue
    n += 1
    for ci, c in enumerate(cols):
        want = vals[ci]
        for slot in range(15, 33):
            got = r[slot]
            if isinstance(got, float):
                continue
            if str(got) == want:
                hits[c][slot] = hits[c].get(slot, 0) + 1

print("rows compared:", n)
for c in cols:
    best = sorted(hits[c].items(), key=lambda kv: -kv[1])[:3]
    print("%-12s -> %s" % (c, ", ".join("col %d: %d/%d" % (s, h, n) for s, h in best)))
