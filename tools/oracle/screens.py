"""Screen register: runs the port for each screen in a table, pairs its frames with oracle dumps by game event and the
presentation phase (D0002), and reports per screen how far the port is from the oracle.

From Stratos's tools/oracle/screens.py (Sega Rally, 2026-12), the register its 1.0 "every screen matches the oracle"
was judged by. Made port-neutral where it was Sega Rally's: the work RAM regions reported come from
tools/oracle/ram_regions.tsv (name, start, end; default: all of work RAM-H), the picture size from the port's own
frames, the exe from src/host/port_identity.h. Still the port's to provide (Stratos's app has them; a new port's app
adds them when it starts comparing screens): `run` with --out/--dump-at writing frame_F.ppm, wramh_F.bin, vdp1_F.bin,
vdp2disp_F.bin, cramdisp_F.bin and vdp2regsdisp_F.bin and the event logs (scenes.tsv, handlers.tsv, counters.tsv:
any it has); `vdp1 <list> <out>` (draw a VDP1 list alone) and `compose <regs> <vram> <cram> <out> --vdp1 <ram>`.
The pairing rules below (phases, '+m') are what Sega Rally needed; a new game checks them against its own oracle.

    py -I tools/oracle/screens.py [--table local/oracle/screens.tsv] [--exe local/build/msvc-release/src/app/<exe>]
        [--only name,name] [--runs id,id] [--tsv out.tsv] [--keep-going] [--rerun] [--port-dir local/oracle/screens]

The table (local: it names oracle runs) has two kinds of tab-separated lines; '#' starts a comment:
    run     <id>  <stratos run arguments, without --out/--dump-at>
    screen  <name>  <run id>  <oracle run>  <event>  <oracle frames>  [class]  [note]
<oracle frames> is a comma list of O (an oracle -Dumps frame: state, VRAM and picture) or p<P> (a picture only:
dump_P.png or shot_P.png from -ShotEvery). <event> pairs the runs: `auto` (the last race counter key or menu handler
both runs logged at or before the oracle frame), `s:<scene/mode>[#n]`, `h:<handler>[#n]`, `c:<counters key>` or
`k:<offset>`; k = oracle frame - port field at that event.

Pairing (D0002 "Presentation phase", trace.lua): the oracle's state dumped at O (work RAM, VDP2 VRAM and colour RAM,
VDP1 RAM) is the port's at field F = O - k, its VDP2 VRAM the port's latch vdp2disp_F; the oracle picture
dump_<O+1>.png is the port's frame_F.ppm (picture P pairs with frame_<P - k - 1>). Older runs without dump_<O+1>
compare dump_O with frame_<O - k - 1>. Some menu screens pair one field later instead (D0002 "Presentation phase",
menus: Options after the sound test, c1_opt 5950: oracle colour RAM = port cram_F = cramdisp_<F+1>, picture O + 1 =
frame_<F+1>): '+m' after the event (`auto+m`, `k:1938+m`) compares the latch and picture of F + 1. Those cases were
pairing (D0002, worker T): the oracle logs an event when its next frame boundary (between the vblank-in handler and
the vblank-out) sees it, and a menu work that writes it late (after that boundary, CPU time) puts it a frame late;
the vblank-in DMA is the clock (oracle colour RAM = the port's latch cramdisp_F). Prefer an event written early in
the work (the main menu's h:06022d8a, set by its loop's entry) or a load-free k; keep '+m' for what no event fixes.

Each run's port output goes to local/oracle/screens/<id>/ (two passes: the events first, then the dumps; reused
while the exe and the arguments are the same). Reported per pair: dots differing (share of the 352 x 224 picture),
latch (VDP2 VRAM / colour RAM bytes differing, port latch vs oracle dump), VDP1 RAM words differing (and command
records differing in the list; not calibrated: the list is rewritten mid game frame, so it differs at most phases and
says nothing alone), `draw` (the oracle's list drawn by the port against the oracle's buffers: the renderer alone),
`compose` (when the latch is equal and the picture is not: the port's display registers over the oracle's VRAM, see
compose_split), and bytes differing in the key work RAM regions (menu/game/cars) outside tools/oracle/ram_masks.tsv
(races: equal only at the dump phase where the oracle's 2-field game frame is complete). Each pair also shows the
event that paired it and its age (frames from that event to O): an old event across a load makes k unreliable.
`--near N` tries the port pictures N fields either side of each differing one (oracle-blank pictures are marked).
Exit code 0 when every pair was compared (differences are reported, not failures).
"""
import argparse
import hashlib
import os
import subprocess
import sys

