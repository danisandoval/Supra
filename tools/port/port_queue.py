"""The porting queue: picks the next functions to port, drafts them and compile-checks the drafts, so a worker's batch
starts from drafts that build (or from a list of what does not), never from a hand-picked guess.

Usage:
  py -I tools/port/port_queue.py next [N] [--max-bytes B] [--file NAME --base 0xADDR] [--config FILE] [--list]
      Picks N (default 10) reachable, unported game functions (tools/port/remaining.py's graph), callees first:
        1. those whose every callee is ported (or library or a stand-in), so the draft calls only real code;
           among them, the ones whose stub stops a run now come first, then the smallest;
        2. if fewer than N, the smallest of the rest.
      Writes each draft (tools/port/draft.py) to local/port/draft/<address>.cpp, and a compile-check unit for it to
      local/port/batch/<address>.cpp, and the batch to local/port/batch/batch.tsv (address, bytes, the
      src/game/code_XXXXX.cpp it belongs in, why it was picked). The previous batch's units are removed.
      --list prints the pick only (the only form allowed with SPE_ROOT: it never writes into another checkout).
  py -I tools/port/port_queue.py check [--preset msvc-release]
      Compiles every unit of the batch alone against src/game/functions.h with spe_game's flags (target
      spe_draft_check, built only here, never linked; scripts\\build.cmd <preset> target:spe_draft_check) and
      prints the errors per draft; batch.tsv gets a `check` column (ok / N errors).

Drafts and the batch are derived from the game: they stay in local/. A draft is ported by moving it into its
src/game/code_XXXXX.cpp and reviewing it (docs/porting.md): only then does draft.py count it as ported.
"""
import argparse
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import autofix  # noqa: E402
import draft  # noqa: E402
import remaining  # noqa: E402

BATCH = os.path.join(draft.ROOT, "local", "port", "batch")
KIT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))


def pick(g, cfg, n, max_bytes):
    groups = dict(g.classes(cfg))
    stops = groups["Reachable game code the port calls or installs (its stub stops the run)"]
    under = groups["Reachable game code under an unported caller"]
    ignore = set(cfg.stand_in) | set(cfg.save_locked)
    # Size 0: declared by hand in functions.h with no Ghidra function (a callback, a slave job): no C to draft from.
    # Under 4 bytes: not a function (the shortest SH-2 one is rts and its delay slot), a Ghidra artifact.
    candidates = [a for a in stops + under if g.funcs[a] >= 4 and (not max_bytes or g.funcs[a] <= max_bytes)]
    stop_set = set(stops)

    def leaf(a):
        return all(t in g.ported or cfg.is_lib(t) or t in ignore or t == a for t in g.edges[a])

    leaves = sorted((a for a in candidates if leaf(a)), key=lambda a: (a not in stop_set, g.funcs[a], a))
    chosen = [(a, "callees ported" + (", stops a run" if a in stop_set else "")) for a in leaves[:n]]
    if len(chosen) < n:
        rest = sorted((a for a in candidates if a not in set(leaves)), key=lambda a: (g.funcs[a], a))
        chosen += [(a, "smallest left (%d unported below)" % (len(g.subtree(a)) - 1)) for a in rest[:n - len(chosen)]]
    return chosen


UNIT = """// Compile check of a draft (tools/port/port_queue.py check): never linked. Derived from the game: stays in local/.
#include "game/functions.h"

namespace spe::game {

%s
}  // namespace spe::game
"""


