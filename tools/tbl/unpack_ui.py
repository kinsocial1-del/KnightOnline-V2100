"""Unpack UI/*.uif from the ui.hdr + ui.src archive pair into Data-friendly output.

Index entries are: u32 offset, u32 size, u16 nameLen, name[nameLen].
ui.src payloads are already the client's on-disk .uif format
(u32 nameLen + name, then UI children), so they are written out verbatim.
"""
import os
import struct

BASE = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)\bin\Client\UI"
HDR = os.path.join(BASE, "ui.hdr")
SRC = os.path.join(BASE, "ui.src")
OUT = os.path.join(BASE, "unpacked")

hdr = open(HDR, "rb").read()

entries = []
pos = 0
while pos + 10 <= len(hdr):
    off, size = struct.unpack_from("<II", hdr, pos)
    nl = struct.unpack_from("<H", hdr, pos + 8)[0]
    if nl == 0 or nl > 260 or pos + 10 + nl > len(hdr):
        break
    name = hdr[pos + 10 : pos + 10 + nl].split(b"\x00")[0].decode("latin1")
    entries.append((off, size, name))
    pos += 10 + nl

os.makedirs(OUT, exist_ok=True)
written = 0
with open(SRC, "rb") as f:
    for off, size, name in entries:
        if not name.lower().endswith(".uif"):
            continue
        f.seek(off)
        blob = f.read(size)
        if len(blob) != size:
            print("SHORT READ", name)
            continue
        # sanity: payload starts with the embedded name the client reads
        # (CN3BaseFileAccess::Load). A zero length means an unnamed resource and
        # is valid - the next bytes are the NTF chunk.
        embedded = struct.unpack_from("<I", blob, 0)[0]
        if embedded < 0 or embedded > 300 or 4 + embedded > len(blob):
            print("BAD PAYLOAD", name, embedded)
            continue

        dst = os.path.join(OUT, name)
        os.makedirs(os.path.dirname(dst), exist_ok=True) if os.path.dirname(dst) else None
        with open(dst, "wb") as o:
            o.write(blob)
        written += 1

print("uif entries:", sum(1 for e in entries if e[2].lower().endswith(".uif")))
print("written:", written)
print("out:", OUT)
