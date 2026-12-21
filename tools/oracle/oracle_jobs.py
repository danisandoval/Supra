"""Records oracle passes in parallel: N BizHawk instances at once, each in its own copy of the BizHawk folder.

Usage: py -I tools/oracle/oracle_jobs.py --jobs N PLAN.jsonl [--count]
PLAN.jsonl holds one oracle pass per line, as `compare.py --oracle-plan` prints them (the request, as
tools/oracle/oracle_cache.py builds it, with the frame its checkpoint must be below and whether it needs the scene
log). For each pass the savestate checkpoints are made first when missing or stale (states.ensure, one at a time: they
write the shared local/oracle/states). Then the passes of one stream that start from the same checkpoint are recorded
as one BizHawk run: the events passes to the longest frames (each gate reads the logs up to its own), the dump
passes with every dump frame (to the last + 2). A dump pass starts from the checkpoint below its first dump, so
passes from different checkpoints stay apart and run side by side. The runs go N at a time, job j in
local/tools/bizhawk_jobs/<j> (run_trace.ps1 -Job j: its own EmuHawk, config.ini, SaveRAM folder and lock), each
stored in the cache as compare.py's would be. The oracle is deterministic, so the output equals a one-at-a-time run's
(gates.ps1 -Jobs 1).
--count: record nothing; print the passes named and the BizHawk runs they make (gates.ps1 -ColdCount).
"""
import argparse
import concurrent.futures
import json
import os
import queue
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import oracle_cache  # noqa: E402
import states  # noqa: E402


def restart(spec, make):
    """The request with the checkpoint it will start from (made first when make and it is missing or stale)."""
    r = spec["request"]
    s = r["stream"]
    if not s["input"] or s["poke"]:  # a poked pass starts at power-on (compare.py)
        return r
    if make:
        states.ensure(s["input"], spec["before"])
    b = states.best(s["input"], spec["before"], scene=None if spec["ram_only"] else (s["scene"] or ""))
    return oracle_cache.request(r["kind"], r["frames"], s["input"], r["dumps"], s["scene"], s["watch"], s["poke"],
                                b[0] if b else None)


def merge(requests):
    """One request per stream, kind and checkpoint: the longest events pass, or one dump pass with every frame."""
    groups = {}
    for r in requests:
        groups.setdefault((r["kind"], r["stream_key"], r["start"]), []).append(r)
    out = []
    for (kind, _, start), rs in groups.items():
        s = rs[0]["stream"]
        if kind == "dump":
            dumps = sorted({d for r in rs for d in r["dumps"]})
            frames = max(dumps) + 2
        else:
            dumps, frames = [], max(r["frames"] for r in rs)
        if kind == "saveram":  # the save at the end: one run per frame count
            for f in sorted({r["frames"] for r in rs}):
                out.append(oracle_cache.request(kind, f, s["input"], [], s["scene"], s["watch"], s["poke"], start))
            continue
        out.append(oracle_cache.request(kind, frames, s["input"], dumps, s["scene"], s["watch"], s["poke"], start))
    return out


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--jobs", type=int, default=4)
    ap.add_argument("--count", action="store_true")
    ap.add_argument("plan")
    args = ap.parse_args(argv)
    specs, seen = [], set()
    with open(args.plan, encoding="utf-8") as f:
        for line in f:
            line = line.strip()
            if line and not line.startswith("#"):
                spec = json.loads(line)
                if args.count or spec["request"]["key"] not in seen:
                    seen.add(spec["request"]["key"])
                    specs.append(spec)
    if args.count:
        runs = merge([restart(s, False) for s in specs])
        print("oracle jobs: %d passes named (one BizHawk run each before 2026-12-18), %d BizHawk runs merged" %
              (len(specs), len(runs)))
        return 0
    # The checkpoints first, one at a time (they run BizHawk through the shared folder and write local/oracle/states).
    requests = [r for r in (restart(s, True) for s in specs) if not oracle_cache.find(r)]
    runs = merge(requests)
    if not runs:
        print("oracle jobs: nothing to record")
        return 0
    jobs = max(1, min(args.jobs, len(runs)))
    free = queue.Queue()
    for j in range(1, jobs + 1):
        free.put(j)

    def record(r):
        job = free.get()
        try:
            return r, job, oracle_cache.record(r, job, quiet=True)
        finally:
            free.put(job)

    t0 = time.time()
    bad = 0
    # The longest first, so the short ones fill the other jobs meanwhile.
    with concurrent.futures.ThreadPoolExecutor(max_workers=jobs) as pool:
        for r, job, out in pool.map(record, sorted(runs, key=lambda r: -r["frames"])):
            print("oracle job %d: %s %s %d frames%s %s" % (
                job, r["kind"], r["stream"]["input"], r["frames"],
                " dumps " + ",".join(map(str, r["dumps"])) if r["dumps"] else "", "ok" if out else "FAILED"),
                flush=True)
            bad += 0 if out else 1
    print("oracle jobs: %d passes in %d BizHawk runs, %d at a time, %.0f s, %d failed" % (
        len(requests), len(runs), jobs, time.time() - t0, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
