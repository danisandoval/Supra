"""The auto-porter: takes batches from the porting queue, makes their drafts compile (autofix.py, no model call), has a
headless Claude Code worker finish them into src/game, and keeps a batch only if the gate passes. One commit per kept
batch; a failed batch is rolled back and its functions set aside, so the loop goes on unattended.

Usage: py -I tools/port/autoport.py run [--batches 5] [--size 12] [--total-usd 10] [--gate "<command>" ...]
           [--model auto|opus|sonnet|haiku] [--small-bytes 600] [--min-bytes 0] [--max-bytes 0]
           [--max-unverified 300] [--retry] [--dry-run] [--file NAME --base 0xADDR]
           [--worktree [--from main]]
       py -I tools/port/autoport.py verify --gate "<command>" [...]
       py -I tools/port/autoport.py unlink
       py -I tools/port/autoport.py status
  --batches     batches to run (each: pick, autofix, worker, gate, commit or roll back)
  --size        functions per batch: the queue's first function (callees ported first, the ones that stop a run
                first), then more of its file (code_XXXXX, a 4 KiB page) and the nearest pages, so one worker reads
                one area of the program and the cost of its reading the rules is shared by more functions
  --model       auto (default): functions up to --small-bytes go to --small-model (sonnet), bigger ones and every
                --retry to --large-model (opus); a batch is all one model. Or one model for everything.
  --total-usd   the run stops once its workers' reported costs reach this (default 10); each worker session is
                capped too (--budget-usd, default 0.6 USD a function for the large model, 0.3 for the small, +1)
  --gate        a command that must exit 0 for a batch to be kept, after the build and the quick tests, e.g.
                "py -I tools/oracle/compare.py --exe local/build/msvc-release/src/app/<exe> --event <STATE+K>"
                (several allowed). Without one, a kept batch is only known to build and pass the quick tests.
  --max-unverified  with no --gate, stop once this many ported functions have had no oracle check (default 300)
  --hints       libfind's report (default local/port/libfind.txt, from `libfind.py --ref <earlier port> --out ...`):
                a function an earlier port already has gets that port's code in the worker's prompt
  --advisor     the worker's advisor model (default none: an advisor set in the owner's settings would otherwise run
                in every worker, at its own price)
  --retry       the set-aside functions go back in the queue, for the large model
  --file/--base the program to port (default: the first program, tools/disc_info.py): an overlay at its own load
                address with its own Ghidra export (tools/ghidra_export.py --file/--base), as remaining.py reads it.
                Pass the matching --hints (libfind.py --file/--base ... --out).
  --dry-run     check the CLI (one tiny call), pick and autofix the first batch and print the worker's prompt; no
                worker, no commit.
  --worktree    run in local/worktrees/autoport (branch `autoport`, created from --from, default main), so the lead
                keeps working here: a rollback there never touches this checkout. The disc, Ghidra's output and the
                dependencies are linked in (junctions); --from is merged in at each start, so nothing ported by hand
                is ported again. The lead merges `autoport` back like any worker's branch. Never `git worktree
                remove` it before `autoport.py unlink`.
  --lane NAME   the worktree local/worktrees/NAME on branch NAME (default autoport): a second program runs at the
                same time in its own lane (e.g. --lane autoport-title --file 0STC/TITLEUSA.BIN), with its own ledger
                and a gate with its own compare.py --name; status/verify/unlink take the same --lane.
  verify        the gate on the tree as it is: on success every function ported so far is marked checked.
  unlink        take the junctions out of the autoport worktree (then `git worktree remove` is safe).
  status        the ledger (local/port/autoport.tsv): ported, set aside (and why), cost per model and per function.

Rules it holds (templates/CLAUDE.md "Porting pipeline", docs/porting.md):
  - it works on the current branch of this checkout and refuses to start with uncommitted changes; a kept batch is
    one commit ("autoport: ..."), never pushed. The lead reviews and merges as with any worker.
  - the worker may change only src/game (its code_XXXXX.cpp files, `// fixed` lines in functions.h); a batch that
    touches anything else is rolled back.
  - a function the worker cannot finish is left unported (its stub stays) and listed with the reason; after a
    failed batch its functions are set aside in local/port/autoport.tsv so the queue moves on (`--retry` clears).
  - no SH-2 recompilation: the worker ports the decompiled C, reading the SH-2 code only to resolve what Ghidra could
    not (the project's rule).
The worker is the Claude Code CLI (`claude -p`): CLAUDE_CLI, `claude` on PATH, or the desktop app's bundled copy.
"""
import argparse
import bisect
import datetime
import glob
import json
import os
import re
import shutil
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import autofix  # noqa: E402
import draft  # noqa: E402
import port_queue  # noqa: E402
import remaining  # noqa: E402

