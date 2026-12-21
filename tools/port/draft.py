"""Porting helper: turns Ghidra's decompiled C (local/port/ghidra, from tools/port/export.py) into a C++ draft that
compiles against src/game/port.h, and keeps the generated game files in step with what has been ported.

  py -I tools/port/draft.py draft <hex address> [...]   print drafts (also saved to local/port/draft/<address>.cpp)
  py -I tools/port/draft.py sync                        regenerate src/game/functions.h (declarations of every
                                                        function; lines marked // fixed are kept)
  py -I tools/port/draft.py gen <dir>                   (run by the build) stubs for unported functions and the
                                                        registry, into the build tree
  py -I tools/port/draft.py status                      counts: ported / total, by address block

A draft is a starting point, not a port: the porter reads it against the decompiled C (and the SH-2 code where
Ghidra is unsure: in_rN, unaff_rN, CONCAT of registers, jump tables), fixes it and checks it against the oracle.
Drafts are derived from the game and stay in local/; the finished port goes into src/game/.
"""
import os
import re
import sys

#   SPE_ROOT    read another port's checkout (its local/ and src/game) instead of this one: for the read-only commands
#               (draft with SPE_DRAFTS set, status; tools/port/remaining.py, port_queue.py, libfind.py). Never `sync`.
#   SPE_DRAFTS  where draft writes (default local/port/draft/ of the root)
ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or
                       os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
GH = os.path.join(ROOT, "local", "port", "ghidra")
DRAFTS = os.environ.get("SPE_DRAFTS") or os.path.join(ROOT, "local", "port", "draft")
GAME = os.path.join(ROOT, "src", "game")

SCALARS = ["undefined1", "undefined2", "undefined3", "undefined4", "undefined8", "undefined", "byte", "ushort",
           "uint3", "int3", "uint", "ulong", "longlong", "ulonglong", "sbyte", "uchar", "char", "short", "int", "long", "bool",
           "float", "double", "code", "void", "pointer"]
TYPE_RE = r"(?:unsigned\s+)?(?:%s)" % "|".join(sorted(SCALARS, key=len, reverse=True))
PTR_RE = re.compile(r"\b(%s)\s*(\*+)" % TYPE_RE)


def ptr_type(base, stars):
    t = "undefined" if base == "pointer" else base
    for _ in range(stars):
        t = "Ptr<%s>" % t
    return t


def convert_types(text):
    # "pointer" (Ghidra's void*) used as a plain type is a Ptr<undefined> too.
    text = PTR_RE.sub(lambda m: ptr_type(m.group(1), len(m.group(2))), text)
    return re.sub(r"\bpointer\b", "Ptr<undefined>", text)


def global_view(gtype, addr):
    """C++ expression for a global used as a value, and for its address."""
    a = "0x%s" % addr
    m = re.match(r"^(.*?)\[(\d+)\]$", gtype)
    if m:  # arrays decay to a pointer to their first element
        elem = convert_types(m.group(1).strip()) if "*" in m.group(1) else m.group(1).strip()
        elem = "Ptr<undefined>" if elem == "pointer" else elem
        return "P<%s>(%s)" % (elem, a), "P<%s>(%s)" % (elem, a)
    if gtype == "string":
        return "P<char>(%s)" % a, "P<char>(%s)" % a
    t = convert_types(gtype) if ("*" in gtype or gtype == "pointer") else gtype
    if t in ("undefined", "") or t.startswith("undefined") and t not in SCALARS:
        t = "undefined1"
    return "G<%s>(%s)" % (t, a), "P<%s>(%s)" % (t, a)


def load_globals(addr):
    path = os.path.join(GH, "f", addr + ".globals.tsv")
    out, by_addr = {}, {}
    if not os.path.isfile(path):
        return out, by_addr
    with open(path, encoding="utf-8", errors="replace") as f:
        next(f, None)
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if len(parts) < 4 or parts[1] == "?":
                continue
            name, a, t, size = parts[0], parts[1], parts[2], int(parts[3])
            out[name] = (a, t, size)
            by_addr[a] = (a, t, size)
    return out, by_addr


SIZED = {1: "undefined1", 2: "undefined2", 4: "undefined4", 8: "undefined8"}
RAM_PREFIX = {"c": "char", "s": "short", "i": "int", "b": "byte", "u": None, "pc": "Ptr<char>",
              "ps": "Ptr<short>", "pi": "Ptr<int>", "pu": "Ptr<undefined4>", "pb": "Ptr<byte>"}


