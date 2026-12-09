"""Unpack the packed Item archive (Item/item.hdr + Item/item.src) into loose files.

The client loads every item mesh and texture as an ordinary file, e.g.
    Item\\5_0878_10_0.n3cpart
via CN3BaseFileAccess::LoadFromFile, which just calls CreateFile. A packed
.hdr/.src archive is invisible to it, so with only item.hdr/item.src present
every part, plug and texture load fails and characters render as nothing.

Format (little endian), as written by the tool that packed the archive:

    u32 unknown0, u32 unknown1          -- 8 byte preamble, not used here
    repeat until the header is exhausted:
        u16 name_length
        char name[name_length]
        u32 data_offset                 -- into the .src file
        u32 data_size

Offsets are not necessarily contiguous: the archive re-uses and appends data,
so entries must be indexed by (offset, size) rather than by walking .src.

The archive is also missing one class of file: 216 pieces ship their texture
(.dxt) and skinned mesh (.n3cskins) but no .n3cpart descriptor, and CN3CPart can
only load a part through that descriptor. --fill-missing-parts writes the
missing descriptors, copying the reserved word and 92-byte material byte for
byte from a sibling descriptor of the same kind so nothing has to be guessed,
and naming the .dxt/.n3cskins pair that is actually present.

A separate, older gap is not addressed here: 23 descriptors point at files that
exist nowhere in the client (Elmorad costume parts), 17 of which cannot be
repaired from any other folder.

Usage:
    python tools/tbl/unpack_item_archive.py                # extract + repair
    python tools/tbl/unpack_item_archive.py --check        # report only
    python tools/tbl/unpack_item_archive.py --force        # rewrite existing
"""
import argparse
import os
import struct
import sys

ITEM_DIR = os.path.join("bin", "Client", "Item")
HDR_NAME = "item.hdr"
SRC_NAME = "item.src"


def read_index(hdr_path):
    """Return [(name, offset, size)] from the archive header."""
    with open(hdr_path, "rb") as f:
        raw = f.read()

    if len(raw) < 8:
        raise SystemExit("%s is too small to be an archive header" % hdr_path)

    entries = []
    pos = 8  # skip the two u32 preamble words
    while pos + 2 <= len(raw):
        name_len = struct.unpack_from("<H", raw, pos)[0]
        if not 1 <= name_len <= 200 or pos + 2 + name_len + 8 > len(raw):
            break
        name = raw[pos + 2:pos + 2 + name_len]
        if not all(32 <= c < 127 for c in name):
            break
        offset, size = struct.unpack_from("<II", raw, pos + 2 + name_len)
        entries.append((name.decode("ascii"), offset, size))
        pos += 2 + name_len + 8

    if pos != len(raw):
        raise SystemExit(
            "header did not parse cleanly: consumed %d of %d bytes" % (pos, len(raw))
        )
    return entries


def extract(item_dir, entries, force):
    """Write every entry out as a loose file. Returns (written, skipped, bytes)."""
    src_path = os.path.join(item_dir, SRC_NAME)
    src_size = os.path.getsize(src_path)
    written = skipped = total = 0

    with open(src_path, "rb") as src:
        for name, offset, size in entries:
            if offset + size > src_size:
                raise SystemExit(
                    "%s points past the end of %s (%d+%d > %d)"
                    % (name, SRC_NAME, offset, size, src_size)
                )
            dest = os.path.join(item_dir, name)
            if not force and os.path.exists(dest) and os.path.getsize(dest) == size:
                skipped += 1
                continue
            src.seek(offset)
            data = src.read(size)
            if len(data) != size:
                raise SystemExit("short read for %s" % name)
            with open(dest, "wb") as out:
                out.write(data)
            written += 1
            total += size

    return written, skipped, total


# After the CN3BaseFileAccess name header, CN3CPart::Load reads a fixed block and
# then two length-prefixed path strings:
#     uint32      reserved
#     __Material  material
# __Material is 92 bytes: sizeof(_D3DMATERIAL9) is 68 (four D3DCOLORVALUE plus
# the trailing float "power"), and CN3 adds six more uint32/BOOL fields.
PART_FIXED_BYTES = 4 + 92


def _part_header_end(blob):
    """Offset of the first length-prefixed path string in a descriptor."""
    name_len = struct.unpack_from("<i", blob, 0)[0]
    return 4 + name_len + PART_FIXED_BYTES


