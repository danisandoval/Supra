"""Extract the owner's disc image (the first .chd in local/, or --chd) into local/disc/ (never committed).

Writes:
  local/disc/<name>.cue + trackNN.bin   redump-style image (audio little-endian)
  local/disc/track01.iso                2048-byte user data of the data track
  local/disc/files/...                  every file of the ISO9660 filesystem
  local/disc/manifest.txt               tracks, hashes and the file list (sha1 + size)

Every hunk is checked against its CRC16. When all tracks are extracted, the CHD's raw
SHA1 (over the whole disc) is checked too.

Usage:
  python tools/extract_disc.py                 # all tracks
  python tools/extract_disc.py --tracks 1      # data track only (seconds)
  python tools/extract_disc.py --jobs 8 --chd <path> --out <dir>
"""
import argparse
import hashlib
import os
import struct
import sys
import time
from multiprocessing import Pool

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import chd  # noqa: E402
import disc_info  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DEFAULT_CHD = disc_info.default_chd() or os.path.join(ROOT, "local", "game.chd")
DEFAULT_OUT = os.path.join(ROOT, "local", "disc")

_worker = None


def _init_worker(path):
    global _worker
    _worker = chd.ChdFile(path)


def _read(hunk):
    return hunk, _worker.read_hunk(hunk)


