"""One command from "is the port still equal to the oracle at this point?" to the first difference: runs the port and
the oracle on the same input, lines them up by a game event, dumps both K fields after it and compares work RAM.

Usage: py -I tools/oracle/compare.py --exe EXE --event STATE[#n][+K] [--fields 3600] [--frames 3600]
           [--input FILE --input-offset N] [--scene "060a001c:4,..."] [--name NAME] [--port-args "..."] [--rerun]
  --event       a state both runs write to scenes.tsv (tools/oracle/align.py), its n-th occurrence (default 1st),
                and K fields after it (default 0): e.g. 0600d214/18+10
  --fields      fields the port runs; --frames the oracle's first run (it loads at disc speed: give it more)
  --input       an input script in oracle frames (trace.lua's format); the port plays it with --input-offset
  --scene       the game's state words (run_trace.ps1 -Scene), passed to both the oracle and the port's run --scene
  --port-args   more arguments for the port's run (quoted)
  --port-lag    the port dumps this many fields later than the oracle (default 0): after a load at disc speed the
                oracle's main loop catches up a pass that the port, loading at once, does not (2 = one 30 Hz pass)
  --rerun       run both oracle passes again (default: each is reused while its key is unchanged, below)
Output: local/oracle/compare/<name>/port/, local/oracle/compare_<name>_events/ and compare_<name>_dump/ (oracle).
  --regions     the port's key work RAM-H regions (default tools/oracle/ram_regions.tsv, as screens.py)
  --masks       a gate's own mask file (tools/oracle/masks/<gate>.tsv, same format; several joined by commas), added
                to ram_masks.tsv for this
                comparison only: words that differ at this gate's dump phase and nowhere else (each line's reason
                names its debt), so the global list keeps them compared at every other gate
  --pass ADDR:SIZE  the game's pass counter (Supra: 060425d4:4): the port's dump field is where its counter took the
                value the oracle's has at the dump frame (+ 2 when the oracle's dump is a frame or more after the
                change: its pass's cars are done by then; + --port-lag), so a gate stays paired where the oracle's
                passes outlast two fields (debt B0008)
  --vdp1-lag N  also compare the VDP1 command lists (tools/oracle/vdp1list.py: the comparison point of the slave's 3D
                work, D0002 "Comparing the 3D work"): the oracle's at the dump frame with the port's N fields before
                its dump field (the list the oracle's VDP1 RAM holds is the one its last finished pass built). Reported
                with the port's commands missing from the oracle's list and the oracle's missing from the port's;
                the exit code also needs the lists equal as multisets when --vdp1-strict is given
Exit code: 0 when the key regions are equal outside the masks (with no regions given: all of work RAM, which a real
port never reaches: library work areas and stacks differ), 1 different, 2 when the event is missing from a run.
Pick K with care: a game that runs its logic every second field is equal to the oracle only at one phase of that
frame (Stratos: "the dump phase where the oracle's 2-field game frame is complete"); try K and K + 1.

The port's side of the contract (Stratos's `run`; a new port's app provides the same before its first comparison):
  <exe> run --fields N --out DIR [--input FILE --input-offset N] [--scene ADDR:SIZE,...] [--dump-at F]
  writes DIR/scenes.tsv (field, old, new: the same states the oracle logs) and, with --dump-at, DIR/wramh_F.bin and
  DIR/wraml_F.bin. The port runs twice (events, then the dump); it is deterministic, so both see the same fields.
Two BizHawk runs at most, and none once they are cached: the oracle is deterministic (pinned save RAM, cartridge
slot, clock and input), so the event pass and the dump pass are kept in tools/oracle/oracle_cache.py's store
(local/oracle/cache/<key>/, keyed on the stream: ORACLE_FORMAT, the input script's bytes, --scene, the watch and the
pokes, the pinned save RAM, the disc and BizHawk; not on the scripts' bytes) and reused by any gate that needs them:
an events pass of the same stream and checkpoint at least --frames long (its logs read up to --frames only), a dump
pass holding the dump frame. The regions and masks are applied to the dumps afterwards, so changing them never
reopens BizHawk. --rerun records both passes again. A pass that runs starts from the latest valid savestate
checkpoint below the frame it needs (tools/oracle/states.py, checkpoints.tsv; D0003).
  --migrate DIR  record nothing: move this gate's passes from the per-gate folders used before 2026-12-18
                (local/oracle/compare_<name>_events / _dump, compare_key.txt) into the store, by hard links, when their
                old key, computed with the three scripts as they were (a copy in DIR), still matches
"""
import argparse
import collections
import os
import shlex
import subprocess
import sys

ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or
                       os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import align  # noqa: E402
