#!/usr/bin/env python3
"""Parse a Knight Online .n3joint and report keyframe counts.

Layout (Client/N3Base/N3Joint.cpp + N3Transform.cpp, N3AnimKey.cpp):
  CN3BaseFileAccess: int32 nameLen, char name[nameLen]
  CN3Transform:      Vector3 pos (12), Quaternion rot (16), Vector3 scale (12)
                     AnimKey pos, AnimKey rot, AnimKey scale
  CN3Joint:          AnimKey orient
                     int32 childCount, child joints...
  AnimKey:           int32 count
                     if count > 0: uint32 type, float samplingRate, values

Usage: python tools/tbl/parse_n3joint.py <file> [--quiet]
"""
import struct
import sys

TYPE_SIZE = {0: 12, 1: 16}  # KEY_VECTOR3 = 3 floats, KEY_QUATERNION = 4 floats


class Reader:
    def __init__(self, b):
        self.b = b
        self.o = 0

    def i32(self):
        (v,) = struct.unpack_from('<i', self.b, self.o)
        self.o += 4
        return v

    def f32(self):
        (v,) = struct.unpack_from('<f', self.b, self.o)
        self.o += 4
        return v

    def skip(self, n):
        self.o += n

    def name(self):
        n = self.i32()
        if n < 0 or n > 256 or self.o + n > len(self.b):
            raise ValueError(f'bad name length {n} at {self.o - 4}')
        s = self.b[self.o:self.o + n]
        self.o += n
        if any(c < 32 or c > 126 for c in s) and s:
            raise ValueError(f'non-printable name {s!r} at {self.o - n}')
        return s.decode('latin1')

    def key(self):
        count = self.i32()
        if count < 0 or count > 200000:
            raise ValueError(f'bad key count {count} at {self.o - 4}')
        if count == 0:
            return (count, 0.0, 0)
        ktype = self.i32()
        rate = self.f32()
        if ktype not in TYPE_SIZE:
            raise ValueError(f'bad key type {ktype} at {self.o - 8}')
        self.skip(TYPE_SIZE[ktype] * count)
        return (count, rate, ktype)


def parse(r, depth, out):
    if depth > 64:
        raise ValueError('nesting too deep')
    nm = r.name()
    r.skip(40)  # pos, rot, scale
    kp, kr, ks, ko = r.key(), r.key(), r.key(), r.key()
    out.append((depth, nm, kp, kr, ks, ko))
    ncc = r.i32()
    if ncc < 0 or ncc > 512:
        raise ValueError(f'bad child count {ncc} for {nm!r} at {r.o - 4}')
    for _ in range(ncc):
        parse(r, depth + 1, out)


def main(paths):
    for p in paths:
        if p == '--quiet':
            continue
        with open(p, 'rb') as f:
            b = f.read()
        r = Reader(b)
        nodes = []
        try:
            parse(r, 0, nodes)
        except Exception as e:
            print(f'{p}: PARSE FAILED at offset {r.o}/{len(b)}: {e}')
            continue
        ok = r.o == len(b)
        tot = sum(max(n[2][0], n[3][0], n[4][0], n[5][0]) for n in nodes)
        print(f'{p}: {len(nodes)} joints, {r.o}/{len(b)} bytes {"OK" if ok else "MISMATCH"}, '
              f'key counts pos={sum(n[2][0] for n in nodes)} rot={sum(n[3][0] for n in nodes)} '
              f'scale={sum(n[4][0] for n in nodes)} orient={sum(n[5][0] for n in nodes)}')
        for d, nm, kp, kr, ks, ko in nodes[:12]:
            print(f'    {"  " * d}{nm}: pos={kp} rot={kr} scale={ks} orient={ko}')
        if len(nodes) > 12:
            print(f'    ... {len(nodes) - 12} more')


if __name__ == '__main__':
    main(sys.argv[1:])
