"""Lists the functions reachable from a root through direct calls and code references in the decompiled C, with
size and port state, deepest first (an order to port in: callees before callers).

Usage: py -I tools/port/calltree.py <hex root> [...] [--stop <hex> ...] [--unported]
  --stop     do not descend into these functions (they are listed)
  --unported list only functions not ported yet
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import draft  # noqa: E402

REF = re.compile(r"\bFUN_([0-9a-f]{8})\b")


def sizes():
    out = {}
    sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    import disc_info  # the first program's Ghidra export (tools/ghidra_export.py)
    stem = os.path.splitext(disc_info.boot_program()[0] or "")[0]
    tsv = os.path.join(draft.ROOT, "local", "ghidra", "out", stem, "functions.tsv")
    with open(tsv, encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.split("\t")
            out[p[0]] = int(p[2])
    return out


def callees(addr, names):
    path = os.path.join(draft.GH, "f", addr + ".c")
    if not os.path.isfile(path):
        return []
    with open(path, encoding="utf-8", errors="replace") as f:
        text = draft.strip_comments(f.read())
    body = text.split("{", 1)[1] if "{" in text else ""
    found = REF.findall(body)
    for name, a in names.items():
        if re.search(r"(?<![\w:])%s\b" % re.escape(name), body):
            found.append(a)
    return [a for a in dict.fromkeys(found) if a != addr]


def main(argv):
    roots, stops, only_unported = [], set(), False
    it = iter(argv)
    for a in it:
        if a == "--stop":
            stops.add(next(it).lower().replace("0x", "").zfill(8))
        elif a == "--unported":
            only_unported = True
        else:
            roots.append(a.lower().replace("0x", "").zfill(8))
    names = draft.function_names()
    size = sizes()
    done = draft.ported()
    order, seen = [], set()

    def visit(a):  # post-order: callees first
        if a in seen:
            return
        seen.add(a)
        if a not in stops:
            for c in callees(a, names):
                visit(c)
        order.append(a)

    for r in roots:
        visit(r)
    total = sum(size.get(a, 0) for a in order)
    todo = [a for a in order if a not in done]
    for a in order:
        if only_unported and a in done:
            continue
        print("%s %5d %s" % (a, size.get(a, 0), "ported" if a in done else ""))
    print("# %d functions, %d bytes; %d not ported (%d bytes)" % (
        len(order), total, len(todo), sum(size.get(a, 0) for a in todo)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