ROOT = port_queue.KIT
LEDGER = os.path.join(draft.ROOT, "local", "port", "autoport.tsv")
LOGS = os.path.join(draft.ROOT, "local", "port", "autoport")


def find_claude(explicit):
    for c in (explicit, os.environ.get("CLAUDE_CLI"), shutil.which("claude")):
        if c and os.path.isfile(c):
            return c
    found = glob.glob(os.path.join(os.environ.get("LOCALAPPDATA", ""), "Claude-Data", "*", "claude-code", "*", "*",
                                   "claude.exe"))
    return max(found, key=os.path.getmtime) if found else None


def git(*args, check=True):
    r = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, errors="replace")
    if check and r.returncode:
        sys.exit("git %s: %s" % (" ".join(args), r.stderr.strip()))
    return r.stdout


COLUMNS = ["address", "status", "batch", "note", "cost_usd", "model", "verified"]


def ledger():
    """address -> row (COLUMNS). status: ported | set aside. verified: yes once an oracle gate passed with it in."""
    rows = {}
    if os.path.isfile(LEDGER):
        with open(LEDGER, encoding="utf-8") as f:
            next(f, None)
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 4:
                    rows[p[0]] = (p + [""] * len(COLUMNS))[:len(COLUMNS)]
    return rows


def ledger_write(rows):
    os.makedirs(os.path.dirname(LEDGER), exist_ok=True)
    with open(LEDGER, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(COLUMNS) + "\n")
        for k in sorted(rows):
            f.write("\t".join(rows[k]) + "\n")


def ledger_add(entries):
    rows = ledger()
    for e in entries:
        row = (list(e) + [""] * len(COLUMNS))[:len(COLUMNS)]
        old = rows.get(e[0])
        if old and old[1] == "set aside":  # a retried function: its earlier batches' cost stays in the spend
            row[4] = "%.4f" % (float(row[4] or 0) + float(old[4] or 0))
        rows[e[0]] = row
    ledger_write(rows)


def load_hints(path):
    """libfind's report (`libfind.py --ref ... --out local/port/libfind.txt`): address -> (ref root, ref address, ref
    file, how) for the functions an earlier port already has: exact matches, and stand-in candidates scoring >= 0.9."""
    hints = {}
    if not os.path.isfile(path):
        return hints
    root, section = None, None
    with open(path, encoding="utf-8") as f:
        for line in f:
            line = line.rstrip("\n")
            m = re.match(r"## Same code as (.+) ported", line)
            if m:
                root, section = m.group(1), "exact"
                continue
            if line.startswith("## Where "):
                section = "near"
                continue
            p = line.split("\t")
            if section == "exact" and len(p) >= 4 and re.fullmatch(r"[0-9a-f]{8}", p[0]):
                hints.setdefault(p[0], (root, p[2], p[3], "the same code"))
            elif section == "near" and len(p) >= 3 and re.fullmatch(r"[0-9a-f]{8}", p[0]):
                for c in p[2].split(", "):
                    cm = re.match(r"([0-9a-f]{8}) ([0-9.]+)", c)
                    if cm and float(cm.group(2)) >= 0.7 and "ported here" not in c:
                        hints.setdefault(cm.group(1), (root, p[0], p[1], "near the same code (score %s)" % cm.group(2)))
    return hints


def is_library(hint):
    """An earlier port's SDK stand-in (lib_*.cpp other than the C runtime, which is plain C and ported as code): the
    lead brings the stand-in over (porting.md rule 8); no worker ports it."""
    return hint[2].startswith("lib_") and hint[2] != "lib_crt.cpp"


LIBRARY_WHY = re.compile(r"\bSDK\b|\blibrary\b", re.I)


