"""VDP2 window probe: window registers injected into the oracle's main menu, composed by the port and compared.

The game copies the 12 words at 0x060AA8A0 (WRAM High) to the window registers 0x25F800C0-0x25F800D6 every frame
in the menus (0x06015b08); writing that shadow (trace.lua's injection) sets the oracle's windows. Five set-ups, 40
frames each from frame 4860 of to_menu.inp, on NBG0 and RBG0: A W0 area inside, B W0 outside, C W0 OR W1, D W0 AND
W1, E W1 on NBG0 only (W0 X 101..201 Y 41..101, W1 X 151..301 Y 71..141: odd X ends show the half-dot units).

    py -I tools/oracle/winprobe.py write local/oracle/probe_win_inj
    powershell -File tools/oracle/run_trace.ps1 -Name win_ref -Frames 5060 -InputFile tools/oracle/inputs/to_menu.inp
        -Dumps 4899,4939,4979,5019,5059
    (the same as win_inj with -Inject "4860-4899:local/oracle/probe_win_inj/win_A.bin;4900-4939:...win_B.bin;
        4940-4979:...win_C.bin;4980-5019:...win_D.bin;5020-5059:...win_E.bin")
    spe run --fields 3500 --input tools/oracle/inputs/to_menu.inp --input-align local/oracle/win_ref/scenes.tsv
        --dump-at-event 06022b5c+40 --out <dir>          (the port's menu registers)
    py -I tools/oracle/winprobe.py compare <spe.exe> <dir>/vdp2regs_<field>.bin [--oracle local/oracle]

compare composes each oracle dump (VRAM, colour RAM, VDP1 RAM) with the port's menu registers, the window registers
and BGON from the oracle's WRAM shadows, colour offset off (the port's dump is mid fade), and prints the share of dots
differing from the oracle's screenshot of the next frame, dump_<O+1>.png (D0002 "Presentation phase": the VDP2 state
dumped at O is what the picture of O + 1 shows; trace.lua writes both). Measured 2026-12-03: 0.00% in all ten (the
0.48-0.71% in the highlighted line before was the picture of O compared, one frame early).
"""
import argparse
import os
import struct
import subprocess
import sys
import tempfile

FRAMES = (4899, 4939, 4979, 5019, 5059)
W0 = (101, 41, 201, 101)
W1 = (151, 71, 301, 141)
Z = (0, 0, 0, 0)
# name: W0, W1, WCTLA, WCTLB, WCTLC, WCTLD
SETUPS = {
    "A": (W0, Z, 0x0002, 0, 0x0002, 0),
    "B": (W0, Z, 0x0003, 0, 0x0003, 0),
    "C": (W0, W1, 0x000A, 0, 0x000A, 0),
    "D": (W0, W1, 0x008A, 0, 0x008A, 0),
    "E": (Z, W1, 0x0008, 0, 0x0000, 0),
}


def write(out):
    os.makedirs(out, exist_ok=True)
    for name, (w0, w1, *ctl) in SETUPS.items():
        data = struct.pack(">12H", *(list(w0) + list(w1) + ctl))
        with open(os.path.join(out, "win_%s.bin" % name), "wb") as f:
            f.write(struct.pack(">II", 0x80000000 | 0xAA8A0, len(data)) + data)


def compare(exe, regs, oracle):
    from PIL import Image, ImageChops
    base = open(regs, "rb").read()
    tmp = tempfile.mkdtemp(prefix="winprobe")
    for run in ("win_ref", "win_inj"):
        for frame in FRAMES:
            d = os.path.join(oracle, run)
            wram = open(os.path.join(d, "wramh_%d.bin" % frame), "rb").read()
            r = bytearray(base)
            r[0xC0:0xD8] = wram[0xAA8A0:0xAA8B8]
            r[0x20:0x22] = wram[0xAA8E6:0xAA8E8]
            rp = os.path.join(tmp, "regs.bin")
            open(rp, "wb").write(r)
            out = os.path.join(tmp, "%s_%d.ppm" % (run, frame))
            subprocess.run([exe, "compose", rp, os.path.join(d, "vdp2_%d.bin" % frame),
                            os.path.join(d, "cram_%d.bin" % frame), out, "--vdp1",
                            os.path.join(d, "vdp1_%d.bin" % frame), "--no-offset"], check=True, capture_output=True)
            port = Image.open(out).convert("RGB")
            # D0002 "Presentation phase": the VDP2 state dumped at O is the picture of O + 1 (trace.lua writes it).
            shot_path = os.path.join(d, "dump_%d.png" % (frame + 1))
            if not os.path.exists(shot_path):
                raise SystemExit("%s: missing; rerun the oracle run with the current trace.lua" % shot_path)
            shot = Image.open(shot_path).convert("RGB")
            top = (shot.size[1] - port.size[1]) // 2
            shot = shot.crop((0, top, port.size[0], top + port.size[1]))
            diff = ImageChops.difference(port, shot)
            n = sum(1 for p in diff.get_flattened_data() if p != (0, 0, 0)) if hasattr(diff, "get_flattened_data") \
                else sum(1 for p in diff.getdata() if p != (0, 0, 0))
            print("%s %d WCTLA %04X: %.2f%% dots differ, box %s" % (run, frame, struct.unpack(">H", wram[0xAA8B0:0xAA8B2])[0],
                                                                  100.0 * n / (port.size[0] * port.size[1]), diff.getbbox()))


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    w = sub.add_parser("write")
    w.add_argument("out")
    c = sub.add_parser("compare")
    c.add_argument("exe")
    c.add_argument("regs")
    c.add_argument("--oracle", default=os.path.join("local", "oracle"))
    a = ap.parse_args(argv)
    if a.cmd == "write":
        write(a.out)
    else:
        compare(a.exe, a.regs, a.oracle)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
