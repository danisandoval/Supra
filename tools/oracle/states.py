"""Oracle savestate checkpoints: a BizHawk run starts from the latest valid state at or before the frame it needs
instead of from power-on (tools/oracle/run_trace.ps1 -FromState / -SaveState, trace.lua SPE_TRACE_LOAD_STATE /
SPE_TRACE_SAVE_STATE).

A state is valid only while its key is unchanged (state_key): the frame, the input script's presses before that
frame (later presses do not change it), ORACLE_FORMAT (trace.lua; bumped when what a run records changes, not on
every edit of the scripts: tools/oracle/oracle_cache.py), the pinned save RAM, the disc image's name and the BizHawk
folder. A state whose key no longer matches is never used; `make` (or compare.py, through ensure) makes it again.
`rekey` moves states made before 2026-12-18 (key "state v1", the scripts' bytes) to the new key when they were made
with the scripts given (--scripts DIR, a copy of the three as they were).

Files under local/oracle/states/ (derived from the game; never committed):
  <name>.State        the BizHawk savestate
  <name>.json         {"frame", "key2", "input", "scene"} ("key": the key before 2026-12-18, kept for older checkouts)
  <name>.scenes.tsv   the scenes.tsv lines up to the frame (logged with the state's "scene" words), and
  <name>.hashes.tsv   hashes.tsv's: a run from the state starts its logs with these, so occurrence counts and hash
                      lists read as from power-on. A run with other scene words still uses the state for its RAM
                      (dumps, watches) but not its scene log (best(..., scene=...)).
The checkpoints to keep are listed in tools/oracle/checkpoints.tsv (name, input script, frame, scene words).

Usage: py -I tools/oracle/states.py list | make [NAME...] | pick --input FILE --before FRAME [--scene WORDS]
       | rekey --scripts DIR
The proof that a run from a state equals one from power-on: docs/decisions (D0003).
"""
import argparse
import hashlib
import json
import os
import subprocess
import sys

ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or
                       os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
STATES = os.path.join(ROOT, "local", "oracle", "states")
CHECKPOINTS = os.path.join(HERE, "checkpoints.tsv")
sys.path.insert(0, HERE)
import oracle_cache  # noqa: E402


def _abs(p):
    return p if os.path.isabs(p) else os.path.join(ROOT, p)


def presses(input_file):
    """trace.lua's load_input in Python: {frame: sorted buttons} (the presses applied before that frame advances)."""
    by_frame = {}
    if not input_file:
        return by_frame
    import re
    with open(_abs(input_file), encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0]
            m = re.match(r"^\s*(\d+)-(\d+)/(\d+)x(\d+)\s+(\S+)", line)
            if m:
                a, b, period, hold, buttons = int(m[1]), int(m[2]), int(m[3]), int(m[4]), m[5]
            else:
                m = re.match(r"^\s*(\d+)-(\d+)\s+(\S+)", line) or re.match(r"^\s*(\d+)()\s+(\S+)", line)
                if not m:
                    continue
                a = int(m[1])
                b = int(m[2]) if m[2] else a
                buttons, period, hold = m[3], 1, 1
            names = [n.replace("_", " ") for n in buttons.split(",") if n]
            for fr in range(a, b + 1):
                if (fr - a) % period < hold:
                    by_frame.setdefault(fr, set()).update(names)
    return {k: sorted(v) for k, v in by_frame.items()}


def state_key(input_file, frame, scripts_dir=None):
    """scripts_dir: the key before 2026-12-18 ("state v1": the three scripts' bytes, read from that folder)."""
    h = hashlib.sha1()
    h.update(b"state v1\n%d\n" % frame if scripts_dir else b"state v2\n%d\n" % frame)
    for fr, names in sorted(presses(input_file).items()):
        if fr < frame:  # trace.lua sets frame fr's input, then advances to fr + 1; the state is taken at `frame`
            h.update(("%d %s\n" % (fr, ",".join(names))).encode())
    if scripts_dir:
        files = [os.path.join(scripts_dir, n) for n in ("run_trace.ps1", "trace.lua", "bizhawk_sync.ps1")]
    else:
        h.update(b"format %d\n" % oracle_cache.oracle_format())
        files = []
    for p in files + [os.path.join(ROOT, "local", "oracle", "saveram", "baseline.bin")]:
        h.update(open(p, "rb").read() if os.path.isfile(p) else b"-")
    local = os.path.join(ROOT, "local")
    h.update(" ".join(sorted(n for n in os.listdir(local) if n.lower().endswith(".chd"))).encode())
    h.update(" ".join(sorted(n for n in os.listdir(os.path.join(local, "tools")) if n.startswith("BizHawk")))
             .encode())
    return h.hexdigest()