def library_spans(rows, min_flags=3, gap=0x2000, funcs=None, ported=()):
    """The SDK is linked as one block: where workers flagged at least min_flags library functions no more than `gap`
    apart, with no unported function between them that no worker flagged, the span between them is library code,
    kept out of the queue. (2026-12-16: without the second condition the rule merged three SDK islands across 0.BIN's
    stream middleware, 0x0601138C-0x0601447E, and hid game code from the queue. With funcs, the program's function
    addresses, a span stops at the first unflagged unported function; without them, the gap rule alone.)"""
    # Only what workers flagged after reading the code: libfind's candidates exclude themselves, no span (on Hornet
    # they sat among game code: 0x06035xxx).
    flagged = sorted(int(a, 16) for a, r in rows.items() if r[1] == "library" and r[2] != "libfind")
    flag_set = set(flagged)
    order = sorted(funcs) if funcs else []

    def clean_between(lo, hi):
        if not order:
            return True
        i = bisect.bisect_right(order, lo)
        while i < len(order) and order[i] < hi:
            if order[i] not in flag_set and order[i] not in ported:
                return False
            i += 1
        return True

    spans, run = [], []
    for a in flagged:
        if run and (a - run[-1] > gap or not clean_between(run[-1], a)):
            if len(run) >= min_flags:
                spans.append((run[0], run[-1]))
            run = []
        run.append(a)
    if len(run) >= min_flags:
        spans.append((run[0], run[-1]))
    return spans


PROMPT = """You are a porting worker on this Saturn PC port. Port these functions of the game's main program from
Ghidra's decompiled C into native C++ in src/game, following docs/porting.md (read its Rules first) and the project's
CLAUDE.md. Do not ask questions: decide, and report what you could not do.

Batch {batch} ({n} functions, callees already ported first):
{table}

For each function:
1. Start from its draft local/port/batch/<address>.cpp: tools/port/autofix.py already made it {state}.
   Every /* autofix: ... */ comment is a guess to resolve. Read the decompiled C (local/port/ghidra/f/<address>.c)
   and, wherever the C shows in_rN, unaff_rN, extraout_rN, CONCAT, a jump table, or an autofix guess about arguments
   or return values, the SH-2 code: `py -I tools/port/sh2dis.py <address> +<count>{program}`. Check what r0 holds at
   the rts.
2. Write the reviewed port into its src/game/code_XXXXX.cpp (create the file if needed; functions in address order),
   starting with the one-line comment `// 0x<address>: <what it does>`. Keep the decompiler's structure; name what you
   understand; no game data copied into source (porting.md rule 5). Locals whose address is taken go on SatStack.
3. If the decompiler's signature is wrong, correct it in src/game/functions.h with `// fixed` at the end of the line,
   and fix the callers you find in src/game.
4. If you cannot port a function correctly (it needs something outside src/game, or you are not sure what it does),
   leave it unported: do not write a guess. Its stub stays. SDK library code that drives hardware the port
   replaces (CD block, GFS, backup RAM, SMPC, DMA: porting.md rule 8) is not ported: skip it with a reason that
   starts "SDK library", so the queue keeps its block out. The compiler runtime (soft-float, division, memcpy) and
   library code that only computes or writes VDP register shadows in work RAM are ported like the game's own code.
{overlay}Then build: `scripts\\build.cmd msvc-release build` must succeed. Change nothing outside src/game. Do not commit.

End your reply with one line of JSON and nothing after it:
{{"ported": ["<address>", ...], "skipped": [{{"address": "<address>", "why": "<one line>"}}, ...]}}
"""


OVERLAY_NOTE = """This program is a tagged overlay ({name}, tag {tag:x}; docs/decisions/0002 "Overlays in the port"): it
shares SH-2 addresses with another program, so its functions are named and filed at their tagged address
(0x{tag:x}0000000 | SH-2 address): f_{tag:x}606xxxx in src/game/code_{tag:x}606x.cpp. Use the SH-2 address (the tagged
one with its first digit 0) for sh2dis.py, G<>/P<> data, CodeRef{{...}} and code pointers stored in RAM; use the
tagged f_ names for direct calls to this program's own functions (the drafts already do).
"""


def make_prompt(batch_id, rows, errors, hints, program="", overlay=""):
    lines = []
    for a, size, fname, why in rows:
        lines.append("  0x%s  %5d bytes  -> src/game/%s  (%s; %s)" % (
            a, int(size), fname, why, "compiles" if not errors.get(a) else "%d compile errors left" % len(errors[a])))
        if a in hints and not is_library(hints[a]):
            root, ra, rfile, how = hints[a]
            body = ref_source(root, rfile, ra)
            if body:
                lines.append("      An earlier port (%s) has %s, ported at 0x%s; start from it, with this game's "
                             "addresses, callees and types:\n%s" % (os.path.basename(root), how, ra,
                                                                    "\n".join("        | " + x for x in body)))
    ok = sum(1 for a, _, _, _ in rows if not errors.get(a))
    state = "compile (%d of %d; the errors left are in local/port/batch/check.log)" % (ok, len(rows))
    return PROMPT.format(batch=batch_id, n=len(rows), table="\n".join(lines), state=state, program=program,
                         overlay=overlay)


