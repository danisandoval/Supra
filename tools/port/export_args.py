"""Find ported calls whose arguments differ from what the SH-2 code passes (three checks; run after every port or merge).

1. M2E exports (the first check): calls through M2E's export table that pass fewer arguments than the export takes.
   Ghidra drops a register argument when the caller loads r5 (or r6) and copies it to r4 (or r5) in the jsr delay
   slot (`mov #6,r5` / `jsr @r3` / `mov r5,r4`): the decompiled call shows one argument, and the port's CodeRef passes
   0 for the rest. Exports whose extra parameters are unused (UNUSED below) are left out.

2. Delay-slot arguments (every program: the resident ones and the tagged overlays, src/game/remaining.tsv): each
   `jsr`/`bsr` whose delay slot writes an argument register r4-r7. The argument's value is read back from the SH-2
   code (literals, register copies, loads: `mov.l @r3,r4` / `jsr` / `mov.l @r4,r4` passes *(*K)) and compared with
   the argument the ported call in the same function passes: a constant against a literal, a chain of loads against
   nested G<>(...) (2026-12-16: 0x0601E120 passed G(0x060425B8) where the SH-2 passes G(G(0x060425B8)); Ghidra wrote
   `*DAT_060425b8`). Arguments the port computes another way (a variable, arithmetic) are not judged. The port's
   calls need not follow the SH-2 layout: an argument is right when any port call to the same target in that function
   passes it. A register the callee never reads (Ghidra's C: fewer parameters, no in_rN) is not an argument.
   --all also reads back the registers set before the slot: a survey, not a gate (2026-12-16: 26 hits, mostly a
   value from another path across a branch join, or a parameter the callee ignores, e.g. 0x0602F93C's).

3. Hook-table calls (2026-12-17): calls through 1.BIN's hook table at 0x06006000 (filled by 0x060205B4) that pass
   fewer arguments than the last parameter the routine there reads (Ghidra's C). Catches a tail call (`jmp`) or a
   fifth argument on the stack that a CodeRef cannot carry; HOOK_CHECKED lists the sites read and right as ported.

Each hit must be checked against the disassembly (tools/port/sh2dis.py) and fixed, or listed in CHECKED below with
the reason it is right. Exit code 1 when a hit is left (the auto-porter's gate runs this: tools/port/autoport.py).

  py -I tools/port/export_args.py            # hits, file:line
  py -I tools/port/export_args.py --verbose  # also the calls it could not pair or judge
"""
import collections
import pathlib
import re
import struct
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools' / 'port'))
from sh2dis import decode  # noqa: E402

M2E = ROOT / 'local/disc/files/0STC/M2E_STCF.BIN'
# Exports whose trailing parameters the function never reads (the rotations take only the angle).
UNUSED = {0x060D6AF4, 0x060D6B70, 0x060D6BF2}
# Calls checked against the disassembly where the missing arguments are 0 in the original: file:line text.
CHECKED_ZERO = {0x060D048E}  # r7 (attr) = 0 at every caller seen so far
# Delay-slot hits checked by hand and right as ported: (call site address, register) -> reason.
CHECKED = {}


def signatures():
    text = (ROOT / 'src/game/functions.h').read_text(encoding='utf-8')
    sig = {}
    for m in re.finditer(r'\bf_([0-9a-f]{8})\(([^)]*)\)', text):
        a = m.group(2).strip()
        sig[int(m.group(1), 16)] = 0 if a in ('', 'void') else len(a.split(','))
    return sig


def call_args(text, start):
    """The argument text of the call whose '(' ends at start, and the count of top-level arguments."""
    depth, i, count, seen = 1, start, 1, False
    while i < len(text) and depth:
        c = text[i]
        if c in '([{':
            depth += 1
        elif c in ')]}':
            depth -= 1
        elif c == ',' and depth == 1:
            count += 1
        elif not c.isspace():
            seen = True
        i += 1
    return text[start:i - 1], (count if seen else 0)