import oracle_cache  # noqa: E402
import states  # noqa: E402


def occurrence(states, state, n):
    hits = [f for f, s in states if s == state]
    return hits[n - 1] if len(hits) >= n else None


def counter_changes(path, addr, upto=None):
    """(frame, value) of each change of one word in a watch.tsv (trace.lua's or the port's run --watch), up to frame
    `upto` (a longer cached pass read as the gate's own)."""
    out = []
    with open(path, encoding="utf-8") as f:
        next(f)
        for line in f:
            frame, a, v = line.split("\t")[:3]
            if a.lower() == addr and (upto is None or int(frame) <= upto):
                out.append((int(frame), int(v, 16)))
    return out


def event_states(events, frames):
    """The oracle's scene log up to frame `frames` (an events pass of N frames logs frames 1..N; a longer cached
    pass of the same stream and checkpoint holds the same lines up to N, then more)."""
    return [(f, s) for f, s in align.read_states(events) if f <= frames]


def start_state(input_file, before, ram_only, scene):
    """The checkpoint a pass of this input starts from: the latest valid one below `before` (tools/oracle/states.py),
    with ram_only False only one whose scene log used the same words (the event pass reads scenes.tsv from frame 0).
    A poked pass starts at power-on: a checkpoint could be past the poke's state."""
    if not input_file or ORACLE_POKE:
        return None
    b = states.best(input_file, before, scene=None if ram_only else (scene or ""))
    return b[0] if b else None


def cached_oracle(gate, kind, frames, input_file, dumps, scene, rerun, before, ram_only, watch=None):
    """The folder of a cached pass that serves this request (oracle_cache.find), else one recorded now (the listed
    checkpoints made first when missing or stale). In --oracle-plan mode a missing pass is named in PLAN instead and
    None returned; in --migrate mode it is taken from the gate's old folder when that still matches."""
    r = oracle_cache.request(kind, frames, input_file, dumps, scene, watch, ORACLE_POKE,
                             start_state(input_file, before, ram_only, scene))
    found = None if rerun else oracle_cache.find(r)
    if PLAN is not None and (found is None or COLD):
        # --oracle-plan: name the pass for tools/oracle/oracle_jobs.py instead of running it.
        PLAN.append({"request": r, "before": before, "ram_only": ram_only})
        return found
    if found:
        print("oracle: %s pass reused (cache %s)" % (kind, os.path.basename(found)[:16]), flush=True)
        return found
    if MIGRATE is not None:
        return migrate_pass(gate, kind, frames, input_file, dumps, scene, watch, r)
    if input_file and not ORACLE_POKE:
        states.ensure(input_file, before)
        r = oracle_cache.request(kind, frames, input_file, dumps, scene, watch, ORACLE_POKE,
                                 start_state(input_file, before, ram_only, scene))
    out = oracle_cache.record(r)
    if out is None:
        sys.exit("oracle %s pass for %s failed" % (kind, gate))
    return out