def ref_source(root, rfile, ra, limit=120):
    """The earlier port's own code of one function (its comment and body), read from its checkout, never stored."""
    path = os.path.join(root, "src", "game", rfile)
    if not os.path.isfile(path):
        return None
    lines = open(path, encoding="utf-8").read().split("\n")
    start = next((i for i, x in enumerate(lines) if re.match(r"^[A-Za-z_].*\bf_%s\s*\(" % ra, x)), None)
    if start is None:
        return None
    while start > 0 and lines[start - 1].startswith("//"):
        start -= 1
    depth, seen = 0, False
    for end in range(start, min(len(lines), start + limit)):
        depth += lines[end].count("{") - lines[end].count("}")
        seen = seen or "{" in lines[end]
        if seen and depth <= 0:
            return lines[start:end + 1]
    return None


def model_for(size, args):
    if args.model != "auto":
        return args.model
    return args.small_model if size <= args.small_bytes else args.large_model


def choose_batch(candidates, sizes, args, retry):
    """A batch from the queue's order: the first candidate fixes the model class; then functions of its file
    (code_XXXXX, one 4 KiB page), then of the nearest pages, all of the same class. Set-aside functions retried get the
    large model."""
    if not candidates:
        return None, []
    cls = lambda a: args.large_model if a in retry else model_for(sizes[a], args)
    first = candidates[0]
    model = cls(first)
    same = [a for a in candidates if cls(a) == model]
    same.sort(key=lambda a: (abs((a >> 12) - (first >> 12)), candidates.index(a)))
    return model, same[:args.size]


ALLOWED = ["Read", "Edit", "Write", "Grep", "Glob",
           "Bash(py -I tools/port/*)", "Bash(cmd /c scripts\\build.cmd *)", "Bash(scripts\\build.cmd *)",
           "PowerShell(py -I tools/port/*)", "PowerShell(scripts\\build.cmd *)", "PowerShell(cmd /c scripts\\build.cmd *)"]


