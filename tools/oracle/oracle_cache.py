"""The oracle's recordings, kept and reused across gate runs (D0003, amendment 2026-12-18).

A BizHawk pass is stored once under local/oracle/cache/<key>/, named by what it recorded (content-addressed), and
any comparison that needs the same recording reads it there. A pass's output depends only on its stream and its
request (the oracle is deterministic: pinned save RAM, cartridge slot, clock and input):
  stream   ORACLE_FORMAT (trace.lua), the BizHawk folder's name, the pinned save RAM's bytes, the disc image's name,
           the input script's path and presses (as trace.lua reads them: not its comments or line endings), the
           scene words, the watch words and the pokes
  request  the kind (events: the scene and watch logs; dump: memories at frames; saveram: the save BizHawk writes
           back), the frames, the dump frames and the checkpoint the pass starts from (tools/oracle/states.py)
The key does not hash the scripts' bytes, so a comment or a new option in run_trace.ps1 / trace.lua /
bizhawk_sync.ps1 invalidates nothing; ORACLE_FORMAT is bumped when what a pass records changes, and the format check
(`check`, run first by gates.ps1) stops a run when the scripts' code changed since the fingerprint in
tools/oracle/oracle_format.txt: bump ORACLE_FORMAT if the output changed, then `fingerprint`.

Reuse beyond the same request: an events pass serves any shorter request from the same stream and checkpoint (the
reader drops log lines past its own frames: compare.py), and a dump pass serves any request whose dump frame it
holds. A pass starting from another checkpoint is not used for events (a savestate carries the scene and hash logs,
not watch.tsv). tools/oracle/oracle_jobs.py records the planned passes of one stream and checkpoint as one pass
(the longest frames, every dump frame).

Files: local/oracle/cache/<key>/ (the pass's files and entry.json, written last: a folder without it is unfinished
and ignored), cache/gates/<gate>.json (the keys each gate read last, for prune), cache/launches.log (one line per
BizHawk start, from here or states.py: the count a cached run must leave unchanged).

Usage: py -I tools/oracle/oracle_cache.py check | fingerprint | list | prune [--delete] | --selftest
  prune   lists the entries no gate pointer names, with their sizes; deletes them only with --delete
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or
                       os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
CACHE = os.environ.get("SUPRA_ORACLE_CACHE") or os.path.join(ROOT, "local", "oracle", "cache")
SCRIPTS = ("run_trace.ps1", "trace.lua", "bizhawk_sync.ps1")
FORMAT_FILE = os.path.join(HERE, "oracle_format.txt")
DISC_NAME = "Sega Touring Car Championship (USA)"


def _abs(p):
    return p if os.path.isabs(p) else os.path.join(ROOT, p)


def _sha1(data):
    return hashlib.sha1(data).hexdigest()


# --- The format and its guard ---------------------------------------------------------------------------------------

def oracle_format(scripts_dir=HERE):
    m = re.search(r"^local ORACLE_FORMAT = (\d+)", open(os.path.join(scripts_dir, "trace.lua"), encoding="utf-8")
                  .read(), re.M)
    if not m:
        sys.exit("trace.lua has no `local ORACLE_FORMAT = N` line")
    return int(m[1])


def code_hash(scripts_dir=HERE):
    """The three scripts' code: comment lines, blank lines, trailing spaces and line endings left out."""
    h = hashlib.sha1()
    for n in SCRIPTS:
        mark = "--" if n.endswith(".lua") else "#"
        for line in open(os.path.join(scripts_dir, n), encoding="utf-8").read().splitlines():
            s = line.rstrip()
            if s and not s.lstrip().startswith(mark):
                h.update(s.encode() + b"\n")
    return h.hexdigest()


def check():
    """None when the fingerprint matches the scripts, else what to do."""
    rec = {}
    if os.path.isfile(FORMAT_FILE):
        for line in open(FORMAT_FILE, encoding="utf-8"):
            p = line.split("#", 1)[0].split()
            if len(p) == 2:
                rec[p[0]] = p[1]
    fmt, code = oracle_format(), code_hash()
    if rec.get("format") == str(fmt) and rec.get("code") == code:
        return None
    return ("the oracle scripts' code changed since tools/oracle/oracle_format.txt (format %s there, %d in trace.lua). "
            "If what a pass records changed (dumps, logs, the pinning, the input), bump ORACLE_FORMAT in trace.lua; "
            "then run `py -I tools/oracle/oracle_cache.py fingerprint` and commit both." % (rec.get("format"), fmt))


def fingerprint():
    with open(FORMAT_FILE, "w", encoding="utf-8", newline="\n") as f:
        f.write("# The oracle scripts' fingerprint (tools/oracle/oracle_cache.py check, run first by gates.ps1): "
                "ORACLE_FORMAT in\n# trace.lua and the hash of run_trace.ps1, trace.lua and bizhawk_sync.ps1 "
                "without comments. Rewritten by `oracle_cache.py\n# fingerprint` after a decision: bump the format "
                "when what a pass records changed.\n")
        f.write("format %d\ncode %s\n" % (oracle_format(), code_hash()))