def read_checkpoints():
    out = []
    if os.path.isfile(CHECKPOINTS):
        with open(CHECKPOINTS, encoding="utf-8") as f:
            for line in f:
                p = line.split("#", 1)[0].split()
                if len(p) >= 3:
                    out.append({"name": p[0], "input": p[1], "frame": int(p[2]), "scene": p[3] if len(p) > 3 else ""})
    return out


def _same_input(a, b):
    return os.path.normcase(os.path.abspath(_abs(a or ""))) == os.path.normcase(os.path.abspath(_abs(b or "")))


def valid(name):
    """The state's metadata if its files exist and its key still matches, else None."""
    meta = os.path.join(STATES, name + ".json")
    if not (os.path.isfile(meta) and os.path.isfile(os.path.join(STATES, name + ".State"))):
        return None
    m = json.load(open(meta, encoding="utf-8"))
    return m if _key(m) == state_key(m.get("input"), m["frame"]) else None


def _key(m):
    # "key2" since 2026-12-18; "key" stays as the older checkouts sharing local/ read it (their "state v1" key).
    return m.get("key2", m.get("key"))


def best(input_file, before, scene=None):
    """The latest valid state for this input script with frame < `before` (a run from it dumps or logs from frame
    + 1 on), or None. With `scene`, only a state whose scene log used the same words. A state made with another
    script serves when this one's presses before its frame are the same (the key, computed with this script)."""
    found = None
    if not os.path.isdir(STATES):
        return None
    for n in os.listdir(STATES):
        if not n.endswith(".json"):
            continue
        m = valid(n[:-5])
        if not m or m["frame"] >= before:
            continue
        if not _same_input(m.get("input"), input_file) and state_key(input_file, m["frame"]) != _key(m):
            continue
        if scene is not None and m.get("scene", "") != (scene or ""):
            continue
        if found is None or m["frame"] > found[1]["frame"]:
            found = (n[:-5], m)
    return found


def make(cp):
    """Make one checkpoint's state, from the latest valid earlier state of the same input and scene words."""
    os.makedirs(STATES, exist_ok=True)
    name, frame = cp["name"], cp["frame"]
    cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", os.path.join(HERE, "run_trace.ps1"),
           "-Name", "states_make_" + name, "-Frames", str(frame), "-InputFile", cp["input"],
           "-SaveState", "%d:%s" % (frame, "local/oracle/states/" + name)]
    if cp["scene"]:
        cmd += ["-Scene", cp["scene"]]
    earlier = best(cp["input"], frame, scene=cp["scene"])
    if earlier:
        cmd += ["-FromState", "local/oracle/states/" + earlier[0]]
    print("state:", " ".join(cmd[5:]), flush=True)
    oracle_cache.launched("state %s %s %d" % (name, cp["input"], frame))
    if subprocess.run(cmd, cwd=ROOT).returncode or not os.path.isfile(os.path.join(STATES, name + ".State")):
        sys.exit("making state %s failed" % name)
    with open(os.path.join(STATES, name + ".json"), "w", encoding="utf-8") as f:
        k = state_key(cp["input"], frame)
        json.dump({"frame": frame, "key": k, "key2": k, "input": cp["input"], "scene": cp["scene"]},
                  f, indent=1)
    return name


def ensure(input_file, before):
    """Make every listed checkpoint of this input script below `before` that is missing or stale (oldest first, so
    each starts from the one before it)."""
    for cp in sorted(read_checkpoints(), key=lambda c: c["frame"]):
        if _same_input(cp["input"], input_file) and cp["frame"] < before and not valid(cp["name"]):
            make(cp)


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["list", "make", "pick", "rekey"])
    ap.add_argument("--scripts")
    ap.add_argument("names", nargs="*")
    ap.add_argument("--input")
    ap.add_argument("--before", type=int)
    ap.add_argument("--scene")
    a = ap.parse_args(argv)
    if a.cmd == "list":
        for cp in read_checkpoints():
            print("%-12s %6d %-6s %s" % (cp["name"], cp["frame"], "valid" if valid(cp["name"]) else "stale",
                                         cp["input"]))
    elif a.cmd == "rekey":
        for n in sorted(os.listdir(STATES)):
            if n.endswith(".json"):
                path = os.path.join(STATES, n)
                m = json.load(open(path, encoding="utf-8"))
                if _key(m) == state_key(m.get("input"), m["frame"], a.scripts):
                    m["key2"] = state_key(m.get("input"), m["frame"])
                    with open(path, "w", encoding="utf-8") as f:
                        json.dump(m, f, indent=1)
                    print("rekeyed", n[:-5])
                elif not valid(n[:-5]):
                    print("stale  ", n[:-5])
    elif a.cmd == "make":
        for cp in sorted(read_checkpoints(), key=lambda c: c["frame"]):
            if not a.names or cp["name"] in a.names:
                make(cp)
    else:
        b = best(a.input, a.before, scene=a.scene)
        print("local/oracle/states/" + b[0] if b else "")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
