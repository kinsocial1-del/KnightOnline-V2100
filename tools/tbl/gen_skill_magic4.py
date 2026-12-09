#!/usr/bin/env python3
"""Build Data\\Skill_Magic_4.tbl from the server's MAGIC_TYPE4 rows.

The client refuses to open Data\\Skill_Magic_4.tbl (it was never shipped), so
the whole type-4 buff path (CMagicSkillMng::EffectingType4) silently returns:
no buff icon, and no speed/AC/attack/HP applied on the client, which is why
buff + AC + speed potions appeared to do nothing even when the server applied
them.

Layout = struct __TABLE_UPC_SKILL_TYPE_4 (GameDef.h): 26 int32 columns, the
first one a DWORD. CN3TableBase validates sizeof(Type) == column size (104)
and that column 0 is DT_DWORD before loading, so the widths matter.
"""
import os
import struct
import subprocess
import sys

SQLCMD = r"C:\Program Files\Microsoft SQL Server\Client SDK\ODBC\170\Tools\Binn\sqlcmd.exe"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "bin", "Client", "Data", "Skill_Magic_4.tbl")

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
DT_INT, DT_DWORD = 5, 6

# struct order -> MAGIC_TYPE4 column
COLUMNS = [
    "iNum",          # 0  SkllNum
    "BuffType",      # 1  iBuffType
    "Radius",        # 2  iIDK1
    "Duration",      # 3  iDuration
    "AttackSpeed",   # 4  iAttackSpeed
    "Speed",         # 5  iMoveSpeed
    "AC",            # 6  iAC
    "Attack",        # 7  iAttack
    "MaxHP",         # 8  iMaxHP
    "Str",           # 9  iStr
    "Sta",           # 10 iSta
    "Dex",           # 11 iDex
    "Intel",         # 12 iInt
    "Cha",           # 13 iMAP
    "FireR",         # 14 iFireResist
    "ColdR",         # 15 iColdResist
    "LightningR",    # 16 iLightningResist
    "MagicR",        # 17 iMagicResist
    "DiseaseR",      # 18 iDeseaseResist
    "PoisonR",       # 19 iPoisonResist
    "ACPct",         # 20 iIdk0
    "MaxHpPct",      # 21 iIdk2
    "MaxMpPct",      # 22 iIdk3
    "MagicAttack",   # 23 iIdk4
    "MaxMP",         # 24 iIdk5
    "ExpPct",        # 25 iIdk6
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
    probe = os.path.join(ROOT, "bin", "Client", "Data", "Texts_us.tbl")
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


def main():
    self_test()

    rows = []
    for line in query("SET NOCOUNT ON; SELECT %s FROM MAGIC_TYPE4 ORDER BY iNum;" % ", ".join(COLUMNS)):
        if not line.strip():
            continue
        f = line.split("|")
        if len(f) != len(COLUMNS):
            raise SystemExit("bad row (%d fields): %r" % (len(f), line))
        vals = []
        for x in f:
            x = x.strip()
            vals.append(0 if x == "NULL" or x == "" else int(x))
        rows.append(vals)

    if not rows:
        raise SystemExit("MAGIC_TYPE4 returned no rows")

    ncol = len(COLUMNS)
    plain = bytearray()
    plain += struct.pack("<i", ncol)
    plain += struct.pack("<%di" % ncol, *([DT_DWORD] + [DT_INT] * (ncol - 1)))
    plain += struct.pack("<i", len(rows))
    for r in rows:
        plain += struct.pack("<26i", *r)

    if len(plain) != 8 + 4 * ncol + 4 * 26 * len(rows):
        raise SystemExit("size mismatch")

    open(OUT, "wb").write(encrypt(bytes(plain)))
    print("wrote %s: %d rows x %d cols (%d bytes)" % (OUT, len(rows), ncol, os.path.getsize(OUT)))

    # Read the file back the way the client does.
    dec = decrypt(open(OUT, "rb").read())
    ncol2 = struct.unpack_from("<i", dec, 0)[0]
    types = struct.unpack_from("<%di" % ncol2, dec, 4)
    nrow = struct.unpack_from("<i", dec, 4 + 4 * ncol2)[0]
    first = struct.unpack_from("<26i", dec, 8 + 4 * ncol2)
    print("verify: ncol=%d types[0]=%d nrow=%d first=%r" % (ncol2, types[0], nrow, first[:8]))
    if ncol2 != 26 or types[0] != DT_DWORD or nrow != len(rows):
        raise SystemExit("verify failed")

    for want in (500034, 500035, 500053, 500067):
        hit = [r for r in rows if r[0] == want]
        print("  %d -> %s" % (want, hit[0] if hit else "MISSING"))


main()