# --- Keys -----------------------------------------------------------------------------------------------------------

def _machine():
    """What every pass shares: the BizHawk folder's name, the pinned save RAM, the disc image's name."""
    local = os.path.join(ROOT, "local")
    base = os.path.join(local, "oracle", "saveram", "baseline.bin")
    return {"bizhawk": " ".join(sorted(n for n in os.listdir(os.path.join(local, "tools")) if n.startswith("BizHawk"))),
            "baseline": _sha1(open(base, "rb").read()) if os.path.isfile(base) else "-",
            "disc": " ".join(sorted(n for n in os.listdir(local) if n.lower().endswith(".chd")))}


_MACHINE = None


def stream(input_file, scene, watch, poke):
    global _MACHINE
    if _MACHINE is None:
        _MACHINE = _machine()
    import states  # noqa: E402  (it imports this module)
    p = _abs(input_file) if input_file else None
    s = dict(_MACHINE)
    # The input script as trace.lua reads it (its presses by frame): its comments and line endings (a worktree checks
    # the scripts out with LF where this checkout has CRLF) change nothing recorded.
    presses = json.dumps(sorted(states.presses(input_file).items())) if p and os.path.isfile(p) else "-"
    s.update({"format": oracle_format(), "input": (input_file or "").replace("\\", "/"),
              "input_presses": _sha1(presses.encode()),
              "scene": scene or "", "watch": watch or "", "poke": poke or ""})
    return s


def _key(obj):
    return _sha1(json.dumps(obj, sort_keys=True).encode())


def request(kind, frames, input_file, dumps, scene, watch, poke, start):
    """One pass the caller needs. dumps: a list of frames; start: the checkpoint name or None (power-on)."""
    s = stream(input_file, scene, watch, poke)
    r = {"kind": kind, "stream": s, "stream_key": _key(s), "frames": int(frames),
         "dumps": sorted(int(d) for d in dumps), "start": start}
    r["key"] = _key({k: r[k] for k in ("kind", "stream_key", "frames", "dumps", "start")})
    return r


# --- The index ------------------------------------------------------------------------------------------------------

_INDEX = None


def entries():
    global _INDEX
    if _INDEX is None:
        _INDEX = []
        if os.path.isdir(CACHE):
            for n in os.listdir(CACHE):
                meta = os.path.join(CACHE, n, "entry.json")
                if os.path.isfile(meta):
                    e = json.load(open(meta, encoding="utf-8"))
                    e["dir"] = os.path.join(CACHE, n)
                    _INDEX.append(e)
    return _INDEX


def serves(e, r):
    if e["kind"] != r["kind"] or e["stream_key"] != r["stream_key"]:
        return False
    if e.get("exact"):  # migrated from the per-gate folders: its checkpoint is unknown
        return e["frames"] == r["frames"] and e["dumps"] == r["dumps"]
    if r["kind"] == "events":
        return e["start"] == r["start"] and e["frames"] >= r["frames"]
    if r["kind"] == "dump":  # memories at a frame do not depend on where the pass started (D0003)
        return set(r["dumps"]) <= set(e["dumps"])
    return e["frames"] == r["frames"] and e["start"] == r["start"]  # saveram: the save written back at the end


def find(r):
    """The folder of a finished pass that serves request r, or None."""
    for e in entries():
        if serves(e, r):
            return e["dir"]
    return None


def _add(dir_, r, exact=False):
    e = {k: r[k] for k in ("kind", "stream", "stream_key", "frames", "dumps", "start", "key")}
    e["exact"] = exact
    e["made"] = time.strftime("%Y-%m-%d %H:%M:%S")
    with open(os.path.join(dir_, "entry.json"), "w", encoding="utf-8") as f:
        json.dump(e, f, indent=1)
    e["dir"] = dir_
    entries().append(e)


def point(gate, **keys):
    """cache/gates/<gate>.json: the entries the gate read (prune keeps them)."""
    d = os.path.join(CACHE, "gates")
    os.makedirs(d, exist_ok=True)
    path = os.path.join(d, gate + ".json")
    old = json.load(open(path, encoding="utf-8")) if os.path.isfile(path) else {}
    old.update({k: os.path.basename(v) for k, v in keys.items() if v})
    with open(path, "w", encoding="utf-8") as f:
        json.dump(old, f, indent=1, sort_keys=True)


# --- Recording ------------------------------------------------------------------------------------------------------

def launched(what):
    os.makedirs(CACHE, exist_ok=True)
    with open(os.path.join(CACHE, "launches.log"), "a", encoding="utf-8") as f:
        f.write("%s\t%s\n" % (time.strftime("%Y-%m-%d %H:%M:%S"), what))


