"""The game's saves against the oracle's: runs the oracle and the port on one input script to a point after the game
has saved, and compares the two save-RAM images byte for byte (the internal backup memory, then BizHawk's trailer).

The oracle's image is the file BizHawk writes back when a run ends (run_trace.ps1 restores the pinned baseline before
each run, so the file holds that run's saves), kept as a "saveram" pass in tools/oracle/oracle_cache.py's store; the
port's is `run --saveram-out`.

Usage: py -I tools/oracle/bupcmp.py --exe EXE --input FILE --frames N --fields F --name NAME
           [--scene WORDS] [--port-args "..."] [--mask START-END[:reason],...] [--rerun]
  --frames  the oracle's run (from the latest valid checkpoint of this input below it); --fields the port's
  --mask    byte ranges of the image left out (hex, end exclusive), each with its reason (a debt)
Output: local/oracle/cache/<key>/saveram_end.bin (oracle), local/oracle/compare/<NAME>/saveram_end.bin (port). Exit 0 when
the images are equal outside the masks, 1 otherwise.
"""
import argparse
import os
import shlex
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import oracle_cache  # noqa: E402
import states  # noqa: E402

ROOT = oracle_cache.ROOT


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--exe", required=True)
    ap.add_argument("--input", required=True)
    ap.add_argument("--frames", type=int, required=True)
    ap.add_argument("--fields", type=int, required=True)
    ap.add_argument("--name", required=True)
    ap.add_argument("--scene", default="")
    ap.add_argument("--port-args", default="")
    ap.add_argument("--mask", default="")
    ap.add_argument("--rerun", action="store_true")
    ap.add_argument("--oracle-poke", default="")  # as compare.py's: run_trace.ps1 -Poke
    ap.add_argument("--migrate")  # as compare.py's: the old folder's pass into the cache, recording nothing
    args = ap.parse_args(argv)

    # 1. The oracle: a saveram pass in the cache (tools/oracle/oracle_cache.py: same stream, frames and checkpoint),
    # else recorded now.
    def request():
        start = None
        if not args.oracle_poke:  # a poked run starts at power-on (compare.py)
            b = states.best(args.input, args.frames, scene=None)
            start = b[0] if b else None
        return oracle_cache.request("saveram", args.frames, args.input, [], args.scene, "", args.oracle_poke, start)
    r = request()
    out = None if args.rerun else oracle_cache.find(r)
    if out:
        print("oracle: saveram pass reused (cache %s)" % os.path.basename(out)[:16], flush=True)
    elif args.migrate:
        # The pass recorded before 2026-12-18 (local/oracle/<name>, bupcmp_key.txt), when its old key still matches.
        old = os.path.join(ROOT, "local", "oracle", args.name)
        suffix = "|saveram" + ("|poke " + args.oracle_poke if args.oracle_poke else "")
        keys = {k + suffix for k in oracle_cache.legacy_oracle_keys(args.frames, args.input, "", args.scene,
                                                                    args.migrate)}
        kf = os.path.join(old, "bupcmp_key.txt")
        if not (os.path.isfile(kf) and os.path.isfile(os.path.join(old, "saveram_end.bin")) and
                open(kf, encoding="utf-8").read().strip() in keys):
            print("migrate: %s saveram: no matching old pass" % args.name)
            return 1
        print("migrate: %s saveram pass moved into the cache" % args.name)
        oracle_cache.point(args.name, saveram=oracle_cache.migrate(old, r))
        return 0
    else:
        if not args.oracle_poke:
            states.ensure(args.input, args.frames)
            r = request()
        out = oracle_cache.record(r)
        if out is None:
            sys.exit("oracle saveram pass for %s failed" % args.name)
    oracle_cache.point(args.name, saveram=out)
    oracle_img = os.path.join(out, "saveram_end.bin")

    # 2. The port.
    port_dir = os.path.join(ROOT, "local", "oracle", "compare", args.name)
    os.makedirs(port_dir, exist_ok=True)
    port_img = os.path.join(port_dir, "saveram_end.bin")
    exe = args.exe if os.path.isabs(args.exe) else os.path.join(ROOT, args.exe)
    cmd = [exe, "run", "--fields", str(args.fields), "--out", port_dir, "--input", args.input,
           "--saveram-out", port_img]
    if args.scene:
        cmd += ["--scene", args.scene]
    cmd += shlex.split(args.port_args)
    print("port:", " ".join(cmd), flush=True)
    r = subprocess.run(cmd, cwd=ROOT)
    if r.returncode:
        sys.exit("port run failed (%d)" % r.returncode)

    # 3. Byte for byte, outside the masks.
    masks = []
    for m in filter(None, args.mask.split(",")):
        span = m.split(":", 1)[0]
        lo, hi = (int(x, 16) for x in span.split("-"))
        masks.append((lo, hi))
    o = open(oracle_img, "rb").read()
    p = open(port_img, "rb").read()
    if len(o) != len(p):
        print("saveram: sizes differ (oracle %d, port %d)" % (len(o), len(p)))
        return 1
    diff = [i for i in range(len(o)) if o[i] != p[i] and not any(lo <= i < hi for lo, hi in masks)]
    masked = sum(1 for i in range(len(o)) if o[i] != p[i]) - len(diff)
    for i in diff[:32]:
        print("  %05x port %02x oracle %02x" % (i, p[i], o[i]))
    print("region saveram    %d bytes: %s (%d masked bytes differ)" % (
        len(o), "equal" if not diff else "%d bytes differ" % len(diff), masked))
    return 1 if diff else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