import numpy as np
from PIL import Image

ROOT = os.path.abspath(os.environ.get("SPE_ROOT") or
                       os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))))


def rel(*p):
    return os.path.join(ROOT, *p)


def read_regions():
    """Key work RAM-H regions, (name, start, end), from tools/oracle/ram_regions.tsv: the port names its own (Stratos's
    were menu 060A8800-060A8E00, game 060AA000-060AB000, cars 060B0000-060B4000)."""
    path = rel("tools", "oracle", "ram_regions.tsv")
    out = []
    if os.path.isfile(path):
        with open(path, encoding="utf-8") as f:
            for line in f:
                p = line.split("#", 1)[0].split()
                if len(p) == 3:
                    out.append((p[0], int(p[1], 16), int(p[2], 16)))
    return out or [("wramh", 0x06000000, 0x06100000)]


REGIONS = read_regions()


def default_exe():
    import re
    name = "spe.exe"
    ident = rel("src", "host", "port_identity.h")
    if os.path.isfile(ident):
        m = re.search(r'kExeName\s*=\s*"([^"]+)"', open(ident, encoding="utf-8").read())
        name = m.group(1) if m else name
    return rel("local", "build", "msvc-release", "src", "app", name)


def read_table(path):
    runs, screens = {}, []
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            p = line.split("\t")
            if p[0] == "run" and len(p) >= 3:
                runs[p[1]] = p[2].split()
            elif p[0] == "screen" and len(p) >= 6:
                frames = []
                for item in p[5].split(","):
                    item = item.strip()
                    if item:
                        frames.append(("p", int(item[1:])) if item.startswith("p") else ("o", int(item)))
                screens.append({"name": p[1], "run": p[2], "oracle": p[3], "event": p[4], "frames": frames,
                                "cls": p[6] if len(p) > 6 else "", "note": p[7] if len(p) > 7 else "", "line": n})
            else:
                raise SystemExit("%s:%d: cannot read %r" % (path, n, line))
    return runs, screens


def read_log(path):
    rows = []
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            next(f, None)
            for line in f:
                p = line.rstrip("\n").split("\t")
                if len(p) >= 2:
                    rows.append((int(p[0]), p[-1]))
    return rows


def numbered(rows, prefix):
    """(frame, '<prefix><value>#<n>') with n the n-th time that value was entered."""
    seen, out = {}, []
    for frame, v in rows:
        seen[v] = seen.get(v, 0) + 1
        out.append((frame, "%s%s#%d" % (prefix, v, seen[v])))
    return out


def events(d):
    """Every event a run logged: counters keys (scene state, entry count, race counter), scene entries, handlers."""
    ev = [(f, "c:" + k) for f, k in read_log(os.path.join(d, "counters.tsv"))]
    ev += numbered(read_log(os.path.join(d, "scenes.tsv")), "s:")
    ev += numbered(read_log(os.path.join(d, "handlers.tsv")), "h:")
    return sorted(ev)


class Pairing:
    def __init__(self, port_dir, oracle_dir):
        self.port = {}
        for f, k in events(port_dir):
            self.port.setdefault(k, f)
        self.oracle = events(oracle_dir)
        self.oracle_first = {}
        for f, k in self.oracle:
            self.oracle_first.setdefault(k, f)

    def offset(self, event, frame):
        """(k, event used, oracle frame of that event) for the oracle frame `frame`."""
        if event.startswith("k:"):
            return int(event[2:]), event, None
        if event == "auto":
            for f, k in reversed(self.oracle):
                if f <= frame and k in self.port and self.oracle_first.get(k) == f:
                    return f - self.port[k], k, f
            return None, "no common event", None
        key = event if "#" in event or event.startswith("c:") else event + "#1"
        if key.startswith("c:"):
            hits = [k for k in self.port if k.startswith(key) and k in self.oracle_first]
            key = min(hits, key=lambda k: self.port[k]) if hits else key
        if key in self.port and key in self.oracle_first:
            return self.oracle_first[key] - self.port[key], key, self.oracle_first[key]
        return None, key + " missing", None