def split_args(args):
    out, depth, cur = [], 0, ''
    for c in args:
        if c in '([{<':
            depth += 1
        elif c in ')]}>':
            depth -= 1
        if c == ',' and depth == 0:
            out.append(cur.strip())
            cur = ''
        else:
            cur += c
    if cur.strip():
        out.append(cur.strip())
    return out


def check_exports():
    if not M2E.exists():
        print(f'needs {M2E}')
        return None
    table = M2E.read_bytes()
    sig = signatures()
    # The plain form and a hand port's local helper (0x06019A7A's `hook(0x060d0150)(4)`, missed until 2026-12-16).
    call = re.compile(r'(?:CodeRef\{G<uint>\(|\bhook\()0x(060d0[0-9a-f]{3})\)\}?\(')
    hits = 0
    for f in sorted((ROOT / 'src/game').glob('*.cpp')):
        text = f.read_text(encoding='utf-8')
        for m in call.finditer(text):
            off = int(m.group(1), 16) - 0x060D0000
            if off + 4 > len(table):
                continue
            target = struct.unpack_from('>I', table, off)[0]
            want = sig.get(target)
            if want is None or target in UNUSED or target in CHECKED_ZERO:
                continue
            args, n = call_args(text, m.end())
            if n < want:
                line = text.count('\n', 0, m.start()) + 1
                print(f'{f.name}:{line} 0x{target:08x} takes {want}, given {n}: {" ".join(args.split())}')
                hits += 1
    return hits


# --- 3. 1.BIN's hook table -----------------------------------------------------------------------------------------
# Calls through the table at 0x06006000 that 0x060205B4 fills (`CodeRef{G<uint>(0x060060xx)}(...)`, or a file's
# `hook(off)` helper over 0x06006000 + off) passing fewer arguments than the routine there takes. Ghidra drops an
# argument the caller sets before the jsr (or copies in its slot, `mov r5,r4`: 2026-12-16, the scale hook +0x64 called
# with one argument where the SH-2 passes r4 = r5) and check 2 only reads what the slot itself writes. A routine's
# parameter count is the last parameter Ghidra's C reads (ghidra_params; the port's signature when there is no C).
# Hits checked by hand and right as ported: (file name, hook offset) -> reason.
_R6_ZERO = 'the SH-2 sets r6 = 0 (mov #0,r6) before every call through this slot in the file (read 2026-12-17)'
_STACK_ZERO = 'the fifth argument the SH-2 pushes is 0 at these calls (the port\'s comment at each call)'
HOOK_CHECKED = {
    **{(f, 0x30): _R6_ZERO for f in ('code_06028.cpp', 'code_0602f.cpp', 'code_06065.cpp', 'code_06066.cpp',
                                    'code_06067.cpp', 'code_0606f.cpp', 'code_06088.cpp', 'code_06089.cpp', 'code_16071.cpp',
                                    'code_16074.cpp', 'code_16075.cpp', 'code_36071.cpp')},
    ('code_36071.cpp', 0x70): _R6_ZERO,
    **{(f, 0xd8): _STACK_ZERO for f in ('code_0602f.cpp', 'code_06065.cpp', 'code_16071.cpp', 'code_36071.cpp')},
}
# Found by this check and fixed (2026-12-17): code_06072.cpp's 0x06072A70 tail-called +0x38 without r6 (the colour
# buffer 0x0023DA00: the queue copied from 0), code_06065.cpp's option-screen fade passed B = 0 for +0xD8's fifth,
# and (once the `lib + 0x..` form was read too) 0x06028C18's screen mode +0x6C without r6 = 3 (the trophy screens ran
# 320 wide where the Saturn shows 704).


def hook_table():
    text = (ROOT / 'src/game/code_06020.cpp').read_text(encoding='utf-8')
    body = text[text.index('void f_060205b4()'):]
    body = body[:body.index('\n}\n')]
    return {int(o, 16): int(a, 16) for o, a in re.findall(r'\{0x([0-9a-f]{3}), 0x(06[0-9a-f]{6})\}', body)}