def migrate_pass(gate, kind, frames, input_file, dumps, scene, watch, r):
    """--migrate: the gate's pass recorded before 2026-12-18 (local/oracle/compare_<gate>_<kind>), added to the store
    when its compare_key.txt equals the old key made with the scripts in MIGRATE; else None."""
    old = os.path.join(ROOT, "local", "oracle", "compare_%s_%s" % (gate, "events" if kind == "events" else "dump"))
    suffix = ("|watch " + watch if watch else "") + ("|poke " + ORACLE_POKE if ORACLE_POKE else "")
    keys = {k + suffix for k in oracle_cache.legacy_oracle_keys(frames, input_file, ",".join(map(str, dumps)), scene,
                                                                MIGRATE)}
    expect = "scenes.tsv" if kind == "events" else "wramh_%d.bin" % dumps[0]
    files = [os.path.join(old, n) for n in ("compare_key.txt", "result.txt", expect)]
    if not all(os.path.isfile(p) for p in files) or open(files[0], encoding="utf-8").read().strip() not in keys or \
            not open(files[1], encoding="utf-8").read().startswith("ok"):
        print("migrate: %s %s: no matching old pass" % (gate, kind), flush=True)
        return None
    print("migrate: %s %s pass moved into the cache" % (gate, kind), flush=True)
    return oracle_cache.migrate(old, r)