def file_sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


PORT_DIR = rel("local", "oracle", "screens")  # --port-dir


def port_run(exe, rid, args, dumps, rerun, log):
    d = os.path.join(PORT_DIR, rid)
    os.makedirs(d, exist_ok=True)
    stamp = "%s %s" % (file_sha1(exe), " ".join(args))
    stamp_path = os.path.join(d, "stamp.txt")
    same = not rerun and os.path.exists(stamp_path) and open(stamp_path, encoding="utf-8").read() == stamp
    have = same and all(os.path.exists(os.path.join(d, "frame_%d.ppm" % f)) for f in dumps)
    if have:
        return d
    if not same:
        for name in os.listdir(d):
            os.remove(os.path.join(d, name))
    cmd = [exe, "run", *args, "--out", d]
    if dumps:
        cmd += ["--dump-at", ",".join(str(f) for f in sorted(dumps))]
    log("  port %s: %s" % (rid, " ".join(cmd[1:])))
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode != 0:
        log("  port %s: exit %d %s" % (rid, r.returncode, (r.stderr or r.stdout).strip()[-300:]))
    with open(stamp_path, "w", encoding="utf-8") as f:
        f.write(stamp)
    return d


def load(path, dtype=np.uint8):
    return np.fromfile(path, dtype=dtype) if os.path.exists(path) else None


def oracle_picture(oracle_png, w, h):
    shot = Image.open(oracle_png).convert("RGB")
    if shot.size[0] != w:
        return None
    top = (shot.size[1] - h) // 2
    return np.asarray(shot.crop((0, top, w, top + h)))


def picture_diff(port_ppm, oracle_png):
    if not (os.path.exists(port_ppm) and os.path.exists(oracle_png)):
        return None
    port = np.asarray(Image.open(port_ppm).convert("RGB"))
    oracle = oracle_picture(oracle_png, port.shape[1], port.shape[0])
    if oracle is None:
        return None
    return 100.0 * float((port != oracle).any(axis=2).mean())


