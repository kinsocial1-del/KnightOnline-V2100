"""Create empty but valid .uif files for UI names the client references but lacks.

The on-disk layout (see CN3UIBase::Load) is:
    string name
    u32 manifest        (low 16 bits = child count)
    [u32 childType, child record] * childCount
    string id
    RECT region
    RECT movable
    u32 style
    u32 reserved
    string tooltip
    string sndOpen
    string sndClose
A base widget stops there, which is a complete 64-byte empty UI.
"""
import os
import struct
import sys

UI_DIR = os.path.join("bin", "Client", "UI")


def s(text):
    b = text.encode("latin1") if isinstance(text, str) else text
    return struct.pack("<I", len(b)) + b


def base(children=(), id_="", rect=(0, 0, 0, 0), style=0, reserved=0):
    out = bytearray()
    out += s("")
    out += struct.pack("<I", len(children) & 0xFFFF)
    for child_type, child in children:
        out += struct.pack("<I", child_type)
        out += child
    out += s(id_)
    out += struct.pack("<4i", *rect)
    out += struct.pack("<4i", 0, 0, 0, 0)
    out += struct.pack("<II", style, reserved)
    out += s("") + s("") + s("")
    return bytes(out)


def main(names):
    os.makedirs(UI_DIR, exist_ok=True)
    made = 0
    for name in names:
        name = name.strip().replace("/", "\\")
        if not name:
            continue
        base_name = name.split("\\")[-1]
        if not base_name.lower().endswith(".uif"):
            continue
        path = os.path.join(UI_DIR, base_name)
        if os.path.exists(path):
            print("exists  %s" % base_name)
            continue
        with open(path, "wb") as f:
            f.write(base())
        made += 1
        print("created %s (%d bytes)" % (base_name, os.path.getsize(path)))
    print("placeholders written:", made)


if __name__ == "__main__":
    if len(sys.argv) > 1:
        main(sys.argv[1:])
    else:
        main(sys.stdin.read().splitlines())
