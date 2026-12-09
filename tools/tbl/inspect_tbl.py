"""Parse an installed (encrypted) client .tbl the way CN3TableBase does.

Strings are variable length on disk (int32 len + bytes), so records are walked
sequentially rather than with a fixed stride.
"""
import sys, struct, os

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
SIZES = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 8: 4, 9: 8}


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def parse_keys(path):
    """Return (ncol, nrow, keys, leftover) or (0, 0, [], -1) on failure."""
    dec = decrypt(open(path, "rb").read())
    if len(dec) < 8:
        return 0, 0, [], -1
    ncol = struct.unpack_from("<i", dec, 0)[0]
    if ncol <= 0 or ncol > 4096:
        return 0, 0, [], -1
    types = list(struct.unpack_from("<%di" % ncol, dec, 4))
    p = 4 + 4 * ncol
    nrow = struct.unpack_from("<i", dec, p)[0]
    p += 4
    if nrow < 0 or nrow > 2000000:
        return ncol, -1, [], -1
    keys = []
    for r in range(nrow):
        start = p
        # The primary key is column 0, read at the width of its declared type.
        kt = types[0]
        if kt == 6:
            key = struct.unpack_from("<I", dec, start)[0]
        elif kt == 5:
            key = struct.unpack_from("<i", dec, start)[0] & 0xFFFFFFFF
        elif kt == 4:
            key = struct.unpack_from("<H", dec, start)[0]
        elif kt == 3:
            key = struct.unpack_from("<h", dec, start)[0] & 0xFFFFFFFF
        else:
            key = dec[start]
        for t in types:
            if t == 7:
                ln = struct.unpack_from("<i", dec, p)[0]
                p += 4
                if ln < 0 or ln > 1024 or p + ln > len(dec):
                    return ncol, nrow, keys, -2
                p += ln
            else:
                p += SIZES.get(t, 0)
            if p > len(dec):
                return ncol, nrow, keys, -2
        keys.append(key)
    return ncol, nrow, keys, len(dec) - p


if __name__ == "__main__":
    for path in sys.argv[1:]:
        name = os.path.basename(path)
        ncol, nrow, keys, left = parse_keys(path)
        if ncol == 0:
            print("%-32s UNPARSEABLE" % name)
        elif nrow < 0:
            print("%-32s ncol=%-4d BAD ROWCOUNT" % (name, ncol))
        elif left == -2:
            print("%-32s ncol=%-4d nrow=%-6d OVERRUN" % (name, ncol, nrow))
        elif left != 0:
            print("%-32s ncol=%-4d nrow=%-6d LEFTOVER %d" % (name, ncol, nrow, left))
        else:
            s = "%-32s ncol=%-4d nrow=%-6d keys=%s" % (
                name, ncol, nrow, keys[:5] if len(keys) <= 5 else keys[:5] + ["..."])
            if keys != sorted(keys):
                s += " UNSORTED"
            print(s)
