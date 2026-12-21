"""Compare matching field windows in scaled, non-beam Supra runs. See docs/DECK_PROFILING.md."""
import argparse
import csv
from pathlib import Path
from statistics import median, quantiles


def read_log(path, counter):
    with path.open(newline="", encoding="utf-8-sig") as source:
        rows = list(csv.DictReader(source))
    for number, row in enumerate(rows, 1):
        if int(row[counter]) != number or None in row.values():
            raise ValueError(f"{path}: incomplete or non-consecutive row {number}")
    return rows


def summary(samples):
    return f"{median(samples):.3f}/{quantiles(samples, n=20)[18]:.3f}"


def report(folder, first, last):
    fields = read_log(folder / "fields.csv", "field")
    gpu = read_log(folder / "gpu.csv", "picture")
    if len(gpu) != len(fields) - 1 or any(int(r["presents"]) != 1 for r in fields):
        raise ValueError(f"{folder}: expected one scaled present per field and one pending GPU result")
    if not 1 <= first < last <= len(gpu):
        raise ValueError(f"{folder}: window needs at least two completed pictures")
    window = slice(first - 1, last)
    times = [int(r["shown_ns"]) for r in fields[window]]
    intervals = [(b - a) / 1e6 for a, b in zip(times, times[1:])]
    if min(intervals) <= 0:
        raise ValueError(f"{folder}: presentation timestamps are not increasing")
    game = [int(r["game_ns"]) / 1e6 for r in fields[window]]
    passes = ("upload_sprites_ms", "vdp2_ms", "output_ms")
    totals = [sum(float(r[k]) for k in passes) for r in gpu[window]]
    if any(float(r[k]) < 0 for r in gpu[window] for k in passes):
        raise ValueError(f"{folder}: invalid GPU timestamps")
    print(f"{folder.name}: {1000 * len(intervals) / sum(intervals):.2f} calls/s, "
          f"{sum(x > 20 for x in intervals)}/{len(intervals)} intervals >20 ms")
    print(f"  median/p95 ms: interval {summary(intervals)}, game {summary(game)}, GPU {summary(totals)}")
    for key in (*passes, "next_settle_ms", "next_swap_wait_ms"):
        print(f"  {key} {summary([float(r[key]) for r in gpu[window]])}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders", type=Path, nargs="+")
    parser.add_argument("--first", type=int, default=6001)
    parser.add_argument("--last", type=int, default=6900)
    args = parser.parse_args()
    for folder in args.folders:
        report(folder, args.first, args.last)