def launches():
    p = os.path.join(CACHE, "launches.log")
    return sum(1 for _ in open(p, encoding="utf-8")) if os.path.isfile(p) else 0


def record(r, job=0, quiet=False):
    """Runs BizHawk for request r (run_trace.ps1, job folder `job`), stores the pass under cache/<key>/ and returns
    the folder. The pass is written to cache/tmp_<key>_<pid> and renamed when it finished ("ok")."""
    s = r["stream"]
    # run_trace.ps1 writes to local/oracle/<Name>: the cache folder (SUPRA_ORACLE_CACHE too) lies under it.
    tmp = os.path.join(CACHE, "tmp_%s_%d" % (r["key"][:16], os.getpid()))
    name = os.path.relpath(tmp, os.path.join(ROOT, "local", "oracle")).replace("\\", "/")
    if name.startswith(".."):
        sys.exit("the oracle cache %s is not under local/oracle" % CACHE)
    shutil.rmtree(tmp, ignore_errors=True)
    cmd = ["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", os.path.join(HERE, "run_trace.ps1"),
           "-Name", name, "-Frames", str(r["frames"]), "-Job", str(job)]
    if s["input"]:
        cmd += ["-InputFile", s["input"]]
    if r["dumps"]:
        cmd += ["-Dumps", ",".join(str(d) for d in r["dumps"])]
    for flag, field in (("-Scene", "scene"), ("-Watch", "watch"), ("-Poke", "poke")):
        if s[field]:
            cmd += [flag, s[field]]
    if r["start"]:
        cmd += ["-FromState", "local/oracle/states/" + r["start"]]
    if not quiet:
        print("oracle: BizHawk run (%s, %d frames%s)" % (r["kind"], r["frames"],
                                                        ", dumps " + ",".join(map(str, r["dumps"])) if r["dumps"]
                                                        else ""), flush=True)
    launched("%s %s %d %s" % (r["kind"], s["input"], r["frames"], ",".join(map(str, r["dumps"]))))
    p = subprocess.run(cmd, cwd=ROOT, capture_output=quiet, text=True)
    result = os.path.join(tmp, "result.txt")
    if p.returncode or not os.path.isfile(result) or not open(result, encoding="utf-8").read().startswith("ok"):
        return None
    if r["kind"] == "saveram":  # the save BizHawk wrote back into its folder when the run ended
        folder = os.path.join(ROOT, "local", "tools", "BizHawk-2.11.1") if job == 0 else \
            os.path.join(ROOT, "local", "tools", "bizhawk_jobs", str(job))
        shutil.copyfile(os.path.join(folder, "Saturn", "SaveRAM", DISC_NAME + ".SaveRAM"),
                        os.path.join(tmp, "saveram_end.bin"))
    final = os.path.join(CACHE, r["key"])
    if os.path.isdir(final):  # recorded meanwhile by another run: the same content
        shutil.rmtree(tmp, ignore_errors=True)
    else:
        _rename(tmp, final)
    _add(final, r)
    return final


def _rename(a, b):
    """os.replace of a folder, retried: right after its files are written Windows (an indexer or the antivirus) can
    hold it open for a moment."""
    for i in range(50):
        try:
            os.replace(a, b)
            return
        except PermissionError:
            if i == 49:
                raise
            time.sleep(0.2)


def migrate(src, r):
    """Adds a copy of the finished per-gate pass `src` as the entry for request r (served for exactly r). A copy, not
    a hard link: the per-gate folders stay for the checkouts that still read them, and their runs rewrite files in
    place."""
    if find(r):
        return find(r)
    final = os.path.join(CACHE, r["key"])
    tmp = final + ".tmp"
    shutil.rmtree(tmp, ignore_errors=True)
    shutil.copytree(src, tmp)
    _rename(tmp, final)
    _add(final, r, exact=True)
    return final


# --- The keys before 2026-12-18, for the migration -----------------------------------------------------------------

def legacy_oracle_keys(frames, input_file, dumps, scene, scripts_dir):
    """compare.py's oracle_key as it was (the scripts' and the input's bytes hashed), with the scripts read from
    scripts_dir: one key per line ending of the input script (the same presses, recorded by a checkout that has the
    script with the other line ending)."""
    raw = open(_abs(input_file), "rb").read() if input_file and os.path.isfile(_abs(input_file)) else None
    variants = {raw}
    if raw is not None:
        lf = raw.replace(b"\r\n", b"\n")
        variants |= {lf, lf.replace(b"\n", b"\r\n")}
    keys = set()
    for data in variants:
        h = hashlib.sha1()
        h.update(("%s|%s|%s|%s\n" % (frames, input_file or "", dumps or "", scene or "")).encode())
        if input_file:
            h.update(data if data is not None else b"-")
        for p in [os.path.join(scripts_dir, n) for n in SCRIPTS] + \
                [os.path.join(ROOT, "local", "oracle", "saveram", "baseline.bin")]:
            h.update(open(p, "rb").read() if os.path.isfile(p) else b"-")
        h.update(" ".join(sorted(n for n in os.listdir(os.path.join(ROOT, "local")) if n.lower().endswith(".chd")))
                 .encode())
        keys.add(h.hexdigest())
    return keys


