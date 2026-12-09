"""Extract C++ struct layouts from GameDef.h for validating converted tables."""
import re
import sys

ROOT = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)"
PATH = ROOT + r"\Client\WarFare\GameDef.h"

CPP = {
    "std::string": (7, 24),
    "char": (1, 1),
    "uint8_t": (2, 1),
    "int16_t": (3, 2),
    "uint16_t": (4, 2),
    "int32_t": (5, 4),
    "int": (5, 4),
    "uint32_t": (6, 4),
    "DWORD": (6, 4),
    "float": (8, 4),
    "double": (9, 8),
}

raw = open(PATH, encoding="utf-8", errors="replace").read().replace("\r", "")
# strip block and line comments so braces in comments do not confuse matching
raw = re.sub(r"/\*.*?\*/", "", raw, flags=re.S)
raw = re.sub(r"//[^\n]*", "", raw)

layouts = {}
for m in re.finditer(r"typedef\s+struct\s+[_A-Za-z0-9]*\s*\{", raw):
    start = m.end()
    depth = 1
    i = start
    while i < len(raw) and depth:
        if raw[i] == "{":
            depth += 1
        elif raw[i] == "}":
            depth -= 1
        i += 1
    body = raw[start : i - 1]
    tail = re.match(r"\s*([\w]+)\s*;", raw[i:])
    if not tail:
        continue
    typedef = tail.group(1)
    types = []
    ok = True
    for line in body.split(";"):
        line = line.strip()
        if not line:
            continue
        mm = re.match(r"([A-Za-z_][\w:]*)\s+(.*)$", line)
        if not mm:
            continue
        t = mm.group(1)
        if t not in CPP:
            ok = False
            break
        types.append(CPP[t])
    if ok and types:
        layouts[typedef] = types
        layouts[typedef.lstrip("_")] = types

if __name__ == "__main__":
    want = sys.argv[1:] or sorted(layouts)
    for name in want:
        lay = layouts.get(name)
        if not lay:
            print(f"{name:32s} NOT FOUND")
            continue
        print(f"{name:32s} cols={len(lay):4d} bytes={sum(s for _, s in lay):6d}")
