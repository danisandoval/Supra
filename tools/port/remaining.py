"""The porting queue's source: every function of a program that is not ported, with how the game reaches it.

Usage: py -I tools/port/remaining.py [--file NAME --base 0xADDR] [--config FILE] [--out FILE] [--summary] [--count]
  --file/--base  the program (default: the first program, tools/disc_info.py); an overlay is read at its own load
                 address with its own Ghidra export (tools/ghidra_export.py --file/--base), and its graph starts at
                 its base: graphs of overlays are not merged (they share addresses).
  --config       the port's hand-kept classes (default src/game/remaining.tsv; see below)
  --out          the report (default local/ghidra/remaining_<program>.md: it names decompiled functions, so local/)
  --summary      print one line per class; --count prints the one line STATUS.md records at each milestone
  SPE_ROOT       read another port's checkout (read-only), e.g. to compare with that port's own report.

From Stratos's tools/port/remaining.py (Sega Rally, 2026-12), made generic. Edges come from three sources, because
the decompiler's call graph misses some:
  1. the SH-2 code of each function: bsr/bra targets and every PC-relative longword literal that is a function entry
     (or entry + 1, a slave-run callback): calls, tail calls, and the scene, handler and callback pointers the game
     writes;
  2. FUN_ references in the decompiled C (local/port/ghidra/f/<address>.c): jump tables the decompiler recovered;
  3. code pointers stored in data (any aligned longword of the image outside the functions that equals an entry):
     tables of handlers and tasks, given to the function whose literal is the nearest table base at or below it
     (within 0x400 bytes).
Reachable = reached from the program's base over these edges. Reachable game code is split into entries the port
calls (its stub) or installs, which stop a run; entries under an unported caller; entries whose callers are all
ported but never call them (assumed run inline by those callers: a fragment Ghidra split off); and the hand-kept
classes of the config.

The config (src/game/remaining.tsv, committed: it describes the port's code, not the game's) has tab-separated
lines; '#' starts a comment:
  lib          <lo>               SDK library code starts here (stand-ins in lib_*.cpp; docs/porting.md rule 8)
  game_in_lib  <lo> <hi>          game code inside the library range (counted as game code)
  lib_span     <lo> <hi>          an SDK library block elsewhere in the program (hi exclusive)
  stand_in     <address> <why>    the port replaces the code this entry belongs to, or runs it under another name
  save_locked  <address> <why>    reached only with a save the pinned save RAM lacks
  data         <address> <why>    a literal's target that looks like code (within 0x40 bytes after a function) but
                                  is data the game reads (counted under "Not code")
  resident     <program> <base>   a program loaded at the same time as the others listed (anywhere in the file)
  overlay      <program> <base> <tag>  a code overlay sharing addresses with another program: its functions are
                                  named f_<(tag << 28) | address> (tools/port/export.py, sat::Machine::resolve_code;
                                  D0002), and this report lists them so
An overlay's lines go after `program <name>`; lines before any `program` apply to the first program.

Calls between programs: a program's graph also starts at what the others resident with it (`resident` lines) and
the port's code reach in it: every word in another resident image that is one of its entries, or points at a table
of its entries (an export table: entries and zero words, up to 0x400 bytes); the port's calls of its functions; and
a word of its image the port's code reads by address (CodeRef{G<uint>(0x060d01c8)}) that holds an entry. Without
these, an M2E export reached only from 1.BIN, or a TITLEUSA entry reached through a pointer in 1.BIN, would enter no
lane's queue and stop a run as a stub one at a time.
"""
import argparse
import bisect
import collections
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import draft  # noqa: E402

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))  # this kit's tools/, not SPE_ROOT's
import disc_info  # noqa: E402