def _descriptor_strings(blob):
    """Return (texture, skins) paths stored in a .n3cpart descriptor."""
    pos = _part_header_end(blob)
    out = []
    for _ in range(2):
        length = struct.unpack_from("<i", blob, pos)[0]
        pos += 4
        if length < 0 or pos + length > len(blob):
            raise ValueError("bad string length %d at %d" % (length, pos))
        out.append(blob[pos:pos + length].decode("latin1"))
        pos += length
    if pos != len(blob):
        raise ValueError("descriptor length mismatch (%d of %d)" % (pos, len(blob)))
    return out[0], out[1]


def _kind_of(stem):
    """'5_0878_10_0' -> 'upper' by its part index; fall back to the stem itself."""
    # The suffix is ITEM_POS * 10 as it appears in the resource name: 10 upper,
    # 20 lower, 30 head (hats), 40 gloves, 50 shoes.
    slots = {"10": "upper", "20": "lower", "30": "head", "40": "hands", "50": "feet"}
    parts = stem.split("_")
    if len(parts) >= 3 and parts[-2] in slots:
        return slots[parts[-2]]
    return os.path.splitext(stem)[0]


def fill_missing_parts(item_dir, force):
    """Synthesise the .n3cpart descriptors the archive never shipped."""
    names = set(os.listdir(item_dir))
    stems = {}
    for name in names:
        stem, dot, ext = name.rpartition(".")
        if dot and ext.lower() in ("dxt", "n3cskins", "n3cpart"):
            stems.setdefault(stem, set()).add(ext.lower())

    # A template descriptor per kind, picked from a real one in the archive.
    templates = {}
    for stem, exts in stems.items():
        if "n3cpart" not in exts:
            continue
        path = os.path.join(item_dir, stem + ".n3cpart")
        try:
            blob = open(path, "rb").read()
            _descriptor_strings(blob)
        except (ValueError, struct.error, IndexError):
            continue
        kind = _kind_of(stem)
        templates.setdefault(kind, blob)

    made = []
    for stem, exts in sorted(stems.items()):
        if "n3cpart" in exts or "n3cskins" not in exts or "dxt" not in exts:
            continue
        kind = _kind_of(stem)
        template = templates.get(kind)
        if template is None:
            continue

        # The internal name matches the .n3cskins payload's own header name, so
        # take it from there instead of inventing one.
        skins_blob = open(os.path.join(item_dir, stem + ".n3cskins"), "rb").read(64)
        inner_len = struct.unpack_from("<i", skins_blob, 0)[0]
        inner = skins_blob[4:4 + inner_len]

        tex = ("item\\" + stem + ".dxt").encode("latin1")
        skins = ("item\\" + stem + ".n3cskins").encode("latin1")

        # Copy the template's fixed block (reserved + material) byte for byte and
        # only replace the three variable-length strings around it.
        tmpl_name_len = struct.unpack_from("<i", template, 0)[0]
        prefix = template[4 + tmpl_name_len:_part_header_end(template)]

        blob = (
            struct.pack("<i", len(inner))
            + inner
            + prefix
            + struct.pack("<i", len(tex))
            + tex
            + struct.pack("<i", len(skins))
            + skins
        )
        dest = os.path.join(item_dir, stem + ".n3cpart")
        if not force and os.path.exists(dest):
            continue
        with open(dest, "wb") as out:
            out.write(blob)
        made.append(stem + ".n3cpart")

    return made


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--item-dir", default=ITEM_DIR)
    ap.add_argument("--check", action="store_true", help="report, write nothing")
    ap.add_argument("--force", action="store_true", help="rewrite existing files")
    args = ap.parse_args()

    hdr = os.path.join(args.item_dir, HDR_NAME)
    if not os.path.exists(hdr):
        raise SystemExit("no %s in %s" % (HDR_NAME, args.item_dir))

    entries = read_index(hdr)
    print("archive entries: %d" % len(entries))

    if args.check:
        missing = [n for n, _, _ in entries
                   if not os.path.exists(os.path.join(args.item_dir, n))]
        print("missing from disk: %d" % len(missing))
        for name in missing[:10]:
            print("   ", name)
        return 0 if not missing else 1

    written, skipped, total = extract(args.item_dir, entries, args.force)
    print("extracted: %d files (%d already present), %.1f MiB"
          % (written, skipped, total / (1024.0 * 1024.0)))

    made = fill_missing_parts(args.item_dir, args.force)
    print("synthesised .n3cpart descriptors: %d" % len(made))
    return 0


if __name__ == "__main__":
    sys.exit(main())
