"""Restore non-ASCII bytes that were lost when files were rewritten as Latin-1.

Several source files carry Korean comments and string literals in CP949. Editing
them through a Latin-1 round-trip turned those bytes into U+FFFD. This repairs
every unchanged line from the committed version while keeping the ASCII edits.
"""
import difflib
import os
import subprocess
import sys


def git_show(path):
    out = subprocess.run(["git", "show", "HEAD:" + path], capture_output=True)
    if out.returncode != 0:
        raise SystemExit("git show failed for %s: %s" % (path, out.stderr.decode()))
    return out.stdout


def norm(line):
    """Collapse each run of high bytes to a single placeholder.

    A CP949 character is 2 bytes and a U+FFFD replacement is 3, so comparing
    byte-for-byte would never line the pristine and damaged versions up.
    """
    line = line.rstrip(b"\r\n")
    out = bytearray()
    in_high = False
    for b in line:
        if b < 0x80:
            out.append(b)
            in_high = False
        elif not in_high:
            out.append(ord("?"))
            in_high = True
    return bytes(out)


def repair(path):
    old = git_show(path)
    new = open(path, "rb").read()
    old_lines = old.splitlines(keepends=True)
    new_lines = new.splitlines(keepends=True)

    # Map each normalised pristine line to its original bytes, but only where
    # that normalised form is unambiguous.
    index = {}
    for line in old_lines:
        key = norm(line)
        if key in index and index[key] != line:
            index[key] = None  # ambiguous, do not restore
        else:
            index.setdefault(key, line)

    result = []
    for line in new_lines:
        original = index.get(norm(line))
        result.append(original if original is not None else line)
    fixed = b"".join(result)
    if fixed != new:
        open(path, "wb").write(fixed)
        return True
    return False


def main():
    changed = False
    for path in sys.argv[1:]:
        if not os.path.exists(path):
            print("missing", path)
            continue
        did = repair(path)
        data = open(path, "rb").read()
        bad = data.count(b"\xef\xbf\xbd")
        print("%-40s repaired=%-5s replacement_chars=%d" % (os.path.basename(path), did, bad))
        changed = changed or did
    print("any file rewritten:", changed)


if __name__ == "__main__":
    main()
