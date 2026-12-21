#!/usr/bin/env python3
"""Assembles the owner's one-click portable build (STATUS week-1 item), after Kamata's scripts/package_release.py.

  py -I scripts/package.py [--preset msvc-release]     (scripts\\package.cmd builds first, then runs this)

Writes local/dist/<FOLDER>/ (made afresh) and local/dist/<FOLDER>-<version>-win64.zip (the version from
src/app/version.h; the update check takes the zip by this name, FOLDER = port_identity.h's kPackageName), holding exactly:
  supra.exe   the port (static C runtime and SDL3: no DLL beside it; its imports are checked below)
  supra.ini   the settings play makes when it has none (`supra default-settings`), disc= empty
  README.txt    the disc image, the modes and the PC features, keys, where settings and saves live
  LICENSE       GPL-3.0
  THIRD_PARTY_NOTICES.txt  name, version, source URL and full licence text of each third-party component linked into
                the exe. The set is read from the build tree (build.ninja: the libraries of supra.exe's link step);
                the texts from the pinned sources in local/deps (zstd's from third_party/notices). It refuses when a
                linked library has no notice, a text is missing or empty, or a pin or version moved.
No Play.bat (owner, 2026-12-17): players start supra.exe itself, which plays with no arguments (full screen, errors in
a message box), as in Stratos and Hornet. Needs the exe's `play` and `default-settings` commands.
No game data, BIOS, save, PDB or log: the file list is fixed, not a folder walk. It refuses (non-zero exit, no zip) when
  - the exe imports a DLL that is not a Windows system DLL (it would have to ship and does not);
  - a text file names a personal path;
  - any packed file holds a run of MIN_RUN bytes or more equal to the disc's files (local/disc/files), the data
    track's system area (first 32 KB of local/disc/track01.iso), the BIOS (local/bios) or the pinned save RAM
    (not covered: the CD-DA tracks): their 32-byte windows, sampled every STEP bytes, are looked for at every
    offset of each packed file, so any such run of STEP + 32 bytes or more is seen. The check first plants a piece of
    a disc file in a copy of the exe and must find it. Without local/disc/files the check refuses (extract the disc).
The zip is reproducible: sorted entries, fixed time stamps.
"""
import argparse
import os
import re
import shutil
import struct
import subprocess
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATES = os.path.join(ROOT, "scripts", "package")
FIXED_TIME = (2026, 1, 1, 0, 0, 0)
FOLDER = "Supra"  # the port's name: the portable folder and the zip
FILES = ["LICENSE", "README.txt", "THIRD_PARTY_NOTICES.txt", "supra.exe", "supra.ini"]

# Windows system DLLs supra.exe may import (2026-12-03, from the msvc-release exe; /MT, SDL3 static). Anything else
# would have to be shipped beside the exe.
ALLOWED_IMPORTS = {
    "kernel32.dll", "user32.dll", "gdi32.dll", "advapi32.dll", "shell32.dll", "ole32.dll", "oleaut32.dll",
    "winmm.dll", "imm32.dll", "version.dll", "setupapi.dll", "cfgmgr32.dll", "hid.dll", "shlwapi.dll",
    "d3d12.dll", "dxgi.dll", "dwmapi.dll", "xaudio2_9.dll", "dbghelp.dll", "bcrypt.dll", "uxtheme.dll",
    "winhttp.dll",  # the update check (Stratos D0008, 2026-12-13)
}
PERSONAL_MARKERS = (b"C:" + b"\\Users\\", b"C:" + b"/Users/", b"C:" + b"\\dev", b"C:" + b"/dev")  # in parts: no self-match

WINDOW = 32
STEP = 256
MIN_DISTINCT = 10   # a window of few byte values (padding, zero tables) is no fingerprint
MIN_RUN = 512       # an equal run this long is data; shorter ones are constants a port may hold


def fail(msg):
    raise SystemExit("package: " + msg)


def git(*args):
    out = subprocess.run(["git", "-C", ROOT, *args], capture_output=True, text=True)
    return out.stdout.strip() if out.returncode == 0 else ""


# --- imports ---------------------------------------------------------------------------------------------------

