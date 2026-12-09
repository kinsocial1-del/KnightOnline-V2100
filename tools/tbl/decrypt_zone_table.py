"""Decrypt Data\\Zones.tbl the way CN3TableBase::LoadFromFile does, then dump it.

The key schedule is the one in Client/N3Base/N3TableBase.h (v2000):
    key_r = 0x0418, key_c1 = 0x8041, key_c2 = 0x1804
    out[i] = in[i] ^ (key_r >> 8); key_r = (in[i] + key_r) * key_c1 + key_c2
with 16-bit wraparound.

The decrypted table is a header followed by length-prefixed strings, so the
useful way to read it without the C++ record layout is to walk it and print the
strings next to the zone ids.
"""
import struct
import sys
import os

PATH = os.path.join('bin', 'Client', 'Data', 'Zones.tbl')


def decrypt(data):
    key_r, key_c1, key_c2 = 0x0418, 0x8041, 0x1804
    out = bytearray(len(data))
    for i, b in enumerate(data):
        out[i] = b ^ (key_r >> 8)
        key_r = ((b + key_r) * key_c1 + key_c2) & 0xFFFF
    return bytes(out)


def strings_in(data):
    """Yield (offset, ascii string) for runs of printable bytes."""
    run = bytearray()
    start = 0
    for i, b in enumerate(data):
        if 32 <= b < 127:
            if not run:
                start = i
            run.append(b)
        else:
            if len(run) >= 3:
                yield start, run.decode('ascii')
            run = bytearray()
    if len(run) >= 3:
        yield start, run.decode('ascii')


def main():
    if not os.path.exists(PATH):
        sys.exit('missing ' + PATH)
    with open(PATH, 'rb') as f:
        raw = f.read()
    plain = decrypt(raw)
    print('size %d' % len(plain))
    print('first 16 bytes: %s' % ' '.join('%02x' % b for b in plain[:16]))

    # The table begins with a uint32 record count and a uint32 field count.
    if len(plain) >= 8:
        count, fields = struct.unpack('<II', plain[:8])
        print('header: records=%d fields=%d' % (count, fields))

    items = list(strings_in(plain))
    print('strings: %d' % len(items))
    for off, s in items:
        print('%6d  %s' % (off, s))


if __name__ == '__main__':
    main()
