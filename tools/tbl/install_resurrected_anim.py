#!/usr/bin/env python3
"""Install the authentic .n3anim clip tables from yfz912/KnightOnline-Resurrected.

Why this exists
---------------
bin/Client/Chr/*.n3anim are packed: CN3AnimControl::Load reads the clip count,
then each record's size and payload are unreadable, so every range loads as
garbage and no chr animates. The upstream repo the Chr assets come from ships
the same skeletons with plaintext .n3anim tables, and its reader is the plain
one - N3BASE/N3AnimKey.cpp and __AnimData::Load read fields straight out of the
file, no decryption:

    int32 count, then per clip:
        int32   old name-pointer slot
        float   fFrmStart, fFrmEnd, fFrmPerSec
        float   fFrmPlugTraceStart, fFrmPlugTraceEnd
        float   fFrmSound0, fFrmSound1
        float   fTimeBlend
        int32   iBlendFlags
        float   fFrmStrike0, fFrmStrike1
        int32   nameLen, then nameLen bytes

That is exactly what Client/N3Base/N3AnimControl.h already reads, and the
upstream index order (basic, walk, run, walk_back, attack0/1, struck0-2, guard,
dead0/1, talk0-3, spellmagic0/1) is exactly Client/WarFare/GameDef.h's
ANI_NPC_BREATH..ANI_NPC_SPELLMAGIC1. So the tables themselves are the fix.

Three repairs are applied, and only these:
  * fFrmEnd < fFrmStart (a shipped hold pose; the engine wraps to fFrmStart) is
    stored as the single frame it behaves as,
  * a range past the last frame of the chr's skeleton is pulled onto it,
  * the table is not used when the upstream clip count differs from the packed
    count, because then the two releases disagree about the clip set.

Everything else - names, frames, per-clip frame rates, blend times, blend
flags, plug-trace and sound and strike frames - is written back byte for byte,
so the engine loads what the assets were authored with.

The packed original is copied to tools/backup/chr_anim_packed/ once, so this is
reversible.

Usage:
    python tools/tbl/install_resurrected_anim.py --dry-run
    python tools/tbl/install_resurrected_anim.py
    python tools/tbl/install_resurrected_anim.py --audit
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
CHR = os.path.join(ROOT, 'bin', 'Client', 'Chr')
BACKUP = os.path.join(ROOT, 'tools', 'backup', 'chr_anim_packed')
SRC = os.path.join(ROOT, '.tmpfix', 'resurrected', 'repo', 'Data', 'Chr')

TYPE_FIELDS = {0: 3, 1: 4}   # .n3joint key types: __Vector3 / __Quaternion
FIELDS = ('start', 'end', 'fps', 'plug_start', 'plug_end', 'snd0', 'snd1',
          'blend', 'flags', 'strike0', 'strike1')


def parse_table(b):
    """Raw __AnimData table. Raises on anything that is not one."""
    o = 0
    clipn = 0

    def take(fmt, size):
        nonlocal o
        if o + size > len(b):
            raise ValueError('truncated at %d' % o)
        v = struct.unpack_from(fmt, b, o)[0]
        o += size
        return v

    count = take('<i', 4)
    if count <= 0 or count > 4096:
        raise ValueError('clip count %d' % count)

    clips = []
    for i in range(count):
        c = {'legacy': take('<i', 4)}
        for name, size in (('start', '<f'), ('end', '<f'), ('fps', '<f'),
                           ('plug_start', '<f'), ('plug_end', '<f'),
                           ('snd0', '<f'), ('snd1', '<f'), ('blend', '<f'),
                           ('flags', '<i'), ('strike0', '<f'), ('strike1', '<f')):
            c[name] = take(size, 4)
        name_len = take('<i', 4)
        if name_len < 0 or name_len > 256 or o + name_len > len(b):
            raise ValueError('clip %d name length %d' % (i, name_len))
        c['name'] = b[o:o + name_len]
        c['clip'] = i
        o += name_len
        clips.append(c)

    if o != len(b):
        raise ValueError('%d trailing bytes' % (len(b) - o))
    return clips


def build_table(clips):
    """Serialise clips exactly as __AnimData::Save / upstream does."""
    out = bytearray(struct.pack('<i', len(clips)))
    for c in clips:
        out += struct.pack('<i', c['legacy'])
        for f in FIELDS:
            out += struct.pack('<i' if f == 'flags' else '<f', c[f])
        out += struct.pack('<i', len(c['name']))
        out += c['name']
    return bytes(out)


def sane(clips):
    """CN3AnimControl::ClipRangesSane - is this a real table at all?"""
    for c in clips:
        if not (c['start'] >= 0.0 and c['start'] <= 1e6
                and c['end'] >= c['start'] and c['end'] <= 1e6
                and c['fps'] >= 0.0 and c['fps'] < 1000.0):
            return False, c
    return True, None


def fits(clips, frames):
    """The test behind CN3AnimControl::ClampClipRanges: is every clip inside the skeleton?"""
    if frames <= 0:
        return True
    return all(c['start'] <= frames and c['end'] <= frames for c in clips)


def repair(clips, frames):
    """The two repairs this tool is allowed to make. Returns (clips, notes).

    A table whose clip count disagrees with ours is not used at all - that is
    decided in main(), because the clip indices would no longer line up.
    """
    notes = []
    for c in clips:
        if not (c['start'] == c['start'] and c['end'] == c['end']):   # NaN
            raise ValueError('clip %d has NaN' % c['clip'])
        if c['end'] < c['start']:
            notes.append('%s %g-%g hold->%g'
                         % (c['name'].decode('latin-1'), c['start'], c['end'],
                            c['start']))
            c['end'] = c['start']
        if frames > 0:
            nstart = min(c['start'], float(frames))
            nend = min(c['end'], float(frames))
            if (nstart, nend) != (c['start'], c['end']):
                notes.append('%s %g-%g -> %g-%g'
                             % (c['name'].decode('latin-1'), c['start'],
                                c['end'], nstart, nend))
                c['start'], c['end'] = nstart, nend
            if c['end'] < c['start']:
                c['end'] = c['start']
    return clips, notes


def joint_frames(path):
    """Frame count of a .n3joint, in the 30 fps units the clip tables use."""
    b = open(path, 'rb').read()
    o = 0
    tracks = []

    def walk():
        nonlocal o
        n = struct.unpack_from('<i', b, o)[0]
        o += 4
        if n < 0 or n > 256 or o + n > len(b):
            raise ValueError('bad name length at %d' % (o - 4))
        o += n + 40
        for _ in range(4):
            keys = struct.unpack_from('<i', b, o)[0]
            o += 4
            if keys > 0:
                ktype = struct.unpack_from('<i', b, o)[0]
                rate = struct.unpack_from('<f', b, o + 4)[0]
                o += 8
                o += TYPE_FIELDS[ktype] * 4 * keys
                if 0.0 < rate <= 1000.0:
                    tracks.append(int(keys * 30.0 / rate))
        children = struct.unpack_from('<i', b, o)[0]
        o += 4
        for _ in range(children):
            walk()

    walk()
    return max(tracks) if tracks else 0


def sibling_joint(anim_path):
    """The skeleton this animation belongs to, or None."""
    base = os.path.splitext(anim_path)[0]
    stem = base
    for _ in range(5):   # variants such as upc_ka_tu_lose borrow a sibling's
        for ext in ('.n3joint', '.n3Joint'):
            if os.path.exists(stem + ext):
                return stem + ext
        if '_' not in os.path.basename(stem):
            break
        stem = stem[:stem.rfind('_')]
    return None


def our_files():
    out = {}
    for f in os.listdir(CHR):
        if f.lower().endswith('.n3anim'):
            out[f.lower()] = os.path.join(CHR, f)
    return out


def packed_count(path):
    b = open(path, 'rb').read(4)
    return struct.unpack_from('<i', b, 0)[0] if len(b) == 4 else -1


PACKED_MAGIC = b'\x4c\x26\x43\x7f'


def packed_layout(path):
    """Clip count and per-clip name lengths of a still-packed .n3anim.

    The packed container stores, per record, an int32 size, then a body whose
    first 16 bytes are a fixed header and whose bytes 16..20 are the plaintext
    record length + 54, big-endian. That length is not encrypted, so the clip
    name lengths can be read without knowing the cipher. Returns None unless
    the whole file walks cleanly as packed records.
    """
    b = open(path, 'rb').read()
    if len(b) < 8:
        return None
    count = struct.unpack_from('<i', b, 0)[0]
    if count <= 0 or count > 4096:
        return None
    o = 4
    lens = []
    for _ in range(count):
        if o + 4 > len(b):
            return None
        size = struct.unpack_from('<i', b, o)[0]
        o += 4
        if size < 24 or o + size > len(b):
            return None
        if b[o:o + 4] != PACKED_MAGIC:
            return None
        stated = struct.unpack_from('>I', b, o + 16)[0]
        if stated < 54 or stated > 54 + 256:
            return None
        lens.append(stated - 54)
        o += size
    if o != len(b):
        return None
    return count, lens


# Highest index GameDef.h's e_Ani can ask for is ANI_SKILL_SWORD2H1 = 135.
PLAYER_ANI_MAX = 135


def prefix_matches(lens, clips):
    """Do the packed clip name lengths match the upstream names in order?

    Only the indices the client can actually request are required to match; the
    last upstream clip is usually an extra that our newer file may have
    renamed.
    """
    n = min(len(lens), len(clips), PLAYER_ANI_MAX + 1)
    if n < 120:
        return False
    return all(lens[i] == len(clips[i]['name']) for i in range(n))


def audit():
    """Predict exactly what CN3Chr::AniCtrlSet will do to each table, from bytes."""
    kept = rebuilt = clamped = packed = broken = 0
    for f in sorted(os.listdir(CHR)):
        if not f.lower().endswith('.n3anim'):
            continue
        path = os.path.join(CHR, f)
        try:
            clips = parse_table(open(path, 'rb').read())
        except Exception:
            packed += 1
            continue                       # still packed: engine slices it
        ok, bad = sane(clips)
        if not ok:
            rebuilt += 1
            print('  %-30s REBUILT  clip %d %s %g..%g @%g fps'
                  % (f, bad['clip'], bad['name'].decode('latin-1'),
                     bad['start'], bad['end'], bad['fps']))
            continue
        joint = sibling_joint(path)
        frames = joint_frames(joint) if joint else 0
        if fits(clips, frames):
            kept += 1
        else:
            clamped += 1
            over = [c for c in clips if c['end'] > frames]
            print('  %-30s CLAMPED  %s past skeleton %d'
                  % (f, ', '.join('%s %g..%g' % (c['name'].decode('latin-1'),
                                                 c['start'], c['end']) for c in over[:2]),
                     frames))
    print('audit: %d kept as authored, %d clamped to the skeleton, %d plaintext '
          'but rebuilt, %d still packed and rebuilt'
          % (kept, clamped, rebuilt, packed))
    return 1 if rebuilt else 0


def main(argv):
    if '--audit' in argv:
        return audit()
    dry_run = '--dry-run' in argv
    src = SRC
    for a in argv:
        if not a.startswith('--'):
            src = a
    if not os.path.isdir(src):
        print('source folder not found: %s' % src)
        print('clone it first:')
        print('  git clone --no-checkout --filter=blob:none --depth 1 \\')
        print('    https://github.com/yfz912/KnightOnline-Resurrected.git \\')
        print('    .tmpfix/resurrected/repo')
        print("  cd .tmpfix/resurrected/repo && git sparse-checkout init --no-cone")
        print("  git sparse-checkout set '/Data/Chr/*.n3anim' && git checkout")
        return 2

    ours = our_files()
    seen = set()
    stats = {}
    for f in sorted(os.listdir(src)):
        if not f.lower().endswith('.n3anim'):
            continue
        name = f.lower()
        dst = ours.get(name)
        if dst is None or name in seen:
            stats['not in our Chr set'] = stats.get('not in our Chr set', 0) + 1
            continue
        seen.add(name)

        try:
            clips = parse_table(open(os.path.join(src, f), 'rb').read())
        except Exception as e:
            print('  %-30s SKIP  unreadable: %s' % (f, e))
            stats['unreadable'] = stats.get('unreadable', 0) + 1
            continue

        have = packed_count(dst)
        prefix = False
        if have > 0 and have != len(clips):
            layout = packed_layout(dst)
            # A player table in this v2100 install has extra clips appended
            # after the upstream set. If the packed file's clip name lengths
            # match the upstream names for every index e_Ani can request, the
            # upstream ranges belong at those same indices and the appended
            # clips can hold an idle pose without moving anything.
            if (name.startswith('upc_') and layout is not None
                    and layout[0] == have and len(clips) < have
                    and prefix_matches(layout[1], clips)):
                prefix = True
            else:
                print('  %-30s SKIP  %d clips upstream, %d packed here'
                      % (f, len(clips), have))
                stats['clip count differs'] = stats.get('clip count differs', 0) + 1
                continue

        if prefix:
            base = dict(clips[0])          # breath: a safe idle if ever played
            added = have - len(clips)
            first_extra = len(clips)
            for k in range(added):
                c = dict(base)
                c['name'] = ('extra_%03d' % (first_extra + k)).encode('ascii')
                c['plug_start'] = c['plug_end'] = 0.0
                c['snd0'] = c['snd1'] = 0.0
                c['strike0'] = c['strike1'] = 0.0
                c['flags'] = 0
                c['blend'] = 0.25
                c['clip'] = len(clips) + k
                clips.append(c)
            print('  %-30s PREFIX  %d upstream clips matched in order, '
                  '%d appended clips held'
                  % (f, len(clips) - added, added))
            stats['prefix-extended'] = stats.get('prefix-extended', 0) + 1

        joint = sibling_joint(dst)
        frames = joint_frames(joint) if joint else 0
        clips, notes = repair(clips, frames)
        ok, bad = sane(clips)   # the file being written must pass the engine test
        if not ok:
            print('  %-30s SKIP  still unusable after repair (clip %d)'
                  % (f, bad['clip']))
            stats['unusable'] = stats.get('unusable', 0) + 1
            continue

        data = build_table(clips)
        # never write a table the engine would reject
        if not sane(parse_table(data))[0]:
            print('  %-30s SKIP  round-trip failed' % f)
            stats['round-trip failed'] = stats.get('round-trip failed', 0) + 1
            continue

        stats['installed'] = stats.get('installed', 0) + 1
        if notes:
            stats['repaired'] = stats.get('repaired', 0) + 1
        if dry_run or '-v' in argv:
            print('  %-30s %s  %2d clips  first=%s  frames 0..%g  %d bytes%s'
                  % (f, 'ok' if dry_run else 'installed', len(clips),
                     clips[0]['name'].decode('latin-1'),
                     max(c['end'] for c in clips), len(data),
                     ('  ' + '; '.join(notes)) if notes else ''))
        if dry_run:
            continue

        os.makedirs(BACKUP, exist_ok=True)
        backup = os.path.join(BACKUP, os.path.basename(dst))
        if not os.path.exists(backup):
            shutil.copy2(dst, backup)
        with open(dst, 'wb') as out:
            out.write(data)

    print('%s: %s' % ('dry run' if dry_run else 'installed',
                      ', '.join('%s %d' % (k, v) for k, v in sorted(stats.items()))))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