PLAN = None  # --oracle-plan: the passes cached_oracle would run, collected instead of run
COLD = bool(os.environ.get("SUPRA_ORACLE_COLD"))  # with --oracle-plan: name every pass, cached or not (gates.ps1 -ColdCount)
MIGRATE = None  # --migrate DIR
ORACLE_POKE = ""  # --oracle-poke: run_trace.ps1 -Poke for every oracle pass of this gate


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--event", required=True)
    ap.add_argument("--fields", type=int, default=3600)
    ap.add_argument("--frames", type=int, default=3600)
    ap.add_argument("--input")
    ap.add_argument("--input-offset", type=int)
    ap.add_argument("--scene")
    ap.add_argument("--name")
    ap.add_argument("--port-args", default="")
    ap.add_argument("--rerun", action="store_true")
    ap.add_argument("--port-lag", type=int, default=0)
    ap.add_argument("--regions", default=os.path.join(ROOT, "tools", "oracle", "ram_regions.tsv"))
    ap.add_argument("--masks")
    ap.add_argument("--vdp1-lag", type=int)
    ap.add_argument("--vdp1-strict", action="store_true")
    ap.add_argument("--pass", dest="pass_word")
    # --oracle-plan FILE: run nothing; append to FILE (JSON lines) the oracle passes this gate still needs, for
    # tools/oracle/oracle_jobs.py to record in parallel (gates.ps1 -Jobs). The dump pass's frame comes from the event
    # pass, so a gate whose event pass is missing names only that one: plan, record, plan again.
    ap.add_argument("--oracle-plan")
    # --oracle-poke "STATE=ADDR:SIZE=VALUE;...": the same words set in the oracle (run_trace.ps1 -Poke) as --port-args'
    # --poke-at sets them in the port: a replay-layer shortcut on both sides (the bonus content's unlock bytes).
    ap.add_argument("--oracle-poke", default="")
    ap.add_argument("--migrate")
    args = ap.parse_args(argv)
    global ORACLE_POKE, MIGRATE
    ORACLE_POKE = args.oracle_poke
    MIGRATE = args.migrate

    event, k = (args.event.split("+", 1) + ["0"])[:2]
    state, n = (event.split("#", 1) + ["1"])[:2]
    k, n = int(k), int(n)
    name = args.name or "".join(c if c.isalnum() else "_" for c in args.event)
    if args.oracle_plan or args.migrate:
        return plan_oracle(args, name, state, n, k)

    # 1. The port (deterministic and fast): a run for its events, then one dumped K fields after the event.
    port_dir = os.path.join(ROOT, "local", "oracle", "compare", name, "port")
    os.makedirs(port_dir, exist_ok=True)

    def run_port(fields, extra):
        # A relative --exe is under this checkout (the auto-porter's gate runs in its worktree); Windows does not
        # look a relative program up in subprocess's cwd.
        exe = args.exe if os.path.isabs(args.exe) else os.path.join(ROOT, *args.exe.replace("\\", "/").split("/"))
        cmd = [exe, "run", "--fields", str(fields), "--out", port_dir] + extra
        if args.input:
            cmd += ["--input", args.input]
        if args.input_offset is not None:
            cmd += ["--input-offset", str(args.input_offset)]
        if args.scene:
            cmd += ["--scene", args.scene]  # the same state words on both sides, so --event names one state
        cmd += shlex.split(args.port_args, posix=False)
        print("port:", " ".join(cmd), flush=True)
        r = subprocess.run(cmd, cwd=ROOT)
        if r.returncode:
            sys.exit("port run failed (%d)" % r.returncode)

    run_port(args.fields, ["--watch", args.pass_word] if args.pass_word else [])
    field = occurrence(align.read_states(port_dir), state, n)
    if field is None:
        print("the port never reached %s (#%d) in %d fields" % (state, n, args.fields))
        return 2

    # 2. The oracle's event pass (reused).
    events = cached_oracle(name, "events", args.frames, args.input, [], args.scene, args.rerun, args.frames, False,
                           args.pass_word)
    frame = occurrence(event_states(events, args.frames), state, n)
    if frame is None:
        print("the oracle never reached %s (#%d) in %d frames" % (state, n, args.frames))
        return 2

    pf = field + k + args.port_lag  # the port's dump field
    of = frame + k  # the oracle's dump frame
    if args.pass_word:
        # --pass ADDR:SIZE (the game's pass counter, Supra 060425d4:4): where the oracle's passes outlast two fields
        # (debt B0008) a fixed lag drifts. The oracle's dump moves back to the frame its counter last changed (a
        # frame later its dump can fall inside the pass: B0003), and the port's is its field of the same change plus
        # --port-lag.
        addr = args.pass_word.split(":")[0].lower().rjust(8, "0")
        oc = counter_changes(os.path.join(events, "watch.tsv"), addr, args.frames)
        pc = counter_changes(os.path.join(port_dir, "watch.tsv"), addr)
        at = [(f, v) for f, v in oc if f <= frame + k]
        if not at:
            sys.exit("--pass: no oracle counter value at frame %d" % (frame + k))
        of, value = at[-1]
        hits = [f for f, v in pc if v == value and f >= field - 64]
        if not hits:
            print("the port's pass counter never reached %x after the event" % value)
            return 2
        pf = hits[0] + args.port_lag
        print("pass %x: oracle frame %d, port field %d" % (value, of, hits[0]), flush=True)
    lf = pf - args.vdp1_lag if args.vdp1_lag is not None else None  # the port's field for the VDP1 list
    run_port(pf + 1, ["--dump-at", str(pf) if lf is None or lf == pf else "%d,%d" % (lf, pf)])

    # 3. The oracle's dump pass at the same point.
    dump_dir = cached_oracle(name, "dump", of + 2, args.input, [of], args.scene, args.rerun, of, True)
    oracle_cache.point(name, events=events, dump=dump_dir)

    # 3. Work RAM, first difference first.
    print("event %s#%d+%d: port field %d, oracle frame %d (offset %d)" % (state, n, k, pf, of,
                                                                         frame - field), flush=True)
    masks = os.path.join(ROOT, "tools", "oracle", "ram_masks.tsv")  # the port's own masks
    if args.masks:
        # The gate's own masks (one file, or several joined by commas) on top of the global list, as one file for
        # ramdiff.py.
        gates = [m if os.path.isabs(m) else os.path.join(ROOT, m) for m in args.masks.split(",") if m]
        merged = os.path.join(port_dir, "masks.tsv")
        with open(merged, "w", encoding="utf-8") as f:
            for path in [masks] + gates:
                with open(path, encoding="utf-8") as g:
                    f.write(g.read().rstrip("\n") + "\n")
        masks = merged
    whole = subprocess.run([sys.executable, "-I", os.path.join(HERE, "ramdiff.py"), port_dir, str(pf),
                            dump_dir, str(of), "--masks", masks, "--ranges", "8"], cwd=ROOT).returncode
    regions = read_regions(args.regions)
    if not regions:
        return whole
    # The verdict: the port's key regions (tools/oracle/ram_regions.tsv), as Stratos judged its screens. Whole work
    # RAM is never equal on a finished port (library work areas, stacks: the list above).
    port = open(os.path.join(port_dir, "wramh_%d.bin" % pf), "rb").read()
    oracle = open(os.path.join(dump_dir, "wramh_%d.bin" % of), "rb").read()
    masked = read_masks(masks)
    bad = 0
    for name, lo, hi in regions:
        n = sum(1 for a in range(lo, hi) if port[a - 0x06000000] != oracle[a - 0x06000000] and
                not any(m0 <= a < m1 for m0, m1 in masked))
        bad += n
        print("region %-10s %08x-%08x: %s" % (name, lo, hi, "equal" if not n else "%d bytes differ" % n))
    if lf is not None:
        # The VDP1 lists (vdp1list.py; its exit code is 0 only for the same commands in the same order).
        print("vdp1 list: port field %d against oracle frame %d" % (lf, of), flush=True)
        import vdp1list  # noqa: E402
        port_list = vdp1list.walk(open(os.path.join(port_dir, "vdp1_%d.bin" % lf), "rb").read())
        oracle_list = vdp1list.walk(open(os.path.join(dump_dir, "vdp1_%d.bin" % of), "rb").read())
        pk = sorted(vdp1list.content(w) for _, w in port_list)
        ok = sorted(vdp1list.content(w) for _, w in oracle_list)
        only_port = sum((collections.Counter(pk) - collections.Counter(ok)).values())
        only_oracle = sum((collections.Counter(ok) - collections.Counter(pk)).values())
        print("region %-10s %d commands, %d only in the port's list, %d only in the oracle's" %
              ("vdp1 list", len(ok), only_port, only_oracle))
        if args.vdp1_strict:
            bad += only_port + only_oracle
    return 1 if bad else 0