def _msf(frames):
    return "%02d:%02d:%02d" % (frames // 4500, frames // 75 % 60, frames % 75)


def _audio_le(sector_be):
    b = bytearray(sector_be)
    b[0::2], b[1::2] = sector_be[1::2], sector_be[0::2]
    return bytes(b)


def extract_tracks(c, tracks, out_dir, jobs):
    first = min(t.start_frame for t in tracks) // c.frames_per_hunk
    last = (max(t.start_frame + t.frames for t in tracks) - 1) // c.frames_per_hunk
    whole_disc = first == 0 and last == c.hunk_count - 1
    files, hashes = {}, {}
    for t in tracks:
        files[t.number] = open(os.path.join(out_dir, "track%02d.bin" % t.number), "wb")
        hashes[t.number] = hashlib.sha1()
    raw_sha = hashlib.sha1() if whole_disc else None
    remaining = c.logical_bytes
    t0 = time.time()
    hunks = range(first, last + 1)
    with Pool(jobs, initializer=_init_worker, initargs=(c.path,)) as pool:
        for done, (hunk, data) in enumerate(pool.imap(_read, hunks, chunksize=8), 1):
            if raw_sha is not None:
                take = min(remaining, len(data))
                raw_sha.update(data[:take])
                remaining -= take
            base = hunk * c.frames_per_hunk
            for i in range(c.frames_per_hunk):
                frame = base + i
                for t in tracks:
                    if t.start_frame <= frame < t.start_frame + t.frames:
                        sector = data[i * chd.FRAME_SIZE:i * chd.FRAME_SIZE + chd.SECTOR_SIZE]
                        if t.is_audio:
                            sector = _audio_le(sector)
                        files[t.number].write(sector)
                        hashes[t.number].update(sector)
                        break
            if done % 500 == 0 or done == len(hunks):
                el = time.time() - t0
                print("  hunk %d/%d  %.0fs elapsed, ~%.0fs left" % (
                    done, len(hunks), el, el / done * (len(hunks) - done)), flush=True)
    for f in files.values():
        f.close()
    raw = None
    if raw_sha is not None:
        raw = raw_sha.hexdigest()
        if raw != c.raw_sha1:
            raise chd.ChdError("raw SHA1 mismatch: %s != %s" % (raw, c.raw_sha1))
    return {n: h.hexdigest() for n, h in hashes.items()}, raw


def write_cue(c, out_dir, name):
    lines = []
    for t in c.tracks:
        lines.append('FILE "track%02d.bin" BINARY' % t.number)
        lines.append("  TRACK %02d %s" % (t.number, "AUDIO" if t.is_audio else "MODE1/2352"))
        if t.pregap and t.pgtype.startswith("V"):
            lines.append("    INDEX 00 00:00:00")
            lines.append("    INDEX 01 " + _msf(t.pregap))
        else:
            if t.pregap:
                lines.append("    PREGAP " + _msf(t.pregap))
            lines.append("    INDEX 01 00:00:00")
    with open(os.path.join(out_dir, name + ".cue"), "w", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def bin_to_iso(bin_path, iso_path):
    with open(bin_path, "rb") as src, open(iso_path, "wb") as dst:
        while True:
            sector = src.read(chd.SECTOR_SIZE)
            if not sector:
                break
            if sector[15] != 1:
                raise chd.ChdError("data track sector is not MODE1")
            dst.write(sector[16:16 + 2048])


def walk_iso(iso_path, files_dir):
    """Dump every ISO9660 file; returns [(path, lba, size, sha1)]."""
    out = []
    with open(iso_path, "rb") as iso:
        def sector(lba, count=1):
            iso.seek(lba * 2048)
            return iso.read(2048 * count)

        pvd = sector(16)
        if pvd[1:6] != b"CD001" or pvd[0] != 1:
            raise chd.ChdError("no ISO9660 primary volume descriptor at sector 16")
        root = pvd[156:156 + 34]

        def walk(lba, size, rel):
            data = sector(lba, (size + 2047) // 2048)
            pos = 0
            while pos < size:
                n = data[pos]
                if n == 0:
                    pos = (pos // 2048 + 1) * 2048
                    continue
                rec = data[pos:pos + n]
                pos += n
                ext = struct.unpack("<I", rec[2:6])[0]
                length = struct.unpack("<I", rec[10:14])[0]
                flags = rec[25]
                name = rec[33:33 + rec[32]]
                if name in (b"\x00", b"\x01"):
                    continue
                name = name.decode("ascii").split(";")[0]
                path = rel + "/" + name if rel else name
                if flags & 2:
                    os.makedirs(os.path.join(files_dir, path), exist_ok=True)
                    walk(ext, length, path)
                else:
                    iso.seek(ext * 2048)
                    body = iso.read(length)
                    with open(os.path.join(files_dir, path), "wb") as f:
                        f.write(body)
                    out.append((path, ext, length, hashlib.sha1(body).hexdigest()))
                    iso.seek(0)

        os.makedirs(files_dir, exist_ok=True)
        walk(struct.unpack("<I", root[2:6])[0], struct.unpack("<I", root[10:14])[0], "")
    return out


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--chd", default=DEFAULT_CHD)
    ap.add_argument("--out", default=DEFAULT_OUT)
    ap.add_argument("--tracks", default="all", help="'all' or comma list, e.g. 1 or 1,2")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 1))
    args = ap.parse_args(argv)

    c = chd.ChdFile(args.chd)
    print("CHD v5 %s: %d tracks, %d hunks, codecs %s" % (
        os.path.basename(args.chd), len(c.tracks), c.hunk_count,
        ",".join(x.decode() for x in c.compressors if any(x))))
    wanted = c.tracks if args.tracks == "all" else [
        t for t in c.tracks if t.number in {int(x) for x in args.tracks.split(",")}]
    if not wanted:
        print("no such track")
        return 1
    os.makedirs(args.out, exist_ok=True)
    name = os.path.splitext(os.path.basename(args.chd))[0]

    track_sha, raw = extract_tracks(c, wanted, args.out, args.jobs)
    write_cue(c, args.out, name)
    report = ["CHD: " + os.path.basename(args.chd),
              "CHD raw SHA1: " + c.raw_sha1 + ("  (verified)" if raw else "  (not checked: partial extract)"),
              "Per-hunk CRC16: verified for every extracted hunk", ""]
    for t in wanted:
        report.append("track%02d.bin  %-9s frames=%-6d pregap=%-3d sha1=%s" % (
            t.number, t.type, t.frames, t.pregap, track_sha[t.number]))

    data = [t for t in wanted if not t.is_audio]
    if data:
        bin_path = os.path.join(args.out, "track%02d.bin" % data[0].number)
        iso_path = os.path.join(args.out, "track%02d.iso" % data[0].number)
        bin_to_iso(bin_path, iso_path)
        with open(iso_path, "rb") as f:
            head = f.read(256)
        if not head.startswith(b"SEGA SEGASATURN "):
            raise chd.ChdError("data track does not start with the Saturn header")
        text = "".join(chr(ch) if 32 <= ch < 127 else "." for ch in head[:0xD0])
        report += ["", "Saturn header: " + " ".join(text.split()), ""]
        listing = walk_iso(iso_path, os.path.join(args.out, "files"))
        report.append("%d files in ISO9660:" % len(listing))
        for path, lba, size, sha in sorted(listing):
            report.append("  %-24s lba=%-6d size=%-9d sha1=%s" % (path, lba, size, sha))
    with open(os.path.join(args.out, "manifest.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(report) + "\n")
    print("\n".join(report[:4 + len(wanted)]))
    print("wrote %s" % args.out)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