def ghidra_params(target, sig):
    """The parameters Ghidra's C for target reads (1-based count of the last one read). A parameter that only
    reappears as the same-numbered argument of a call whose callee reads fewer (Ghidra keeps r6/r7 alive across a call:
    0x06029BD4's param_4 handed on to 0x06029B34) is not read."""
    found = sorted((ROOT / 'local/ghidra/out').glob('**/decomp/%08x_*.c' % target))
    if not found:
        return None
    c = found[0].read_text(encoding='utf-8', errors='replace')
    head = re.search(r'\w+\s*\(([^)]*)\)\s*\{', c)
    params = head.group(1).strip() if head else ''
    n = 0 if params in ('', 'void') else len(params.split(','))
    body = c[head.end():] if head else c
    dead = collections.Counter()
    for m in re.finditer(r'\bFUN_([0-9a-f]{8})\(', body):
        callee = sig.get(int(m.group(1), 16))
        if callee is None:
            continue
        for i, a in enumerate(split_args(call_args(body, m.end())[0])):
            if i >= callee and re.fullmatch(r'param_\d|in_r[4-7]', a):
                dead[a] += 1

    def read(name):
        return len(re.findall(r'\b%s\b' % name, body)) > dead[name]

    last = max([0] + [k for k in range(1, n + 1) if read('param_%d' % k)])
    # A register read with no parameter for it (Ghidra's in_r5...) is an argument too.
    return max([last] + [int(r) - 3 for r in set(re.findall(r'\bin_r([4-7])\b', body)) if read('in_r' + r)])


def check_hooks():
    table = hook_table()
    sig = signatures()
    plain = re.compile(r'CodeRef\{G<uint>\(0x(06006[0-9a-f]{3})\)\}\(')
    helper = re.compile(r'\bhook\(0x([0-9a-f]{1,3})\)\(')
    local = re.compile(r'CodeRef\{G<uint>\(lib \+ 0x([0-9a-f]{1,3})\)\}\(')
    hits = 0
    for f in sorted((ROOT / 'src/game').glob('*.cpp')):
        text = f.read_text(encoding='utf-8')
        found = [(int(m.group(1), 16) - 0x06006000, m) for m in plain.finditer(text)]
        if 'G<uint>(0x06006000 + ' in text:  # this file's hook() is the table's
            found += [(int(m.group(1), 16), m) for m in helper.finditer(text)]
        if re.search(r'\blib = 0x06006000;', text):  # a local `lib` naming the table (0x06028C18's)
            found += [(int(m.group(1), 16), m) for m in local.finditer(text)]
        for off, m in found:
            target = table.get(off)
            if target is None or (f.name, off) in HOOK_CHECKED:
                continue
            want = ghidra_params(target, sig)
            if want is None:
                want = sig.get(target, 0)
            args, n = call_args(text, m.end())
            if n < want:
                line = text.count('\n', 0, m.start()) + 1
                print(f'{f.name}:{line} hook +0x{off:x} (0x{target:08x}) takes {want}, given {n}: {" ".join(args.split())}')
                hits += 1
    return hits


# --- 2. Delay-slot arguments -------------------------------------------------------------------------------------

def programs():
    """(disc file, base, tag) of every program the port runs, from src/game/remaining.tsv."""
    tags, out = {}, []
    for line in (ROOT / 'src/game/remaining.tsv').read_text(encoding='utf-8').splitlines():
        f = line.split('\t')
        if f[0] == 'overlay' and len(f) >= 4:
            tags[f[1]] = int(f[3])
    for line in (ROOT / 'src/game/remaining.tsv').read_text(encoding='utf-8').splitlines():
        f = line.split('\t')
        if f[0] == 'resident' and len(f) >= 3:
            out.append((f[1], int(f[2], 16), tags.get(f[1], 0)))
    return out


def ghidra_functions(disc_file):
    stem = disc_file[:-4] if disc_file.upper().endswith('.BIN') else disc_file
    path = ROOT / 'local/ghidra/out' / stem / 'functions.tsv'
    if not path.exists():
        return None
    out = []
    for line in path.read_text(encoding='utf-8').splitlines()[1:]:
        f = line.split('\t')
        if len(f) >= 3:
            out.append((int(f[0], 16), int(f[2])))
    return out


