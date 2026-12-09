"""Extract selected files from a Knight Online .hdr/.src asset archive.

Usage:
    python tools/tbl/extract_hdr.py <dir with ui.hdr+ui.src> <substring> <outdir>

Only entries whose name contains <substring> (case-insensitive) are written, so
pulling a handful of UI files out of an 800 MB archive stays cheap.
"""
import os
import struct
import sys


def read_index(hdr_path):
    with open(hdr_path, "rb") as f:
        raw = f.read()

    def need(pos, n):
        if pos + n > len(raw):
            raise SystemExit("truncated .hdr at offset %d" % pos)
        return raw[pos:pos + n]

    pos = 0
    total = struct.unpack_from("<I", raw, pos)[0]
    pos += 4
    new_version = total & 0xFF0000
    total &= 0xFFFF
    if total > 16000:
        raise SystemExit("not a .hdr (record count %d)" % total)
    if new_version:
        pos += 4

    entries = []
    for _ in range(total):
        if new_version:
            name_len = struct.unpack_from("<H", raw, pos)[0]
            pos += 2
        else:
            name_len = struct.unpack_from("<I", raw, pos)[0]
            pos += 4
        if name_len > 2048:
            raise SystemExit("bad name length %d" % name_len)
        name = need(pos, name_len).decode("latin1")
        pos += name_len
        offset, size = struct.unpack_from("<II", raw, pos)
        pos += 8
        entries.append((name, offset, size))
    return entries


def main():
    src_dir, needle, out_dir = sys.argv[1], sys.argv[2].lower(), sys.argv[3]
    hdr = os.path.join(src_dir, "ui.hdr")
    src = os.path.join(src_dir, "ui.src")
    entries = read_index(hdr)
    print("index entries:", len(entries))

    hits = [e for e in entries if needle in e[0].lower()]
    print("matching '%s': %d" % (needle, len(hits)))
    if not hits:
        raise SystemExit(1)

    os.makedirs(out_dir, exist_ok=True)
    with open(src, "rb") as f:
        for name, offset, size in hits:
            f.seek(offset)
            data = f.read(size)
            dest = os.path.join(out_dir, os.path.basename(name.replace("\\", "/")))
            with open(dest, "wb") as out:
                out.write(data)
            print("  %-40s %8d bytes" % (name, size))


if __name__ == "__main__":
    main()
