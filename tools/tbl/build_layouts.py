"""Build tools/tbl/node/layouts.json.

CN3TableBase<T>::Load rejects any .tbl whose declared columns do not add up to
sizeof(T), so each file must be written with exactly the columns its C++ struct
declares. The struct layouts come from GameDef.h; the mapping from .tbl file to
struct mirrors the loader calls in GameBase.cpp.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from struct_layout import layouts as STRUCTS  # noqa: E402

OUT = os.path.join(HERE, "node", "layouts.json")

# .tbl base name (lowercase) -> typedef name in GameDef.h
TABLE_STRUCT = {
    "texts": "TABLE_TEXTS",
    "zones": "TABLE_ZONE",
    "uis": "TABLE_UI",
    "item_org": "TABLE_ITEM_BASIC",
    "quest_menu": "TABLE_QUEST_MENU",
    "quest_talk": "TABLE_QUEST_TALK",
    "upc_defaultlooks": "TABLE_PLAYER",
    "npc_looks": "TABLE_PLAYER",
    "skill_magic_main": "TABLE_UPC_SKILL_TYPE_1",
    "exchange_quest": "TABLE_EXCHANGE_QUEST",
    "fx": "TABLE_FX",
}

CPP = {1: 1, 2: 1, 3: 2, 4: 2, 5: 4, 6: 4, 7: 24, 8: 4, 9: 8}

# GameDef.h names TABLE_UI with a leading TBL_ tag; the parser keys both.
alias = {"TABLE_UI": "TBL_TABLE_UI"}

out, unmapped = {}, []
for table, struct in TABLE_STRUCT.items():
    lay = STRUCTS.get(struct) or STRUCTS.get(alias.get(struct, ""))
    if not lay:
        unmapped.append(f"{table} -> {struct}")
        continue
    out[table] = [t for t, _ in lay]

# Item_Ext_N all share one layout
lay = STRUCTS.get("TABLE_ITEM_EXT")
if lay:
    cols = [t for t, _ in lay]
    for i in range(64):
        out[f"item_ext_{i}"] = cols
else:
    unmapped.append("item_ext_* -> TABLE_ITEM_EXT")

os.makedirs(os.path.dirname(OUT), exist_ok=True)
with open(OUT, "w", encoding="utf-8") as f:
    json.dump(out, f, indent=1, sort_keys=True)

print(f"wrote {OUT} with {len(out)} layouts")
for k in sorted(out):
    if k.startswith("item_ext_") and k not in ("item_ext_0", "item_ext_1"):
        continue
    print(f"  {k:24s} cols={len(out[k]):4d} bytes={sum(CPP[t] for t in out[k]):6d}")
if unmapped:
    print("--- unmapped ---")
    for u in unmapped:
        print(" ", u)