def run_worker(claude, prompt, model, budget, log_path, advisor="none"):
    # The prompt goes in on stdin: a batch with reference code passes Windows' 32 KiB command line.
    # An advisor configured for the owner's own sessions would also run in every worker (on Hornet's data it was half
    # of a Sonnet worker's cost, at Opus prices): the worker sets its own, none by default.
    cmd = [claude, "-p", "--output-format", "json", "--model", model, "--permission-mode", "acceptEdits",
           "--max-budget-usd", str(budget), "--no-session-persistence",
           "--settings", json.dumps({"advisorModel": advisor}), "--allowedTools", *ALLOWED]
    r = subprocess.run(cmd, cwd=ROOT, input=prompt, capture_output=True, text=True, encoding="utf-8",
                       errors="replace")
    with open(log_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(r.stdout + "\n--- stderr ---\n" + r.stderr)
    try:
        out = json.loads(r.stdout)
    except ValueError:
        return {"result": r.stdout[-2000:], "cost": 0.0, "error": "no JSON from the CLI (exit %d)" % r.returncode}
    text = out.get("result") or ""
    report = None
    for line in reversed(text.strip().splitlines()):
        line = line.strip().strip("`")
        if line.startswith("{") and '"ported"' in line:
            try:
                report = json.loads(line)
            except ValueError:
                pass
            break
    error = None
    if out.get("is_error"):
        error = "worker: %s" % (out.get("api_error") or out.get("terminal_reason") or text[:200] or out.get("subtype"))
    return {"result": text, "cost": float(out.get("total_cost_usd") or 0.0), "report": report, "error": error}


def preflight(claude):
    """One tiny headless call: the CLI must be logged in, or every batch would fail at no cost and be set aside."""
    r = subprocess.run([claude, "-p", "Reply with the word ready.", "--output-format", "json", "--model", "haiku",
                        "--max-budget-usd", "0.05", "--no-session-persistence"], cwd=ROOT, capture_output=True,
                       text=True, errors="replace")
    try:
        out = json.loads(r.stdout)
    except ValueError:
        return "the Claude Code CLI gave no answer (exit %d): %s" % (r.returncode, (r.stderr or r.stdout)[-300:])
    if out.get("is_error"):
        why = out.get("api_error") or out.get("result") or out.get("terminal_reason")
        if why == "no_credential" or "login" in str(out.get("result", "")).lower():
            return ("the Claude Code CLI is not logged in. Once, in this folder: run `\"%s\"`, type /login, and "
                    "accept the trust dialog for the folder; then run autoport again." % claude)
        return "the Claude Code CLI failed: %s" % why
    if "has not been trusted" in r.stderr:
        print("autoport: note: this folder is not trusted by Claude Code yet, so its .claude/settings.json (hooks, "
              "allow rules) is ignored; run `\"%s\"` here once and accept the trust dialog." % claude)
    return None


def gate(extra):
    """Build and quick tests, then the extra gate commands. Returns None if all pass, else why not."""
    r = subprocess.run(["cmd", "/c", os.path.join(ROOT, "scripts", "build.cmd"), "msvc-release", "quick"], cwd=ROOT,
                       capture_output=True, text=True, errors="replace")
    if r.returncode:
        # The compiler's and the tests' own error lines first: vcvars' stderr notes (e.g. "vswhere.exe" not found)
        # come last and used to hide them.
        lines = (r.stdout + "\n" + r.stderr).strip().splitlines()
        errors = [l.strip() for l in lines if re.search(r": (fatal )?error |error LNK|FAILED:|tests failed|Failed", l)]
        return "build or quick tests failed: " + " ".join((errors[:3] or lines[-3:]))[-300:]
    # Arguments the SH-2 code passes that the ported calls lose or load at another depth (Ghidra's delay slots,
    # `*DAT_x` read as G(x)): tools/port/export_args.py, every program. A hit fails the batch.
    r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "port", "export_args.py")], cwd=ROOT,
                       capture_output=True, text=True, errors="replace")
    if r.returncode == 2:  # an input missing in this worktree (disc files, Ghidra export): never a silent pass
        return "export_args.py could not check: " + " ".join(r.stdout.strip().splitlines()[-1:])[-300:]
    if r.returncode:
        hits = [l for l in r.stdout.splitlines() if re.match(r"\S+\.cpp:\d+ ", l)]
        return "call arguments differ from the SH-2 code (export_args.py): " + " | ".join(hits[:3])[-300:]
    for g in extra:
        r = subprocess.run(g, cwd=ROOT, shell=True, capture_output=True, text=True, errors="replace")
        if r.returncode:
            return "gate failed (%s): %s" % (g, " ".join((r.stdout + r.stderr).strip().splitlines()[-2:])[-300:])
    return None


def changed_files():
    out = git("status", "--porcelain", "--untracked-files=all")
    return [line[3:].strip().strip('"').replace("\\", "/") for line in out.splitlines() if line.strip()]


def roll_back():
    git("checkout", "--", "src/game")
    git("clean", "-fq", "--", "src/game")


WORKTREE = os.path.join(ROOT, "local", "worktrees", "autoport")


def lane_worktree(lane):
    """A lane's worktree: local/worktrees/<lane>, on the branch <lane> (default lane `autoport`). Two lanes (two
    programs) run at once, each with its own ledger; their gates' compare.py runs need their own --name (local/oracle
    is shared), and run_trace.ps1 runs one oracle at a time."""
    return os.path.join(ROOT, "local", "worktrees", lane)
# Linked into the worktree, not copied: the disc, Ghidra's output, the drafts' C, the fetched dependencies. Junctions:
# never `git worktree remove` it (that would follow them); `autoport.py unlink` takes them out first.
LINKED = ["local/disc", "local/ghidra", "local/port/ghidra", "local/deps", "local/bios", "local/tools", "local/oracle"]


def junction(link, target):
    os.makedirs(os.path.dirname(link), exist_ok=True)
    if os.path.isdir(target) and not os.path.exists(link):
        subprocess.run(["cmd", "/c", "mklink", "/J", link, target], capture_output=True, check=True)


