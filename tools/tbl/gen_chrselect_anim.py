#!/usr/bin/env python3
"""Rebuild plaintext .n3anim metadata for the character-select skeletons.

Why this exists
---------------
Every .n3anim shipped with this client (470 of them: 441 in Chr, 29 in ChrSelect)
is in an encrypted/packed format that the engine in this repository cannot read:
CN3AnimControl::Load expects `int32 count` followed by `__AnimData` records made
of an int, eleven floats and a length-prefixed name, but each record in these
files is `int32 size` + `size` opaque bytes with a 16 byte header that is
identical in all 470 files.  The Knight Online community has not published a
decryptor for it either, so the metadata is unrecoverable as-is.

What is *not* lost is the animation itself: the keyframes live in the matching
.n3joint, which is plain text and parses cleanly.  The .n3anim only records
where each clip starts and ends inside that key array.

So this tool rewrites the metadata the engine can read, recovering the clip
layout from the joint:

  * total frame count = rotation key count of the joint (30 fps for ChrSelect)
  * three clips, the same three the character-select code indexes:
        0 = pre-select idle, 1 = selected, 2 = dummy
  * the two cut points are placed at the calmest frames near a third and two
    thirds of the stream, so each clip starts and ends on a low-motion frame
    instead of in the middle of a swing

The encrypted original is copied to tools/backup/chrselect_anim_encrypted/ the
first time a file is rewritten, so this is reversible.

Usage:
    python tools/tbl/gen_chrselect_anim.py            # rebuild the five files the
                                                     # character-select code uses
    python tools/tbl/gen_chrselect_anim.py --all     # every ChrSelect anim whose
                                                     # joint parses
    python tools/tbl/gen_chrselect_anim.py --dry-run
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
CHRSELECT = os.path.join(ROOT, 'bin', 'Client', 'ChrSelect')
BACKUP = os.path.join(ROOT, 'tools', 'backup', 'chrselect_anim_encrypted')

# Anim files the character select code pairs with a skeleton
# (CGameProcCharacterSelect::AddChr).
USED = [
    'upc_el_ba_wa',
    'upc_el_rf_wa',
    'upc_el_rm_wa',
    'upc_el_rm_rog',
    'upc_ka_at_wa',
]

CLIP_NAMES = ['select_wait', 'select_selected', 'select_dummy']
FPS = 30.0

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
        if n < 0 or n > 256 or self.o + n > len(self.b):
            raise ValueError(f'bad name length {n} at {self.o - 4}')
        s = self.b[self.o:self.o + n]
        self.o += n
        if s and any(c < 32 or c > 126 for c in s):
            raise ValueError(f'non-printable name at {self.o - n}')
        return s.decode('latin1')

    def key(self):
        count = self.i32()
        if count < 0 or count > 400000:
            raise ValueError(f'bad key count {count} at {self.o - 4}')
        if count == 0:
            return None
        ktype = self.i32()
        if ktype not in TYPE_FIELDS:
            raise ValueError(f'bad key type {ktype} at {self.o - 8}')
        rate = self.f32()
        vals = struct.unpack_from('<%df' % (TYPE_FIELDS[ktype] * count), self.b, self.o)
        self.o += TYPE_FIELDS[ktype] * 4 * count
        return {'type': ktype, 'rate': rate, 'count': count, 'vals': vals}


def parse_joint(path):
    with open(path, 'rb') as f:
        b = f.read()
    r = Reader(b)
    joints = []

    def walk():
        r.name()
        r.skip(40)  # pos, rot, scale
        kp, kr, ks = r.key(), r.key(), r.key()
        ko = r.key()
        joints.append((kr, kp))
        ncc = r.i32()
        for _ in range(ncc):
            walk()

    walk()
    if r.o != len(b):
        raise ValueError(f'joint parse ended at {r.o} of {len(b)} bytes')
    return joints


def motion_profile(joints):
    """Per-frame motion: how far the whole skeleton travels into that frame."""
    rots = [kr for kr, _ in joints if kr]
    poss = [kp for kr, kp in joints if kp]
    if not rots:
        raise ValueError('joint has no rotation keys')
    frames = max(k['count'] for k in rots)

    def rot_at(k, i):
        i = min(max(i, 0), k['count'] - 1)
        return k['vals'][i * 4:i * 4 + 4]

    def pos_at(k, i):
        i = min(max(i, 0), k['count'] - 1)
        return k['vals'][i * 3:i * 3 + 3]

    deltas = [0.0] * frames
    for i in range(1, frames):
        d = 0.0
        for k in rots:
            a, b = rot_at(k, i - 1), rot_at(k, i)
            d += 1.0 - abs(sum(x * y for x, y in zip(a, b)))
        for k in poss:
            a, b = pos_at(k, i - 1), pos_at(k, i)
            d += sum((x - y) ** 2 for x, y in zip(a, b)) ** 0.5
        deltas[i] = d
    return frames, deltas


def choose_cuts(frames, deltas):
    """Two cut points at low-motion frames, one per third."""
    if frames < 30:
        raise ValueError(f'only {frames} frames, too short to split into 3 clips')

    lo1, hi1 = frames // 6, frames // 2
    lo2, hi2 = frames // 2 + 1, max(frames // 2 + 2, frames * 5 // 6)
    c1 = min(range(lo1, hi1 + 1), key=lambda f: deltas[f])
    c2 = min(range(max(lo2, c1 + 10), hi2 + 1), key=lambda f: deltas[f])
    if c2 - c1 < 10:
        c2 = min(max(c1 + 10, lo2), frames - 10)
    return c1, c2


def build(clips):
    """Serialise __AnimData records exactly as CN3AnimControl::Load reads them."""
    out = bytearray()
    out += struct.pack('<i', len(clips))
    for name, start, end in clips:
        out += struct.pack('<i', 0)          # legacy string-length field, ignored
        out += struct.pack('<11f',
                           float(start), float(end), FPS,
                           0.0, 0.0,                  # plug trace range
                           0.0, 0.0,                  # sound frames
                           0.25,                      # blend time
                           0.0,                       # blend flags (int)
                           0.0, 0.0)                  # strike frames
        raw = name.encode('ascii')
        out += struct.pack('<i', len(raw))
        out += raw
    return bytes(out)


def rebuild(stem, dry_run):
    anim = os.path.join(CHRSELECT, stem + '.n3anim')
    joint = os.path.join(CHRSELECT, stem + '.n3joint')
    if not os.path.exists(anim) or not os.path.exists(joint):
        print(f'  {stem}: skipped (missing {"anim" if not os.path.exists(anim) else "joint"})')
        return False

    joints = parse_joint(joint)
    frames, deltas = motion_profile(joints)
    c1, c2 = choose_cuts(frames, deltas)
    clips = [
        (CLIP_NAMES[0], 0, c1 - 1),
        (CLIP_NAMES[1], c1, c2 - 1),
        (CLIP_NAMES[2], c2, frames - 1),
    ]
    data = build(clips)

    print(f'  {stem}: {frames} frames -> ' +
          ', '.join(f'{n} {a}..{b}' for n, a, b in clips) +
          f'  ({len(data)} bytes)')
    if dry_run:
        return True

    os.makedirs(BACKUP, exist_ok=True)
    backup = os.path.join(BACKUP, stem + '.n3anim')
    if not os.path.exists(backup):
        shutil.copy2(anim, backup)
    with open(anim, 'wb') as f:
        f.write(data)
    return True


def main(argv):
    dry_run = '--dry-run' in argv
    if '--all' in argv:
        stems = sorted(f[:-7] for f in os.listdir(CHRSELECT) if f.lower().endswith('.n3anim'))
    else:
        stems = USED

    print(f'rebuilding {len(stems)} char-select animation metadata file(s)'
          + (' [dry run]' if dry_run else ''))
    done = failed = 0
    for stem in stems:
        try:
            if rebuild(stem, dry_run):
                done += 1
        except Exception as e:
            print(f'  {stem}: FAILED - {e}')
            failed += 1
    print(f'{done} rebuilt, {failed} failed')
    if not dry_run and done:
        print(f'encrypted originals kept in {os.path.relpath(BACKUP, ROOT)}')
    return 0 if failed == 0 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
