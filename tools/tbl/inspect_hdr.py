"""Inspect the .hdr/.src archive pair used by the v2689 (and later) KO clients."""
import struct
import sys

HDR = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)\bin\Client\UI\ui.hdr"
SRC = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)\bin\Client\UI\ui.src"

hdr = open(HDR, "rb").read()
src_size = 817978957

pos = 0
entries = []
while pos + 10 <= len(hdr):
    off, size = struct.unpack_from("<II", hdr, pos)
    nl = struct.unpack_from("<H", hdr, pos + 8)[0]
    if nl == 0 or nl > 260 or pos + 10 + nl > len(hdr):
        break
    name = hdr[pos + 10 : pos + 10 + nl].split(b"\x00")[0].decode("latin1")
    entries.append((off, size, name))
    pos += 10 + nl

print("entries:", len(entries))
print("parsed bytes:", pos, "of", len(hdr), "remaining:", len(hdr) - pos)
print("first 3:", entries[:3])
print("last 3:", entries[-3:])

exts = {}
for _, _, n in entries:
    e = n.lower().rsplit(".", 1)[-1]
    exts[e] = exts.get(e, 0) + 1
print("extensions:", sorted(exts.items(), key=lambda x: -x[1])[:8])

mx = max(o + s for o, s, _ in entries)
print("max offset+size:", mx, "src size:", src_size, "match:", mx == src_size)

uifs = [e for e in entries if e[2].lower().endswith(".uif")]
print("uif entries:", len(uifs))
print("sample uif:", uifs[:5])

# Inspect one .uif payload header
if uifs:
    off, size, name = uifs[0]
    with open(SRC, "rb") as f:
        f.seek(off)
        blob = f.read(min(size, 96))
    print("payload len", size, "name", name)
    print("payload hex:", blob[:48].hex())
    s = struct.unpack_from("<I", blob, 0)[0]
    print("leading u32:", s)
    if 0 < s < 300:
        print("path:", blob[4 : 4 + s].decode("latin1", "replace"))
        print("next 24:", blob[4 + s : 4 + s + 24].hex())