def in_worktree(args, argv):
    """Runs autoport in its own worktree (branch `autoport`), so the lead keeps working in this checkout: a rollback
    there never touches the lead's files. Merges `--from` (the lead's branch) in first: nothing already ported by hand
    is ported again. The lead merges `autoport` back like any worker's branch."""
    if not os.path.isdir(WORKTREE):
        branch = args.lane
        exists = subprocess.run(["git", "rev-parse", "--verify", "-q", "refs/heads/" + branch], cwd=ROOT,
                                capture_output=True).returncode == 0
        git("worktree", "add", WORKTREE, branch) if exists else git("worktree", "add", "-b", branch, WORKTREE,
                                                                    args.from_branch)
    for rel in LINKED:
        junction(os.path.join(WORKTREE, *rel.split("/")), os.path.join(ROOT, *rel.split("/")))
    # The disc image, which an oracle gate's run_trace.ps1 looks for in local/: a hard link (a file; deleting the
    # link with the worktree leaves the image).
    for name in os.listdir(os.path.join(ROOT, "local")):
        link = os.path.join(WORKTREE, "local", name)
        if name.lower().endswith(".chd") and not os.path.exists(link):
            os.makedirs(os.path.dirname(link), exist_ok=True)
            os.link(os.path.join(ROOT, "local", name), link)
    port_dir = os.path.join(ROOT, "local", "port")  # libfind's reports (one per program: libfind*.txt)
    for name in sorted(os.listdir(port_dir)) if os.path.isdir(port_dir) else []:
        if name.startswith("libfind") and name.endswith(".txt"):
            os.makedirs(os.path.join(WORKTREE, "local", "port"), exist_ok=True)
            shutil.copyfile(os.path.join(port_dir, name), os.path.join(WORKTREE, "local", "port", name))
    r = subprocess.run(["git", "merge", "--no-edit", "-q", args.from_branch], cwd=WORKTREE, capture_output=True,
                       text=True)
    if r.returncode:
        subprocess.run(["git", "merge", "--abort"], cwd=WORKTREE, capture_output=True)
        sys.exit("autoport: merging %s into the autoport branch conflicts; merge it by hand in %s" % (
            args.from_branch, WORKTREE))
    inner = [a for a in argv if a != "--worktree"]
    return subprocess.run([sys.executable, "-I", os.path.join(WORKTREE, "tools", "port", "autoport.py"), *inner],
                          cwd=WORKTREE).returncode


def cmd_unlink(args):
    """Takes the junctions out of the worktree; after this `git worktree remove` is safe."""
    for rel in LINKED:
        link = os.path.join(WORKTREE, *rel.split("/"))
        if os.path.isdir(link):
            subprocess.run(["cmd", "/c", "rmdir", link], capture_output=True)
    print("autoport: junctions removed from %s" % WORKTREE)
    return 0


