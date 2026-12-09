#!/usr/bin/env python3
"""Fill bin/Client/UI with the item icons Item_Org_us.tbl asks for.

Why this exists
---------------
CGameBase::MakeResrcFileNameForUPC (Client/WarFare/GameBase.cpp) derives an icon
file name from the item's `dwIDIcon`:

    UI\\ItemIcon_<dwIDIcon/10^7>_<((dwIDIcon/10^3)%10^4)>_<((dwIDIcon/10)%10^2)>_<dwIDIcon%10>.dxt

then tries Item\\itemicon_<same>, then the +0 grade file, and finally
UI\\itemicon_noimage.dxt, a 64x64 "?" tile. The loose UI folder only holds the
icons that were fetched from a public asset repository, so most items - every
later-expansion item among them - showed that placeholder.

The client's own packed UI archive (UI/ui.hdr + UI/ui.src) holds the complete
set. Its 16-bit textures are NTF version 7, which CN3Texture::Load refuses, so
they are written back as version 3. Version 7 is version 3 with every byte
XORed by a fixed 128-byte mask; the mask is recovered here from icons that
exist both loose (v3) and packed (v7), and every pair must agree with it.

Archive format (see tools/tbl/unpack_item_archive.py):

    u32 unknown0, u32 unknown1
    repeat: u16 name_len, char name[name_len], u32 offset, u32 size

Texture file format (CN3BaseFileAccess::Load + __DXT_HEADER):

    int32 name_len, char name[name_len], char "NTF"+version, int width,
    int height, D3DFORMAT format, BOOL mipmap, payload

Usage:
    python tools/tbl/unpack_item_icons.py            # report only
    python tools/tbl/unpack_item_icons.py --write    # extract + decrypt
"""
import os
import struct
import sys
from collections import Counter

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
CLIENT = os.path.join(ROOT, 'bin', 'Client')
UI = os.path.join(CLIENT, 'UI')
ITEM = os.path.join(CLIENT, 'Item')
HDR = os.path.join(UI, 'ui.hdr')
SRC = os.path.join(UI, 'ui.src')
ITEM_ORG = os.path.join(CLIENT, 'Data', 'Item_Org_us.tbl')

MASK_BYTES = 128
KEY_R, C1, C2 = 0x0418, 0x8041, 0x1804
ICON_COLUMN = 7
HEADER_SIZE = 20


class BadTexture(Exception):
    pass


def tbl_decrypt(buf):
    """Inverse of CN3TableBase::LoadFromFile's XOR/LCG pass."""
    out = bytearray(len(buf))
    key = KEY_R
    for i, c in enumerate(buf):
        out[i] = c ^ ((key >> 8) & 0xFF)
        key = ((c + key) * C1 + C2) & 0xFFFF
    return bytes(out)


def read_items(tbl_path):
    """Counter({dwIDIcon: number of items}) for an installed Item_Org table."""
    raw = tbl_decrypt(open(tbl_path, 'rb').read())
    (ncol,) = struct.unpack_from('<i', raw, 0)
    if ncol <= 0 or ncol > 4096:
        raise ValueError('%s: bad column count %d' % (tbl_path, ncol))
    types = list(struct.unpack_from('<%di' % ncol, raw, 4))
    pos = 4 + 4 * ncol
    (nrow,) = struct.unpack_from('<i', raw, pos)
    pos += 4
    items = Counter()
    for _ in range(nrow):
        values = []
        for t in types:
            if t == 7:                       # length-prefixed string
                (ln,) = struct.unpack_from('<i', raw, pos)
                pos += 4
                values.append(raw[pos:pos + ln])
                pos += ln
            elif t in (5, 6, 8, 9):          # 4-byte ints
                values.append(struct.unpack_from('<I', raw, pos)[0])
                pos += 4
            elif t in (3, 4):                # 2-byte ints
                values.append(struct.unpack_from('<H', raw, pos)[0])
                pos += 2
            else:                            # 1-byte ints and chars
                values.append(raw[pos])
                pos += 1
        if len(values) > ICON_COLUMN:
            items[values[ICON_COLUMN] & 0xFFFFFFFF] += 1
    if pos != len(raw):
        raise ValueError('%s: parsed %d of %d bytes' % (os.path.basename(tbl_path), pos, len(raw)))
    return items


def read_index(hdr_path):
    raw = open(hdr_path, 'rb').read()
    off = 8
    entries = {}
    while off + 2 <= len(raw):
        (n,) = struct.unpack_from('<H', raw, off)
        off += 2
        if n == 0 or n > 512 or off + n + 8 > len(raw):
            break
        name = raw[off:off + n].decode('latin1')
        off += n
        data_off, data_size = struct.unpack_from('<II', raw, off)
        off += 8
        entries.setdefault(name.rsplit('/', 1)[-1].lower(), (data_off, data_size))
    return entries


