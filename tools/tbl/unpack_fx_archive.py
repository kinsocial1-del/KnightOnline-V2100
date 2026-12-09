#!/usr/bin/env python3
"""Extract the packed FX archive (fx/fx.hdr + fx/fx.src) into loose files.

CN3FXBundle loads every effect with an ordinary CreateFile call, so a packed
.hdr/.src archive is invisible to it. The archive already contains the missing
effect bundles (for example heal_cast0_1.fxb and ability_target0_1.fxb), but
the client cannot see them until they exist as loose files.

Format (little endian), the same as the Item archive:
    u32 unknown0, u32 unknown1
    repeat: u16 name_len, char name[name_len], u32 offset, u32 size

Usage:
    python tools/tbl/unpack_fx_archive.py           # report only
    python tools/tbl/unpack_fx_archive.py --write   # extract missing files
"""
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
FX = os.path.join(ROOT, "bin", "Client", "fx")
HDR = os.path.join(FX, "fx.hdr")
SRC = os.path.join(FX, "fx.src")


def read_index():
    raw = open(HDR, "rb").read()
    pos = 8
    entries = []
    while pos + 2 <= len(raw):
        n = struct.unpack_from("<H", raw, pos)[0]
        if n == 0 or n > 1024 or pos + 2 + n + 8 > len(raw):
            break
        name = raw[pos + 2:pos + 2 + n]
        off, size = struct.unpack_from("<II", raw, pos + 2 + n)
        entries.append((name, off, size))
        pos += 2 + n + 8
    return entries


def main():
    entries = read_index()
    want_write = "--write" in sys.argv
    src = open(SRC, "rb")
    src_size = os.path.getsize(SRC)
    written = skipped = invalid = 0
    print("fx archive: %d entries, %d source bytes" % (len(entries), src_size))
    for name_raw, off, size in entries:
        name = name_raw.decode("cp949", "replace").replace("\\", os.sep).replace("/", os.sep)
        parts = name.split(os.sep)
        if ".." in parts or os.path.isabs(name):
            invalid += 1
            continue
        dest = os.path.join(FX, name)
        if off + size > src_size or size <= 0:
            invalid += 1
            continue
        if os.path.exists(dest):
            skipped += 1
            continue
        if want_write:
            os.makedirs(os.path.dirname(dest), exist_ok=True)
            src.seek(off)
            data = src.read(size)
            with open(dest, "wb") as f:
                f.write(data)
            written += 1
    print("written %d, already present %d, invalid %d" % (written, skipped, invalid))
    if not want_write:
        print("report only; pass --write to extract")


main()
