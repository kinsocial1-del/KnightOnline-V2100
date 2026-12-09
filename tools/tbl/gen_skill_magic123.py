#!/usr/bin/env python3
"""Build Data\\Skill_Magic_1/2/3.tbl from the server's MAGIC_TYPE1/2/3 rows.

The v2100 client asks for these tables but the data set never shipped them, so
CMagicSkillMng::EffectingType1/3 found no row and the local combo/buff effects
did nothing.  The server already owns the values; this script copies them into
the client's v2000 column-typed table format.

Column mapping (client struct in GameDef.h -> server column):
  type 1 (12 int32): iNum, Type, HitRate, Hit, Delay, ComboType, ComboCount,
                     ComboDamage, Range, unk1, unk2, unk3
  type 2 ( 6 int32): iNum, HitType, AddDamage, HitRate, AddRange, NeedArrow
  type 3 ( 7 int32): iNum, Radius, DirectType, FirstDamage, TimeDamage,
                     Duration, Attribute

The extra server columns (type 1 AddDamage/unk4, type 3 EndDamage/Angle) are
not part of the client struct and are not written.
"""
import os
import struct
import subprocess
import sys

SQLCMD = r"C:\Program Files\Microsoft SQL Server\Client SDK\ODBC\170\Tools\Binn\sqlcmd.exe"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DATA = os.path.join(ROOT, "bin", "Client", "Data")

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
DT_INT, DT_DWORD = 5, 6

TABLES = [
    ("Skill_Magic_1.tbl", "MAGIC_TYPE1", [
        "iNum", "Type", "HitRate", "Hit", "Delay", "ComboType",
        "ComboCount", "ComboDamage", "Range", "unk1", "unk2", "unk3",
    ], {101001: [101001, 0, 100, 70, 0, 1, 0, 0, 131, 113, 150, 0]}),
    ("Skill_Magic_2.tbl", "MAGIC_TYPE2", [
        "iNum", "HitType", "AddDamage", "HitRate", "AddRange", "NeedArrow",
    ], {102008: [102008, 0, 120, 100, 100, 1]}),
    ("Skill_Magic_3.tbl", "MAGIC_TYPE3", [
        "iNum", "Radius", "DirectType", "FirstDamage", "TimeDamage",
        "Duration", "Attribute",
    ], {103003: [103003, 0, 1, 0, -60, 20, 2]}),
]


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def encrypt(plain):
    out = bytearray(len(plain))
    key = KEY_R
    for i, p in enumerate(plain):
        c = p ^ ((key >> 8) & 0xFF)
        out[i] = c
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def self_test():
    probe = os.path.join(DATA, "Texts_us.tbl")
    raw = open(probe, "rb").read()
    if encrypt(decrypt(raw)) != raw:
        raise SystemExit("crypto self-test failed on Texts_us.tbl")
    print("crypto self-test ok (%d bytes round-tripped)" % len(raw))


def query(sql):
    p = subprocess.run([SQLCMD, "-S", r".\SQLEXPRESS", "-d", "KN_online", "-E",
                        "-h-1", "-w", "8000", "-s", "|", "-Q", sql],
                       capture_output=True)
    if p.returncode != 0:
        sys.stderr.write(p.stderr.decode("cp949", "replace"))
    return p.stdout.decode("cp949", "replace").splitlines()


def build(fn, table, columns, known):
    rows = []
    sql = "SET NOCOUNT ON; SELECT %s FROM %s ORDER BY iNum;" % (", ".join(columns), table)
    for line in query(sql):
        if not line.strip():
            continue
        f = line.split("|")
        if len(f) != len(columns):
            raise SystemExit("%s: bad row (%d fields): %r" % (table, len(f), line))
        vals = []
        for x in f:
            x = x.strip()
            vals.append(0 if x == "NULL" or x == "" else int(x))
        rows.append(vals)

    if not rows:
        raise SystemExit("%s returned no rows" % table)

    ncol = len(columns)
    plain = bytearray()
    plain += struct.pack("<i", ncol)
    plain += struct.pack("<%di" % ncol, *([DT_DWORD] + [DT_INT] * (ncol - 1)))
    plain += struct.pack("<i", len(rows))
    for r in rows:
        plain += struct.pack("<%di" % ncol, *r)

    out = os.path.join(DATA, fn)
    open(out, "wb").write(encrypt(bytes(plain)))
    print("wrote %-18s %4d rows x %d cols, %d bytes" % (fn, len(rows), ncol, os.path.getsize(out)))

    dec = decrypt(open(out, "rb").read())
    ncol2 = struct.unpack_from("<i", dec, 0)[0]
    types = struct.unpack_from("<%di" % ncol2, dec, 4)
    nrow = struct.unpack_from("<i", dec, 4 + 4 * ncol2)[0]
    if ncol2 != ncol or types[0] != DT_DWORD or nrow != len(rows):
        raise SystemExit("%s verify failed: ncol=%d types[0]=%d nrow=%d" %
                         (fn, ncol2, types[0], nrow))
    for want, expected in known.items():
        hit = [r for r in rows if r[0] == want]
        print("  %d -> %s" % (want, hit[0] if hit else "MISSING"))
        if not hit or hit[0] != expected:
            raise SystemExit("%s: %d does not match expected %r" % (table, want, expected))
    return len(rows)


def main():
    self_test()
    for fn, table, columns, known in TABLES:
        build(fn, table, columns, known)


main()
