"""Rewrite .uif paths inside UIs.tbl so every reference resolves on disk.

The downloaded table is a localised build whose *_us columns still hold paths
such as "UI_ch\\co_login_ch.uif" or "ui_tw\\foo_tw.uif". For this English client
we prefer ui\\<stem>_en.uif when present, otherwise ui\\<stem>.uif, and leave a
reference untouched (reporting it) when neither exists.
"""
import os
import struct
import sys

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
SIZES = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 8: 4, 9: 8}
LOCALES = ("_ch", "_tw", "_kr", "_jp", "_th", "_us", "_en")


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def encrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, b in enumerate(buf):
        c = (b ^ ((key >> 8) & 0xFF)) & 0xFF
        out[i] = c
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def read_table(path):
    dec = decrypt(open(path, "rb").read())
    ncol = struct.unpack_from("<i", dec, 0)[0]
    types = list(struct.unpack_from("<%di" % ncol, dec, 4))
    p = 4 + 4 * ncol
    nrow = struct.unpack_from("<i", dec, p)[0]
    p += 4
    rows = []
    for _ in range(nrow):
        row = []
        for t in types:
            if t == 7:
                ln = struct.unpack_from("<i", dec, p)[0]
                p += 4
                row.append(dec[p:p + ln])
                p += ln
            else:
                sz = SIZES[t]
                row.append(dec[p:p + sz])
                p += sz
        rows.append(row)
    return types, rows


def write_table(types, rows):
    out = bytearray()
    out += struct.pack("<i", len(types))
    for t in types:
        out += struct.pack("<i", t)
    out += struct.pack("<i", len(rows))
    for row in rows:
        for t, v in zip(types, row):
            if t == 7:
                out += struct.pack("<i", len(v))
                out += v
            else:
                out += v
    return encrypt(bytes(out))


def rewrite(value, ui_dir):
    text = value.decode("latin1")
    if ".uif" not in text.lower():
        return value, None
    base = text.replace("/", "\\").split("\\")[-1]
    stem = base[:-4]
    for loc in LOCALES:
        if stem.lower().endswith(loc):
            stem = stem[:-len(loc)]
            break
    for cand in ("ui\\%s_en.uif" % stem, "ui\\%s.uif" % stem):
        if os.path.exists(os.path.join(ui_dir, os.path.basename(cand))):
            return cand.encode("latin1"), text
    return value, text


def main(paths):
    ui_dir = os.path.join("bin", "Client", "UI")
    for path in paths:
        types, rows = read_table(path)
        changed = unresolved = 0
        for row in rows:
            for i, t in enumerate(types):
                if t != 7:
                    continue
                new, old = rewrite(row[i], ui_dir)
                if old is None:
                    continue
                if new == row[i]:
                    if ".uif" in old.lower():
                        unresolved += 1
                        print("  unresolved %s" % old)
                    continue
                if new != row[i]:
                    row[i] = new
                    changed += 1
        open(path, "wb").write(write_table(types, rows))
        print("%-22s rows=%d rewritten=%d unresolved=%d"
              % (os.path.basename(path), len(rows), changed, unresolved))


if __name__ == "__main__":
    main(sys.argv[1:])