def convert_body(text, addr):
    names, by_addr = load_globals(addr)
    text = convert_types(text)

    def piece(m):
        name, off, size = m.group(1), int(m.group(2)), int(m.group(3))
        if name in names:
            return "G<%s>(0x%08x)" % (SIZED.get(size, "undefined1"), int(names[name][0], 16) + off)
        return m.group(0)
    text = re.sub(r"\b(\w+)\._(\d+)_(\d+)_", piece, text)

    def ram(m):
        prefix, a = m.group(1), m.group(2).lower()
        t = RAM_PREFIX.get(prefix)
        if t is None:
            size = by_addr.get(a, (a, "", 4))[2]
            t = SIZED.get(size, "undefined4")
        return "G<%s>(0x%s)" % (t, a)
    text = re.sub(r"\b(c|s|i|b|u|pc|ps|pi|pu|pb)Ram([0-9a-fA-F]{8})\b", ram, text)

    def ident(m):
        amp, name = m.group(1), m.group(2)
        fm = re.match(r"^FUN_([0-9a-f]{8})$", name)
        if fm:
            after = text[m.end():m.end() + 1]
            if after == "(" and not amp:
                return "f_" + fm.group(1)
            return "Ptr<code>(0x%s)" % fm.group(1)
        if name in names:
            a, t, _ = names[name]
            if name.startswith("LAB_") or (t == "undefined" and name.startswith(("FUN_", "LAB_"))):
                return "Ptr<code>(0x%s)" % a
            value, address = global_view(t, a)
            return address if amp else value
        return m.group(0)
    text = re.sub(r"(&?)\b((?:DAT|PTR|FUN|LAB|SHORT_ARRAY|INT_ARRAY|BYTE_ARRAY|s|main_loop|main_loop_scene_fn|ld)"
                  r"\w*)\b", ident, text)
    return text


