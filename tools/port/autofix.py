"""The rule-based layer of the auto-porter: turns a draft (tools/port/draft.py) into C++ that compiles against
src/game/port.h and functions.h, without a model call. Two passes:

  static (fix_static): rules for what Ghidra always writes the same way, before any compile:
    - the definition's signature from functions.h (a `// fixed` declaration wins over the decompiler's guess; the
      draft's parameter names are kept when the counts agree);
    - a pointer global read as a value (`G<Ptr<T>>(a) + n`, `(int)G<Ptr<T>>(a)`) gets `.get()`;
    - a call through a code value, `(*x)(args)`, becomes `CodeRef{to_u32(x)}(args)` (port.h: the registry);
    - Ghidra's names for registers and fixed addresses (`_DAT_25c00000`, `ram0x0605a21c`) become `G<undefined4>`;
    - switch labels (`switchD_06026332::caseD_4`) become plain labels.
  errors (fix_errors): after a compile, each error of a known kind is fixed at its line, the least change that
    compiles: an argument of the wrong type gets `as<T>(...)` (T from the callee's declaration), an argument count
    that disagrees with the declaration is cut or padded with 0, each marked `/* autofix: ... */` for review.

What it cannot know (in_rN / unaff_rN registers, CONCAT of registers, a jump table, the r0 a function really leaves)
is left for the porter or the worker: autofix makes drafts compile, not correct. tools/port/autoport.py runs it.
"""
import os
import re

import draft

DECL_RE = re.compile(r"^\s*(.+?)\s*\bf_([0-9a-f]{8})\s*\((.*)\)\s*;")


def split_top(s, sep=","):
    """Split on sep at parenthesis/bracket/brace depth 0 (template angle brackets in this code hold no commas)."""
    out, depth, cur = [], 0, []
    for ch in s:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == sep and depth == 0:
            out.append("".join(cur))
            cur = []
        else:
            cur.append(ch)
    out.append("".join(cur))
    return out


def param_type(p):
    """'Ptr<char> param_2' -> 'Ptr<char>'; 'int' -> 'int'."""
    p = p.strip()
    m = re.match(r"^(.*>)\s*([A-Za-z_]\w*)$", p)  # sync writes `char *p` as `Ptr<char>p`, with no space
    if not m:
        m = re.match(r"^(.*\S)\s+([A-Za-z_]\w*)$", p)
    return (m.group(1).strip(), m.group(2)) if m else (p, None)


def load_decls():
    """{address: (return type, [(type, name)], raw declaration)} from src/game/functions.h."""
    decls = {}
    path = os.path.join(draft.GAME, "functions.h")
    if not os.path.isfile(path):
        return decls
    with open(path, encoding="utf-8") as f:
        for line in f:
            body = line.split("//")[0]
            m = DECL_RE.match(body)
            if m:
                params = [] if m.group(3).strip() in ("", "void") else [param_type(p) for p in split_top(m.group(3))]
                decls[m.group(2)] = (m.group(1).strip(), params, body.strip().rstrip(";"))
    return decls


def find_close(text, i):
    """Index of the parenthesis closing the one at text[i]."""
    depth = 0
    for j in range(i, len(text)):
        if text[j] == "(":
            depth += 1
        elif text[j] == ")":
            depth -= 1
            if depth == 0:
                return j
    return -1


# ---- static rules ------------------------------------------------------------------------------------------------

def fix_signature(text, addr, decls):
    d = decls.get(addr)
    if not d:
        return text
    m = re.search(r"^([^\n;{}]*?)\bf_%s\s*\(" % addr, text, re.M)
    if not m:
        return text
    open_i = m.end() - 1
    close_i = find_close(text, open_i)
    if close_i < 0:
        return text
    ret, params, _ = d
    have = text[open_i + 1:close_i].strip()
    have = [] if have in ("", "void") else [param_type(p) for p in split_top(have)]
    if len(have) == len(params):
        plist = ", ".join("%s %s" % (t, h[1] or "param_%d" % (i + 1)) for i, ((t, _), h) in enumerate(zip(params, have)))
        note = ""
    else:
        plist = ", ".join("%s %s" % (t, n or "param_%d" % (i + 1)) for i, (t, n) in enumerate(params))
        note = "/* autofix: the draft had %d parameters, functions.h %d */ " % (len(have), len(params))
    return text[:m.start()] + note + "%s f_%s(%s)" % (ret, addr, plist) + text[close_i + 1:]