def pe_imports(data):
    """Names of the DLLs in the import and delay-import tables of a PE32+ image."""
    if data[:2] != b"MZ":
        fail("supra.exe is not a PE file")
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        fail("supra.exe has no PE header")
    sections_n = struct.unpack_from("<H", data, pe + 6)[0]
    opt_size = struct.unpack_from("<H", data, pe + 20)[0]
    opt = pe + 24
    if struct.unpack_from("<H", data, opt)[0] != 0x20B:
        fail("supra.exe is not a 64-bit image")
    dirs = opt + 112
    sections = []
    for i in range(sections_n):
        s = opt + opt_size + 40 * i
        vsize, va, rsize, raw = struct.unpack_from("<IIII", data, s + 8)
        sections.append((va, max(vsize, rsize), raw))

    def off(rva):
        for va, size, raw in sections:
            if va <= rva < va + size:
                return raw + rva - va
        fail("RVA 0x%x is in no section" % rva)

    def cstr(o):
        return data[o:data.index(b"\0", o)].decode("ascii").lower()

    names = []
    for index, entry, name_at in ((1, 20, 12), (13, 32, 4)):   # imports; delay imports
        rva = struct.unpack_from("<I", data, dirs + 8 * index)[0]
        if not rva:
            continue
        o = off(rva)
        while True:
            name_rva = struct.unpack_from("<I", data, o + name_at)[0]
            if not name_rva:
                break
            names.append(cstr(off(name_rva)))
            o += entry
    return names


# --- fingerprints of the game's data ----------------------------------------------------------------------------

def source_files():
    files = []
    disc = os.path.join(ROOT, "local", "disc", "files")
    if not os.path.isdir(disc):
        fail("local/disc/files is missing: run python tools/extract_disc.py first (the data check needs it)")
    for base in (disc, os.path.join(ROOT, "local", "bios")):
        for d, _, names in os.walk(base):
            files += [os.path.join(d, n) for n in sorted(names)]
    save = os.path.join(ROOT, "local", "oracle", "saveram", "baseline.bin")
    if os.path.isfile(save):
        files.append(save)
    iso = os.path.join(ROOT, "local", "disc", "track01.iso")   # its system area (IP.BIN) is in no file
    if os.path.isfile(iso):
        files.append(iso)
    return files


SYSTEM_AREA = 32768   # of track01.iso, the only part sampled (the rest is the files above)


def fingerprints(files):
    """{window: (file, offset)} for windows every STEP bytes of each file."""
    table = {}
    for path in files:
        with open(path, "rb") as f:
            data = f.read(SYSTEM_AREA if path.endswith(".iso") else -1)
        for at in range(0, len(data) - WINDOW + 1, STEP):
            w = data[at:at + WINDOW]
            if len(set(w)) >= MIN_DISTINCT:
                table.setdefault(w, (path, at))
    return table


def longest_runs(blob, table, cache):
    """[(run length, packed offset, source file, source offset)] for each window of `blob` found in `table`."""
    hits, i, end = [], 0, len(blob) - WINDOW + 1
    while i < end:
        src = table.get(blob[i:i + WINDOW])
        if src is None:
            i += 1
            continue
        path, at = src
        if path not in cache:
            cache[path] = open(path, "rb").read()
        data = cache[path]
        a, b = 0, WINDOW
        while i - a > 0 and at - a > 0 and blob[i - a - 1] == data[at - a - 1]:
            a += 1
        while i + b < len(blob) and at + b < len(data) and blob[i + b] == data[at + b]:
            b += 1
        hits.append((a + b, i - a, path, at - a))
        i += b
    return hits