def cmd_run(args):
    if os.environ.get("SPE_ROOT"):
        sys.exit("autoport works in this checkout: unset SPE_ROOT")
    if args.worktree:
        return in_worktree(args, sys.argv[1:])
    if changed_files() and not args.dry_run:
        sys.exit("uncommitted changes: commit or stash them first (autoport commits each kept batch)")
    claude = find_claude(args.claude)
    os.makedirs(LOGS, exist_ok=True)
    problem = preflight(claude) if claude else "no Claude Code CLI: set CLAUDE_CLI or put `claude` on PATH"
    if problem and not args.dry_run:
        sys.exit("autoport: " + problem)
    print("autoport: worker check: %s" % (problem or "the Claude Code CLI is ready (%s)" % claude))
    rows_now = ledger()
    retry = set()
    if args.retry:  # the set-aside functions go back in the queue, for the large model
        retry = {int(a, 16) for a, r in rows_now.items() if r[1] == "set aside"}
        # (The rows stay, with their cost: dropping them took their spend out of `status`.)
    hints = load_hints(args.hints)
    lib = [[a, "library", "libfind", "%s's %s at 0x%s (%s)" % (os.path.basename(h[0]), h[2], h[1], h[3]), "0", "", ""]
           for a, h in hints.items() if is_library(h) and a not in rows_now]
    if lib and not args.dry_run:
        ledger_add(lib)
        print("autoport: %d functions are an earlier port's SDK stand-ins (libfind): left for the lead" % len(lib))
    spent = sum(float(r[4] or 0) for r in ledger().values())
    run_spent = 0.0
    for n in range(args.batches):
        rows_now = ledger()
        unverified = sum(1 for r in rows_now.values() if r[1] == "ported" and r[6] != "yes")
        if not args.gate and args.max_unverified and unverified >= args.max_unverified:
            print("autoport: stopping, %d functions ported with no oracle check (--max-unverified %d). Add an oracle "
                  "--gate, and run `autoport.py verify --gate ...` on what is there." % (unverified, args.max_unverified))
            break
        batch_id = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
        aside = {int(a, 16) for a, r in rows_now.items() if r[1] != "ported"} - retry
        g = remaining.Graph(args.file, int(args.base, 16) if args.base else None)
        spans = library_spans(rows_now, funcs=g.funcs, ported=g.ported)
        cfg = remaining.load_config(os.path.join(draft.GAME, "remaining.tsv"), g.program, g.first)
        why_of = {}
        candidates = []
        for a, why in port_queue.pick(g, cfg, 1 << 30, args.max_bytes):
            if a not in aside and g.funcs[a] >= args.min_bytes and not any(lo <= a <= hi for lo, hi in spans):
                candidates.append(a)
                why_of[a] = why
        model, chosen = choose_batch(candidates, g.funcs, args, retry)
        # A set-aside function is retried once per run: once picked it leaves the retry set, so if this batch sets it
        # aside again it stays aside (before, a retry run sent the same non-functions to the large model forever).
        retry -= set(chosen)
        if not chosen:
            print("autoport: nothing left to pick")
            break
        rows = [("%08x" % a, g.funcs[a], "code_%05x.cpp" % (a >> 12), why_of[a]) for a in chosen]
        os.makedirs(port_queue.BATCH, exist_ok=True)
        for name in os.listdir(port_queue.BATCH):
            if name.endswith(".cpp") or name in ("batch.tsv", "check.log"):
                os.remove(os.path.join(port_queue.BATCH, name))
        decls = autofix.load_decls()
        for a, _, _, _ in rows:
            port_queue.write_unit(a, decls)
        with open(os.path.join(port_queue.BATCH, "batch.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("address\tbytes\tfile\twhy\n" + "".join("%s\t%d\t%s\t%s\n" % r for r in rows))
        errors, _, _ = port_queue.compile_and_fix("msvc-release", args.rounds, log_fn=lambda m: None)
        prompt = make_prompt(batch_id, rows, errors, hints,
                             " --file local/disc/files/%s --base 0x%08x" % (g.program, g.base) if args.file else "",
                             OVERLAY_NOTE.format(name=g.program, tag=g.tag) if g.tag else "")
        budget = args.budget_usd or round(len(rows) * (0.6 if model == args.large_model else 0.3) + 1, 2)
        print("batch %s (%s, %d bytes, cap %.2f USD): %s; %d of %d drafts compile, %d with an earlier port's code" % (
            batch_id, model, sum(int(r[1]) for r in rows), budget, " ".join(r[0] for r in rows),
            sum(1 for r in rows if not errors.get(r[0])), len(rows), sum(1 for r in rows if r[0] in hints)))
        if args.dry_run:
            print(prompt)
            return 0
        w = run_worker(claude, prompt, model, budget, os.path.join(LOGS, batch_id + ".json"), args.advisor)
        spent += w["cost"]
        run_spent += w["cost"]
        done = set(draft.ported())
        ported = [r[0] for r in rows if r[0] in done]
        stray = [p for p in changed_files() if not p.startswith("src/game/")]
        why = w.get("error") or ("files outside src/game changed: %s" % ", ".join(stray[:5]) if stray else None)
        if not why and ported:
            why = gate(args.gate)
        skipped = {s.get("address", "").lower().replace("0x", ""): s.get("why", "")
                   for s in ((w.get("report") or {}).get("skipped") or []) if isinstance(s, dict)}
        each = "%.4f" % (w["cost"] / len(rows))
        verified = "yes" if args.gate else "no"
        unported = lambda a: "library" if LIBRARY_WHY.search(skipped.get(a, "")) else "set aside"
        if why or not ported:
            roll_back()
            reason = why or "the worker ported none"
            ledger_add([[r[0], unported(r[0]), batch_id, (skipped.get(r[0]) or reason)[:200], each, model, ""]
                        for r in rows])
            print("  rolled back: %s (%.2f USD)" % (reason, w["cost"]))
        else:
            msg = "autoport: %d functions (%s)\n\nBatch %s by tools/port/autoport.py (%s worker, %.2f USD); gate: build, " \
                  "quick tests%s.\nSet aside: %s\n" % (
                      len(ported), " ".join("f_" + a for a in ported), batch_id, model, w["cost"],
                      "".join("; " + x for x in args.gate) or " (no oracle check yet)",
                      "; ".join("f_%s (%s)" % (a, skipped.get(a, "not ported")) for a in (r[0] for r in rows)
                                if a not in ported) or "none")
            git("add", "--", "src/game")
            path = os.path.join(LOGS, batch_id + ".msg")
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(msg)
            git("commit", "-q", "-F", path)
            ledger_add([[r[0], "ported" if r[0] in ported else unported(r[0]), batch_id,
                         "" if r[0] in ported else skipped.get(r[0], "not ported")[:200], each, model,
                         verified if r[0] in ported else ""] for r in rows])
            print("  kept: %d ported, %d set aside (%.2f USD)" % (len(ported), len(rows) - len(ported), w["cost"]))
        if args.total_usd and run_spent >= args.total_usd:
            print("autoport: stopping, %.2f USD spent in this run (--total-usd %.2f)" % (run_spent, args.total_usd))
            break
    cmd_status(args)
    return 0


def cmd_verify(args):
    """The gate on the tree as it is, with every function ported so far: on success they are all marked verified."""
    if not args.gate:
        sys.exit("verify needs at least one --gate (an oracle comparison)")
    why = gate(args.gate)
    if why:
        print("autoport verify: %s\nThe functions ported since the last check are listed by `autoport.py status`; "
              "compare.py's first difference says where to look." % why)
        return 1
    rows = ledger()
    n = 0
    for r in rows.values():
        if r[1] == "ported" and r[6] != "yes":
            r[6] = "yes"
            n += 1
    ledger_write(rows)
    print("autoport verify: passed; %d functions marked verified" % n)
    return 0


def cmd_status(args):
    if not os.path.isfile(LEDGER) and os.path.isdir(WORKTREE):  # the lead's checkout: report the worktree's run
        print("autoport (in %s, branch %s):" % (WORKTREE, args.lane))
        return subprocess.run([sys.executable, "-I", os.path.join(WORKTREE, "tools", "port", "autoport.py"),
                               "status"], cwd=WORKTREE).returncode
    rows = ledger()
    ported = [r for r in rows.values() if r[1] == "ported"]
    aside = [r for r in rows.values() if r[1] == "set aside"]
    library = [r for r in rows.values() if r[1] == "library"]
    cost = sum(float(r[4] or 0) for r in rows.values())
    print("autoport: %d ported (%d not yet checked against the oracle), %d set aside, %d SDK library (stand-ins for "
          "the lead; spans kept out: %s), %.2f USD" % (
              len(ported), sum(1 for r in ported if r[6] != "yes"), len(aside), len(library),
              ", ".join("%08x-%08x" % s for s in library_spans(rows)) or "none", cost))
    by_model = {}
    for r in rows.values():
        if not r[5]:
            continue
        m = by_model.setdefault(r[5], [0, 0, 0.0])
        m[0 if r[1] == "ported" else 1] += 1
        m[2] += float(r[4] or 0)
    for m, (p, s, c) in sorted(by_model.items()):
        print("  %-8s %4d ported, %4d not ported, %7.2f USD, %.3f USD per function ported" % (m, p, s, c,
                                                                                             c / p if p else 0))
    for r in aside[-15:]:
        print("  set aside %s (batch %s): %s" % (r[0], r[2], r[3]))
    return 0


def main(argv):
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run")
    r.add_argument("--batches", type=int, default=5)
    r.add_argument("--size", type=int, default=12)
    r.add_argument("--max-bytes", type=int, default=0)
    r.add_argument("--min-bytes", type=int, default=0)
    r.add_argument("--model", default="auto")
    r.add_argument("--small-model", default="sonnet")
    r.add_argument("--large-model", default="opus")
    r.add_argument("--small-bytes", type=int, default=600)
    r.add_argument("--budget-usd", type=float, default=0.0)
    r.add_argument("--total-usd", type=float, default=10.0)
    r.add_argument("--max-unverified", type=int, default=300)
    r.add_argument("--hints", default=os.path.join(draft.ROOT, "local", "port", "libfind.txt"))
    r.add_argument("--gate", action="append", default=[])
    r.add_argument("--rounds", type=int, default=3)
    r.add_argument("--claude")
    r.add_argument("--retry", action="store_true")
    r.add_argument("--dry-run", action="store_true")
    r.add_argument("--worktree", action="store_true")
    r.add_argument("--advisor", default="none")
    r.add_argument("--from", dest="from_branch", default="main")
    r.add_argument("--file")
    r.add_argument("--base")
    r.add_argument("--lane", default="autoport")
    v = sub.add_parser("verify")
    v.add_argument("--gate", action="append", default=[])
    v.add_argument("--lane", default="autoport")
    sub.add_parser("status").add_argument("--lane", default="autoport")
    sub.add_parser("unlink").add_argument("--lane", default="autoport")
    args = ap.parse_args(argv)
    global WORKTREE
    WORKTREE = lane_worktree(args.lane)
    return {"run": cmd_run, "verify": cmd_verify, "status": cmd_status, "unlink": cmd_unlink}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