LHS_AFTER = re.compile(r"\s*(?:[-+*/%&|^]|<<|>>)?=(?!=)|\s*(?:\+\+|--)")


def fix_pointer_reads(text):
    """G<Ptr<T>>(a) used as a value (not stored to, not dereferenced or indexed) -> .get()."""
    out, i = [], 0
    for m in re.finditer(r"G<Ptr<[^()]*?>+>\(0x[0-9a-fA-F]+\)", text):
        after = text[m.end():m.end() + 4]
        before = text[max(0, m.start() - 2):m.start()]
        if LHS_AFTER.match(text, m.end()) or after.startswith(("[", ".get")) or before.endswith(("*", "&", "++", "--")):
            continue
        out.append(text[i:m.end()] + ".get()")
        i = m.end()
    out.append(text[i:])
    return "".join(out)


def fix_code_calls(text):
    """(*x)(args) where x is not a declared function -> CodeRef{to_u32(x)}(args)."""
    out, i = [], 0
    for m in re.finditer(r"\(\*", text):
        if m.start() < i:
            continue
        close = find_close(text, m.start())
        if close < 0 or text[close + 1:close + 2] != "(":
            continue
        inner = text[m.start() + 2:close].strip()
        if not inner or re.fullmatch(r"f_[0-9a-f]{8}", inner):
            continue
        out.append(text[i:m.start()] + "CodeRef{to_u32(%s)}" % inner)
        i = close + 1
    out.append(text[i:])
    return "".join(out)


def fix_names(text):
    text = re.sub(r"\b_DAT_([0-9a-fA-F]{8})\b", lambda m: "G<undefined4>(0x%s)" % m.group(1).lower(), text)
    text = re.sub(r"\bram0x([0-9a-fA-F]{8})\b", lambda m: "G<undefined4>(0x%s)" % m.group(1).lower(), text)
    # Ghidra's names for strings in the image: s_<text>_<address> (the address is the string's).
    text = re.sub(r"&?\bs_\w*?_([0-9a-f]{8})\b", lambda m: "P<char>(0x%s)" % m.group(1), text)
    text = re.sub(r"\b(switchD_[0-9a-f]{8})::(caseD_\w+)", r"\1_\2", text)
    return re.sub(r"\bswitchD_[0-9a-f]{8}::", "", text)  # a switch table's data, already an address


def fix_static(text, addr, decls):
    text = fix_signature(text, addr, decls)
    text = fix_names(text)
    text = fix_pointer_reads(text)
    return fix_code_calls(text)


# ---- error-driven fixes ------------------------------------------------------------------------------------------

def line_starts(text):
    starts = [0]
    for m in re.finditer("\n", text):
        starts.append(m.end())
    return starts


def call_at(text, callee, lo, hi):
    """(open paren, close paren) of the call to callee that starts in [lo, hi) or spans lo, else None."""
    best = None
    for m in re.finditer(r"\b%s\s*\(" % callee, text):
        close = find_close(text, m.end() - 1)
        if close < 0:
            continue
        if lo <= m.start() < hi:
            return (m.end() - 1, close)
        if m.start() < lo <= close:
            best = (m.end() - 1, close)
    return best


def rewrite_call(text, callee, lo, hi, fn):
    span = call_at(text, callee, lo, hi)
    if not span:
        return text
    open_i, close = span
    inner = text[open_i + 1:close]
    args = [] if not inner.strip() else split_top(inner)
    new = fn(args)
    if new is None:
        return text
    return text[:open_i + 1] + ", ".join(a.strip() for a in new) + text[close:]


