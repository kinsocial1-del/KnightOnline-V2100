"""Build Data/NewChrValue.tbl in the format CN3TableBase<__TABLE_NEW_CHR> reads.

The original table is not readable in any available client source: the copies that
ship with the asset archives are in a different cipher, so the starting stats have to
be reconstructed. The shape matches vanilla Knight Online: every class starts with
50-70 in each stat and 10 free bonus points the player must spend before the server
accepts the character.

Layout (after decryption) is exactly what the client's loader expects:
    int32 ncol
    int32 types[ncol]     DT_INT = 5, DT_DWORD = 6, DT_STRING = 7
    int32 nrow
    rows, each field at the offset MakeOffsetTable() computes:
        uint32 dwID       race * 10000 + class
        int32  len + bytes szName
        int32  6x         iStr iSta iDex iInt iMAP iBonus
        uint32 12x        dwIDK
That sums to 104 bytes, which is sizeof(__TABLE_NEW_CHR) on MSVC x86
(4 + sizeof(std::string) 28 + 6*4 + 12*4).
"""
import struct
import sys

KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804

DT_INT, DT_DWORD, DT_STRING = 5, 6, 7
SIZEOF_STD_STRING = 28

# race id -> name, from e_Race in Client/WarFare/GameDef.h
KARUS = {1: "Ark Tuarek", 2: "Tuarek", 3: "Wrinkle Tuarek", 4: "Puri Tuarek"}
ELMORAD = {11: "Barbarian", 12: "El Morad Man", 13: "El Morad Woman"}

# class id -> (name, str, sta, dex, int, map)
KARUS_CLASSES = {
    101: ("Warrior", 70, 65, 50, 50, 50),
    102: ("Rogue", 60, 55, 70, 50, 50),
    103: ("Wizard", 50, 50, 55, 70, 65),
    104: ("Priest", 50, 60, 50, 60, 65),
}
ELMORAD_CLASSES = {
    201: ("Warrior", 65, 65, 55, 50, 50),
    202: ("Rogue", 55, 55, 70, 50, 50),
    203: ("Wizard", 50, 50, 60, 70, 60),
    204: ("Priest", 50, 60, 55, 60, 65),
}
BONUS_POINTS = 10


def encrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, p in enumerate(buf):
        c = p ^ ((key >> 8) & 0xFF)
        out[i] = c
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def decrypt(buf):
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def build():
    types = [DT_DWORD, DT_STRING] + [DT_INT] * 6 + [DT_DWORD] * 12

    rows = bytearray()
    count = 0
    for races, classes in ((KARUS, KARUS_CLASSES), (ELMORAD, ELMORAD_CLASSES)):
        for race_id, race_name in races.items():
            for class_id, (class_name, s, st, d, i, m) in classes.items():
                wid = race_id * 10000 + class_id
                name = "%s %s" % (race_name, class_name)
                raw = name.encode("ascii")
                rows += struct.pack("<I", wid)
                rows += struct.pack("<i", len(raw))
                rows += raw
                rows += struct.pack("<6i", s, st, d, i, m, BONUS_POINTS)
                rows += struct.pack("<12I", *([0] * 12))
                count += 1

    head = struct.pack("<i", len(types))
    head += struct.pack("<%di" % len(types), *types)
    head += struct.pack("<i", count)
    return head + bytes(rows), count


def parse(payload):
    """Walk the payload exactly the way CN3TableBase::Load does and return the ids."""
    ncol = struct.unpack_from("<i", payload, 0)[0]
    types = list(struct.unpack_from("<%di" % ncol, payload, 4))
    p = 4 + 4 * ncol
    nrow = struct.unpack_from("<i", payload, p)[0]
    p += 4
    ids = []
    for _ in range(nrow):
        ids.append(struct.unpack_from("<I", payload, p)[0])
        p += 4
        if types[1] == DT_STRING:
            ln = struct.unpack_from("<i", payload, p)[0]
            p += 4 + ln
        p += 4 * 6 + 4 * 12
    if p != len(payload):
        sys.exit("payload does not end on a row boundary: %d != %d" % (p, len(payload)))
    if ncol != 20 or types[0] != DT_DWORD:
        sys.exit("column layout does not match __TABLE_NEW_CHR")
    return ids


def main():
    payload, count = build()
    ids = parse(payload)
    if len(ids) != count:
        sys.exit("row walk found %d rows, built %d" % (len(ids), count))

    out = sys.argv[1] if len(sys.argv) > 1 else "bin/Client/Data/NewChrValue.tbl"
    blob = encrypt(payload)
    with open(out, "wb") as f:
        f.write(blob)

    # Round trip: the client decrypts first, so the file must decrypt to payload.
    check = decrypt(open(out, "rb").read())
    if check != payload:
        sys.exit("round trip check failed")

    print("%s: %d rows, %d bytes (plain %d)" % (out, count, len(blob), len(payload)))
    print("ids:", ids[:6], "...", ids[-3:])


if __name__ == "__main__":
    main()