# --- prune / list ---------------------------------------------------------------------------------------------------

def _size(d):
    return sum(os.path.getsize(os.path.join(d, n)) for n in os.listdir(d) if os.path.isfile(os.path.join(d, n)))


def prune(delete):
    used = set()
    gd = os.path.join(CACHE, "gates")
    if os.path.isdir(gd):
        for n in os.listdir(gd):
            used.update(json.load(open(os.path.join(gd, n), encoding="utf-8")).values())
    total = 0
    for e in sorted(entries(), key=lambda e: e["made"]):
        k = os.path.basename(e["dir"])
        if k in used:
            continue
        size = _size(e["dir"])
        total += size
        print("%s  %7.1f MB  %-7s %6d  %s  %s" % (k[:16], size / 1e6, e["kind"], e["frames"], e["made"],
                                                  e["stream"]["input"]))
        if delete:
            shutil.rmtree(e["dir"])
    for n in os.listdir(CACHE) if os.path.isdir(CACHE) else []:
        if n.startswith("tmp_"):
            d = os.path.join(CACHE, n)
            total += _size(d)
            print("%s  %7.1f MB  unfinished" % (n, _size(d) / 1e6))
            if delete:
                shutil.rmtree(d)
    print("%s %.1f MB in entries no gate reads" % ("deleted" if delete else "unused:", total / 1e6))


def selftest():
    global CACHE, _INDEX
    old = CACHE
    CACHE, _INDEX = tempfile.mkdtemp(), None
    try:
        ev = request("events", 5000, "tools/oracle/inputs/to_race.inp", [], "a:4", "w:4", "", "heat")
        _add(_mk(ev), ev)
        assert find(request("events", 4000, "tools/oracle/inputs/to_race.inp", [], "a:4", "w:4", "", "heat"))
        assert not find(request("events", 6000, "tools/oracle/inputs/to_race.inp", [], "a:4", "w:4", "", "heat"))
        assert not find(request("events", 4000, "tools/oracle/inputs/to_race.inp", [], "a:4", "w:4", "", None))
        assert not find(request("events", 4000, "tools/oracle/inputs/to_race.inp", [], "a:4", "", "", "heat"))
        du = request("dump", 7002, "tools/oracle/inputs/to_race.inp", [5000, 7000], "a:4", "", "", "heat")
        _add(_mk(du), du)
        assert find(request("dump", 5002, "tools/oracle/inputs/to_race.inp", [5000], "a:4", "", "", "carsel"))
        assert not find(request("dump", 6002, "tools/oracle/inputs/to_race.inp", [6000], "a:4", "", "", "heat"))
        mi = request("dump", 302, "tools/oracle/inputs/to_title.inp", [300], "", "", "", None)
        _add(_mk(mi), mi, exact=True)
        assert find(mi) and not find(request("dump", 402, "tools/oracle/inputs/to_title.inp", [300], "", "", "",
                                             None))
        assert code_hash() and oracle_format() >= 1
        print("oracle_cache selftest: ok")
        return 0
    finally:
        shutil.rmtree(CACHE, ignore_errors=True)
        CACHE, _INDEX = old, None


def _mk(r):
    d = os.path.join(CACHE, r["key"])
    os.makedirs(d, exist_ok=True)
    return d


def main(argv):
    if argv == ["--selftest"]:
        return selftest()
    ap = argparse.ArgumentParser()
    ap.add_argument("cmd", choices=["check", "fingerprint", "list", "prune"])
    ap.add_argument("--delete", action="store_true")
    a = ap.parse_args(argv)
    if a.cmd == "check":
        msg = check()
        print(msg or "oracle format %d: the scripts match their fingerprint" % oracle_format())
        return 1 if msg else 0
    if a.cmd == "fingerprint":
        fingerprint()
        print("tools/oracle/oracle_format.txt: format %d" % oracle_format())
        return 0
    if a.cmd == "list":
        for e in sorted(entries(), key=lambda e: e["made"]):
            print("%s %-7s %6d %-12s %s %s" % (os.path.basename(e["dir"])[:16], e["kind"], e["frames"],
                                               ",".join(map(str, e["dumps"]))[:12], e["start"], e["stream"]["input"]))
        print("%d entries, %d BizHawk starts logged" % (len(entries()), launches()))
        return 0
    prune(a.delete)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
