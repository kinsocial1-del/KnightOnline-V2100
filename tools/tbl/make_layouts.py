"""Build layouts.json: table file base name -> exact column DATA_TYPE list.

The client's CN3TableBase<T>::Load rejects a .tbl whose declared columns do not
add up to sizeof(T), so every file must be written with exactly the columns its
C++ struct declares. Rather than parsing C++ loosely, this pairs each known
loader line in GameBase.cpp with the struct that member is declared as.
"""
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from struct_layout import layouts as struct_layouts  # noqa: E402

ROOT = r"C:\Users\benne\OneDrive\Desktop\Knight Online (v2100)"
GAMEBASE = os.path.join(ROOT, "Client", "WarFare", "GameBase.cpp")
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "node", "layouts.json")

gb = open(GAMEBASE, encoding="utf-8", errors="replace").read().replace("\r", "")

# member -> C++ struct, from the declarations at the top of GameBase.cpp
member_struct = {
    m.group(2): m.group(1)
    for m in re.finditer(
        r"CN3TableBase<\s*([\w]+)\s*>\s+CGameBase::(\w+)\s*(?:\[[^\]]*\])?\s*;", gb
    )
}

# For each loader line, work out both the .tbl base name and the member.
#   szFN = "Data\\Texts" + szLangTail;   file_Tbl_Texts.LoadFromFile(...)
#   szFN = "Data\\Zones.tbl";            file_Tbl_Zones.LoadFromFile(...)
#   szFN = szFNTmp + szLangTail;         s_pTbl_Items_Exts[i].LoadFromFile(...)
#   szFN = "Data\\sound.tbl" inside N3SndMgr (not in this file)
pairs = []
for line in gb.splitlines():
    if "LoadFromFile" not in line:
        continue
    mm = re.search(r"(\w+)(?:\[i\])?\.LoadFromFile", line)
    if not mm:
        continue
    member = mm.group(1)
    # file name: last quoted "Data\\Name(.tbl)?" before the call, ignoring the .c_str()
    names = re.findall(r'"(Data\\\\[^"]+)"', line)
    base = None
    for n in names:
        stem = n.split("Data\\\\", 1)[-1]
        stem = stem[: -len(".tbl")] if stem.lower().endswith(".tbl") else stem
        base = stem
    if base is None:
        # the Item_Ext loop builds the name on a previous line
        if "Items_Exts" in member:
            base = "Item_Ext_*"
        else:
            continue
    pairs.append((base, member))

CPP_SIZE = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 7: 24, 8: 4, 9: 8}

out = {}
unmapped = []
for base, member in pairs:
    struct = member_struct.get(member)
    lay = None
    if struct:
        key = struct.lstrip("_")
        lay = struct_layouts.get(key) or struct_layouts.get(struct)
        if lay is None and struct.startswith("__"):
            lay = struct_layouts.get(struct[2:])
        if not lay and key.startswith("TB_"):
            lay = struct_layouts.get("T" + key)  # _TB_TABLE_UPC_SKILL typo
    if not lay:
        unmapped.append(f"{base} ({member} -> {struct})")
        continue
    out[base.lower()] = [t for t, _ in lay]

if "item_ext_*" in out:
    lay = out.pop("item_ext_*")
    for i in range(64):
        out[f"item_ext_{i}"] = lay

with open(OUT, "w", encoding="utf-8") as f:
    json.dump(out, f, indent=1, sort_keys=True)

print("wrote", OUT, "with", len(out), "layouts")
for k in sorted(out):
    print(
        f"  {k:24s} cols={len(out[k]):4d} bytes={sum(CPP_SIZE[t] for t in out[k]):6d}"
    )
if unmapped:
    print("--- unmapped ---")
    for u in unmapped:
        print(" ", u)