class Config:
    def __init__(self):
        self.lib_lo = None
        self.game_in_lib = []
        self.lib_spans = []  # [(lo, hi)]: SDK library blocks inside a program (an overlay linked with its own SDK)
        self.stand_in = {}
        self.save_locked = {}
        self.data = {}  # `data` lines: addresses a literal names that the game reads, never runs
        self.resident = []  # [(program, base)]

    def is_lib(self, a):
        if any(lo <= a < hi for lo, hi in self.lib_spans):
            return True
        return self.lib_lo is not None and a >= self.lib_lo and not any(lo <= a < hi for lo, hi in self.game_in_lib)


def load_config(path, program, first):
    cfg = Config()
    if not os.path.isfile(path):
        return cfg
    current = first
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].rstrip()
            if not line.strip():
                continue
            p = line.split("\t") if "\t" in line else line.split(None, 2)
            p = [x.strip() for x in p]
            if p[0] == "program":
                current = p[1]
                continue
            if p[0] == "resident":
                cfg.resident.append((p[1], int(p[2], 16)))
                continue
            if p[0] == "overlay":  # draft.overlays(): a tagged overlay's names (D0002)
                continue
            if current != program:
                continue
            if p[0] == "lib":
                cfg.lib_lo = int(p[1], 16)
            elif p[0] == "game_in_lib":
                cfg.game_in_lib.append((int(p[1], 16), int(p[2], 16)))
            elif p[0] == "lib_span":
                cfg.lib_spans.append((int(p[1], 16), int(p[2], 16)))
            elif p[0] in ("stand_in", "save_locked", "data"):
                getattr(cfg, p[0])[int(p[1], 16)] = p[2] if len(p) > 2 else ""
            else:
                sys.exit("%s: unknown line %r" % (path, line))
    return cfg