def port_bodies():
    """f_<name> -> (file, line, body text) for every function defined in src/game."""
    bodies = {}
    head = re.compile(r'^[A-Za-z_][\w<>:, *&]*?\bf_([0-9a-f]{8})\(([^)]*)\)\s*\{', re.M)
    for f in sorted((ROOT / 'src/game').glob('*.cpp')):
        text = f.read_text(encoding='utf-8')
        for m in head.finditer(text):
            i, depth = m.end(), 1
            while i < len(text) and depth:
                depth += {'{': 1, '}': -1}.get(text[i], 0)
                i += 1
            bodies[m.group(1)] = (f.name, text.count('\n', 0, m.start()) + 1, text[m.end():i - 1], m.end(), text)
    return bodies


REG = re.compile(r'^r(\d+)$')
CALLS = ('jsr @', 'bsr ', 'bsrf ')
STOPS = ('rts', 'bra ', 'jmp @', 'braf ', 'rte')
NO_WRITE = ('cmp', 'tst', 'mac', 'mov.b r', 'mov.w r', 'mov.l r')


class Prog:
    def __init__(self, data, base):
        self.data, self.base = data, base
        self.pool = set()

    def r16(self, a):
        o = a - self.base
        return struct.unpack_from('>H', self.data, o)[0] if 0 <= o < len(self.data) - 1 else 0

    def r32(self, a):
        o = a - self.base
        return struct.unpack_from('>I', self.data, o)[0] if 0 <= o < len(self.data) - 3 else 0

    def ins(self, pc):
        return decode(self.r16(pc), pc, self.r32, self.r16)


def dest(text):
    """The register an instruction writes (the last operand, when it is a plain register), or None."""
    if ',' not in text:
        m = re.match(r'(?:shl|sha|shr|rot|dt|movt)\w* r(\d+)$', text)  # one-operand writers (shll16 r4, dt r3)
        return int(m.group(1)) if m else None
    if text.startswith(NO_WRITE):
        return None
    m = REG.match(text.rsplit(',', 1)[1].strip())
    return int(m.group(1)) if m else None


def value(p, reg, pc, lo, depth=0):
    """The value in `reg` just before the instruction at pc: ('k', K), ('ld', size, expr) or None (unknown)."""
    if depth > 6:
        return None
    q = pc - 2
    while q >= lo and q > pc - 80:
        if q in p.pool:
            return None  # a literal pool: the code before it is another block
        t = p.ins(q)
        if t.startswith(STOPS):
            return None
        if t.startswith(CALLS) and reg <= 7:
            return None  # a call between clobbers r0-r7
        if dest(t) == reg:
            before = p.ins(q - 2)
            if before.startswith(CALLS) and reg <= 7:
                return None  # written in an earlier call's delay slot: clobbered by that call
            return evaluate(p, t, q, lo, depth + 1)
        q -= 2
    return None


def evaluate(p, t, q, lo, depth):
    """The value an instruction (at q) writes to its destination register."""
    m = re.match(r'mov\.([lw]) @\(0x[0-9a-f]+\) ; =0x([0-9a-f]+),r\d+$', t)
    if m:
        v = int(m.group(2), 16)
        if m.group(1) == 'w' and v & 0x8000:
            v -= 0x10000
        return ('k', v & 0xFFFFFFFF)
    m = re.match(r'mov #(-?\d+),r\d+$', t)
    if m:
        return ('k', int(m.group(1)) & 0xFFFFFFFF)
    m = re.match(r'mova 0x([0-9a-f]+),r0$', t)
    if m:
        return ('k', int(m.group(1), 16))
    m = re.match(r'mov r(\d+),r\d+$', t)
    if m:
        return value(p, int(m.group(1)), q, lo, depth)
    m = re.match(r'mov\.([lwb]) @r(\d+),r\d+$', t)
    if m:
        inner = value(p, int(m.group(2)), q, lo, depth)
        return ('ld', m.group(1), inner) if inner else None
    return None


