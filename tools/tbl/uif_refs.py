"""List .uif files referenced by UIs.tbl/UIs_us.tbl and report which are missing."""
import os
import struct
import sys

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
SIZES = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 8: 4, 9: 8}


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def strings_in(path):
    dec = decrypt(open(path, "rb").read())
    ncol = struct.unpack_from("<i", dec, 0)[0]
    types = list(struct.unpack_from("<%di" % ncol, dec, 4))
    p = 4 + 4 * ncol
    nrow = struct.unpack_from("<i", dec, p)[0]
    p += 4
    found = []
    for _ in range(nrow):
        for t in types:
            if t == 7:
                ln = struct.unpack_from("<i", dec, p)[0]
                p += 4
                s = dec[p:p + ln].decode("latin1") if ln > 0 else ""
                p += max(ln, 0)
                if ".uif" in s.lower():
                    found.append(s)
            else:
                p += SIZES.get(t, 0)
    return found


if __name__ == "__main__":
    root = os.path.join("bin", "Client")
    ui_dir = os.path.join(root, "UI")
    existing = {}
    if os.path.isdir(ui_dir):
        for dirpath, _, files in os.walk(ui_dir):
            for f in files:
                existing[f.lower()] = os.path.join(dirpath, f)

    for tbl in sys.argv[1:]:
        refs = strings_in(tbl)
        uniq = sorted({r.replace("/", "\\") for r in refs}, key=str.lower)
        print("=== %s: %d refs, %d distinct ===" % (tbl, len(refs), len(uniq)))
        seen = set()
        for r in uniq:
            base = os.path.basename(r).lower()
            key = base
            if key in seen:
                continue
            seen.add(key)
            print("  %-6s %s" % ("ok" if key in existing else "MISS", r))