def load_functions(tsv):
    funcs = {}
    with open(tsv, encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            funcs[int(p[0], 16)] = int(p[2])
    # Functions declared by hand (no Ghidra function: callbacks, slave jobs).
    header = os.path.join(draft.GAME, "functions.h")
    if os.path.isfile(header):
        with open(header, encoding="utf-8") as f:
            for m in re.finditer(r"\bf_([0-9a-f]{8})\s*\(", f.read()):
                funcs.setdefault(int(m.group(1), 16), 0)
    return funcs


def code_edges(image, base, start, size):
    """Targets of bsr/bra and the longword literals of the code at [start, start + size)."""
    out = set()
    for pc in range(start, start + max(size, 2), 2):
        off = pc - base
        if off < 0 or off + 2 > len(image):
            break
        w = struct.unpack_from(">H", image, off)[0]
        top = w >> 12
        if top in (0xA, 0xB):  # bra / bsr disp12
            d = w & 0xFFF
            d = d - 0x1000 if d & 0x800 else d
            out.add(pc + 4 + d * 2)
        elif top == 0xD:  # mov.l @(disp,PC),Rn
            a = ((pc + 4) & ~3) + (w & 0xFF) * 4
            if 0 <= a - base <= len(image) - 4:
                out.add(struct.unpack_from(">I", image, a - base)[0])
    return out


def c_edges(addr, names):
    path = os.path.join(draft.GH, "f", "%08x.c" % addr)
    if not os.path.isfile(path):
        return set()
    with open(path, encoding="utf-8", errors="replace") as f:
        text = draft.strip_comments(f.read())
    body = text.split("{", 1)[1] if "{" in text else ""
    found = {int(a, 16) for a in re.findall(r"\bFUN_([0-9a-f]{8})\b", body)}
    for name, a in names.items():
        if re.search(r"(?<![\w:])%s\b" % re.escape(name), body):
            found.add(int(a, 16))
    found.discard(addr)
    return found


def inline_unported():
    """(function, address, file) for each `unported(0x...)` inside a ported function."""
    out = []
    for name in sorted(os.listdir(draft.GAME)):
        if not name.endswith(".cpp"):
            continue
        cur = None
        with open(os.path.join(draft.GAME, name), encoding="utf-8") as f:
            for line in f:
                m = re.match(r"^[A-Za-z_][\w<>:, \*]*?\bf_([0-9a-f]{8})\s*\(", line)
                if m and not line.rstrip().endswith(";"):
                    cur = m.group(1)
                for u in re.findall(r"unported\((0x[0-9a-fA-F]{8})\)", line):
                    out.append((cur or name, u.lower()[2:], name))
    return out


class Graph:
    """The program's functions and edges, what is ported, and what the port names. Importable (port_queue.py)."""

    def __init__(self, program=None, base=None, config=None):
        first, first_base = disc_info.boot_program()
        self.program = program or first
        self.base = base if base is not None else first_base
        if self.program is None or self.base is None:
            sys.exit("no program: extract the disc first (python tools/extract_disc.py --tracks 1)")
        self.first = first
        stem = os.path.splitext(self.program)[0]
        self.image_path = os.path.join(draft.ROOT, "local", "disc", "files", self.program)
        self.tsv = os.path.join(draft.ROOT, "local", "ghidra", "out", stem, "functions.tsv")
        for p in (self.image_path, self.tsv):
            if not os.path.isfile(p):
                sys.exit("missing %s (tools/extract_disc.py, tools/ghidra_export.py)" % p)
        self.image = open(self.image_path, "rb").read()
        end = self.base + len(self.image)
        # A tagged overlay (D0002) names its functions at (tag << 28) | address: the graph's function keys are those
        # names; the image is read at the real address (self.real). Untagged programs: both are the identity.
        overlay = draft.overlay_of(self.program)
        self.tag = overlay[1] if overlay else 0
        # functions.h declares every program's hand-added entries: keep this program's only.
        funcs = {}
        for a, s in load_functions(self.tsv).items():
            # Ghidra's functions (s > 0) are SH-2 addresses; functions.h's hand-declared ones (s == 0) are names: a
            # tagged overlay keeps only its own tagged ones (the untagged names in its range are another program's).
            if s and a >> 28 == 0:
                funcs[self.p(a)] = s
            elif not s and a >> 28 == self.tag and self.base <= self.real(a) < end:
                funcs.setdefault(a, 0)
        # A tagged overlay's header words (base+0..0xC) are its entries, which 1.BIN calls through: each one is an
        # entry even when Ghidra made no function there (SRCSCARU's 0x0606ED7C: Ghidra decoded the header itself as
        # a function, and missed the code the header points at), so --entries lists it for AddEntries.
        if self.tag:
            for k in range(0, 0x10, 4):
                w = int.from_bytes(self.image[k:k + 4], "big")
                if self.base < w < end and not w & 1:
                    funcs.setdefault(self.p(w), 0)
        self.funcs = funcs
        cfg = load_config(config or os.path.join(draft.GAME, "remaining.tsv"), self.program, first)
        self.resident = [(n, b) for n, b in cfg.resident if n != self.program]
        # Ported: this program's names (a tagged overlay's are tagged; another overlay's tagged names are not ours).
        self.ported = {a for a in (int(x, 16) for x in draft.ported()) if a >> 28 in (0, self.tag)}
        self._build()

    def p(self, a):
        """The function key of address a: tagged inside a tagged overlay's image, else a itself."""
        if self.tag and a >> 28 == 0 and self.base <= a < self.base + len(self.image):
            return (self.tag << 28) | a
        return a

    def real(self, a):
        """The SH-2 address of a function key."""
        return a & 0x0FFFFFFF if self.tag and a >> 28 == self.tag else a

    def owns_source(self, name):
        """Whether a src/game file speaks for this program: code_<tag>XXXX.cpp files belong to their tagged overlay,
        the other code_ files to the untagged programs, everything else (lib_*, game.cpp) to all."""
        m = re.match(r"code_([0-9a-f])[0-9a-f]{4}\.cpp$", name)
        return not m or int(m.group(1), 16) == self.tag

    def as_entry(self, v):
        if v in self.funcs:
            return v
        if v & 1 and (v - 1) in self.funcs:
            return v - 1
        return None

    def _build(self):
        image, base, funcs = self.image, self.base, self.funcs
        names = draft.function_names() if os.path.isdir(os.path.join(draft.GH, "f")) else {}
        edges = collections.defaultdict(set)
        literals = collections.defaultdict(set)  # function -> image addresses its literals point at
        body = []
        p = self.p
        for a, size in sorted(funcs.items()):
            if size:
                body.append((self.real(a), self.real(a) + size))
            for t in code_edges(image, base, self.real(a), size):
                e = self.as_entry(p(t))
                if e is not None and e != a:
                    edges[a].add(e)
                elif base <= t < base + len(image):
                    literals[a].add(t)
            edges[a] |= {t for t in c_edges(a, names) if t in funcs}

        # Code pointers in data, given to the nearest table base a function's literal points at.
        body.sort()
        starts = [b[0] for b in body]

        def in_body(x):
            i = bisect.bisect_right(starts, x) - 1
            return i >= 0 and body[i][0] <= x < body[i][1]

        bases = sorted((t, f) for f, ts in literals.items() for t in ts)
        base_addrs = [b[0] for b in bases]
        self.data_refs = collections.defaultdict(set)
        for off in range(0, len(image) - 3, 2):
            x = base + off
            e = self.as_entry(p(struct.unpack_from(">I", image, off)[0]))
            if e is None or in_body(x):
                continue
            self.data_refs[e].add(x)
            i = bisect.bisect_right(base_addrs, x) - 1
            j = i
            while j >= 0 and base_addrs[j] == base_addrs[i] and x - base_addrs[i] <= 0x400:
                edges[bases[j][1]].add(e)
                j -= 1
        self.edges = edges

        # What the port names: a case it runs inline, a table it reads as data, an entry it calls or installs.
        self.mentioned = collections.defaultdict(set)
        self.as_case, self.as_data, self.needed = set(), set(), set()
        self.code_named = set()  # code addresses the port names (CodeRef{0x...}, {offset, address} tables)
        self.stand_ins = set()  # SDK functions the port replaces (lib_*.cpp): their own callees never run
        # (Addresses written 0x0... in the port's text are SH-2 addresses: p() keys them; f_ names are keys already.)
        def keys(found):
            return {p(int(a, 16)) for a in found}

        def names_of(found):
            return {int(a, 16) for a in found if int(a, 16) >> 28 in (0, self.tag)}

        for name in sorted(os.listdir(draft.GAME)):
            if name.endswith((".cpp", ".h")) and name != "functions.h" and self.owns_source(name):
                with open(os.path.join(draft.GAME, name), encoding="utf-8") as f:
                    text = f.read().lower()
                for m in re.finditer(r"0x(0[0-9a-f]{7})", text):
                    self.mentioned[int(m.group(1), 16)].add(name)
                self.as_case |= keys(re.findall(r"case 0x(0[0-9a-f]{7})\s*:", text))
                self.as_data |= keys(re.findall(r"\b[gp]<[^>()]*>\(0x(0[0-9a-f]{7})\b", text))
                if name.endswith(".cpp"):
                    self.needed.update(names_of(re.findall(r"\bf_([0-9a-f]{8})\(", text)))
                    self.needed.update(keys(re.findall(r"\b0x(0[0-9a-f]{7})u\b", text)))
                    self.code_named.update(keys(re.findall(r"coderef\{0x(0[0-9a-f]{7})u?\}", text)))
                    self.code_named.update(keys(re.findall(r"\{0x[0-9a-f]+, 0x(0[0-9a-f]{7})\}", text)))
                if name.startswith("lib_") and name.endswith(".cpp"):
                    self.stand_ins.update(names_of(re.findall(r"^\S[^\n;]*\bf_([0-9a-f]{8})\(", text, re.M)))

        self.callers = collections.defaultdict(set)
        for a, ts in edges.items():
            for t in ts:
                self.callers[t].add(a)
        root = p(base)
        self.parent = {root: None}
        queue = collections.deque([root])
        end = base + len(image)

        def word(x):
            return struct.unpack_from(">I", image, x - base)[0] if base <= x <= end - 4 else None

        seeds = set()
        if not edges.get(root):
            # An overlay whose base holds its entry's address, not code (Supra's TITLEUSA: 0x06063000 -> 0x0606CDCE,
            # which Ghidra did not make a function; it calls the 4-byte word a function): its graph starts at what
            # the port already runs there, the program's ported functions.
            seeds |= {a for a in self.ported & set(funcs) if base <= self.real(a) < end}
        # An overlay's entries are the words of its header (SRCSCARU's 0x0606E000 -> 0x0606ED7C, and the next words,
        # which 1.BIN calls through 0x0606E000 / 04 / 08; SRCRSLTU's 0x06088000 -> 0x06088090), whether or not Ghidra
        # made the header a function: a tagged overlay, or any program whose first word points into its own image.
        if self.tag or base < (word(base) or 0) < end:
            for k in range(0, 0x10, 4):
                e = self.as_entry(p(word(base + k) or 0))
                if e is not None:
                    seeds.add(e)
        # The port's calls into this program, and the entries it reads out of this program's words by address.
        seeds |= {a for a in self.needed & set(funcs) if base <= self.real(a) < end}
        for x in self.mentioned:
            if base <= x < end and p(x) not in funcs and not in_body(x):
                e = self.as_entry(p(word(x) or 0))
                if e is not None:
                    seeds.add(e)
        # The other resident programs' words that are this program's entries or point at a table of them.
        self.cross = set()
        for name, qbase in self.resident:
            path = os.path.join(draft.ROOT, "local", "disc", "files", name)
            if not os.path.isfile(path):
                continue
            q = open(path, "rb").read()
            if qbase < end and base < qbase + len(q):
                continue  # loaded over this program (or under it): never in RAM with it, its words are its own
            for off in range(0, len(q) - 3, 2):
                w = struct.unpack_from(">I", q, off)[0]
                if not base <= w < end:
                    continue
                e = self.as_entry(p(w))
                if e is not None:
                    self.cross.add(e)
                    continue
                if in_body(w):
                    continue
                for k in range(0, 0x400, 4):
                    v = word(w + k)
                    if v is None:
                        break
                    e = self.as_entry(p(v))
                    if e is not None:
                        self.cross.add(e)
                    elif v:
                        break
        seeds |= self.cross
        # This program's own tables of code pointers, wherever their base comes from (TITLEUSA's attract scripts at
        # 0x06074C78: (step, handler) pairs read through a base computed at run time): a run of two or more words
        # outside any function's body that each point at code. Their entries seed the graph; a pointer into the
        # middle of a Ghidra function (a second entry point: 0x0606E250 inside 0x0606E240) is named code with no
        # Ghidra function (unknown_code).
        self.table_code, self.table_seeds = set(), set()
        run = []

        def in_code(v):  # in a function's body, or in a short gap after one (code Ghidra left between functions)
            i = bisect.bisect_right(starts, v) - 1
            return i >= 0 and v - body[i][0] < max(body[i][1] - body[i][0], 0) + 0x40

        def close(run):
            if len(run) >= 2 and any(self.as_entry(p(v)) is not None for v in run):
                for v in run:
                    e = self.as_entry(p(v))
                    if e is not None:
                        self.table_seeds.add(e)
                    else:
                        self.table_code.add(p(v))

        for off in range(0, len(image) - 3, 4):
            x = base + off
            v = struct.unpack_from(">I", image, off)[0]
            if not in_body(x) and base <= v < end and not v & 1 and (self.as_entry(p(v)) is not None or in_code(v)):
                run.append(v)
            else:
                close(run)
                run = []
        close(run)
        seeds |= self.table_seeds
        self.code_named |= self.table_code
        # A word that holds a work-RAM address is data, not an instruction (1.BIN's section table at 0x0603C1AC,
        # TITLEUSA's screen table at 0x06063008): a pointer to it is not code.
        self.data_like = {v for v in self.code_named
                          if (word(self.real(v)) or 0) >> 24 == 0x06 or (word(self.real(v)) or 0) >> 20 == 0x002}
        for a in sorted(seeds):
            if a not in self.parent:
                self.parent[a] = root
                queue.append(a)
        while queue:
            a = queue.popleft()
            if a in self.stand_ins:
                continue
            for t in sorted(edges[a]):
                if t not in self.parent:
                    self.parent[t] = a
                    queue.append(t)

    def chain(self, a):
        out = []
        while a is not None and len(out) < 40:
            out.append(a)
            a = self.parent[a]
        return out[::-1]

    def subtree(self, a):
        """The unported functions a leads to (itself included)."""
        seen, stack = set(), [a]
        while stack:
            x = stack.pop()
            if x in seen:
                continue
            seen.add(x)
            stack.extend(t for t in self.edges[x] if t not in self.ported)
        return seen

    def classes(self, cfg):
        """[(title, [addresses])] in report order."""
        unported = sorted(a for a in self.funcs if a not in self.ported)
        reach, dead_nocaller, dead_unreached, inline_case, data_table = [], [], [], [], []
        for a in unported:
            if a in self.as_case:
                inline_case.append(a)
            elif a in self.as_data:
                data_table.append(a)
            elif a in self.parent:
                reach.append(a)
            elif not self.callers[a]:
                dead_nocaller.append(a)
            else:
                dead_unreached.append(a)
        game = [a for a in reach if not cfg.is_lib(self.real(a))]
        # (An entry of a table of code pointers is called through the table, never run inline by the table's owner.)
        inlined = [a for a in game if a not in self.needed and a not in self.table_seeds and self.callers[a] and
                   self.callers[a] <= self.ported]
        hand = [a for a in game if self.real(a) in cfg.save_locked or self.real(a) in cfg.stand_in]
        game = [a for a in game if a not in hand]
        inlined = [a for a in inlined if a not in hand]
        named = [a for a in self.unknown_code() if not cfg.is_lib(self.real(a))]
        data_table = data_table + [a for a in named if self.real(a) in cfg.data]  # (`data` lines: read, not run)
        named = [a for a in named if self.real(a) not in cfg.data]
        return [
            ("Reachable game code the port calls or installs (its stub stops the run)", [a for a in game if a in self.needed]),
            ("Reachable game code under an unported caller", [a for a in game if a not in self.needed and a not in inlined]),
            ("Reachable only with saves the pinned image lacks (hand-kept)", [a for a in hand if self.real(a) in cfg.save_locked]),
            ("Covered by a stand-in or other port code (hand-kept)", [a for a in hand if self.real(a) in cfg.stand_in]),
            ("Reachable game code its ported callers run inline", inlined),
            ("Reachable, SDK library range (stand-ins in lib_*.cpp cover their callers)", [a for a in reach if cfg.is_lib(self.real(a))]),
            ("Unreached: callers exist but none is reachable", dead_unreached),
            ("Dead: no caller, no pointer in code or data", dead_nocaller),
            ("Ported inline: a switch case of a ported function", inline_case),
            ("Not code: a table the port reads as data", data_table),
            ("Named by the port as code, no Ghidra function and not ported (port from the disassembly)", named),
        ]

    def unknown_code(self):
        """Addresses in this program's image that the port's code names as code (a CodeRef, a table of code
        addresses such as 1.BIN's export table at 0x06006000 that f_060205b4 fills) but Ghidra made no function of
        and the port does not define: each stops a run when it is called."""
        end = self.base + len(self.image)
        out = []
        for a in sorted(self.code_named):
            if (self.base <= self.real(a) < end and not a & 1 and a not in self.funcs and a not in self.ported and
                    a not in self.as_data and a not in self.data_like):
                out.append(a)
                self.funcs.setdefault(a, 0)
        return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--file")
    ap.add_argument("--base")
    ap.add_argument("--config", default=os.path.join(draft.GAME, "remaining.tsv"))
    ap.add_argument("--out")
    ap.add_argument("--summary", action="store_true")
    ap.add_argument("--count", action="store_true")
    ap.add_argument("--entries", action="store_true",
                    help="add the code named with no Ghidra function to local/ghidra/entries/<program>.txt, which "
                         "tools/ghidra_export.py makes functions (AddEntries.java); then re-export the program")
    args = ap.parse_args(argv)

    g = Graph(args.file, int(args.base, 16) if args.base else None, args.config)
    cfg = load_config(args.config, g.program, g.first)
    groups = g.classes(cfg)
    if args.entries:
        path = os.path.join(draft.ROOT, "local", "ghidra", "entries",
                            os.path.splitext(g.program)[0].replace("/", "_") + ".txt")
        os.makedirs(os.path.dirname(path), exist_ok=True)
        have = set()
        if os.path.isfile(path):
            with open(path, encoding="utf-8") as f:
                have = {int(l.split("#")[0], 16) for l in f if l.split("#")[0].strip()}
        # (Ghidra's entries are SH-2 addresses: a tagged overlay's are written untagged.)
        # (Every listed entry with no Ghidra function: the last group's, and a tagged overlay's header entries.)
        named = {a for _, members in groups for a in members if g.funcs.get(a) == 0} | set(groups[-1][1])
        new = sorted({g.real(a) for a in named if g.real(a) not in have and not cfg.is_lib(g.real(a))})
        with open(path, "a", encoding="utf-8", newline="\n") as f:
            f.write("".join("%08x\n" % a for a in new))
        print("%s: %d entries added (%d in all)" % (path, len(new), len(have) + len(new)))
        return 0
    if args.count:
        named = len(groups[-1][1])
        to_port = len(groups[0][1]) + len(groups[1][1]) + named
        print("%s: ported %d of %d functions; reachable game code left to port: %d (stops a run now: %d; named by "
              "the port with no Ghidra function: %d)" %
              (g.program, len(g.ported & set(g.funcs)), len(g.funcs), to_port, len(groups[0][1]) + named, named))
        return 0

    funcs = g.funcs
    lines = ["# Unported functions of %s" % g.program, "",
             "Generated by tools/port/remaining.py (local: names decompiled functions). Ported %d of %d entries." %
             (len(g.ported & set(funcs)), len(funcs)), ""]
    w = lines.append
    for title, items in groups:
        w("## %s (%d, %d bytes)" % (title, len(items), sum(funcs[a] for a in items)))
        w("")
        w("| address | bytes | callers | path from the entry (nearest ported caller last) | unported below | named in |")
        w("|---|---|---|---|---|---|")
        for a in items:
            cs = ",".join("%08x" % c for c in sorted(g.callers[a])[:4])
            if a in g.parent:
                p = g.chain(a)
                last_ported = next((x for x in reversed(p[:-1]) if x in g.ported), None)
                path = " > ".join("%08x" % x for x in p[-4:])
                path += " (ported: %08x)" % last_ported if last_ported else ""
            else:
                path = "-"
            refs = " data %s" % ",".join("%08x" % x for x in sorted(g.data_refs[a])[:2]) if g.data_refs[a] else ""
            named = (cfg.save_locked.get(g.real(a)) or cfg.stand_in.get(g.real(a)) or
                     ",".join(sorted(g.mentioned[g.real(a)])[:3]))
            w("| %08x | %d | %s%s | %s | %d | %s |" % (a, funcs[a], cs, refs, path, len(g.subtree(a)), named))
        w("")
    inl = inline_unported()
    w("## Inline unported branches in ported functions (%d)" % len(inl))
    w("")
    for fn, u, fname in inl:
        w("- %s in f_%s (%s)" % (u, fn, fname))
    w("")
    out = args.out or os.path.join(draft.ROOT, "local", "ghidra",
                                   "remaining_%s.md" % os.path.splitext(g.program)[0])
    os.makedirs(os.path.dirname(out), exist_ok=True)
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    if args.summary:
        for title, items in groups:
            print("%-75s %4d %7d bytes" % (title, len(items), sum(funcs[a] for a in items)))
        print("%-75s %4d" % ("Inline unported branches", len(inl)))
    print("written", out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
