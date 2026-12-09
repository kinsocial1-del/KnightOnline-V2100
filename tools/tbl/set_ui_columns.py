"""Point the login and tooltip columns at files that exist.

The column order of a downloaded table can differ from this client's compiled
struct, so the column is located by scanning the ORIGINAL table (whose values
bound correctly) for the known file names, then that index is set in the new
table.
"""
import os
import shutil
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from fix_ui_paths import read_table, write_table   # noqa: E402


def find_column(path, needle):
    types, rows = read_table(path)
    hits = []
    for col in range(len(types)):
        for row in rows:
            if types[col] == 7 and needle in row[col].decode("latin1").lower():
                hits.append(col)
                break
    return hits


def set_column(path, col, value):
    types, rows = read_table(path)
    if not (0 <= col < len(types)):
        raise SystemExit("column %d out of range for %s" % (col, path))
    if types[col] != 7:
        raise SystemExit("column %d of %s is not a string column" % (col, path))
    if not os.path.exists(path + ".bak"):
        shutil.copyfile(path, path + ".bak")
    for row in rows:
        row[col] = value.encode("latin1")
    open(path, "wb").write(write_table(types, rows))


def main():
    orig = sys.argv[1]
    login_cols = find_column(orig, "login_intro")
    tip_cols = find_column(orig, "tooltip")
    print("login columns in original:", login_cols)
    print("tooltip columns in original:", tip_cols)

    ui = os.path.join("bin", "Client", "UI")
    login_file = "ui\\co_login_en.uif"
    tip_file = "ui\\co_tooltip_en.uif"
    for cand in ("co_login_en.uif", "co_login.uif"):
        if os.path.exists(os.path.join(ui, cand)):
            login_file = "ui\\" + cand
            break
    for cand in ("co_tooltip_en.uif", "co_tooltip.uif"):
        if os.path.exists(os.path.join(ui, cand)):
            tip_file = "ui\\" + cand
            break
    print("setting login ->", login_file, " tooltip ->", tip_file)

    for target in sys.argv[2:]:
        if login_cols:
            set_column(target, login_cols[0], login_file)
        if tip_cols:
            set_column(target, tip_cols[0], tip_file)
        print("updated", os.path.basename(target))


if __name__ == "__main__":
    main()