def comment(s):
    """Text for an /* autofix */ comment inside code that later rounds split on commas: no commas, no parentheses."""
    s = " ".join(s.split()).replace("*/", "* /")
    return s.replace(",", " |").replace("(", "[").replace(")", "]")


ASSIGN_RE = re.compile(r"^(\s*)([A-Za-z_]\w*)\s*=\s*(.+);\s*$")


def fix_errors(text, errors, decls, unit_offset=0):
    """errors: [(line in the unit, code, message)]: compile errors, and the warnings MSVC turns into them
    (C4244 lines arrive with their own code). Each kind gets the least change that compiles, marked where the
    meaning may have changed. Returns (text, number of fixes)."""
    fixed = 0
    done = set()
    for ln, code, msg in errors:
        if (ln, code) in done:
            continue
        done.add((ln, code))
        starts = line_starts(text)
        i = ln - 1 - unit_offset
        if not 0 <= i < len(starts):
            continue
        lo = starts[i]
        hi = starts[i + 1] if i + 1 < len(starts) else len(text)
        line = text[lo:hi]
        before = text
        callee = re.search(r"\bf_([0-9a-f]{8})\b", msg)
        if code == "C2664" and callee and callee.group(1) in decls:
            rest = msg.split("':", 1)[1] if "':" in msg else msg  # after the quoted signature: "argument N ..."
            n = re.search(r"\b(\d+)\b", rest)
            params = decls[callee.group(1)][1]
            if n and int(n.group(1)) - 1 < len(params):
                k, t = int(n.group(1)) - 1, params[int(n.group(1)) - 1][0]

                def wrap(args, k=k, t=t):
                    if k < len(args) and not args[k].strip().startswith("as<"):
                        args[k] = "as<%s>(%s)" % (t, args[k].strip())
                        return args
                    return None
                text = rewrite_call(text, "f_" + callee.group(1), lo, hi, wrap)
        elif code == "C2660" and callee and callee.group(1) in decls:
            want = len(decls[callee.group(1)][1])

            def count(args, want=want):
                if len(args) > want:
                    extra = comment(" | ".join(a.strip() for a in args[want:]))
                    if want == 0:
                        return ["/* autofix: arguments dropped: %s */" % extra]
                    return args[:want - 1] + [args[want - 1].strip() + " /* autofix: dropped: %s */" % extra]
                if len(args) < want:
                    return args + ["0 /* autofix: missing argument */"] * (want - len(args))
                return None
            text = rewrite_call(text, "f_" + callee.group(1), lo, hi, count)
        elif code == "C2562":  # a void function returns a value (its declaration says void)
            m = re.search(r"\breturn\s+([^;]+);", line)
            if m:
                new = line[:m.start()] + "(void)(%s); return; /* autofix: declared void */" % m.group(1) + line[m.end():]
                text = text[:lo] + new + text[hi:]
        elif code == "C2561":  # returns nothing where the declaration returns a value
            m = re.search(r"\breturn\s*;", line)
            if m:
                new = line[:m.start()] + "return {}; /* autofix: no value in the draft */" + line[m.end():]
                text = text[:lo] + new + text[hi:]
        elif code in ("C2440", "C2679", "C4244") and "[" not in msg:  # an assignment between image types
            m = ASSIGN_RE.match(line.rstrip("\n"))
            if m and "'void'" in msg:
                rhs_call = re.match(r"(f_[0-9a-f]{8}\s*\(.*\))$", m.group(3).strip())
                if rhs_call:
                    new = "%s%s; %s = {}; /* autofix: the callee is declared void */\n" % (m.group(1), rhs_call.group(1),
                                                                                         m.group(2))
                    text = text[:lo] + new + text[hi:]
            elif m and not m.group(3).strip().startswith("as<"):
                new = "%s%s = as<decltype(%s)>(%s);\n" % (m.group(1), m.group(2), m.group(2), m.group(3).strip())
                text = text[:lo] + new + text[hi:]
        fixed += text != before
    return text, fixed
