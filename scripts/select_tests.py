"""Chooses which ctest tests to run (CLAUDE.md, Tests: test only what the change can reach).

Run with `py -I scripts/select_tests.py`. Every test carries a tier label (quick | data) and its area labels
(tests/CMakeLists.txt). This script turns a mode into a ctest label filter:

  quick            the quick tier: unit tests, no disc, seconds
  area:<a>[+<b>]   the quick tier plus every test of those areas (data tests included)
  changed          (default) the areas the changed files reach: git diff of the working tree against HEAD,
                   untracked files, and the commits since the branch left main (origin/main when there is one)
  full             every test: once per gate on the final tree, with the marker gate-run

Usage:
  select_tests.py [--mode M]                       print the ctest arguments, the reason on stderr
  select_tests.py --run --preset P [--mode M] [-- ctest args]
  select_tests.py --selftest
"""
import argparse
import os
import re
import subprocess
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
AREAS = ["cd", "app", "sat", "game", "gfx", "snd", "host"]

# Path prefix -> areas whose tests it can change. First match wins; "*" means every test (still not "full":
# the tier labels decide nothing more here, but the mode name stays out of the guard hook).
PATH_RULES = [
    ("CMakeLists.txt", "*"),
    ("CMakePresets.json", "*"),
    ("cmake/", "*"),
    ("scripts/build.cmd", "*"),
    ("tests/CMakeLists.txt", "*"),
    ("tests/check.h", "*"),
    ("src/cd/", ["cd", "app"]),
    ("tests/test_disc_data", ["cd"]),
    ("tests/test_iso9660", ["cd"]),
    ("tests/test_sha1", ["cd"]),
    ("src/app/", ["app"]),
    ("src/core/", ["sat", "game", "app"]),
    ("src/sat/", ["sat", "game", "app"]),
    ("src/game/", ["game", "app"]),
    ("src/gfx/", ["gfx", "app"]),
    ("src/rhi/", ["gfx", "app"]),
    ("src/snd/", ["snd", "sat", "game", "app"]),
    ("src/host/", ["host", "app"]),
    ("tests/test_host", ["host"]),
    ("tests/test_update", ["host"]),
    ("tests/test_snd", ["snd"]),
    ("tests/test_sat", ["sat"]),
    ("tests/test_game", ["game"]),
    ("tests/test_gfx", ["gfx"]),
    ("tests/test_output", ["gfx"]),
    ("tests/test_input", ["app"]),
    ("tests/test_snapshot", ["app"]),
    ("tests/test_milestones", ["app"]),
    # Nothing a test builds or reads.
    ("docs/", []),
    ("tools/", []),
    ("scripts/", []),
    (".claude/", []),
    ("local/", []),
]
NO_TEST_SUFFIXES = (".md",)


def git_lines(*args):
    try:
        out = subprocess.run(["git", *args], cwd=REPO, capture_output=True, text=True, check=True).stdout
    except (OSError, subprocess.CalledProcessError):
        return None
    return [line.strip() for line in out.splitlines() if line.strip()]


def changed_files():
    files = set()
    for args in (["diff", "--name-only", "HEAD"], ["ls-files", "--others", "--exclude-standard"]):
        files.update(git_lines(*args) or [])
    for base in ("origin/main", "main"):
        if git_lines("rev-parse", "--verify", "--quiet", base) is not None:
            files.update(git_lines("diff", "--name-only", base + "...HEAD") or [])
            break
    return sorted(files)


def areas_for(paths):
    """Returns (areas, reasons); areas is None for 'every test'."""
    areas, reasons = set(), []
    for p in paths:
        p = p.replace("\\", "/")
        if p.endswith(NO_TEST_SUFFIXES):
            continue
        rule = next((r for prefix, r in PATH_RULES if p == prefix or p.startswith(prefix)), None)
        if rule is None:
            reasons.append(p + " -> no rule, every test")
            return None, reasons
        if rule == "*":
            reasons.append(p + " -> every test")
            return None, reasons
        if rule:
            reasons.append(p + " -> " + "+".join(rule))
        areas.update(rule)
    return sorted(areas), reasons


def label_regex(names):
    return "^(" + "|".join(re.escape(n) for n in names) + ")$"


def ctest_args(mode):
    """Returns (args, reason). An empty list means every test."""
    if mode == "full":
        return [], "every test"
    if mode == "quick":
        return ["-L", label_regex(["quick"])], "quick tier"
    if mode.startswith("area:"):
        names = [a for a in re.split(r"[+,]", mode[5:]) if a]
        unknown = [a for a in names if a not in AREAS]
        if not names or unknown:
            raise SystemExit("select_tests: unknown area %s (known: %s)" % (unknown or "(none)", ", ".join(AREAS)))
        return ["-L", label_regex(["quick"] + names)], "quick tier + areas " + "+".join(names)
    if mode == "changed":
        areas, reasons = areas_for(changed_files())
        detail = ("; ".join(reasons) or "no changed files that reach a test")
        if areas is None:
            return [], "changed: " + detail
        return ["-L", label_regex(["quick"] + areas)], "changed: quick tier + " + ("+".join(areas) or "no areas") + \
            " (" + detail + ")"
    raise SystemExit("select_tests: unknown mode %r (changed | quick | area:<a>[+<b>] | full)" % mode)


def selftest():
    bad = []

    def expect(name, got, want):
        if got != want:
            bad.append("%s: got %r, want %r" % (name, got, want))

    expect("cd source", areas_for(["src/cd/iso9660.cpp"])[0], ["app", "cd"])
    expect("app source", areas_for(["src/app/main.cpp"])[0], ["app"])
    expect("host source", areas_for(["src/host/settings.cpp"])[0], ["app", "host"])
    expect("rhi source", areas_for(["src/rhi/d3d12/d3d12_device.cpp"])[0], ["app", "gfx"])
    expect("docs only", areas_for(["docs/STATUS.md", "tools/chd.py"])[0], [])
    expect("cmake", areas_for(["src/app/main.cpp", "cmake/Libchdr.cmake"])[0], None)
    expect("unknown path", areas_for(["src/new_area/x.cpp"])[0], None)
    expect("quick", ctest_args("quick")[0], ["-L", "^(quick)$"])
    expect("area", ctest_args("area:cd+app")[0], ["-L", "^(quick|cd|app)$"])
    expect("full", ctest_args("full")[0], [])
    for line in bad:
        print("selftest FAILED: " + line)
    print("select_tests selftest: " + ("FAILED" if bad else "passed"))
    return 1 if bad else 0


def main(argv):
    extra = []
    if "--" in argv:
        i = argv.index("--")
        argv, extra = argv[:i], [a for x in argv[i + 1:] for a in x.split()]
    ap = argparse.ArgumentParser()
    ap.add_argument("--mode", default="changed")
    ap.add_argument("--preset")
    ap.add_argument("--run", action="store_true")
    ap.add_argument("--selftest", action="store_true")
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    args, reason = ctest_args(a.mode)
    print("select_tests: " + reason, file=sys.stderr)
    if not a.run:
        print(" ".join(args))
        return 0
    if not a.preset:
        raise SystemExit("select_tests: --run needs --preset")
    return subprocess.run(["ctest", "--preset", a.preset, *args, *extra], cwd=REPO).returncode


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
