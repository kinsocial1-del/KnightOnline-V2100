"""Report, for every .uif referenced by UIs_us.tbl, whether it is real art."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)

from fix_invalid_uif import is_valid          # noqa: E402
from uif_refs import strings_in               # noqa: E402

PLACEHOLDER_SIZE = 64
INTEREST = {"re_login_intro.uif", "co_login.uif", "re_characterselect.uif",
            "re_charactercreate.uif", "re_nation_select.uif",
            "el_characterselect.uif", "ka_characterselect.uif"}


def main():
    ui_dir = os.path.join("bin", "Client", "UI")
    refs = sorted({os.path.basename(r.replace("/", "\\")) for r in strings_in(
        os.path.join("bin", "Client", "Data", "UIs_us.tbl"))}, key=str.lower)

    real = placeholder = invalid = missing = 0
    real_names = []
    for name in refs:
        path = os.path.join(ui_dir, name)
        if not os.path.exists(path):
            missing += 1
            continue
        size = os.path.getsize(path)
        valid = is_valid(open(path, "rb").read())
        if not valid:
            invalid += 1
        elif size == PLACEHOLDER_SIZE:
            placeholder += 1
        else:
            real += 1
            real_names.append(name)

    print("referenced: %d" % len(refs))
    print("  real art : %d" % real)
    print("  placeholder: %d" % placeholder)
    print("  invalid  : %d" % invalid)
    print("  missing  : %d" % missing)

    print("\nlogin-path files:")
    for name in sorted(INTEREST, key=str.lower):
        path = os.path.join(ui_dir, name)
        if not os.path.exists(path):
            print("  %-28s MISSING" % name)
            continue
        size = os.path.getsize(path)
        kind = "real" if (is_valid(open(path, "rb").read())
                          and size != PLACEHOLDER_SIZE) else "placeholder/invalid"
        print("  %-28s %-8s %d bytes" % (name, kind, size))

    with open("/tmp/refs_real.txt", "w") as f:
        f.write("\n".join(real_names))
    print("\nreal names written to /tmp/refs_real.txt")


if __name__ == "__main__":
    main()