def check_no_game_data(packed):
    files = source_files()
    table = fingerprints(files)
    print("package: data check: %d windows from %d files (disc, BIOS, pinned save)" % (len(table), len(files)))
    cache = {}
    # The check must see a planted piece: MIN_RUN bytes of the first disc file with a fingerprint, in a copy of the exe.
    for path in files:
        data = open(path, "rb").read()
        at = next((a for a in range(0, len(data) - MIN_RUN, STEP) if len(set(data[a:a + WINDOW])) >= MIN_DISTINCT), None)
        if at is not None:
            break
    else:
        fail("no disc file has a fingerprint window")
    exe = packed["supra.exe"]
    planted = exe[:len(exe) // 2] + data[at + 7:at + 7 + MIN_RUN + STEP] + exe[len(exe) // 2:]
    if not any(n >= MIN_RUN for n, *_ in longest_runs(planted, table, cache)):
        fail("the data check did not see a planted disc piece: the check is broken")
    problems = []
    for name, blob in sorted(packed.items()):
        runs = longest_runs(blob, table, cache)
        big = [r for r in runs if r[0] >= MIN_RUN]
        longest = max((r[0] for r in runs), default=0)
        print("package: data check: %-23s %d window hits, longest equal run %d bytes" % (name, len(runs), longest))
        for n, o, path, at in big:
            problems.append("%s holds %d bytes of %s (offset 0x%x, source offset 0x%x)" % (name, n, os.path.relpath(path, ROOT), o, at))
    if problems:
        fail("game data in the package:\n  " + "\n  ".join(problems))


# --- third-party notices -------------------------------------------------------------------------------------------
# After Kamata's scripts/package_release.py notice_sections() (the owner's code). The linked set is read from the build
# tree: the libraries of supra.exe's link step in build.ninja (what the CMake targets resolved to), and, inside a
# library, the objects its archive step takes. Each text is read from local/deps (one exception: zstd, below).

DEPS = os.path.join(ROOT, "local", "deps")
RULE = "=" * 100

# Import libraries of Windows and the Windows SDK on the link line: code of the system, not shipped, no notice.
SYSTEM_LIBS = {
    "kernel32.lib", "user32.lib", "gdi32.lib", "winspool.lib", "shell32.lib", "ole32.lib", "oleaut32.lib", "uuid.lib",
    "comdlg32.lib", "advapi32.lib", "winmm.lib", "imm32.lib", "version.lib", "setupapi.lib", "dinput8.lib",
    "xaudio2.lib", "dbghelp.lib", "d3d12.lib", "dxgi.lib", "dwmapi.lib",
    "winhttp.lib", "bcrypt.lib",  # the update check (Stratos D0008)
}

# Each third-party static library the link may hold -> the notice sections it brings in (keys of notice_sections()).
LIB_SECTIONS = {
    "SDL3-static.lib": ["sdl", "hidapi", "stb_image", "sdl_miniz", "fdlibm", "dlmalloc", "sdl_gfx", "yuv_rgb"],
    "chdr-static.lib": ["libchdr", "dr_flac"],
    "chdr-lzma.lib": ["lzma"],
    "miniz.lib": ["miniz"],
    "zstd.lib": ["zstd"],
}


def text_of(path):
    if not os.path.isfile(path):
        fail("a licence text is missing: %s (the pinned source in local/deps changed or is absent)" % os.path.relpath(path, ROOT))
    return open(path, encoding="utf-8", errors="replace").read()


def whole(path):
    return text_of(path).rstrip() + "\n"


def between(path, start, end):
    """The text of a file from `start` to the end of `end`; a refusal when a marker is missing (the licence moved)."""
    text = text_of(path)
    a = text.find(start)
    if a < 0:
        fail("%s no longer holds %r (its licence text moved)" % (os.path.relpath(path, ROOT), start[:40]))
    b = text.find(end, a)
    if b < 0:
        fail("%s no longer holds %r after the licence start" % (os.path.relpath(path, ROOT), end[:40]))
    return text[a:b + len(end)].rstrip() + "\n"


def tail_from(path, marker):
    text = text_of(path)
    at = text.rfind(marker)
    if at < 0:
        fail("%s holds no %r" % (os.path.relpath(path, ROOT), marker[:40]))
    return text[at:].rstrip().removesuffix("*/").rstrip() + "\n"


def macro_version(path, names):
    text = text_of(path)
    parts = []
    for n in names:
        m = re.search(r"#define\s+%s\s+\(?(\d+)\)?" % n, text)
        if not m:
            fail("%s defines no %s" % (os.path.relpath(path, ROOT), n))
        parts.append(m.group(1))
    return ".".join(parts)


def expect(what, found, wanted):
    if found != wanted:
        fail("%s is %s in local/deps but the notice says %s: check the CMake pin and update the notice" % (what, found, wanted))


def pinned_url(cmake_file, commit):
    """The archive URL of a FetchContent pin; a refusal when the pinned commit moved."""
    m = re.search(r"^\s*URL\s+(https://\S+)", open(os.path.join(ROOT, cmake_file), encoding="utf-8").read(), re.M)
    if not m or commit not in m.group(1):
        fail("%s no longer pins %s: update the notices" % (cmake_file, commit))
    return m.group(1)


def ninja_statements(build_dir):
    """{output: (inputs, variables)} of the build statements in build.ninja."""
    path = os.path.join(build_dir, "build.ninja")
    if not os.path.isfile(path):
        fail("%s is missing: build first" % path)
    statements, current = {}, None
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        if line.startswith("build "):
            outs, _, rest = line[6:].partition(": ")
            current = ({}, rest.split()[1:])
            statements[outs.split(" | ")[0].strip().replace("$:", ":")] = (current[1], current[0])
        elif line.startswith("  ") and current is not None:
            name, _, value = line.strip().partition(" = ")
            current[0][name] = value
        else:
            current = None
    return statements


def linked_sections(build_dir):
    """The notice keys of the third-party code linked into supra.exe, from the build tree. Refuses on a library
    on the link line that is neither the port's own, a Windows import library, nor one with known notices."""
    statements = ninja_statements(build_dir)
    exe = next((k for k in statements if k.replace("/", "\\") == "src\\app\\supra.exe"), None)
    if exe is None:
        fail("build.ninja has no link step for src/app/supra.exe")
    libs = statements[exe][1].get("LINK_LIBRARIES", "").split()
    if not libs:
        fail("the link step of supra.exe names no libraries")
    keys, unknown = [], []
    for lib in libs:
        norm = lib.replace("/", "\\")
        base = norm.rsplit("\\", 1)[-1]
        if "\\" not in norm and base.lower() in SYSTEM_LIBS:
            continue
        if norm.startswith("src\\") and base.startswith("spe_"):
            continue
        if norm.startswith("_deps\\") and base in LIB_SECTIONS:
            for k in LIB_SECTIONS[base]:
                if k not in keys:
                    keys.append(k)
            continue
        unknown.append(lib)
    if unknown:
        fail("supra.exe links libraries with no licence notice here (add them to LIB_SECTIONS and notice_sections, "
             "or to SYSTEM_LIBS): " + ", ".join(sorted(set(unknown))))

    def compiled(lib, source):
        """Whether the archive step of `lib` takes the object of `source` (the code is in the library)."""
        step = next((v for k, v in statements.items() if k.replace("/", "\\").endswith("\\" + lib)), None)
        if step is None:
            fail("build.ninja has no archive step for %s" % lib)
        return any(i.replace("/", "\\").endswith("\\" + source + ".obj") for i in step[0])

    # Parts of a library that only some configurations build: kept when their source is compiled.
    markers = {"dr_flac": ("chdr-static.lib", "libchdr_flac.c"), "hidapi": ("SDL3-static.lib", "SDL_hidapi.c"),
               "stb_image": ("SDL3-static.lib", "SDL_stb.c"), "sdl_miniz": ("SDL3-static.lib", "SDL_stb.c"),
               "fdlibm": ("SDL3-static.lib", "e_atan2.c"), "dlmalloc": ("SDL3-static.lib", "SDL_malloc.c"),
               "sdl_gfx": ("SDL3-static.lib", "SDL_rotate.c"), "yuv_rgb": ("SDL3-static.lib", "yuv_rgb_std.c")}
    kept = []
    for k in keys:
        if k in markers and not compiled(*markers[k]):
            print("package: notices: %s is not compiled into %s, no section" % (k, markers[k][0]))
            continue
        kept.append(k)
    return kept, libs


def notice_sections():
    """{key: (title, version, source, used for, licence, text)} for every component this port can link. Every text
    is read from local/deps, except zstd's (third_party/notices, see there); versions are read from the vendored
    headers and pinned commits from the CMake files, and a mismatch refuses."""
    chdr, sdl = os.path.join(DEPS, "libchdr-src"), os.path.join(DEPS, "sdl3-src")
    chdr_url = pinned_url("cmake/Libchdr.cmake", "47d794151b2b64f6aba60304e6480f4f5a2bc24b")
    sdl_url = pinned_url("cmake/Sdl3.cmake", "d9d5536704d585616d4db3c8ba3c4ff6fc2757e1")
    expect("SDL", macro_version(os.path.join(sdl, "include", "SDL3", "SDL_version.h"),
                                ["SDL_MAJOR_VERSION", "SDL_MINOR_VERSION", "SDL_MICRO_VERSION"]), "3.4.8")
    for folder in ("lzma-26.02", "miniz-3.1.2", "zstd-1.5.7"):
        if not os.path.isdir(os.path.join(chdr, "deps", folder)):
            fail("local/deps/libchdr-src/deps/%s is missing: the bundled version changed, update the notices" % folder)
    zstd_h = os.path.join(chdr, "deps", "zstd-1.5.7", "zstd.h")
    expect("zstd", macro_version(zstd_h, ["ZSTD_VERSION_MAJOR", "ZSTD_VERSION_MINOR", "ZSTD_VERSION_RELEASE"]), "1.5.7")
    head = text_of(zstd_h)[:1000]
    if not all(s in head for s in ("Copyright (c) Meta Platforms", "BSD-style", "GPLv2")):
        fail("zstd.h no longer states Meta's copyright and the BSD/GPLv2 dual licence: check third_party/notices/zstd-LICENSE.txt")
    flac_h = os.path.join(chdr, "include", "dr_libs", "dr_flac.h")
    m = re.search(r"dr_flac - v(\d+\.\d+\.\d+)", text_of(flac_h))
    expect("dr_flac", m.group(1) if m else None, "0.13.4")
    s = os.path.join(sdl, "src")
    m = re.search(r"stb_image - v(\d+\.\d+)", text_of(os.path.join(s, "video", "stb_image.h")))
    expect("stb_image", m.group(1) if m else None, "2.30")
    m = re.search(r"miniz\.c v(\d+\.\d+)", text_of(os.path.join(s, "video", "miniz.h")))
    expect("SDL's miniz", m.group(1) if m else None, "1.15")
    hidapi_v = text_of(os.path.join(s, "hidapi", "VERSION")).strip()
    in_sdl = "inside SDL 3.4.8 (%s), %s"
    in_chdr = "inside libchdr (%s), %s"
    return {
        "sdl": ("SDL", "3.4.8 (commit d9d5536, tag release-3.4.8)", sdl_url,
                "window, keyboard, gamepads (statically linked)", "zlib", whole(os.path.join(sdl, "LICENSE.txt"))),
        "hidapi": ("hidapi (inside SDL)", hidapi_v, in_sdl % (sdl_url, "src/hidapi"),
                   "SDL's game-controller access; used under SDL's BSD option", "BSD-style",
                   whole(os.path.join(s, "hidapi", "LICENSE-bsd.txt"))),
        "stb_image": ("stb_image (inside SDL)", "2.30", in_sdl % (sdl_url, "src/video/stb_image.h"),
                      "SDL's image loading", "MIT or public domain",
                      tail_from(os.path.join(s, "video", "stb_image.h"),
                                "------------------------------------------------------------------------------\n"
                                "This software is available under 2 licenses")),
        "sdl_miniz": ("miniz (inside SDL; not libchdr's miniz below)", "1.15", in_sdl % (sdl_url, "src/video/miniz.h"),
                      "SDL's PNG writing", "public domain (Unlicense)",
                      tail_from(os.path.join(s, "video", "miniz.h"), "  This is free and unencumbered software")),
        "fdlibm": ("fdlibm-derived maths (SDL's libm)", "as bundled in SDL 3.4.8", in_sdl % (sdl_url, "src/libm"),
                   "SDL's maths functions", "Sun Microsystems permission notice",
                   between(os.path.join(s, "libm", "e_atan2.c"), " * Copyright (C) 1993 by Sun Microsystems", "preserved.")),
        "dlmalloc": ("dlmalloc (inside SDL)", "as bundled in SDL 3.4.8", in_sdl % (sdl_url, "src/stdlib/SDL_malloc.c"),
                     "SDL's allocator", "public domain (CC0)",
                     between(os.path.join(s, "stdlib", "SDL_malloc.c"), "  This is a version (aka dlmalloc)", "dl@cs.oswego.edu")),
        "sdl_gfx": ("SDL_gfx rotation (inside SDL)", "as bundled in SDL 3.4.8", in_sdl % (sdl_url, "src/video/SDL_rotate.c"),
                    "SDL's surface rotation", "zlib-style",
                    between(os.path.join(s, "video", "SDL_rotate.c"), "Copyright (C) 2001-2011  Andreas Schiffler", "ferzkopp dot net")),
        "yuv_rgb": ("yuv_rgb (inside SDL)", "as bundled in SDL 3.4.8", in_sdl % (sdl_url, "src/video/yuv2rgb"),
                    "SDL's YUV conversion", "BSD-3-Clause", whole(os.path.join(s, "video", "yuv2rgb", "LICENSE"))),
        "libchdr": ("libchdr", "commit 47d7941", chdr_url, "reads the player's CHD disc image", "BSD-3-Clause",
                    whole(os.path.join(chdr, "LICENSE.txt"))),
        "lzma": ("LZMA SDK (inside libchdr)", "26.02", in_chdr % (chdr_url, "deps/lzma-26.02"), "CHD LZMA decoding",
                 "public domain", whole(os.path.join(chdr, "deps", "lzma-26.02", "LICENSE"))),
        "miniz": ("miniz (inside libchdr)", "3.1.2", in_chdr % (chdr_url, "deps/miniz-3.1.2"), "CHD deflate decoding",
                  "MIT", between(os.path.join(chdr, "deps", "miniz-3.1.2", "miniz.c"), "/**", "*/")),
        "zstd": ("zstd decoder (inside libchdr)", "1.5.7", in_chdr % (chdr_url, "deps/zstd-1.5.7"),
                 "CHD zstd decoding (this disc does not use it)", "BSD-3-Clause (the BSD option of BSD and GPLv2)",
                 whole(os.path.join(ROOT, "third_party", "notices", "zstd-LICENSE.txt"))),
        "dr_flac": ("dr_flac (inside libchdr)", "0.13.4", in_chdr % (chdr_url, "include/dr_libs/dr_flac.h"),
                    "CHD FLAC decoding (the CD-DA tracks)", "public domain or MIT-0",
                    tail_from(flac_h, "=" * 79 + "\nALTERNATIVE 1")),
    }


def make_notices(build_dir):
    keys, libs = linked_sections(build_dir)
    sections = notice_sections()
    out = [FOLDER + ": licences of the third-party software inside supra.exe", "",
           "The port's own code is under the GNU General Public License version 3 (LICENSE in this folder).",
           "The components below are statically linked into supra.exe (the libraries of its link step: %s)."
           % ", ".join(sorted({l.replace("/", "\\").rsplit("\\", 1)[-1] for l in libs if l.replace("/", "\\").startswith("_deps\\")})),
           "Each text is the one the component ships with, except zstd's: libchdr's copy of zstd has no LICENSE file, so",
           "its section gives zstd's standard BSD text with the copyright line its header states.",
           "Tracy and PIX markers are compiled out of this build. SDL's source also holds headers and code for other",
           "systems that are not built for Windows. Microsoft Windows, Direct3D 12, DXGI and XAudio2 are used from the",
           "system and are not part of this download; the DXC shader compiler is a build tool only.", ""]
    for k in keys:
        if k not in sections:
            fail("no licence notice for the linked component %s" % k)
        title, version, source, used, licence, text = sections[k]
        if not text.strip():
            fail("no licence text could be read for " + title)
        out += [RULE, title, "Version: " + version, "Source: " + source, "Used for: " + used, "Licence: " + licence,
                RULE, "", text.rstrip(), ""]
    print("package: notices: " + ", ".join("%s %s" % (sections[k][0], sections[k][1]) for k in keys))
    return "\n".join(out)


# --- assembly ----------------------------------------------------------------------------------------------------

def crlf(text):
    return text.replace("\r\n", "\n").replace("\n", "\r\n").encode("utf-8")


def check_identity():
    """The package's names must be the ones the update check asks for (src/host/port_identity.h): the folder and zip
    prefix kPackageName, the exe kExeName, the ini <kFileStem>.ini. Hornet's renamed by hand and drifted (its 2d36517)."""
    text = open(os.path.join(ROOT, "src", "host", "port_identity.h"), encoding="utf-8").read()

    def value(name):
        m = re.search(r'\b%s\s*=\s*"([^"]*)"' % name, text)
        if not m:
            fail("no %s in src/host/port_identity.h" % name)
        return m.group(1)

    want = {"kPackageName": FOLDER, "kExeName": next((f for f in FILES if f.endswith(".exe")), ""),
            "kFileStem": next((f[:-4] for f in FILES if f.endswith(".ini")), "")}
    wrong = ["%s is %r in port_identity.h, %r here" % (k, value(k), v) for k, v in want.items() if value(k) != v]
    if wrong:
        fail("scripts/package.py and src/host/port_identity.h disagree: " + "; ".join(wrong))


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--preset", default="msvc-release")
    args = ap.parse_args()
    check_identity()
    exe_path = os.path.join(ROOT, "local", "build", args.preset, "src", "app", "supra.exe")
    if not os.path.isfile(exe_path):
        fail("%s is missing: build first (scripts\\package.cmd does)" % exe_path)
    exe = open(exe_path, "rb").read()

    imports = pe_imports(exe)
    print("package: supra.exe imports " + ", ".join(sorted(set(imports))))
    foreign = sorted(set(imports) - ALLOWED_IMPORTS)
    if foreign:
        fail("supra.exe imports DLLs that are not on the system list (they would have to ship): " + ", ".join(foreign))

    dist = os.path.join(ROOT, "local", "dist")
    out = os.path.join(dist, FOLDER)
    os.makedirs(dist, exist_ok=True)
    tmp_ini = os.path.join(dist, "default.ini.tmp")
    r = subprocess.run([exe_path, "default-settings", tmp_ini], capture_output=True, text=True)
    if r.returncode != 0:
        fail("supra default-settings failed: " + r.stderr.strip())
    ini = open(tmp_ini, "rb").read()
    os.remove(tmp_ini)

    commit = git("rev-parse", "--short=10", "HEAD") or "unknown"
    if git("status", "--porcelain", "--untracked-files=no"):
        commit += "+modified"
    # The release number (src/app/version.h): the zip's name, which the update check takes (Stratos D0008).
    vh = open(os.path.join(ROOT, "src", "app", "version.h"), encoding="utf-8").read()
    m = re.search(r'#define \w+_VERSION_TEXT "([0-9]+\.[0-9]+\.[0-9]+)"', vh)
    if not m:
        fail("no <PORT>_VERSION_TEXT in src/app/version.h")
    version = m.group(1)
    readme = (open(os.path.join(TEMPLATES, "README.txt"), encoding="utf-8").read().replace("{commit}", commit)
              .replace("{port}", FOLDER).replace("{version}", version))
    packed = {
        "LICENSE": crlf(open(os.path.join(ROOT, "LICENSE"), encoding="utf-8").read()),
        "README.txt": crlf(readme),
        "supra.exe": exe,
        "supra.ini": crlf(ini.decode("utf-8")),
        "THIRD_PARTY_NOTICES.txt": crlf(make_notices(os.path.join(ROOT, "local", "build", args.preset))),
    }
    assert sorted(packed) == sorted(FILES)
    for name, blob in packed.items():
        if name != "supra.exe":
            for m in PERSONAL_MARKERS:
                if m.lower() in blob.lower():
                    fail("%s names a personal path (%r)" % (name, m))
    check_no_game_data(packed)

    if os.path.isdir(out):
        shutil.rmtree(out)
    os.makedirs(out)
    for name, blob in packed.items():
        with open(os.path.join(out, name), "wb") as f:
            f.write(blob)
    zip_path = os.path.join(dist, "%s-%s-win64.zip" % (FOLDER, version))
    tmp_zip = zip_path + ".tmp"
    with zipfile.ZipFile(tmp_zip, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for name in sorted(packed):
            info = zipfile.ZipInfo(FOLDER + "/" + name, FIXED_TIME)
            info.compress_type = zipfile.ZIP_DEFLATED
            info.external_attr = 0o644 << 16
            z.writestr(info, packed[name], compresslevel=9)
    with zipfile.ZipFile(tmp_zip) as z:
        names = sorted(z.namelist())
        if names != sorted(FOLDER + "/" + n for n in FILES):
            fail("the zip holds %s" % names)
        for n in FILES:
            if z.read(FOLDER + "/" + n) != packed[n]:
                fail("the zip's %s differs from what was packed" % n)
    os.replace(tmp_zip, zip_path)
    print("package: %s (commit %s)" % (os.path.relpath(out, ROOT), commit))
    with zipfile.ZipFile(zip_path) as z:
        for i in z.infolist():
            print("package:   %-22s %10d bytes" % (i.filename, i.file_size))
    print("package: %s %d bytes" % (os.path.relpath(zip_path, ROOT), os.path.getsize(zip_path)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