def blank(oracle_png):
    """True when the oracle picture is one colour (a load or a cut to black: nothing to pair)."""
    if not os.path.exists(oracle_png):
        return False
    a = np.asarray(Image.open(oracle_png).convert("RGB"))
    return bool((a == a[a.shape[0] // 2, a.shape[1] // 2]).all())


def masks():
    out = []
    with open(rel("tools", "oracle", "ram_masks.tsv"), encoding="utf-8") as f:
        for line in f:
            line = line.split("#", 1)[0].strip()
            if line:
                p = line.split("\t")
                out.append((int(p[0], 16), int(p[1], 16)))
    return out


MASKS = masks()


def ram_diff(port, oracle):
    if port is None or oracle is None:
        return None
    diff = port != oracle
    for a, b in MASKS:
        if 0x06000000 <= a < 0x06100000:
            diff[a - 0x06000000:b - 0x06000000] = False
    return [int(diff[a - 0x06000000:b - 0x06000000].sum()) for _, a, b in REGIONS]


def vdp1_diff(port, oracle):
    """(words differing in VDP1 RAM, command records differing in the list from 0 until the end bit)."""
    if port is None or oracle is None:
        return None
    pw, ow = port.view(">u2"), oracle.view(">u2")
    words = int((pw != ow).sum())
    cmds = differing = 0
    addr, stack, seen = 0, [], set()
    while addr + 16 <= len(ow) and addr not in seen:
        seen.add(addr)
        rec_o, rec_p = ow[addr:addr + 16], pw[addr:addr + 16]
        cmds += 1
        differing += int((rec_o != rec_p).any())
        ctrl = int(rec_o[0])
        if ctrl & 0x8000:
            break
        jump = (ctrl >> 12) & 3
        link = int(rec_o[1]) * 4  # CMDLINK in 8-byte units -> words
        if jump == 1:
            addr = link
        elif jump == 2:
            stack.append(addr + 16)
            addr = link
        elif jump == 3 and stack:
            addr = stack.pop()
        else:
            addr += 16
    return words, cmds, differing


def vdp1_draw(exe, odir, o, tmp, w=352, h=224):
    """Share of words equal between the port drawing the oracle's list (`<exe> vdp1`) and the oracle buffer that
    matches best (frames O..O+2, as vdp1batch.py): the renderer alone. w x h: the game's picture (the port's frame)."""
    src = os.path.join(odir, "vdp1_%d.bin" % o)
    later = any(os.path.exists(os.path.join(odir, "vdp1fb_%d.bin" % (o + d))) for d in (1, 2))
    if not os.path.exists(src) or not os.path.exists(os.path.join(odir, "vdp1fb_%d.bin" % o)) or not later:
        return None  # the list at O is often drawn only by O + 1 or O + 2: without their buffers it says nothing
    out = os.path.join(tmp, "vdp1_%d.bin" % o)
    if subprocess.run([exe, "vdp1", src, out], capture_output=True).returncode != 0:
        return None
    port = np.fromfile(out, dtype=">u2")[:512 * 256].reshape(256, 512)[:h, :w]
    best = 0
    for d in range(3):
        fb = os.path.join(odir, "vdp1fb_%d.bin" % (o + d))
        if os.path.exists(fb):
            bufs = np.fromfile(fb, dtype=">u2")[:2 * 512 * 256].reshape(-1, 256, 512)
            best = max([best] + [int((port == b[:h, :w]).sum()) for b in bufs])
    return 100.0 * best / (w * h)


def compose_split(exe, pdir, f, odir, o, pic):
    """With the latch equal and the picture not: the port's display registers (vdp2regsdisp_F) over the oracle's VDP2
    VRAM, colour RAM and VDP1 RAM of O, against the oracle picture. 0% puts the difference in the port's registers or
    VDP1 list (game side); a difference left is the renderer's (or a VDP1 list drawn at another time)."""
    regs = os.path.join(pdir, "vdp2regsdisp_%d.bin" % f)
    if not os.path.exists(regs):
        return None
    out = os.path.join(pdir, "compose_%d_%d.ppm" % (f, o))
    r = subprocess.run([exe, "compose", regs, os.path.join(odir, "vdp2_%d.bin" % o), os.path.join(odir, "cram_%d.bin" % o),
                        out, "--vdp1", os.path.join(odir, "vdp1_%d.bin" % o)], capture_output=True)
    return picture_diff(out, pic) if r.returncode == 0 else None


def split_event(event):
    """'<event>+m': a menu pairing (see the docstring): the picture and latch one field after the RAM pairing."""
    return (event[:-2], 1) if event.endswith("+m") else (event, 0)


def pair_fields(kind, frame, k, menu, odir):
    """(o, RAM field, latch field, picture field, oracle picture, phase note) for one table frame."""
    if kind == "o":
        o, f = frame, frame - k
        pic = os.path.join(odir, "dump_%d.png" % (o + 1))
        if os.path.exists(pic):
            return o, f, f + menu, f + menu, pic, ""
        return o, f, f + menu, f - 1 + menu, os.path.join(odir, "dump_%d.png" % o), "P=O"
    pic = os.path.join(odir, "dump_%d.png" % frame)
    if not os.path.exists(pic):
        pic = os.path.join(odir, "shot_%05d.png" % frame)
    return frame - 1, None, None, frame - k - 1 + menu, pic, ""


def compare(exe, sc, pdir, odir, pairing):
    rows = []
    event, menu = split_event(sc["event"])
    for kind, frame in sc["frames"]:
        o = frame if kind == "o" else frame - 1
        k, used, at = pairing.offset(event, o)
        if k is None:
            rows.append({"O": frame, "kind": kind, "err": used})
            continue
        row = {"O": frame, "kind": kind, "k": k, "event": used, "age": None if at is None else o - at}
        o, f, f_latch, f_pic, pic, phase = pair_fields(kind, frame, k, menu, odir)
        row["F"], row["pic"], row["Fp"] = (f if f is not None else f_pic), pic, f_pic
        if phase:
            row["phase"] = phase
        row["dots"] = picture_diff(os.path.join(pdir, "frame_%d.ppm" % f_pic), pic)
        if kind == "o":
            row["vram"] = None
            pv, ov = load(os.path.join(pdir, "vdp2disp_%d.bin" % f_latch)), load(os.path.join(odir, "vdp2_%d.bin" % o))
            pc, oc = load(os.path.join(pdir, "cramdisp_%d.bin" % f_latch)), load(os.path.join(odir, "cram_%d.bin" % o))
            if pv is not None and ov is not None:
                row["vram"] = int((pv != ov[:len(pv)]).sum())
                row["cram"] = int((pc != oc[:len(pc)]).sum()) if pc is not None and oc is not None else None
            row["vdp1"] = vdp1_diff(load(os.path.join(pdir, "vdp1_%d.bin" % f)), load(os.path.join(odir, "vdp1_%d.bin" % o)))
            ppm = os.path.join(pdir, "frame_%d.ppm" % f_pic)
            size = Image.open(ppm).size if os.path.exists(ppm) else (352, 224)
            row["draw"] = vdp1_draw(exe, odir, o, pdir, min(size[0], 512), min(size[1], 256))
            if row["dots"] and row["vram"] == 0 and os.path.exists(pic):
                row["compose"] = compose_split(exe, pdir, f_latch, odir, o, pic)
            row["ram"] = ram_diff(load(os.path.join(pdir, "wramh_%d.bin" % f)), load(os.path.join(odir, "wramh_%d.bin" % o)))
        row["blank"] = blank(row["pic"])
        rows.append(row)
    return rows


def needed_fields(sc, pairing, odir):
    out = set()
    event, menu = split_event(sc["event"])
    for kind, frame in sc["frames"]:
        k, _, _ = pairing.offset(event, frame if kind == "o" else frame - 1)
        if k is not None:
            _, f, f_latch, f_pic, _, _ = pair_fields(kind, frame, k, menu, odir)
            out |= {x for x in (f, f_latch, f_pic) if x is not None}
    return {f for f in out if f > 0}


def fmt(row):
    if "err" in row:
        return "%s%d: %s" % ("p" if row["kind"] == "p" else "", row["O"], row["err"])
    s = "%s%d F%d k%d" % ("p" if row["kind"] == "p" else "", row["O"], row["F"], row["k"])
    if row.get("age") is not None:
        s += " (%s +%d)" % (row["event"][:24], row["age"])
    s += " dots %s" % ("-" if row.get("dots") is None else "%.2f%%" % row["dots"])
    if row["kind"] == "o":
        if row.get("vram") is not None:
            s += " latch %d/%s" % (row["vram"], "-" if row.get("cram") is None else row["cram"])
        if row.get("vdp1"):
            s += " vdp1ram %d w %d/%d cmd" % (row["vdp1"][0], row["vdp1"][2], row["vdp1"][1])
        if row.get("draw") is not None:
            s += " draw %.2f%%" % row["draw"]
        if row.get("compose") is not None:
            s += " compose %.2f%%" % row["compose"]
        if row.get("ram"):
            s += " ram " + "/".join(str(v) for v in row["ram"])
        if row.get("phase"):
            s += " (" + row["phase"] + ")"
    if row.get("blank"):
        s += " [oracle blank]"
    if row.get("near"):
        s += " [best F%+d: %.2f%%]" % row["near"]
    return s


def near_search(a, rid, args, rows, log):
    """For pictures that differ: the port frames F-N..F+N (a separate run folder, pictures kept, the rest deleted),
    and the offset whose picture is closest. A difference that vanishes one or two fields away is phase or pairing."""
    flagged = [r for r in rows if r.get("dots") and not r.get("blank") and r.get("Fp", 0) > a.near]
    fields = {r["Fp"] + d for r in flagged for d in range(-a.near, a.near + 1) if d}
    if not fields:
        return
    d = port_run(a.exe, rid + "_near", args, fields, False, log)
    for name in os.listdir(d):
        if name.endswith(".bin") and not name.startswith("frame_"):
            os.remove(os.path.join(d, name))
    for r in flagged:
        best = (0, r["dots"])
        for delta in range(-a.near, a.near + 1):
            if delta:
                v = picture_diff(os.path.join(d, "frame_%d.ppm" % (r["Fp"] + delta)), r["pic"])
                if v is not None and v < best[1]:
                    best = (delta, v)
        if best[0]:
            r["near"] = best


def main(argv):
    global PORT_DIR
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--table", default=rel("local", "oracle", "screens.tsv"))
    ap.add_argument("--exe", default=default_exe())
    ap.add_argument("--only", default="")
    ap.add_argument("--runs", default="")
    ap.add_argument("--tsv", default=None)
    ap.add_argument("--rerun", action="store_true", help="run the port again even when its output is current")
    ap.add_argument("--near", type=int, default=0, help="also try port pictures up to N fields either side")
    ap.add_argument("--port-dir", default=PORT_DIR, help="where the port runs go (one folder per run id)")
    a = ap.parse_args(argv)
    PORT_DIR = a.port_dir
    runs, screens = read_table(a.table)
    only = set(x for x in a.only.split(",") if x)
    wanted_runs = set(x for x in a.runs.split(",") if x)
    screens = [s for s in screens if (not only or s["name"] in only) and (not wanted_runs or s["run"] in wanted_runs)]
    log = lambda m: print(m, flush=True)
    results = []
    for rid in dict.fromkeys(s["run"] for s in screens):
        if rid not in runs:
            raise SystemExit("screens: no run line for %s" % rid)
        mine = [s for s in screens if s["run"] == rid]
        pdir = port_run(a.exe, rid, runs[rid], set(), a.rerun, log)  # the events (reused when current)
        dumps, pairings = set(), {}
        for s in mine:
            odir = rel("local", "oracle", s["oracle"])
            pairings[s["name"]] = Pairing(pdir, odir)
            dumps |= needed_fields(s, pairings[s["name"]], odir)
        if dumps:
            pdir = port_run(a.exe, rid, runs[rid], dumps, False, log)
        done = [(s, compare(a.exe, s, pdir, rel("local", "oracle", s["oracle"]), pairings[s["name"]])) for s in mine]
        if a.near:
            near_search(a, rid, runs[rid], [r for _, rows in done for r in rows], log)
        for s, rows in done:
            results.append((s, rows))
            log("%-28s %-10s %s%s" % (s["name"], s["oracle"], s["cls"], ("  " + s["note"]) if s["note"] else ""))
            for r in rows:
                log("    " + fmt(r))
    if a.tsv:
        with open(a.tsv, "w", encoding="utf-8") as f:
            f.write("screen\toracle\tO\tF\tk\tevent\tdots\tvram\tcram\tvdp1_words\tvdp1_cmds\tvdp1_draw\t" +
                    "".join("ram_%s\t" % name for name, _, _ in REGIONS) + "blank\tnear\tcompose\tevent_age\tclass\n")
            for s, rows in results:
                for r in rows:
                    v1 = r.get("vdp1") or ("", "", "")
                    ram = r.get("ram") or ("",) * len(REGIONS)
                    f.write("\t".join(str(x) for x in (
                        s["name"], s["oracle"], ("p" if r["kind"] == "p" else "") + str(r["O"]), r.get("F", ""),
                        r.get("k", ""), r.get("event", r.get("err", "")),
                        "" if r.get("dots") is None else "%.2f" % r["dots"], r.get("vram", ""), r.get("cram", ""),
                        v1[0], "%s/%s" % (v1[2], v1[1]) if v1[0] != "" else "",
                        "" if r.get("draw") is None else "%.2f" % r["draw"], *ram, int(bool(r.get("blank"))),
                        "%+d:%.2f" % r["near"] if r.get("near") else "",
                        "" if r.get("compose") is None else "%.2f" % r["compose"],
                        "" if r.get("age") is None else r["age"], s["cls"])) + "\n")
    bad = [s["name"] for s, rows in results for r in rows if "err" in r]
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