def show(e):
    if e is None:
        return '?'
    if e[0] == 'k':
        return '0x%x' % e[1]
    return 'G%s(%s)' % ({'l': '', 'w': '16', 'b': '8'}[e[1]], show(e[2]))


CAST = re.compile(r'^\(\s*(?:const\s+)?(?:unsigned\s+)?(?:u?int|uint\d*_t|int\d*_t|u?short|u?char|s?byte|'
                  r'undefined\d?|long|ulong|code\s*\*|void\s*\*)\s*\)\s*')


def parse_cpp(s):
    """A C++ argument as ('k', K), ('ld', '?', expr) or None (another form, not judged)."""
    s = s.strip()
    while True:
        m = CAST.match(s)
        if not m:
            break
        s = s[m.end():].strip()
    while s.startswith('(') and s.endswith(')') and balanced(s[1:-1]):
        s = s[1:-1].strip()
    m = re.match(r'^(-?)(0x[0-9a-fA-F]+|\d+)[uUlL]*$', s)
    if m:
        v = int(m.group(2), 0)
        return ('k', (-v if m.group(1) else v) & 0xFFFFFFFF)
    for wrap, load in (('G<', True), ('P<', False), ('Ptr<', False)):
        if s.startswith(wrap):
            i, depth = len(wrap), 1
            while i < len(s) and depth:
                depth += {'<': 1, '>': -1}.get(s[i], 0)
                i += 1
            rest = s[i:].strip()
            if wrap == 'Ptr<' and rest.startswith('(') is False:
                return None
            if rest.startswith('(') and rest.endswith(')') and balanced(rest[1:-1]):
                inner = parse_cpp(rest[1:-1])
                if inner is None:
                    return None
                return ('ld', '?', inner) if load else inner
            if rest.startswith('(') and rest.endswith(').get()') and balanced(rest[1:-7]):
                inner = parse_cpp(rest[1:-7])
                if inner is None:
                    return None
                return ('ld', '?', inner) if load else inner
            return None
    return None


def balanced(s):
    depth = 0
    for c in s:
        depth += {'(': 1, ')': -1}.get(c, 0)
        if depth < 0:
            return False
    return depth == 0


def same(e, c):
    if e[0] != c[0]:
        return False
    if e[0] == 'k':
        return e[1] == c[1]
    return same(e[2], c[2])


def reads_register(target, reg, disc_file):
    """False when Ghidra's C for the target has fewer parameters than reg - 3 and reads no in_r<reg> (the caller sets
    the register for nothing, or keeps a value in it across a leaf); True otherwise, or when there is no C."""
    stem = disc_file[:-4] if disc_file.upper().endswith('.BIN') else disc_file
    found = sorted((ROOT / 'local/ghidra/out' / stem / 'decomp').glob('%08x_*.c' % target)) or \
        sorted((ROOT / 'local/ghidra/out').glob('**/decomp/%08x_*.c' % target))
    if not found:
        return True
    c = found[0].read_text(encoding='utf-8', errors='replace')
    head = re.search(r'\w+\s*\(([^)]*)\)\s*\{', c)
    params = head.group(1).strip() if head else ''
    if params not in ('', 'void') and len(params.split(',')) > reg - 4:
        return True
    return re.search(r'\b(?:in|unaff)_r%d\b' % reg, c) is not None


MISSING = []  # programs (or M2E's table) the checks could not read: exit 2, so a gate never passes on no data


def fname(addr, tag, base, size):
    return '%x%07x' % (tag, addr) if tag and base <= addr < base + size else '%08x' % addr


