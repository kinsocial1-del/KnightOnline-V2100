#!/usr/bin/env python3
"""Point the command-list (H) and command-edit windows at the UIFs that ship.

The UI table this client loads had columns 75 (Co_CmdList_us) and 76
(co_CmdEdit_us) empty for both nations. CN3UIBase::LoadFromFile("") then leaves
CUICmdList with no children and a zero-size region, so CommandToggleCmdList
reports the dialog as visible while it sits at x = viewport width, off-screen.
Consequence: pressing H appears to do nothing.

The table layout is the client's own variable-length one (int32 count, int32
types[], int32 rows, then per-string int32 length + bytes), wrapped in the
standard-0418 cipher. fix_ui_paths.read_table/write_table round-trip that
byte-for-byte, so only the two named columns change.

Usage:
    python tools/tbl/fix_cmdlist_paths.py bin/Client/Data/UIs_us.tbl bin/Client/Data/UIs.tbl
"""
import os
import shutil
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from fix_ui_paths import read_table, write_table  # noqa: E402

COL_LIST = 75      # Co_CmdList_us
COL_EDIT = 76      # co_CmdEdit_us
BACKUP = os.path.join(HERE, "..", "backup", "tbl")

# UIndex 1 = Karus, 2 = El Morad, matching GameDef.h's _TBL_TABLE_UI rows.
LIST_UI = {1: "ui_en\\ka_cmdlist_en.uif", 2: "ui_en\\el_cmdlist_en.uif"}
EDIT_UI = {1: "ui_en\\co_cmdedit_en.uif", 2: "ui_en\\co_cmdedit_en.uif"}


def main(paths):
    for path in paths:
        types, rows = read_table(path)
        if len(types) <= COL_EDIT:
            print("%s: only %d columns, no command-list column" % (path, len(types)))
            continue
        if types[COL_LIST] != 7 or types[COL_EDIT] != 7:
            print("%s: columns 75/76 are not strings" % path)
            continue

        changed = 0
        for row in rows:
            key = struct.unpack("<I", row[0])[0]
            if key not in LIST_UI:
                continue
            for col, value, name in ((COL_LIST, LIST_UI[key], "Co_CmdList_us"),
                                     (COL_EDIT, EDIT_UI[key], "co_CmdEdit_us")):
                if row[col]:
                    print("  keep %-15s row %d: %r" % (name, key, row[col]))
                    continue
                row[col] = value.encode("latin1")
                changed += 1
                print("  set  %-15s row %d: %s" % (name, key, value))

        if changed:
            os.makedirs(BACKUP, exist_ok=True)
            backup = os.path.join(BACKUP, os.path.basename(path) + ".orig")
            if not os.path.exists(backup):
                shutil.copyfile(path, backup)
        open(path, "wb").write(write_table(types, rows))
        print("%s: %d column(s) set" % (path, changed))


if __name__ == "__main__":
    args = sys.argv[1:] or ["bin/Client/Data/UIs_us.tbl", "bin/Client/Data/UIs.tbl"]
    main(args)
