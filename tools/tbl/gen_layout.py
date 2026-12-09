"""Extract the column layout the client's own structs imply, for every table.

The client validates `sizeof(Type)` against the column types in each .tbl, so a
table is only loadable when its declared columns match its C++ struct exactly.
This maps each `CN3TableBase<T>` member to the struct definition in GameDef.h and
prints the number of columns + total byte size the client expects.
"""
import re

ROOT = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)"
GAMEDEF = ROOT + r"\Client\WarFare\GameDef.h"
GAMEBASE = ROOT + r"\Client\WarFare\GameBase.cpp"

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

src = open(GAMEDEF, encoding="utf-8", errors="replace").read().replace("\r", "")

# typedef struct X { ... } Y;
structs = {}
for m in re.finditer(r"typedef\s+struct\s+[_A-Za-z0-9]+\s*\{(.*?)\}\s*([_A-Za-z0-9]+)\s*;", src, re.S):
    body = m.group(1)
    structs[m.group(2)] = body
    structs[m.group(2).lstrip("_")] = body

layouts = {}
for name, body in structs.items():
    types = []
    ok = True
    for line in body.splitlines():
        line = line.split("//")[0].strip()
        if not line or line.startswith("#"):
            continue
        mm = re.match(r"([A-Za-z_][\w:]*)\s+[\w\[\]]+\s*;", line)
        if not mm:
            continue
        t = mm.group(1)
        if t not in CPP:
            ok = False
            break
        types.append(CPP[t])
    if ok and types:
        layouts[name] = types

print("parsed structs:", len(layouts))

# CN3TableBase<__TABLE_X> CGameBase::file_Tbl_X;
gb = open(GAMEBASE, encoding="utf-8", errors="replace").read().replace("\r", "")
members = dict(
    (m.group(2), m.group(1))
    for m in re.finditer(r"CN3TableBase<\s*(\w+)\s*>\s+CGameBase::(\w+)\s*;", gb)
)
print("table members:", len(members))

# which file each member loads
loads = {}
for m in re.finditer(r'szFN\s*=\s*"Data\\\\\\\\(\w+?)(?:"\s*\+\s*szLangTail|\.tbl")', gb):
    pass

for member, struct in sorted(members.items()):
    lay = layouts.get(struct)
    if not lay:
        print(f"  ?? {member} -> {struct}: not found")
        continue
    size = sum(s for _, s in lay)
    print(f"{member:28s} {struct:22s} cols={len(lay):4d} bytes={size:6d}")