def check_slots(verbose, every=False):
    bodies = port_bodies()
    hits = unpaired = judged = 0
    for disc_file, base, tag in programs():
        path = ROOT / 'local/disc/files' / disc_file
        funcs = ghidra_functions(disc_file)
        if not path.exists() or funcs is None:
            print(f'skipped {disc_file}: needs {path.name} and its Ghidra export')
            MISSING.append(disc_file)
            continue
        p = Prog(path.read_bytes(), base)
        for start, size in funcs:
            caller = fname(start, tag, base, len(p.data))
            if caller not in bodies:
                continue
            # The function's literal pools (the words its PC-relative loads read): never decoded as code.
            p.pool = set()
            for pc in range(start, start + size, 2):
                m = re.match(r'mov\.([lw]) @\(0x([0-9a-f]+)\)', p.ins(pc))
                if m:
                    a = int(m.group(2), 16)
                    p.pool.update((a, a + 2) if m.group(1) == 'l' else (a,))
            file, line, body, body_at, text = bodies[caller]
            sites = []  # (pc, target, slot register, expected value) for every call in the function
            for pc in range(start, start + size, 2):
                t = p.ins(pc)
                target = None
                if t.startswith('bsr '):
                    target = int(t.split()[1], 16)
                elif t.startswith('jsr @'):
                    v = value(p, int(t[6:]), pc, start)
                    target = v[1] if v and v[0] == 'k' else None
                if not t.startswith(('bsr ', 'jsr @')):
                    continue
                slot = p.ins(pc + 2)
                reg = dest(slot)
                # The slot runs before the call: its sources are read from before the jsr itself.
                expect = evaluate(p, slot, pc, start, 0) if reg is not None and 4 <= reg <= 7 else None
                sites.append((pc, target, reg, expect))
                if every:
                    # --all: the other argument registers too, as they stand at the call (set before the slot).
                    for r in range(4, 8):
                        if r != reg:
                            v = value(p, r, pc, start)
                            if v is not None:
                                sites.append((pc, target, r, v))
            for target in {s[1] for s in sites if s[1] is not None}:
                mine = [s for s in sites if s[1] == target]
                if not any(s[2] is not None and 4 <= s[2] <= 7 for s in mine):
                    continue
                name = 'f_' + fname(target, tag, base, len(p.data))
                cpp = [m for m in re.finditer(re.escape(name) + r'\(', body)]
                if not cpp:
                    unpaired += 1
                    if verbose:
                        print(f'  no port call {file}:{line} {caller} -> {name} ({len(mine)} SH-2 calls)')
                    continue
                # The port's calls need not follow the SH-2 code's layout (a branch laid out last can come first):
                # an SH-2 argument is right when any port call to the same target passes it in that position.
                calls = [(split_args(call_args(body, m.end())[0]), text.count('\n', 0, body_at + m.start()) + 1)
                         for m in cpp]
                for pc, _, reg, expect in mine:
                    if reg is None or not 4 <= reg <= 7 or expect is None or (pc, reg) in CHECKED:
                        continue
                    if all(reg - 4 >= len(a) for a, _ in calls):
                        if reads_register(target, reg, disc_file):
                            print(f'{file}:{calls[0][1]} {caller} 0x{pc:08x} -> {name}: r{reg} = {show(expect)} '
                                  f'not passed')
                            hits += 1
                        continue
                    forms = [(parse_cpp(a[reg - 4]), a[reg - 4], at) for a, at in calls if reg - 4 < len(a)]
                    known = [f for f in forms if f[0] is not None]
                    if not known:
                        if verbose:
                            print(f'  not judged {file}:{forms[0][2]} 0x{pc:08x} r{reg} = {show(expect)}: {forms[0][1]}')
                        continue
                    judged += 1
                    if not any(same(expect, c) for c, _, _ in known) and len(known) == len(forms):
                        c, a, at = known[0] if len(known) == 1 else known[min(mine.index((pc, _, reg, expect)),
                                                                                len(known) - 1)]
                        print(f'{file}:{at} {caller} 0x{pc:08x} -> {name}: r{reg} = {show(expect)}, '
                              f'the port passes {" ".join(a.split())}')
                        hits += 1
    print(f'delay-slot arguments: {judged} judged, {unpaired} caller/target pairs not paired')
    return hits


def main(argv):
    verbose = '--verbose' in argv
    a = check_exports()
    b = check_slots(verbose, "--all" in argv)
    c = check_hooks()
    if a is None:
        MISSING.append('M2E_STCF.BIN')
    total = (a or 0) + b + c
    print(f'{total} call(s) to check')
    if total:
        return 1
    if MISSING:
        print('not checked (missing input): ' + ', '.join(MISSING))
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