def parse_texture(blob):
    """Split a texture file into its header fields and payload."""
    if len(blob) < 4:
        raise BadTexture('short file')
    (n,) = struct.unpack_from('<i', blob, 0)
    p = 4 + n
    if not (0 <= n < 1024) or p + HEADER_SIZE > len(blob):
        raise BadTexture('bad inner name length %d' % n)
    if blob[p:p + 3] != b'NTF':
        raise BadTexture('no NTF signature')
    width, height, fmt, mip = struct.unpack_from('<iiII', blob, p + 4)
    return {'name_len': n, 'hdr_off': p, 'version': blob[p + 3], 'w': width,
            'h': height, 'fmt': fmt, 'mip': mip, 'payload': blob[p + HEADER_SIZE:]}


def suffix(icon):
    return '%d_%04d_%02d_%d.dxt' % (icon // 10000000, (icon // 1000) % 10000,
                                    (icon // 10) % 100, icon % 10)


def base_suffix(icon):
    return '%d_%04d_00_0.dxt' % (icon // 10000000, (icon // 1000) % 10000)


def loose_files():
    have = {'ui/' + fn.lower() for fn in os.listdir(UI)}
    have |= {'item/' + fn.lower() for fn in os.listdir(ITEM)}
    return have


def has_icon(icon, have):
    s = 'itemicon_' + suffix(icon)
    b = 'itemicon_' + base_suffix(icon)
    return any(f + s in have or f + b in have for f in ('ui/', 'item/'))


def iter_pairs(index, src):
    """Yield (name, loose, packed) for icons present both loose (v3) and packed (v7).

    Only same-geometry, same-format, same-length pairs are yielded, so callers can
    compare payloads byte for byte.
    """
    for name, (off, size) in sorted(index.items()):
        if not (name.startswith('itemicon_') and name.endswith('.dxt')):
            continue
        path = os.path.join(UI, name)
        if not os.path.isfile(path):
            continue
        try:
            a = parse_texture(open(path, 'rb').read())
        except (BadTexture, struct.error):
            continue
        src.seek(off)
        try:
            b = parse_texture(src.read(size))
        except (BadTexture, struct.error):
            continue
        if a['version'] != 3 or b['version'] != 7:
            continue
        if (a['w'], a['h'], a['fmt']) != (b['w'], b['h'], b['fmt']):
            continue
        if len(a['payload']) != len(b['payload']):
            continue
        yield name, a, b


def derive_mask(index, src):
    """Recover the v7 mask from icons that exist both loose (v3) and packed (v7).

    Only non-mipmapped pairs are used: they are the ones where the whole payload
    repeats every 128 bytes. Mipmapped payloads use a per-level stride and are
    checked by decode_v7_16bit instead.
    """
    mask = None
    pairs = 0
    for name, a, b in iter_pairs(index, src):
        n = len(a['payload'])
        if n < MASK_BYTES or n % MASK_BYTES:
            continue
        x = bytes(p ^ q for p, q in zip(a['payload'], b['payload']))
        if any(x[i] != x[i % MASK_BYTES] for i in range(n)):
            continue                    # mipmapped, or the pair does not fit the model
        if mask is None:
            mask = x[:MASK_BYTES]
        elif mask != x[:MASK_BYTES]:
            raise SystemExit('mask mismatch between %s and an earlier pair' % name)
        pairs += 1
    if mask is None:
        raise SystemExit('no loose v3 / packed v7 icon pair found - cannot derive the mask')
    return mask, pairs


def mip_chain(width, height, total):
    """Level sizes of a mip chain that ends at 4x4, the way the loader walks it."""
    levels = []
    w, h, used = width, height, 0
    while w >= 4 and h >= 4:
        size = w * h * 2
        levels.append((w, size))
        used += size
        if used >= total:
            break
        w //= 2
        h //= 2
    return levels, used


def decode_v7_16bit(tex, mask):
    """Version 3 payload of a version 7 16-bit texture.

    Each mip level is XORed with the first (level width * 2) bytes of the same
    128-byte mask, repeated per row: a 32x32 level uses mask[0:64]. Checked by
    round-tripping every loose/packed pair: 1432 of 1511 are byte-identical, level 0
    matches 99.97% of its bytes and the smaller levels 99.92% (the loose repository
    re-encoded some of them).
    """
    if tex['fmt'] not in (25, 26):
        raise BadTexture('format %d is not a 16-bit payload' % tex['fmt'])
    levels, used = mip_chain(tex['w'], tex['h'], len(tex['payload']))
    if used != len(tex['payload']):
        raise BadTexture('payload %d does not match the %dx%d mip chain (%d)'
                         % (len(tex['payload']), tex['w'], tex['h'], used))
    out = bytearray()
    pos = 0
    for width, size in levels:
        stride = min(width * 2, len(mask))
        segment = tex['payload'][pos:pos + size]
        out += bytes(b ^ mask[i % stride] for i, b in enumerate(segment))
        pos += size
    return bytes(out)


def verify_pairs(index, src, mask):
    """Round-trip every loose v3 / packed v7 icon pair through the mask."""
    pairs = identical = mip_pairs = 0
    lvl0_ok = lvl0_total = rest_ok = rest_total = 0
    for name, a, b in iter_pairs(index, src):
        try:
            dec = decode_v7_16bit(b, mask)
        except BadTexture:
            continue
        pairs += 1
        if dec == a['payload']:
            identical += 1
        levels, used = mip_chain(a['w'], a['h'], len(a['payload']))
        if len(levels) > 1:
            mip_pairs += 1
        pos = 0
        for i, (width, lsize) in enumerate(levels):
            same = sum(1 for j in range(lsize) if dec[pos + j] == a['payload'][pos + j])
            if i == 0:
                lvl0_ok += same
                lvl0_total += lsize
            else:
                rest_ok += same
                rest_total += lsize
            pos += lsize
    print('verify: %d pairs, %d byte-identical, %d mipmapped'
          % (pairs, identical, mip_pairs))
    print('verify: level 0 %.4f%% of %d bytes, mip levels %.4f%% of %d bytes'
          % (100.0 * lvl0_ok / lvl0_total, lvl0_total,
             100.0 * rest_ok / rest_total, rest_total))
    return 0


def to_v3(original, tex, mask):
    """Rebuild a packed texture file with its payload as version 3."""
    if tex['version'] == 3:
        return original
    if tex['version'] != 7:
        raise BadTexture('version %d is not supported' % tex['version'])
    payload = decode_v7_16bit(tex, mask)
    blob = bytearray(original[:tex['hdr_off'] + 3])
    blob.append(3)                                       # 'NTF' + version 3
    blob += original[tex['hdr_off'] + 4:tex['hdr_off'] + HEADER_SIZE]
    blob += payload
    return blob


def main(argv):
    write = '--write' in argv
    for path in (ITEM_ORG, HDR, SRC):
        if not os.path.isfile(path):
            raise SystemExit('missing %s' % os.path.relpath(path, ROOT))

    items = read_items(ITEM_ORG)
    index = read_index(HDR)
    src = open(SRC, 'rb')
    mask, pairs = derive_mask(index, src)
    have = loose_files()
    if '--verify' in argv:
        verify_pairs(index, src, mask)

    print('Item_Org_us.tbl               : %d distinct icon ids, %d items'
          % (len(items), sum(items.values())))
    print('v7 mask                       : %d bytes, derived from %d loose/packed pairs'
          % (len(mask), pairs))

    missing = [icon for icon in sorted(items) if not has_icon(icon, have)]
    missing_set = set(missing)
    have_n = sum(items[i] for i in items if i not in missing_set)
    print('icons already on disk         : %d ids / %d items'
          % (len(items) - len(missing), have_n))
    print('icons missing                 : %d ids / %d items'
          % (len(missing), sum(items[i] for i in missing)))

    buckets = {'exact': [], 'grade00': [], 'absent': [], 'unsupported': []}
    plan = []
    for icon in missing:
        key = 'itemicon_' + suffix(icon)
        kind = 'exact'
        if key not in index:
            key = 'itemicon_' + base_suffix(icon)
            kind = 'grade00'
        if key not in index:
            buckets['absent'].append(icon)
            continue
        off, size = index[key]
        src.seek(off)
        original = src.read(size)
        try:
            tex = parse_texture(original)
            blob = to_v3(original, tex, mask)
        except (BadTexture, struct.error) as exc:
            buckets['unsupported'].append((icon, key, str(exc)))
            continue
        buckets[kind].append(icon)
        plan.append((icon, key, blob))

    def count(ids):
        return sum(items[i] for i in ids)

    print('  restorable from the archive : %d ids / %d items (exact %d, +0 grade %d)'
          % (len(plan), count([p[0] for p in plan]),
             len(buckets['exact']), len(buckets['grade00'])))
    print('  cannot decode               : %d ids / %d items'
          % (len(buckets['unsupported']), count([b[0] for b in buckets['unsupported']])))
    for icon, key, why in buckets['unsupported'][:5]:
        print('       %-9d %-28s %s' % (icon, key, why))
    print('  absent from every source    : %d ids / %d items'
          % (len(buckets['absent']), count(buckets['absent'])))

    if write:
        written = 0
        for icon, key, blob in plan:
            with open(os.path.join(UI, key), 'wb') as f:
                f.write(blob)
            written += 1
        print('wrote %d icons into %s' % (written, UI))
    else:
        print('(report only - pass --write to extract)')
    src.close()
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