def oracle_dump_frame(events, frames, state, n, k, pass_word):
    """The oracle's dump frame for event state#n + k, from the event pass alone (as main computes it), or None."""
    frame = occurrence(event_states(events, frames), state, n)
    if frame is None:
        return None
    if not pass_word:
        return frame + k
    addr = pass_word.split(":")[0].lower().rjust(8, "0")
    at = [(f, v) for f, v in counter_changes(os.path.join(events, "watch.tsv"), addr, frames) if f <= frame + k]
    return at[-1][0] if at else None


def plan_oracle(args, name, state, n, k):
    """--oracle-plan (the passes to record, for oracle_jobs.py) or --migrate (the old folders into the cache)."""
    global PLAN
    PLAN = [] if args.oracle_plan else None
    events = cached_oracle(name, "events", args.frames, args.input, [], args.scene, args.rerun, args.frames, False,
                           args.pass_word)
    dump = None
    if events is not None:
        of = oracle_dump_frame(events, args.frames, state, n, k, args.pass_word)
        if of is not None:
            dump = cached_oracle(name, "dump", of + 2, args.input, [of], args.scene, args.rerun, of, True)
    if args.migrate:
        if events and dump:
            oracle_cache.point(name, events=events, dump=dump)
        return 0 if events and dump else 1
    import json  # noqa: E402
    with open(args.oracle_plan, "a", encoding="utf-8") as f:
        for spec in PLAN:
            f.write(json.dumps(spec) + "\n")
    return 0


def read_regions(path):
    out = []
    if path and os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                p = line.split("#", 1)[0].split()
                if len(p) == 3:
                    out.append((p[0], int(p[1], 16), int(p[2], 16)))
    return out


def read_masks(path):
    out = []
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                p = line.split("#", 1)[0].split()
                if len(p) >= 2:
                    out.append((int(p[0], 16), int(p[1], 16)))
    return out


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
