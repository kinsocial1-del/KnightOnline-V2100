#!/usr/bin/env python3
"""Profile a .n3joint keyframe stream to find animation clip boundaries.

Knight Online stores the keyframes of every animation clip of a character in one
continuous key array inside the .n3joint.  The matching .n3anim only records the
frame ranges of each clip.  When (as in this asset set) the .n3anim files are in
an undocumented encrypted format, the ranges can be recovered from the joint:
at a clip boundary the last frame of one clip does not flow into the first frame
of the next, which shows up as a spike in per-frame motion.

Usage: python tools/tbl/anim_profile.py <file.n3joint> [--top N] [--all]
"""
import struct
import sys

TYPE_SIZE = {0: 12, 1: 16}
TYPE_FIELDS = {0: 3, 1: 4}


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
        s = self.b[self.o:self.o + n]
        self.o += n
        return s.decode('latin1')

    def key(self):
        count = self.i32()
        if count <= 0:
            return None
        ktype = self.i32()
        rate = self.f32()
        nf = TYPE_FIELDS[ktype]
        vals = struct.unpack_from('<%df' % (nf * count), self.b, self.o)
        self.o += TYPE_SIZE[ktype] * count
        return {'type': ktype, 'rate': rate, 'count': count, 'vals': vals}


def parse(r, joints):
    r.name()
    r.skip(40)
    kp, kr, ks = r.key(), r.key(), r.key()
    ko = r.key()
    joints.append((kp, kr, ks, ko))
    ncc = r.i32()
    for _ in range(ncc):
        parse(r, joints)


def load(path):
    with open(path, 'rb') as f:
        b = f.read()
    r = Reader(b)
    joints = []
    parse(r, joints)
    if r.o != len(b):
        print(f'warning: parsed {r.o} of {len(b)} bytes')
    return joints


def main(argv):
    path = argv[0]
    top = 12
    show_all = '--all' in argv
    if '--top' in argv:
        top = int(argv[argv.index('--top') + 1])

    joints = load(path)
    rot = [j[1] for j in joints if j[1]]
    pos = [j[0] for j in joints if j[0]]
    if not rot:
        print('no rotation keys')
        return

    frames = max(k['count'] for k in rot)
    step = max(k['rate'] for k in rot) / 30.0  # key index per 30fps frame
    print(f'{path}: {len(joints)} joints, {frames} keys, key step {step:g} frame(s)')

    def rot_at(k, i):
        n = k['count']
        i = 0 if i < 0 else (n - 1 if i >= n else i)
        return k['vals'][i * 4:i * 4 + 4]

    def pos_at(k, i):
        n = k['count']
        i = 0 if i < 0 else (n - 1 if i >= n else i)
        return k['vals'][i * 3:i * 3 + 3]

    def rdist(a, b):
        d = sum(x * y for x, y in zip(a, b))
        return 1.0 - abs(d)  # 0 == identical orientation

    def pdist(a, b):
        return sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5

    deltas = []
    for i in range(1, frames):
        dr = sum(rdist(rot_at(k, i), rot_at(k, i - 1)) for k in rot)
        dp = sum(pdist(pos_at(k, i), pos_at(k, i - 1)) for k in pos)
        deltas.append((dr, dp, i))

    avg = sum(d[0] for d in deltas) / len(deltas)
    print(f'mean rotation delta {avg:.5f}')
    ranked = sorted(deltas, key=lambda d: -d[0])
    print(f'top {top} frames by rotation jump:')
    for dr, dp, i in ranked[:top]:
        print(f'  frame {i:5d}  rot {dr:9.4f} ({dr / avg:6.1f}x)  pos {dp:8.4f}')

    if show_all:
        for dr, dp, i in deltas:
            bar = '#' * min(60, int(dr / avg * 4))
            print(f'{i:5d} {dr:9.4f} {bar}')


if __name__ == '__main__':
    main(sys.argv[1:])
