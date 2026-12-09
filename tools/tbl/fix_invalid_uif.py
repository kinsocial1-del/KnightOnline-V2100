"""Replace .uif files referenced by UIs_us.tbl that are not real UI payloads.

The v2689 ui.src holds texture data under many .uif names, so a window that
references one loads garbage or nothing. Rather than let the client parse junk,
any file that does not walk as a complete UI record is rewritten as an empty
(but valid) placeholder.
"""
import os
import struct
import sys

from make_uif import base

MAX_CHILDREN = 512
STRING_TYPES = {0, 3, 5, 7, 10}  # base fields only


class Bad(Exception):
    pass


class Reader:
    def __init__(self, data):
        self.b = data
        self.p = 0

    def u32(self):
        if self.p + 4 > len(self.b):
            raise Bad("eof")
        v = struct.unpack_from("<I", self.b, self.p)[0]
        self.p += 4
        return v

    def skip(self, n):
        if self.p + n > len(self.b):
            raise Bad("eof")
        self.p += n

    def string(self):
        n = self.u32()
        if n > 1024:
            raise Bad("string length %d" % n)
        start = self.p
        self.skip(n)
        return self.b[start:start + n]


def walk(r, ui_type, depth=0):
    if depth > 10:
        raise Bad("depth")
    r.string()                      # name
    manifest = r.u32()
    nchild = manifest & 0xFFFF
    if nchild > MAX_CHILDREN:
        raise Bad("child count %d" % nchild)

    for _ in range(nchild):
        walk(r, r.u32(), depth + 1)

    r.string()                      # id
    r.skip(16 + 16)                 # region, movable
    r.u32()                         # style
    r.u32()                         # reserved
    r.string()                      # tooltip
    r.string()                      # sndOpen
    r.string()                      # sndClose

    if ui_type in STRING_TYPES:
        pass
    elif ui_type == 1:              # button
        r.skip(16)
        r.string()
        r.string()
    elif ui_type == 2:              # static
        r.string()
    elif ui_type == 4:              # image
        r.string()
        r.skip(16)
        r.skip(4)
    elif ui_type == 6:              # string
        font = r.string()
        if font:
            r.skip(8)
        r.skip(4)                   # color
        r.string()                  # text
        r.skip(4)                   # trailer
    elif ui_type == 8:              # edit (static + edit)
        r.string()
        r.string()
    elif ui_type == 9:              # area
        r.skip(4)
    elif ui_type == 14:             # list
        font = r.string()
        if font:
            r.skip(16)
    else:
        raise Bad("unmodelled type %d" % ui_type)


def is_valid(data):
    # The file does not record its own root type: the class that loads it does.
    # Base windows and CN3UIStatic-derived windows (one extra sound string) are
    # both plausible roots, so accept either shape.
    for root_type in (0, 2):
        r = Reader(data)
        try:
            walk(r, root_type)
        except Exception:
            continue
        if r.p == len(data):
            return True
    return False


def refs_from(path):
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import uif_refs
    return uif_refs.strings_in(path)


def main():
    ui_dir = os.path.join("bin", "Client", "UI")
    names = sorted({os.path.basename(r.replace("/", "\\"))
                    for r in refs_from(os.path.join("bin", "Client", "Data", "UIs_us.tbl"))},
                   key=str.lower)
    replaced = valid = missing = 0
    for name in names:
        path = os.path.join(ui_dir, name)
        if not os.path.exists(path):
            with open(path, "wb") as f:
                f.write(base())
            missing += 1
            continue
        data = open(path, "rb").read()
        if is_valid(data):
            valid += 1
            continue
        with open(path, "wb") as f:
            f.write(base())
        replaced += 1
        if replaced <= 8:
            print("placeholder  %-36s (%d bytes)" % (name, len(data)))

    print("referenced: %d  valid: %d  replaced: %d  created-missing: %d"
          % (len(names), valid, replaced, missing))


if __name__ == "__main__":
    main()
