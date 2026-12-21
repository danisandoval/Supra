"""Lines up a port run and an oracle run by game events: the scene/mode states both write to scenes.tsv, and the
menu handler pointers (0x060A8800) both write to handlers.tsv.

Usage: py -I tools/oracle/align.py <port dir> <oracle dir>
  For every state in the order the port reached it, prints the field the port reached it at, the oracle frame,
  and the offset frame - field. The port starts at the game's entry point and loads instantly, so the offset
  grows at each load; dump both sides "K after an event" to compare (spe run --dump-at-event STATE+K, and
  an oracle trace with -Dumps <oracle frame + K>), then tools/oracle/ramdiff.py. An input script written in
  oracle frames drives the port with --input-offset <offset at the scene the input starts in>. Pictures pair one
  later: the port's frame_<field> is the oracle's screenshot of frame field + offset + 1 (D0002).
  When both runs have handlers.tsv, a second table lists the menu handlers: a menu scene writes its pointer before
  it loads, so its first handler is the event that marks when the menu runs (--dump-at-event h:<pointer>+K).
"""
import os
import sys


def read_states(path, name="scenes.tsv"):
    states = []
    with open(os.path.join(path, name), encoding="utf-8") as f:
        next(f)
        for line in f:
            p = line.rstrip("\n").split("\t")
            if len(p) == 3:
                states.append((int(p[0]), p[2]))
    return states


def table(port, oracle, title):
    used = 0
    print("%-14s %8s %8s %8s" % (title, "field", "frame", "offset"))
    for field, state in port:
        frame = None
        for j in range(used, len(oracle)):
            if oracle[j][1] == state:
                frame, used = oracle[j][0], j + 1
                break
        if frame is None:
            print("%-14s %8d %8s %8s" % (state, field, "-", "-"))
        else:
            print("%-14s %8d %8d %8d" % (state, field, frame, frame - field))


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    table(read_states(argv[0]), read_states(argv[1]), "state")
    if all(os.path.exists(os.path.join(d, "handlers.tsv")) for d in argv):
        print()
        table(read_states(argv[0], "handlers.tsv"), read_states(argv[1], "handlers.tsv"), "handler")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