def cmd_next(args):
    g = remaining.Graph(args.file, int(args.base, 16) if args.base else None)
    cfg = remaining.load_config(args.config, g.program, g.first)
    chosen = pick(g, cfg, args.n, args.max_bytes)
    rows = [("%08x" % a, g.funcs[a], "code_%05x.cpp" % (a >> 12), why) for a, why in chosen]
    for r in rows:
        print("%s %6d  %-18s %s" % r)
    if not rows:
        print("nothing reachable is left to port in %s" % g.program)
    if args.list or not rows:
        return 0
    if os.environ.get("SPE_ROOT"):
        sys.exit("SPE_ROOT is set: use --list (the queue never writes into another checkout)")
    os.makedirs(BATCH, exist_ok=True)
    for name in os.listdir(BATCH):
        if re.fullmatch(r"[0-9a-f]{8}\.cpp|batch\.tsv|check\.log", name):
            os.remove(os.path.join(BATCH, name))
    decls = autofix.load_decls()
    for a, _, _, _ in rows:
        write_unit(a, decls)
    with open(os.path.join(BATCH, "batch.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("address\tbytes\tfile\twhy\n")
        for r in rows:
            f.write("%s\t%d\t%s\t%s\n" % r)
    print("drafts: local/port/draft/, check units: local/port/batch/ (next: port_queue.py check)")
    return 0


def write_unit(a, decls):
    """The draft of a, through autofix's static rules, as a compile unit of the batch."""
    text = autofix.fix_static(draft.draft(a), a, decls)
    with open(os.path.join(BATCH, a + ".cpp"), "w", encoding="utf-8", newline="\n") as f:
        f.write(UNIT % text)


def compile_batch(preset):
    """Builds spe_draft_check; returns ({address: [(line, code, message)]}, log, exit code)."""
    r = subprocess.run(["cmd", "/c", os.path.join(KIT, "scripts", "build.cmd"), preset, "target:spe_draft_check"],
                       cwd=KIT, capture_output=True, text=True, errors="replace")
    log = r.stdout + r.stderr
    with open(os.path.join(BATCH, "check.log"), "w", encoding="utf-8", newline="\n") as f:
        f.write(log)
    errors = {}
    for m in re.finditer(r"[\\/]([0-9a-f]{8})\.cpp\((\d+)\)\s*:\s*(?:fatal )?(error|warning) (\w+): ([^\r\n]*)", log):
        if m.group(3) == "warning" and m.group(4) != "C4244":  # the one warning autofix fixes; C2220 marks the rest
            continue
        errors.setdefault(m.group(1), []).append((int(m.group(2)), m.group(4), m.group(5)))
    return errors, log, r.returncode


def compile_and_fix(preset, rounds, log_fn=print):
    """Compiles the batch, then up to `rounds` times applies autofix's error-driven fixes to the failing units and
    compiles again. Returns the last ({address: errors}, log, exit code)."""
    decls = autofix.load_decls()
    errors, log, code = compile_batch(preset)
    for n in range(rounds):
        changed = 0
        for a, errs in errors.items():
            path = os.path.join(BATCH, a + ".cpp")
            text = open(path, encoding="utf-8").read()
            new, k = autofix.fix_errors(text, errs, decls, 0)
            if k:
                changed += 1
                with open(path, "w", encoding="utf-8", newline="\n") as f:
                    f.write(new)
        log_fn("autofix round %d: %d units changed" % (n + 1, changed))
        if not changed:
            break
        errors, log, code = compile_batch(preset)
    return errors, log, code


def cmd_check(args):
    if os.environ.get("SPE_ROOT"):
        sys.exit("check builds this checkout: run it without SPE_ROOT")
    tsv = os.path.join(BATCH, "batch.tsv")
    if not os.path.isfile(tsv):
        sys.exit("no batch: run port_queue.py next first")
    raw, log, code = compile_and_fix(args.preset, args.rounds)
    errors = {a: ["line %d %s %s" % e for e in errs] for a, errs in raw.items()}
    r = argparse.Namespace(returncode=code)
    with open(tsv, encoding="utf-8") as f:
        head, *rows = [l.rstrip("\n").split("\t")[:4] for l in f]
    ok = 0
    with open(tsv, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(head + ["check"]) + "\n")
        for row in rows:
            errs = errors.get(row[0], [])
            ok += not errs
            f.write("\t".join(row + ["ok" if not errs else "%d errors" % len(errs)]) + "\n")
            print("%s %s" % (row[0], "compiles" if not errs else "%d errors" % len(errs)))
            for e in errs[:3]:
                print("    " + e)
    if r.returncode and not errors:
        print(log[-3000:])
        return 1
    print("%d of %d drafts compile (log: local/port/batch/check.log)" % (ok, len(rows)))
    return 0


def main(argv):
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)
    n = sub.add_parser("next")
    n.add_argument("n", nargs="?", type=int, default=10)
    n.add_argument("--max-bytes", type=int, default=0)
    n.add_argument("--file")
    n.add_argument("--base")
    n.add_argument("--config", default=os.path.join(draft.GAME, "remaining.tsv"))
    n.add_argument("--list", action="store_true")
    c = sub.add_parser("check")
    c.add_argument("--preset", default="msvc-release")
    c.add_argument("--rounds", type=int, default=3, help="autofix rounds after compile errors (0: none)")
    args = ap.parse_args(argv)
    return cmd_next(args) if args.cmd == "next" else cmd_check(args)


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