def draft(addr):
    addr = addr.lower().replace("0x", "").zfill(8)
    src = os.path.join(GH, "f", addr + ".c")
    if not os.path.isfile(src):
        failed = os.path.join(GH, "f", addr + ".failed")
        return "// %s: no decompiled C (%s)\n" % (addr, "decompiler failed" if os.path.isfile(failed) else "missing")
    with open(src, encoding="utf-8", errors="replace") as f:
        c = f.read()
    for name, a in sorted(function_names().items(), key=lambda kv: -len(kv[0])):
        c = re.sub(r"(?<![\w:])%s(?=\s*\()" % re.escape(name), "FUN_" + a, c)
    body = convert_body(c, addr)
    body = re.sub(r"\bFUN_([0-9a-f]{8})\b", r"f_\1", body)
    out = "// 0x%s (draft from the decompiler: review against the C and the SH-2 code before use)\n%s" % (addr, body)
    os.makedirs(DRAFTS, exist_ok=True)
    with open(os.path.join(DRAFTS, addr + ".cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write(out)
    return out


# ---- sync: prototypes, stubs and registry ---------------------------------------------------------------------

SIG_RE = re.compile(r"^(.+?)\s*\b(FUN_([0-9a-f]{8})|start_\w+|main_loop|[A-Za-z_]\w*::\w+|[A-Za-z_]\w*)"
                    r"\s*\((.*)\)\s*$")
_NAMES = None


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    return re.sub(r"//[^\n]*", " ", text)


def function_names():
    """{name the decompiler printed: address} for functions not named FUN_<address> (switch-case functions...)."""
    global _NAMES
    if _NAMES is None:
        _NAMES = {}
        fdir = os.path.join(GH, "f")
        for name in os.listdir(fdir):
            if name.endswith(".c"):
                with open(os.path.join(fdir, name), encoding="utf-8", errors="replace") as f:
                    head = " ".join(strip_comments(f.read()).split("{", 1)[0].split())
                m = SIG_RE.match(head)
                if m and not m.group(2).startswith("FUN_"):
                    _NAMES[m.group(2)] = name[:8]
    return _NAMES


def signatures():
    """{address: (return type, name, params)} from the first line of each decompiled function."""
    sigs = {}
    fdir = os.path.join(GH, "f")
    for name in sorted(os.listdir(fdir)):
        if not name.endswith(".c"):
            continue
        a = name[:8]
        with open(os.path.join(fdir, name), encoding="utf-8", errors="replace") as f:
            text = f.read()
        head = strip_comments(text).split("{", 1)[0]
        for line in [" ".join(head.split())]:
                m = SIG_RE.match(line)
                if m:
                    ret, params = convert_types(m.group(1)), convert_types(m.group(4))
                    params = "" if params.strip() == "void" else params
                    sigs[a] = (ret, "f_" + a, params)
                break
    for name in os.listdir(fdir):  # functions the decompiler could not do still need a declaration
        if name.endswith(".failed") and name[:8] not in sigs:
            sigs[name[:8]] = ("void", "f_" + name[:8], "")
    return sigs


# A definition starts at column 0: return type, f_<address>(params), then "{" (same or next line).
DEF_RE = re.compile(r"^[A-Za-z_][\w<>:, \*]*?\bf_([0-9a-f]{8})\s*\([^;{)]*\)\s*\{", re.M)


def ported():
    """Addresses defined in src/game/*.cpp (excluding the generated stubs)."""
    found = {}
    for name in sorted(os.listdir(GAME)):
        if not name.endswith(".cpp") or name == "unported.cpp":
            continue
        with open(os.path.join(GAME, name), encoding="utf-8") as f:
            for m in DEF_RE.finditer(f.read()):
                found[m.group(1)] = name
    return found


HEADER = """// Generated by tools/port/draft.py sync: one declaration per function of the main program (signatures as the decompiler
// inferred them; a port may correct one here by hand, and sync keeps hand-corrected lines marked // fixed).
#pragma once

#include "game/port.h"

namespace spe::game {
"""


def overlays(path=None):
    """[(program, base, tag)] from the `overlay` lines of src/game/remaining.tsv: code overlays that share addresses
    with another program; each one's functions are named and registered at (tag << 28) | address (D0002)."""
    path = path or os.path.join(GAME, "remaining.tsv")
    out = []
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                p = line.split("#", 1)[0].split()
                if len(p) == 4 and p[0] == "overlay":
                    out.append((p[1], int(p[2], 16), int(p[3], 16)))
    return out


def overlay_of(program):
    """(base, tag) of a tagged overlay program (a disc path like 0STC/SRCSCARU.BIN), else None."""
    for name, base, tag in overlays():
        if name.lower() == (program or "").replace("\\", "/").lower():
            return base, tag
    return None


def generate(out_dir):
    """Writes unported.cpp (stubs) and registry.inc into out_dir from functions.h and the ported definitions.
    Run by the build (src/game/CMakeLists.txt); needs no Ghidra output, only the committed sources."""
    decls = {}
    with open(os.path.join(GAME, "functions.h"), encoding="utf-8") as f:
        for line in f:
            m = re.search(r"\bf_([0-9a-f]{8})\s*\(", line)
            if m and line.rstrip().split("//")[0].rstrip().endswith(";"):
                decls[m.group(1)] = line.split("//")[0].strip().rstrip(";")
    done = ported()
    stubs = ["// Generated at build time by tools/port/draft.py gen: functions not ported yet. Reaching one stops the run.",
             '#include "game/functions.h"', "", "namespace spe::game {", ""]
    for a in sorted(decls):
        if a not in done:
            stubs.append("%s { unported(0x%s); }" % (decls[a], a))
    stubs += ["", "}  // namespace spe::game", ""]
    reg = ["// Generated at build time by tools/port/draft.py gen."] + \
          ["SPE_CODE(0x%s, f_%s)" % (a, a) for a in sorted(decls)] + [""]
    ovl = ["// Generated at build time by tools/port/draft.py gen from src/game/remaining.tsv's overlay lines."] + \
          ['SPE_OVERLAY(0x%x, "%s", 0x%08x)' % (tag, name, base) for name, base, tag in overlays()] + [""]
    os.makedirs(out_dir, exist_ok=True)
    for name, lines in (("unported.cpp", stubs), ("registry.inc", reg), ("overlays.inc", ovl)):
        path = os.path.join(out_dir, name)
        text = "\n".join(lines)
        old = open(path, encoding="utf-8").read() if os.path.isfile(path) else None
        if old != text:  # keep timestamps when nothing changed, so the build does not recompile
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
    print("gen: %d functions, %d ported" % (len(decls), len(done)))


def sync():
    if os.environ.get("SPE_ROOT"):
        sys.exit("sync writes src/game/functions.h: run it in the port's own checkout, without SPE_ROOT")
    sigs = signatures()
    fixed = {}
    fh = os.path.join(GAME, "functions.h")
    if os.path.isfile(fh):
        with open(fh, encoding="utf-8") as f:
            for line in f:
                m = re.search(r"\bf_([0-9a-f]{8})\s*\(", line)
                if m and "// fixed" in line:
                    fixed[m.group(1)] = line.rstrip("\n")
    lines = [HEADER]
    # Hand-fixed lines stay even for addresses the export has no function at (slave jobs, code reached only
    # through a pointer).
    for a in sorted(set(sigs) | set(fixed)):
        if a in fixed:
            lines.append(fixed[a])
        else:
            ret, name, params = sigs[a]
            lines.append("%s %s(%s);" % (ret, name, params))
    lines.append("\nvoid register_ported(sat::Machine& m);\n\n}  // namespace spe::game\n")
    with open(fh, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print("sync: %d declarations in src/game/functions.h" % len(set(sigs) | set(fixed)))


def status():
    sigs, done = signatures(), ported()
    print("ported %d of %d functions" % (len(done), len(sigs)))


def main(argv):
    if not argv:
        print(__doc__)
        return 2
    if argv[0] == "draft":
        for a in argv[1:]:
            sys.stdout.write(draft(a) + "\n")
        return 0
    if argv[0] == "sync":
        sync()
        return 0
    if argv[0] == "gen" and len(argv) == 2:
        if os.environ.get("SPE_ROOT"):  # the build runs gen: it must read this checkout's functions.h, never another's
            sys.exit("gen: SPE_ROOT is set (%s); unset it before building" % os.environ["SPE_ROOT"])
        generate(argv[1])
        return 0
    if argv[0] == "status":
        status()
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
