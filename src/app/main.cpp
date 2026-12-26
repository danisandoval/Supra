// supra.exe: the disc tools and boot check (from the kit). Reads the owner's CHD at run time; nothing from the disc is
// built in.
//   supra info                 tracks (with the CD block's FAD ranges) and the data track's file count
//   supra ls                   ISO9660 files: lba, size, path
//   supra sha1 <file|track:N>  SHA-1 of a file, or of track N as raw .bin bytes
//   supra extract <file> <out> copy one file out of the image
//   supra boot                 load IP.BIN and the first program file as the BIOS does (src/sat/bios.h) and print
//                            the IP.BIN header: the game's identity, its first program and where it loads
//   supra run --fields N [--out DIR] [--dump-at F[,F...]] [--input FILE.inp [--input-offset K]] [--saveram FILE]
//                            [--trace-calls 1] [--scene ADDR:SIZE,...] [--wav FILE.wav] [--tick 30|60]
//                            [--full-step 1]  (the logic rate, game/rate.h: 30 by default, the oracle's)
//                            --wav writes the run's mixed sound (the sound driver and the CD-DA, src/app/
//                            audio_record.h) and FILE.wav.cmds.tsv, the sound commands the driver took by field.
//                            runs the ported game headless for N fields (always give N). --out gets scenes.tsv (each
//                            change of the scene and step words 0x06006200 / 0x06006204, as the oracle's
//                            run_trace.ps1 -Scene "06006200:4,06006204:4" logs them: "scene/step"; --scene names
//                            other words, sizes 1, 2 or 4, in the oracle's -Scene format) and
//                            wramh_<field>.bin / wraml_<field>.bin at each dump field, for tools/oracle/compare.py,
//                            with vdp1_ (VDP1 RAM), vdp2_, cram_, vdp2regs_ (after the field's vblank-in) and
//                            vdp2disp_, cramdisp_, vdp2regsdisp_ (latched at its vblank-out), as Stratos's run.
//                            The backup memories start from --saveram (default local/oracle/saveram/baseline.bin,
//                            the oracle's; --saveram-out FILE writes their image at the run's end; --pads-in /
//                            --pads-out FILE read and write the saves' odd-step pads, play's supra.pads,
//                            game/lib.h). --input plays
//                            an oracle input script on the pads (script frame = field + --input-offset K, default
//                            0; with --input-align ORACLE/scenes.tsv the script frame follows the oracle's events
//                            instead: the n-th entry into a state lines up with the oracle's n-th,
//                            src/app/input_script.h EventClock; a frame played again starts no new press; the
//                            run's --scene must match the oracle run's -Scene). --input-delay N plays the script N
//                            frames late (frame - N): a race's presses line up with its cars, not its go event,
//                            when the two are apart (Supra: 3, the race's 2-field port lag plus the oracle's pad
//                            latch; D0004). --poke-at
//                            STATE=ADDR:SIZE=VALUE (repeatable; a gate's test aid
//                            past an accepted timing debt, B0005) sets a word to the oracle's value when the port
//                            first enters STATE. --watch ADDR:SIZE,... logs each change of those words to
//                            watch.tsv; --counter ADDR:SIZE[@PREFIX] makes each change of the game's pass counter
//                            (Supra: 0x060425D4) in a state starting with PREFIX an --input-align event, logged to
//                            counters.tsv (trace.lua's SPE_TRACE_COUNTER; docs/debts/B0008).
//                            --pairtest F (with --out; a 30 Hz run): from field F, at each race frame point (scene 1
//                            step 5, the main loop's wait returned), one full 30 Hz tick against the one-field loop's
//                            two half steps (sub-steps 0 and 1, as --tick 60) from the same snapshot and pads; the
//                            player's car record word by word: |half - full| / |full - start| (median, 90%), positions
//                            within 1/256 unit, DIR/pairtest.tsv (src/app/pairtest.h; Stratos D0007 check 3).
//                            --pairtest-whole 1: whole ticks in both runs (the tool's zero test: every ratio 0);
//                            --pairtest-double 1: the second run two whole ticks (the one-field loop, every helper
//                            the identity: the unconverted game at 60; a negative control, ratios about 1).
//                            --pairtest-car N: car record N (a computer car past the players: its object's words).
//   supra vdp1 <vdp1.bin> <out.bin> [--erase WORD]
//                            draws a VDP1 RAM image's command list (a port or oracle dump) into a framebuffer, 512 x
//                            256 big-endian words like the oracle's vdp1fb_ dump (tools/oracle/vdp1batch.py)
//   supra compose <vdp2regs.bin> <vdp2.bin> <cram.bin> <out.ppm> [--vdp1 <vdp1.bin> | --fb <vdp1fb.bin> <N>]
//                            [--no-offset] [--hw]
//                            renders a VDP2 snapshot from files, the sprite layer from a VDP1 RAM image or buffer N of
//                            an oracle framebuffer dump (tools/oracle/screens.py). Both from Stratos's app; no disc.
// Every disc command takes --disc <path.chd>; otherwise SPE_DISC, otherwise the first .chd in local/ of the current
// folder or of a parent of the exe's folder.
//
//   supra [play] [--settings FILE] [--save FILE] [--saveram SEED] [--scale N] [--window WxH] [--fullscreen on|off]
//                            [--resolution original|Nx|window] [--frame-log FILE] [--fields N] [--unpaced] [--mute]
//                            [--input FILE.inp [--input-offset K | --input-align ORACLE/scenes.tsv [--scene ...]]
//                            [--input-delay N]] [--autodrive [TUNING]] [--debug-win]
//                            [--out DIR --shot-at F,... --ram-at F,...]
//                            the game in a window (D0006): no arguments plays, full screen by default, errors in a
//                            message box. supra.ini (beside the exe) and supra.sav (the saves) beside it.
//   supra default-settings <file> writes the settings file play makes, with its comments.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <windows.h>
#include <dbghelp.h>
#pragma comment(lib, "dbghelp.lib")

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "app/audio_record.h"
#include "app/autodrive.h"
#include "app/debug_win.h"
#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/input_script.h"
#include "app/pairtest.h"
#include "app/presenter.h"
#include "app/update_launch.h"
#include "cd/sha1.h"
#include "core/crash.h"
#include "core/profile.h"
#include "host/atomic_file.h"
#include "host/disc_locate.h"
#include "host/frame_log.h"
#include "host/port_identity.h"
#include "app/settings_menu.h"
#include "host/settings.h"
#include "host/update_install.h"
#include "game/game.h"
#include "game/lib.h"
#include "game/wide.h"
#include "gfx/renderer.h"
#include "sat/bios.h"
#include "sat/devices.h"
#include "sat/machine.h"
#include "snd/stckssd.h"

namespace fs = std::filesystem;
using namespace spe::cd;

namespace {

fs::path exe_dir() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path();
}

// The first .chd (by name) in `dir`/local, or empty.
fs::path chd_in_local(const fs::path& dir) {
    std::error_code ec;
    const fs::path local = dir / "local";
    if (!fs::is_directory(local, ec)) return {};
    std::vector<fs::path> found;
    for (const auto& e : fs::directory_iterator(local, ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) return {};
    std::sort(found.begin(), found.end());
    return found.front();
}

std::string find_disc(const std::string& given) {
    if (!given.empty()) return given;
    if (const char* env = std::getenv("SPE_DISC"); env && *env) return env;
    if (fs::path p = chd_in_local(fs::current_path()); !p.empty()) return p.string();
    for (fs::path dir = exe_dir(); !dir.empty() && dir != dir.root_path(); dir = dir.parent_path())
        if (fs::path p = chd_in_local(dir); !p.empty()) return p.string();
    return {};
}

// run --watch-write: each write that touches the watched range, with the field, the value, the last calls through
// code addresses and the host call stack (names from the exe's PDB). A debug aid for "what writes this byte".
void report_watch_write(std::uint32_t a, int size, std::uint32_t v) {
    static bool sym_ready = false;
    const HANDLE process = GetCurrentProcess();
    if (!sym_ready) {
        SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
        SymInitialize(process, nullptr, TRUE);
        sym_ready = true;
    }
    spe::sat::Machine& m = spe::sat::machine();
    std::fprintf(stderr, "[watch-write] field %llu: w%d %08X = %X; calls:%s\n", (unsigned long long)m.field, size * 8, a,
                 v, m.recent_calls().c_str());
    void* frames[12];
    const USHORT n = CaptureStackBackTrace(1, 12, frames, nullptr);
    alignas(SYMBOL_INFO) char buf[sizeof(SYMBOL_INFO) + 256];
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(buf);
    for (USHORT i = 0; i < n; ++i) {
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 disp = 0;
        const DWORD64 addr = reinterpret_cast<DWORD64>(frames[i]);
        if (SymFromAddr(process, addr, &disp, sym)) {
            IMAGEHLP_LINE64 line{};
            line.SizeOfStruct = sizeof line;
            DWORD ldisp = 0;
            if (SymGetLineFromAddr64(process, addr, &ldisp, &line))
                std::fprintf(stderr, "    %s+0x%llx (%s:%lu)\n", sym->Name, (unsigned long long)disp, line.FileName,
                             line.LineNumber);
            else
                std::fprintf(stderr, "    %s+0x%llx\n", sym->Name, (unsigned long long)disp);
        } else {
            std::fprintf(stderr, "    %p\n", frames[i]);
        }
    }
}

int usage() {
    std::fputs("usage: supra [--disc <path.chd>] [play [--settings FILE] [--save FILE] [--saveram SEED] [--scale N]\n"
               "                 [--window WxH] [--fullscreen on|off] [--resolution original|Nx|window] [--frame-log FILE]\n"
               "                 [--fields N] [--unpaced] [--mute] [--input FILE.inp [--input-offset K |\n"
               "                 --input-align ORACLE/scenes.tsv [--scene ADDR:SIZE,...]] [--input-delay N]]\n"
               "                 [--autodrive [TUNING]] [--debug-win] [--out DIR --shot-at F,... --ram-at F,...]]\n"
               "                 [--music game|SONG] [--bonus earned|all] [--event off|christmas|valentine|april]\n"
               "                 [--detail best|game]\n"
               "                 [--settings-shot F [--settings-row N] [--settings-shot-out FILE]]\n"
               "       supra default-settings <file>\n"
               "       supra [--disc <path.chd>] info | ls | sha1 <file|track:N> | extract <file> <out> | boot\n"
               "       supra run --fields N [--out DIR] [--dump-at F,...] [--input FILE.inp [--input-offset K |\n"
               "                 --input-align ORACLE/scenes.tsv] [--input-delay N]] [--poke-at STATE=ADDR:SIZE=VALUE]\n"
               "                 [--tick 30|60] [--full-step 1] [--debug-win 1]\n"
               "                 [--saveram FILE] [--saveram-out FILE] [--pads-in FILE] [--pads-out FILE]\n"
               "                 [--trace-calls 1] [--scene ADDR:SIZE,...]\n"
               "                 [--watch ADDR:SIZE,...]\n"
               "                 [--counter ADDR:SIZE[@PREFIX]] [--watch-write ADDR[:SIZE]] [--wav FILE.wav]\n"
               "                 [--pairtest F [--pairtest-whole 1 | --pairtest-double 1] [--pairtest-car N]]\n"
               "       supra vdp1 <vdp1.bin> <out.bin> [--erase WORD]\n"
               "       supra compose <vdp2regs.bin> <vdp2.bin> <cram.bin> <out.ppm> [--vdp1 <vdp1.bin> | --fb "
               "<vdp1fb.bin> <N>] [--no-offset] [--hw]\n",
               stderr);
    return 2;
}

// Started by a double click (the console is the exe's own): errors go to a message box too (D0006).
bool g_message_boxes = false;

bool console_is_own() {
    DWORD ids[2];
    return GetConsoleProcessList(ids, 2) <= 1;
}

int fail(const std::string& msg) {
    std::fprintf(stderr, "supra: %s\n", msg.c_str());
    if (g_message_boxes) MessageBoxA(nullptr, msg.c_str(), spe::host::kPortName, MB_OK | MB_ICONERROR);
    return 1;
}

int track_sha1(ChdDisc& disc, int number) {
    for (const Track& t : disc.tracks()) {
        if (t.number != number) continue;
        Sha1 h;
        std::uint8_t raw[kRawSectorBytes];
        for (std::uint32_t i = 0; i < t.frames; ++i) {
            if (!disc.read_track_raw(t, i, raw)) return fail(disc.last_error());
            h.update(raw);
        }
        std::printf("%s  track%02d.bin\n", h.finish_hex().c_str(), number);
        return 0;
    }
    return fail("no track " + std::to_string(number));
}

using spe::game::fill_toc;

std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::size_t at = 0;
    for (;;) {
        const std::size_t next = s.find(sep, at);
        out.push_back(s.substr(at, next == std::string::npos ? std::string::npos : next - at));
        if (next == std::string::npos) return out;
        at = next + 1;
    }
}

void write_file(const fs::path& path, const std::uint8_t* data, std::size_t size) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(data), std::streamsize(size));
}

// The file's bytes, padded with zeros to at least `min_size`; empty when it cannot be read.
std::vector<std::uint8_t> read_all(const std::string& path, std::size_t min_size) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    std::vector<std::uint8_t> v((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (v.size() < min_size) v.resize(min_size, 0);
    return v;
}

// `compose` (the header above; Stratos's src/app/main.cpp): a VDP2 snapshot from files, with a sprite layer.
int compose(const std::vector<std::string>& args) {
    if (args.size() < 5) return usage();
    auto regs = read_all(args[1], 0x120);
    const auto vram = read_all(args[2], 0x80000), cram = read_all(args[3], 0x1000);
    if (regs.empty() || vram.empty() || cram.empty()) return fail("cannot read the snapshot files");
    std::vector<std::uint8_t> vdp1;
    std::vector<std::uint16_t> fb_words;
    bool hardware = false;
    for (std::size_t i = 5; i < args.size(); ++i) {
        if (args[i] == "--no-offset") regs[0x110] = regs[0x111] = 0;
        else if (args[i] == "--vdp1" && i + 1 < args.size()) vdp1 = read_all(args[++i], 0x80000);
        else if (args[i] == "--fb" && i + 2 < args.size()) {
            // An oracle framebuffer dump (trace.lua's vdp1fb_<O>.bin: two 512 x 256 buffers, big-endian words).
            const auto both = read_all(args[i + 1], 0x80000);
            const std::size_t n = std::stoul(args[i + 2]);
            i += 2;
            if (both.empty() || n > 1) return fail("cannot read the framebuffer dump");
            fb_words.resize(512 * 256);
            for (std::size_t w = 0; w < fb_words.size(); ++w)
                fb_words[w] = std::uint16_t(both[n * 0x40000 + 2 * w] << 8 | both[n * 0x40000 + 2 * w + 1]);
        }
        else if (args[i] == "--hw") hardware = true;
        else return usage();
    }
    std::string error;
    auto renderer = spe::gfx::Renderer::create(!hardware, error);
    if (!renderer) return fail(error);
    std::vector<std::uint16_t> fb = fb_words;
    if (!vdp1.empty() && !renderer->draw_vdp1({vdp1.data(), 0}, fb, error)) return fail(error);
    spe::gfx::Image image;
    const spe::gfx::Vdp2View view{regs.data(), vram.data(), cram.data(), fb.empty() ? nullptr : fb.data()};
    if (!renderer->compose(view, image, error)) return fail(error);
    if (!spe::gfx::write_ppm(args[4], image)) return fail("cannot write " + args[4]);
    return 0;
}

// `vdp1` (the header above; Stratos's src/app/main.cpp): a VDP1 RAM image's list drawn into a framebuffer file.
int vdp1(const std::vector<std::string>& args) {
    if (args.size() < 3) return usage();
    const auto vram = read_all(args[1], 0x80000);
    if (vram.empty()) return fail("cannot read " + args[1]);
    std::uint16_t erase = 0;
    for (std::size_t i = 3; i < args.size(); ++i) {
        if (args[i] == "--erase" && i + 1 < args.size()) erase = std::uint16_t(std::stoul(args[++i], nullptr, 0));
        else return usage();
    }
    std::string error;
    auto renderer = spe::gfx::Renderer::create(true, error);
    if (!renderer) return fail(error);
    std::vector<std::uint16_t> fb;
    int prims = 0;
    if (!renderer->draw_vdp1({vram.data(), erase}, fb, error, &prims)) return fail(error);
    std::vector<std::uint8_t> out(fb.size() * 2);
    for (std::size_t i = 0; i < fb.size(); ++i) {
        out[2 * i] = std::uint8_t(fb[i] >> 8);
        out[2 * i + 1] = std::uint8_t(fb[i]);
    }
    write_file(args[2], out.data(), out.size());
    std::printf("vdp1: %d primitives\n", prims);
    return 0;
}

// `run` (the header above): the ported game headless, after Hornet's src/app/main.cpp run without its measuring aids.
int run(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args) {
    std::uint64_t fields = 0;
    fs::path out;
    std::vector<std::uint64_t> dump_at;
    std::string saveram = "local/oracle/saveram/baseline.bin";  // the oracle's pinned save RAM (CLAUDE.md)
    std::string saveram_out;  // --saveram-out: the save-RAM image at the run's end (the oracle's written-back file)
    std::string pads_in, pads_out;  // --pads-in / --pads-out: the saves' odd-step pad side file (play's supra.pads)
    spe::app::InputScript input;
    std::int64_t input_offset = 0;
    std::int64_t input_delay = 0;  // --input-delay
    std::int64_t input_played = -1;           // the latest script frame played
    constexpr std::int64_t kReplayWindow = 32;  // the longest step back taken as a replay of played frames
    std::array<std::uint16_t, 2> input_held{};  // the script's buttons played last field
    spe::app::EventClock align;  // --input-align
    struct SceneWord {
        std::uint32_t addr, size;
    };
    // --poke-at STATE=ADDR:SIZE=VALUE (repeatable): a test aid for a gate past an accepted timing debt (B0005): when the
    // port first enters STATE, the word is set to the oracle's value at its own entry, before the next field runs.
    struct Poke {
        std::string state;
        std::uint32_t addr, size, value;
        bool done = false;
    };
    std::vector<Poke> pokes;
    // --debug-win 1: each race won at the player's first finish-line crossing (app/debug_win.h, D0007); off by default.
    std::unique_ptr<spe::app::DebugWin> debug_win;
    std::vector<SceneWord> scene_words{{spe::game::kSceneWord, 4}, {spe::game::kStepWord, 4}};
    std::string wav;  // --wav
    // --watch ADDR:SIZE,... : watch.tsv in --out logs each change of these words (field, address, value), as
    // trace.lua's SPE_TRACE_WATCH does for the oracle.
    struct Watch {
        std::uint32_t addr, size, last = 0;
        bool seen = false;
    };
    std::vector<Watch> watches;
    // --counter ADDR:SIZE[@PREFIX]: the game's pass counter. Each change while the scene state starts with PREFIX is an
    // --input-align event keyed "pass@<value hex>", as trace.lua's counters.tsv (SPE_TRACE_COUNTER), so a script stays
    // in step pass by pass where the oracle's pass outlasts two fields (B0008). The value, not the passes since a
    // state's entry: the oracle's dump can see a state one pass late (the heat's go). Needs the counter equal on both
    // sides (the race gates' --poke-at); EventClock takes such an anchor only when it moves the offset by a few frames.
    SceneWord counter{0, 0};
    std::string counter_prefix;
    const auto read_word = [](spe::sat::Machine& mm, std::uint32_t addr, std::uint32_t size) -> std::uint32_t {
        return size == 1 ? mm.mem.r8(addr) : size == 2 ? mm.mem.r16(addr) : mm.mem.r32(addr);
    };
    spe::sat::Machine& m = spe::sat::machine();
    spe::app::PairTest pair;  // --pairtest (src/app/pairtest.h)
    for (std::size_t i = 1; i + 1 < args.size(); i += 2) {
        const std::string& k = args[i];
        const std::string& v = args[i + 1];
        if (k == "--fields") fields = std::strtoull(v.c_str(), nullptr, 10);
        else if (k == "--out") out = v;
        else if (k == "--saveram") saveram = v;
        else if (k == "--saveram-out") saveram_out = v;
        else if (k == "--pads-in") pads_in = v;
        else if (k == "--pads-out") pads_out = v;
        else if (k == "--input") {
            // A later --input replaces an earlier one (compare.py passes the oracle's script, then --port-args may
            // name the port's own, e.g. one without the skipped clock check).
            input = {};
            if (std::string error; !spe::app::load_input_script(v, input, error)) return fail(error);
        } else if (k == "--input-offset") input_offset = std::strtoll(v.c_str(), nullptr, 10);
        else if (k == "--input-delay") input_delay = std::strtoll(v.c_str(), nullptr, 10);
        else if (k == "--debug-win") {
            if (v != "0") debug_win = std::make_unique<spe::app::DebugWin>();
        }
        else if (k == "--input-align") {
            if (std::string error; !align.load(v, error)) return fail(error);
        } else if (k == "--poke-at") {
            const auto parts = split(v, '=');
            if (parts.size() != 3) return usage();
            const auto colon = parts[1].find(':');
            if (colon == std::string::npos) return usage();
            Poke p{parts[0], std::uint32_t(std::stoul(parts[1].substr(0, colon), nullptr, 16)),
                   std::uint32_t(std::stoul(parts[1].substr(colon + 1))), std::uint32_t(std::stoul(parts[2], nullptr, 0))};
            if (p.size != 1 && p.size != 2 && p.size != 4) return usage();
            pokes.push_back(p);
        }
        else if (k == "--wav") wav = v;
        else if (k == "--tick") {  // the logic rate (game/rate.h): 30 (the default, the oracle's) or 60
            if (v != "30" && v != "60") return usage();
            m.rate.tick = std::uint8_t(std::stoi(v));
        } else if (k == "--full-step") m.rate.full_step = v == "1";  // the one-field loop, every helper the identity
        else if (k == "--pairtest") pair.from = std::max<std::uint64_t>(1, std::strtoull(v.c_str(), nullptr, 10));
        else if (k == "--pairtest-whole") pair.whole = v == "1";
        else if (k == "--pairtest-double") pair.twice = v == "1";
        else if (k == "--pairtest-car") pair.car = std::uint32_t(std::strtoul(v.c_str(), nullptr, 10));
        else if (k == "--dump-at")
            for (const std::string& f : split(v, ',')) dump_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        else if (k == "--trace-calls") m.trace_calls = v == "1";
        else if (k == "--watch") {
            for (const std::string& w : split(v, ',')) {
                const auto colon = w.find(':');
                const std::uint32_t size = colon == std::string::npos ? 4 : std::uint32_t(std::stoul(w.substr(colon + 1)));
                if (size != 1 && size != 2 && size != 4) return usage();
                watches.push_back({std::uint32_t(std::stoul(w.substr(0, colon), nullptr, 16)), size});
            }
        } else if (k == "--watch-write") {
            // ADDR[:SIZE]: report every write touching these bytes (stderr; report_watch_write).
            const auto colon = v.find(':');
            const std::uint32_t size = colon == std::string::npos ? 1 : std::uint32_t(std::stoul(v.substr(colon + 1)));
            m.mem.watch_lo = spe::sat::Memory::physical(std::uint32_t(std::stoul(v.substr(0, colon), nullptr, 16)));
            m.mem.watch_hi = m.mem.watch_lo + size - 1;
            m.mem.on_watch_write = report_watch_write;
        } else if (k == "--counter") {
            const auto at = v.find('@');
            const std::string word = v.substr(0, at);
            if (at != std::string::npos) counter_prefix = v.substr(at + 1);
            const auto colon = word.find(':');
            counter.size = colon == std::string::npos ? 4 : std::uint32_t(std::stoul(word.substr(colon + 1)));
            if (counter.size != 1 && counter.size != 2 && counter.size != 4) return usage();
            counter.addr = std::uint32_t(std::stoul(word.substr(0, colon), nullptr, 16));
        }
        else if (k == "--scene") {
            scene_words.clear();
            for (const std::string& w : split(v, ',')) {
                const auto colon = w.find(':');
                const std::uint32_t size = colon == std::string::npos ? 4 : std::uint32_t(std::stoul(w.substr(colon + 1)));
                if (size != 1 && size != 2 && size != 4) return usage();
                scene_words.push_back({std::uint32_t(std::stoul(w.substr(0, colon), nullptr, 16)), size});
            }
        } else return usage();
    }
    if (args.size() % 2 == 0 || fields == 0) return usage();
    align.set_delay(input_delay);
    if (std::string error; !spe::game::bup_load_image(saveram, error)) return fail(error);
    if (!pads_in.empty() && !spe::game::bup_side_read(pads_in)) return fail(pads_in + ": not a pad side file");
    m.stop_at_field = fields;
    std::FILE* scenes = nullptr;
    if (!out.empty()) {
        fs::create_directories(out);
        scenes = std::fopen((out / "scenes.tsv").string().c_str(), "w");
        if (!scenes) return fail("cannot write " + (out / "scenes.tsv").string());
        std::fputs("frame\told\tnew\n", scenes);
    }
    // --wav: the mixed sound, and the sound commands the driver took (field, command) for FILE.wav.cmds.tsv.
    std::unique_ptr<spe::app::AudioRecorder> recorder;
    static std::vector<std::pair<std::uint64_t, std::uint32_t>> sound_commands;
    if (!wav.empty()) {
        recorder = std::make_unique<spe::app::AudioRecorder>(disc);
        if (std::string error; !recorder->open(wav, error)) return fail(error);
        sound_commands.clear();
        spe::snd::Stckssd::on_command = [](std::uint32_t c) {
            sound_commands.push_back({spe::sat::machine().field, c});
        };
    }
    std::FILE* watch_file = nullptr;
    std::FILE* counters = nullptr;
    if (!out.empty() && !watches.empty()) {
        watch_file = std::fopen((out / "watch.tsv").string().c_str(), "w");
        if (!watch_file) return fail("cannot write " + (out / "watch.tsv").string());
        std::fputs("frame\taddress\tvalue\n", watch_file);
    }
    if (!out.empty() && counter.size) {
        counters = std::fopen((out / "counters.tsv").string().c_str(), "w");
        if (!counters) return fail("cannot write " + (out / "counters.tsv").string());
        std::fputs("frame\tkey\n", counters);
    }
    std::uint32_t counter_last = 0;
    bool have_state = false;
    std::string last_state;
    std::unique_ptr<spe::gfx::Renderer> picture;  // made at the first --dump-at field
    // Pads for the field about to run, from the script's oracle frame.
    const auto set_pads = [&](spe::sat::Machine& mm) {
        if (input.frames.empty()) return;
        const std::int64_t frame = (align.loaded() ? align.oracle_frame(mm.field) : std::int64_t(mm.field) + input_offset) -
                                   input_delay;
        std::array<std::uint16_t, 2> pads = input.at(std::uint64_t(std::max<std::int64_t>(0, frame)));
        // A state event can move the clock back over frames already played (the port entered the state a few
        // fields later after a press than the oracle did): those frames keep a held button held but start no
        // new press, or the press acts twice (to_vs.inp: the longitude's Start replayed through nationality
        // and "Are you sure?" in 8 fields). A button so released stays released while the script holds it on.
        // Only a short step back is a replay: a long one means an earlier anchor matched a later oracle event
        // (to_replay.inp: the replay's own states), and the script restarts from the new frame.
        if (input_played - frame > kReplayWindow) input_played = frame - 1;
        if (frame <= input_played) {
            for (std::size_t p = 0; p < pads.size(); ++p) pads[p] &= input_held[p];
        } else {
            const auto before = input.at(std::uint64_t(std::max<std::int64_t>(0, input_played)));
            for (std::size_t p = 0; p < pads.size(); ++p) pads[p] &= std::uint16_t(input_held[p] | ~before[p]);
            input_played = frame;
        }
        input_held = pads;
        if (align.loaded() && !pair.busy()) align.pass_pads(mm.field, pads);  // the oracle's next pass's buttons
        mm.pad = pads;
    };
    // --pairtest: the script's replay state goes back with each snapshot, so every run from it gets the same pads.
    std::int64_t pair_played = -1;
    std::array<std::uint16_t, 2> pair_held{};
    if (pair.on()) {
        if (out.empty()) return fail("run: --pairtest needs --out");
        if (m.rate.tick != 30 || m.rate.full_step) return fail("run: --pairtest runs at --tick 30");
        if (std::string error; !pair.open(out, error)) return fail(error);
        pair.save_host = [&] { pair_played = input_played, pair_held = input_held; };
        pair.load_host = [&] { input_played = pair_played, input_held = pair_held; };
        pair.set_pads = set_pads;
    }
    m.on_field = [&](spe::sat::Machine& mm) {
        if (pair.on()) {
            pair.install(mm);
            if (pair.busy()) {  // the pair test's own steps: their pads only
                set_pads(mm);
                return;
            }
        }
        if (recorder) recorder->field(mm);
        std::string state;
        for (const SceneWord& w : scene_words) {
            char part[12];
            const std::uint32_t v = w.size == 1 ? mm.mem.r8(w.addr) : w.size == 2 ? mm.mem.r16(w.addr) : mm.mem.r32(w.addr);
            std::snprintf(part, sizeof part, "%0*x", int(w.size * 2), v);
            if (!state.empty()) state += '/';
            state += part;
        }
        if (!have_state || state != last_state) {
            if (scenes) {
                std::fprintf(scenes, "%llu\t%s\t%s\n", (unsigned long long)mm.field,
                             have_state ? last_state.c_str() : "-", state.c_str());
                std::fflush(scenes);
            }
            have_state = true;
            last_state = state;
            if (align.loaded()) align.port_state(state, mm.field);
            for (Poke& p : pokes) {
                if (p.done || p.state != state) continue;
                p.done = true;
                if (p.size == 1) mm.mem.w8(p.addr, std::uint8_t(p.value));
                else if (p.size == 2) mm.mem.w16(p.addr, std::uint16_t(p.value));
                else mm.mem.w32(p.addr, p.value);
            }
        }
        if (debug_win) debug_win->field(mm.mem);
        if (counter.size) {
            const std::uint32_t v = read_word(mm, counter.addr, counter.size);
            if (v != counter_last && state.rfind(counter_prefix, 0) == 0) {
                char key[24];
                std::snprintf(key, sizeof key, "%s%x", spe::app::EventClock::kPassPrefix, v);
                if (counters) std::fprintf(counters, "%llu\t%s\n", (unsigned long long)mm.field, key);
                if (align.loaded()) align.port_state(key, mm.field);
            }
            counter_last = v;
        }
        if (watch_file) {
            for (Watch& w : watches) {
                const std::uint32_t v = read_word(mm, w.addr, w.size);
                if (w.seen && v == w.last) continue;
                w.seen = true;
                w.last = v;
                std::fprintf(watch_file, "%llu\t%08x\t%x\n", (unsigned long long)mm.field, w.addr, v);
            }
        }
        set_pads(mm);
        if (!out.empty() && std::find(dump_at.begin(), dump_at.end(), mm.field) != dump_at.end()) {
            const std::string n = std::to_string(mm.field);
            write_file(out / ("wramh_" + n + ".bin"), mm.mem.wram_h.data(), mm.mem.wram_h.size());
            write_file(out / ("wraml_" + n + ".bin"), mm.mem.wram_l.data(), mm.mem.wram_l.size());
            const auto put = [&](const char* name, const std::vector<std::uint8_t>& v) {
                write_file(out / (name + n + ".bin"), v.data(), v.size());
            };
            put("vdp1_", mm.mem.vdp1_vram);
            put("vdp2_", mm.mem.vdp2_vram);
            put("cram_", mm.mem.vdp2_cram);
            put("vdp2regs_", mm.mem.device_at(0x05F80000)->regs());
            put("vdp1regs_", mm.mem.device_at(0x05D00000)->regs());
            put("soundram_", mm.mem.sound_ram);
            {  // the sound chip as the driver programmed it (snd::Driver::chip(), 0x1000 register bytes)
                std::vector<std::uint8_t> scsp(0x1000);
                for (std::uint32_t r = 0; r < 0x1000; ++r) scsp[r] = mm.sound.chip().read8(r);
                put("scsp_", scsp);
            }
            // The VDP2 state this field's picture shows: latched at its vblank-out (sat::Machine::display).
            put("vdp2disp_", mm.display.vram);
            put("cramdisp_", mm.display.cram);
            put("vdp2regsdisp_", mm.display.regs);
            // The field's picture for screens.py: the framebuffer the VDP2 shows (the VDP1 list as it was when that
            // frame's drawing started, sat::Vdp1Device::shown, as Stratos's presenter draws it) over the latched VDP2
            // state, by the software renderer.
            std::string error;
            if (!picture) picture = spe::gfx::Renderer::create(true, error);
            std::vector<std::uint16_t> fb;
            spe::gfx::Image image;
            const auto* dev = dynamic_cast<spe::sat::Vdp1Device*>(mm.mem.device_at(0x05D00000));
            const bool drawn = dev && !dev->shown().vram.empty();
            if (!picture ||
                (drawn && !picture->draw_vdp1({dev->shown().vram.data(), dev->shown().erase_word}, fb, error)) ||
                !picture->compose({mm.display.regs.data(), mm.display.vram.data(), mm.display.cram.data(),
                                   drawn ? fb.data() : nullptr},
                                  image, error) ||
                !spe::gfx::write_ppm((out / ("frame_" + n + ".ppm")).string(), image))
                std::fprintf(stderr, "run: no picture at field %s: %s\n", n.c_str(), error.c_str());
        }
    };
    std::string error;
    const bool ok = spe::game::run_game(m, disc, iso, error);
    if (scenes) std::fclose(scenes);
    if (recorder) {
        spe::snd::Stckssd::on_command = nullptr;
        if (std::string werror; !recorder->close(werror)) return fail(werror);
        if (std::FILE* c = std::fopen((wav + ".cmds.tsv").c_str(), "w")) {
            std::fputs("field\tcommand\n", c);
            for (const auto& [field, command] : sound_commands)
                std::fprintf(c, "%llu\t%08X\n", (unsigned long long)field, command);
            std::fclose(c);
        }
        std::printf("run: %llu frames of sound to %s\n", (unsigned long long)recorder->frames(), wav.c_str());
    }
    if (!ok) return fail(error);
    if (!saveram_out.empty()) {
        // The image BizHawk writes back when a run ends (run_trace.ps1 -SaveRamOut), byte for byte comparable.
        std::vector<std::uint8_t> img;
        if (std::string berror; !spe::game::bup_save_image(img, berror)) return fail(berror);
        std::FILE* f = std::fopen(saveram_out.c_str(), "wb");
        if (!f || std::fwrite(img.data(), 1, img.size(), f) != img.size()) {
            if (f) std::fclose(f);
            return fail("cannot write " + saveram_out);
        }
        std::fclose(f);
    }
    if (!pads_out.empty())
        if (std::string perror; !spe::game::bup_side_write(pads_out, perror)) return fail(perror);
    if (pair.on()) pair.summary();
    if (m.left_to_system)  // (play starts the game again there; a run ends)
        std::printf("run: the game left for the system menu (SYS_EXIT) at field %llu\n", (unsigned long long)m.field);
    std::printf("run: stopped at field %llu, scene %s\n", (unsigned long long)m.field, last_state.c_str());
    return 0;
}

// Settings of `play` (supra.ini beside the exe, or --settings FILE), read before the disc is opened: [game] disc names
// the image. The flags of play() override them for one run and are never written back.
struct PlaySettings {
    fs::path path;
    spe::host::Settings settings;
};

PlaySettings load_play_settings(const std::vector<std::string>& args) {
    PlaySettings ps{spe::host::default_settings_path(), {}};
    for (std::size_t i = 1; i + 1 < args.size(); ++i)
        if (args[i] == "--settings") ps.path = args[i + 1];
    std::vector<std::string> problems;
    if (std::string error; !spe::host::load_settings(ps.path, ps.settings, problems, error))
        std::fprintf(stderr, "play: %s (defaults used)\n", error.c_str());
    for (const std::string& p : problems) std::fprintf(stderr, "play: %s\n", p.c_str());
    return ps;
}

// supra play (D0006, Stratos's play cut to the original mode as Hornet's D0004): the game in a window at the Saturn's
// field rate, pads from the keyboard and gamepads, the sound out of the speakers. Each field presents its picture
// (app::field_picture: the VDP2 state latched at its vblank-out over the VDP1 framebuffer it shows: the picture `run
// --dump-at` writes) as soon as the field's game work and vblank-in have run, handed to the display at the steady
// present's time.
int play(ChdDisc& disc, const Iso9660& iso, const std::vector<std::string>& args, PlaySettings ps,
         const std::vector<std::string>& start_again_args, spe::app::UpdateCheck& update) {
    spe::host::Settings& settings = ps.settings;
    // The values spe.ini holds, before any flag: the settings menu writes what it changed against these (D0006).
    const spe::host::Settings file_settings = settings;
    std::vector<std::string> cli_keys;  // the keys a flag set: the menu shows them and never writes them
    std::uint64_t settings_shot = 0;          // --settings-shot F [--settings-row N]: a developer's menu picture
    int settings_row = 0;
    std::string settings_shot_out = "local/run/settings_shot.ppm";
    fs::path save_path = ps.path.parent_path() / (std::string(spe::host::kFileStem) + ".sav");
    std::string seed;  // --saveram: a save-RAM image to start from when there is no save file (read only)
    int window_w = 0, window_h = 0;
    // The enhanced mode (D0005 after Stratos and Hornet): [video] resolution other than original (the default,
    // `window`) draws the enhanced picture (the modern renderer, the aspect, the HUD, the texture filter); `original`
    // is the Saturn's own picture, bit-exact with `run`. The flags --resolution, --aspect, --hud, --renderer,
    // --texture-filter and --depth override the file for one run.
    bool paced = true, mute = false;
    spe::app::InputScript input;
    std::int64_t input_offset = 0, input_delay = 0;
    spe::app::EventClock align;  // --input-align: as run's (the n-th entry into a state lines up with the oracle's)
    std::vector<std::pair<std::uint32_t, std::uint32_t>> scene_words{{spe::game::kSceneWord, 4},
                                                                     {spe::game::kStepWord, 4}};
    bool scripted = false;
    std::unique_ptr<spe::app::AutoDrive> autodrive;  // --autodrive [TUNING]: the race driven by the autopilot
    std::unique_ptr<spe::app::DebugWin> debug_win;   // --debug-win: each race won at the first crossing (D0007)
    fs::path out;
    std::vector<std::uint64_t> shot_at;
    std::vector<std::uint64_t> ram_at;  // --ram-at: work RAM (high, low) written as run --dump-at writes it
    spe::sat::Machine& m = spe::sat::machine();
    for (std::size_t i = 1; i < args.size(); ++i) {
        const std::string& a = args[i];
        const bool has = i + 1 < args.size();
        if (a == "--settings" && has) ++i;
        else if (a == "--save" && has) save_path = args[++i];
        else if (a == "--saveram" && has) seed = args[++i];
        else if (a == "--scale" && has) {
            if (!spe::host::parse_setting("scale", args[++i], settings)) return usage();
            cli_keys.push_back("scale");
        } else if (a == "--fullscreen" && has) {
            if (!spe::host::parse_setting("fullscreen", args[++i], settings)) return usage();
            cli_keys.push_back("fullscreen");
        } else if (a == "--window" && has) {  // WxH: the window's client size (measured profiles)
            if (std::sscanf(args[++i].c_str(), "%dx%d", &window_w, &window_h) != 2 || window_w < 1 || window_h < 1)
                return usage();
            settings.fullscreen = false;
            cli_keys.push_back("fullscreen");
        } else if ((a == "--resolution" || a == "--aspect" || a == "--hud" || a == "--renderer" ||
                    a == "--texture-filter" || a == "--depth" || a == "--display" || a == "--crt-beam" ||
                    a == "--crt-beam-brightness" || a == "--draw-distance" || a == "--tick" || a == "--shadow" ||
                    a == "--detail" || a == "--music" || a == "--bonus" || a == "--event") &&
                   has) {
            std::string key = a.substr(2);
            std::replace(key.begin(), key.end(), '-', '_');
            if (!spe::host::parse_setting(key, args[++i], settings)) return usage();
            cli_keys.push_back(key);
        } else if (a == "--frame-log" && has) {
            settings.frame_log = args[++i];
            cli_keys.push_back("frame_log");
        } else if (a == "--settings-shot" && has) settings_shot = std::max<std::uint64_t>(1, std::stoull(args[++i]));
        else if (a == "--settings-row" && has) settings_row = std::atoi(args[++i].c_str());
        else if (a == "--settings-shot-out" && has) settings_shot_out = args[++i];
        else if (a == "--fields" && has) m.stop_at_field = std::stoull(args[++i]);
        else if (a == "--unpaced") paced = false;
        else if (a == "--mute") mute = true;
        else if (a == "--input" && has) {
            if (std::string error; !spe::app::load_input_script(args[++i], input, error)) return fail(error);
            scripted = true;
        } else if (a == "--input-offset" && has) input_offset = std::strtoll(args[++i].c_str(), nullptr, 10);
        else if (a == "--input-delay" && has) input_delay = std::strtoll(args[++i].c_str(), nullptr, 10);
        else if (a == "--input-align" && has) {
            if (std::string error; !align.load(args[++i], error)) return fail(error);
        } else if (a == "--scene" && has) {
            scene_words.clear();
            for (const std::string& w : split(args[++i], ',')) {
                const auto colon = w.find(':');
                const std::uint32_t size = colon == std::string::npos ? 4 : std::uint32_t(std::stoul(w.substr(colon + 1)));
                if (size != 1 && size != 2 && size != 4) return usage();
                scene_words.push_back({std::uint32_t(std::stoul(w.substr(0, colon), nullptr, 16)), size});
            }
        } else if (a == "--autodrive") {
            spe::app::AutoDriveTuning tuning;
            if (has && args[i + 1].rfind("--", 0) != 0) {
                if (std::string error; !spe::app::AutoDrive::parse_tuning(args[++i], tuning, error)) return fail(error);
            }
            autodrive = std::make_unique<spe::app::AutoDrive>(tuning);
        } else if (a == "--debug-win") {
            debug_win = std::make_unique<spe::app::DebugWin>();
        } else if (a == "--out" && has) out = args[++i];
        else if (a == "--shot-at" && has) {
            for (const std::string& f : split(args[++i], ',')) shot_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        } else if (a == "--ram-at" && has) {
            for (const std::string& f : split(args[++i], ',')) ram_at.push_back(std::strtoull(f.c_str(), nullptr, 10));
        } else return usage();
    }
    // The update check's answer (Stratos D0008): a newer release offered once, before anything is loaded or opened.
    if (update.finish(ps.path, settings, start_again_args)) return 0;
    std::fflush(stdout);  // (the check's line reaches a redirected log at once)
    // The saves: the player's save file when it exists, else the --saveram seed, else an empty internal memory (the
    // game formats it). Every change the game makes is written to the save file (atomically), never to the seed.
    if (!seed.empty() && fs::exists(save_path) && fs::equivalent(seed, save_path))
        return fail("--saveram may not name the save file");
    const std::string load_from = fs::exists(save_path) ? save_path.string() : seed;
    if (!load_from.empty())
        if (std::string error; !spe::game::bup_load_image(load_from, error)) return fail(error);
    // The odd steps' pads of a ghost saved at 60 (game/lib.h): supra.pads beside the save, read with it (an entry
    // applies only to a save whose data still matches its hash), written after each change, removed when none.
    const fs::path pads_path = save_path.parent_path() / (std::string(spe::host::kFileStem) + ".pads");
    if (load_from == save_path.string() && !spe::game::bup_side_read(pads_path.string()))
        std::fprintf(stderr, "play: %s is not a pad side file (ignored)\n", pads_path.string().c_str());
    spe::game::bup_on_change([save_path, pads_path] {
        std::vector<std::uint8_t> image;
        std::string error;
        if (!spe::game::bup_save_image(image, error) ||
            !spe::host::write_file_atomic(save_path, {reinterpret_cast<const char*>(image.data()), image.size()},
                                          error))
            std::fprintf(stderr, "play: saves not written: %s\n", error.c_str());
        if (!spe::game::bup_side_write(pads_path.string(), error))
            std::fprintf(stderr, "play: %s not written: %s\n", pads_path.string().c_str(), error.c_str());
    });
    spe::core::install_crash_handler("local/logs", [] {
        auto& mm = spe::sat::machine();
        return "field: " + std::to_string(mm.field) + "\nrecent calls:" + mm.recent_calls() + "\n";
    });
    std::string error;
    const int resolution = spe::host::play_resolution(settings);
    // The window is scale x 320 x 240 (the Saturn's 4:3 TV; wider for a wide aspect with the enhanced picture), or full
    // screen at the desktop's size.
    int default_w = 0, default_h = 0;
    spe::host::window_size(settings, default_w, default_h);
    auto window = spe::app::HostWindow::create(spe::host::kPortName, window_w ? window_w : default_w,
                                               window_h ? window_h : default_h, settings.fullscreen, error);
    if (!window) return fail(error);
    auto renderer = spe::gfx::Renderer::create(false, error);
    if (!renderer) return fail(error);
    std::unique_ptr<spe::app::HostAudio> audio;
    if (!mute && !(audio = spe::app::HostAudio::create(disc, error)))
        std::fprintf(stderr, "play: no sound: %s\n", error.c_str());
    // With the beam asked (as the presenter decides it), the log carries the beam's columns (frame_log.h, version 3).
    const bool beam_log = settings.crt_beam && settings.display == spe::gfx::kDisplayCrt &&
                          resolution != spe::gfx::kResolutionOriginal;
    std::unique_ptr<spe::host::FrameLog> frame_log;
    if (!settings.frame_log.empty() &&
        !(frame_log = spe::host::FrameLog::open(settings.frame_log, error, beam_log)))
        std::fprintf(stderr, "play: %s (no frame log)\n", error.c_str());
    spe::app::Presenter::Options options;
    options.paced = paced;
    options.resolution = resolution;
    options.modern = settings.renderer == 1;
    options.aspect = settings.aspect;
    options.hud = settings.hud;
    options.texture_filter = settings.texture_filter;
    options.anisotropy = settings.anisotropy;
    options.depth = settings.depth;
    options.shadow = settings.shadow;
    if (resolution != spe::gfx::kResolutionOriginal) {
        options.display.mode = settings.display;
        options.display.mask = settings.crt_mask;
        options.display.strength = float(settings.crt_strength) / 100.0f;
        options.display.brightness = float(settings.crt_beam_brightness) / 100.0f;
        options.crt_beam = settings.crt_beam;
    }
    spe::app::Presenter presenter(*window, *renderer, audio.get(), frame_log.get(), options);
    presenter.set_scripted(scripted);
    // The settings menu (D0006): F1 or a pad's Back in a run; by itself once on the first start played by hand. Its
    // values: the file's, and the run's (the flags applied); written on close only by a run played by hand.
    spe::app::SettingsMenu menu(ps.path, file_settings, settings, cli_keys, spe::app::played_by_hand(args));
    menu.load_font(iso);
    presenter.set_settings_menu(
        &menu, settings, [&start_again_args] { return spe::app::host_start_again(start_again_args); }, settings_shot,
        settings_shot_out, settings_row);
    // The logic rate (game/rate.h): 60 only off the original picture (host::play_tick); a scene takes it as it starts.
    m.rate.tick = std::uint8_t(spe::host::play_tick(settings));
    spe::app::apply_game_settings(settings);
    // The draw distance (D0008): course blocks past the game's list made on the host, with the modern renderer only.
    spe::game::wide::set_reach(resolution != spe::gfx::kResolutionOriginal && options.modern
                                   ? spe::game::wide::reach_of(settings.draw_distance)
                                   : 0);
    spe::app::SpriteLayer shot_sprites;
    int shots = 0;
    std::uint64_t driven = 0;  // fields the autodrive drove
    std::string last_state;    // the scene words at the last field (--input-align)
    if (!out.empty()) fs::create_directories(out);
    m.on_field = [&](spe::sat::Machine& mm) {
        presenter.field(mm);
        if (debug_win) debug_win->field(mm.mem);
        if (!out.empty() && std::find(ram_at.begin(), ram_at.end(), mm.field) != ram_at.end()) {
            const std::string n = std::to_string(mm.field);
            write_file(out / ("wramh_" + n + ".bin"), mm.mem.wram_h.data(), mm.mem.wram_h.size());
            write_file(out / ("wraml_" + n + ".bin"), mm.mem.wram_l.data(), mm.mem.wram_l.size());
            // VDP2 as run --dump-at writes it (a picture's layers checked from a played run)
            const std::vector<std::uint8_t>& regs = mm.mem.device_at(0x05F80000)->regs();
            write_file(out / ("vdp2regs_" + n + ".bin"), regs.data(), regs.size());
            write_file(out / ("vdp2_" + n + ".bin"), mm.mem.vdp2_vram.data(), mm.mem.vdp2_vram.size());
            write_file(out / ("cram_" + n + ".bin"), mm.mem.vdp2_cram.data(), mm.mem.vdp2_cram.size());
            // and the registers the field's picture shows (latched at its vblank-out, sat::Machine::display)
            if (!mm.display.regs.empty())
                write_file(out / ("vdp2disp_" + n + ".bin"), mm.display.regs.data(), mm.display.regs.size());
        }
        if (!out.empty() && std::find(shot_at.begin(), shot_at.end(), mm.field) != shot_at.end()) {
            // The field's picture as `run --dump-at` writes it (frame_<field>.ppm), on this run's adapter.
            // With --resolution, the scaled picture instead (compose_scaled at the size present_scaled draws).
            spe::gfx::Image image;
            std::string serr;
            bool drawn = false;
            if (resolution == spe::gfx::kResolutionOriginal) {
                drawn = renderer->compose(spe::app::field_picture(mm, shot_sprites, renderer.get()), image, serr);
            } else {
                int ow = 0, oh = 0;
                window->size_in_pixels(ow, oh);
                drawn = presenter.shot(mm, ow, oh, image, serr);
            }
            if (drawn &&
                spe::gfx::write_ppm((out / ("frame_" + std::to_string(mm.field) + ".ppm")).string(), image))
                ++shots;
            else
                std::fprintf(stderr, "play: no picture at field %llu: %s\n", (unsigned long long)mm.field, serr.c_str());
        }
        if (scripted) {
            if (align.loaded()) {
                std::string state;
                for (const auto& [addr, size] : scene_words) {
                    char part[12];
                    const std::uint32_t v = size == 1 ? mm.mem.r8(addr) : size == 2 ? mm.mem.r16(addr) : mm.mem.r32(addr);
                    std::snprintf(part, sizeof part, "%0*x", int(size * 2), v);
                    if (!state.empty()) state += '/';
                    state += part;
                }
                if (state != last_state) align.port_state(state, mm.field);
                last_state = state;
            }
            const std::int64_t frame =
                (align.loaded() ? align.oracle_frame(mm.field) : std::int64_t(mm.field) + input_offset) - input_delay;
            mm.pad = input.at(std::uint64_t(std::max<std::int64_t>(0, frame)));
        }
        // The autodrive's presses for the race (with the script's or the window's for port 1).
        if (std::uint16_t drive = 0; autodrive && autodrive->decide(mm.mem, drive)) {
            mm.pad[0] = std::uint16_t(mm.pad[0] | drive);
            ++driven;
        }
    };
    if (!spe::game::run_game(m, disc, iso, error)) return fail(error);
    if (m.left_to_system) {
        // SYS_EXIT (A+B+C+Start on the title, as on the Saturn): there is no system menu to show, so the game starts
        // again from power-on, as Start Application would. The save is already on disk (bup_on_change).
        std::printf("play: the game left for the system menu at field %llu: starting it again\n",
                    (unsigned long long)m.field);
        if (!spe::app::host_start_again(start_again_args)) return fail("cannot start the game again");
        return 0;
    }
    if (shots) std::printf("play: %d pictures to %s\n", shots, out.string().c_str());
    if (resolution != spe::gfx::kResolutionOriginal) {
        const auto& st = spe::game::wide::stats();
        std::printf("play: enhanced: %llu fields drew the captured 3D scene; capture: %llu records, %llu queued, %llu "
                    "dropped (%llu kept); projection check: %llu vertices, worst %.3f dots, %llu over a dot\n",
                    (unsigned long long)presenter.wide_fields(), (unsigned long long)st.records,
                    (unsigned long long)st.queued, (unsigned long long)st.dropped, (unsigned long long)st.kept,
                    (unsigned long long)st.vertices, st.worst, (unsigned long long)st.off_by_more);
        std::printf("play: draw distance %s: %llu far blocks made, %llu polygons; move check: %llu blocks, worst %lld "
                    "(16.16)\n",
                    spe::host::draw_distance_text(settings.draw_distance).c_str(), (unsigned long long)st.far_blocks,
                    (unsigned long long)st.far_polys, (unsigned long long)st.move_checked,
                    (long long)st.move_worst);
        std::printf("play: wide cars: %llu made (%llu polygons); car check: %llu drawn by the game, worst %lld (16.16); "
                    "best detail%s: %llu cars drawn whole (%llu polygons), %llu blocks drawn near (%llu polygons)\n",
                    (unsigned long long)st.wide_cars, (unsigned long long)st.wide_car_polys,
                    (unsigned long long)st.car_checked, (long long)st.car_worst,
                    spe::game::wide::best_detail() ? "" : " (off)",
                    (unsigned long long)st.upgraded_cars, (unsigned long long)st.upgraded_polys,
                    (unsigned long long)st.upgraded_blocks, (unsigned long long)st.upgraded_block_polys);
        if (spe::game::wide::shadow_hd())
            std::printf("play: HD shadow: %llu casters (%llu as a box); %llu course polygons drawn, %llu under a caster\n",
                        (unsigned long long)st.casters, (unsigned long long)st.shadow_boxed,
                        (unsigned long long)st.receivers, (unsigned long long)st.shadowed);
    }
    if (autodrive) std::printf("play: the autodrive drove %llu fields\n", (unsigned long long)driven);
    if (audio) {  // the sound's queues (a field a buffer): drops or empty finds mean the output stuttered
        const spe::app::HostAudio::Stats a = audio->stats();
        std::printf("play: sound: buffers queued at exit %u, dropped %llu, found empty %llu; CD-DA sectors queued %u, "
                    "flushes while playing %llu\n",
                    a.driver_queued, (unsigned long long)a.driver_dropped, (unsigned long long)a.driver_empty,
                    a.cd_queued, (unsigned long long)a.cd_resyncs);
    }
    std::printf("play: stopped at field %llu\n", (unsigned long long)m.field);
    return 0;
}

// A text field of IP.BIN as loaded at 0x06002000, trailing spaces dropped.
std::string ip_text(spe::sat::Machine& m, std::uint32_t offset, std::uint32_t size) {
    std::string s;
    for (std::uint32_t i = 0; i < size; ++i) {
        const char c = char(m.mem.r8(0x06002000 + offset + i));
        s += (c >= 32 && c < 127) ? c : ' ';
    }
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

int boot(ChdDisc& disc, const Iso9660& iso) {
    spe::sat::Machine& m = spe::sat::machine();  // the one machine: the BIOS stand-ins and ported code reach it so
    spe::sat::map_default_devices(m.mem);
    fill_toc(m.cd, disc);
    spe::sat::BootInfo info;
    std::string error;
    if (!spe::sat::boot_load(m, disc, iso, info, error)) return fail(error);
    std::printf("hardware:   %s\n", ip_text(m, 0x00, 16).c_str());
    std::printf("maker:      %s\n", ip_text(m, 0x10, 16).c_str());
    std::printf("product:    %s  version %s  date %s\n", ip_text(m, 0x20, 10).c_str(), ip_text(m, 0x2A, 6).c_str(),
                ip_text(m, 0x30, 8).c_str());
    std::printf("areas:      %s\n", ip_text(m, 0x40, 10).c_str());
    std::printf("title:      %s\n", ip_text(m, 0x60, 112).c_str());
    std::printf("IP.BIN:     %u bytes at 0x06002000\n", info.ip_size);
    std::printf("first file: %s, %u bytes, loaded at 0x%08X (its entry point)\n", info.first_file.c_str(),
                info.first_file_size, info.first_read_address);
    std::printf("ghidra:     python tools/ghidra_export.py --file %s --base 0x%08X\n", info.first_file.c_str(),
                info.first_read_address);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    spe::core::start_profile_from_env();  // (SPE_PROFILE=<file>: a developer's sampling profile, docs/PERFORMANCE.md)
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string disc_arg;
    for (std::size_t i = 0; i < args.size(); ++i)
        if (args[i] == "--disc" && i + 1 < args.size()) {
            disc_arg = args[i + 1];
            args.erase(args.begin() + std::ptrdiff_t(i), args.begin() + std::ptrdiff_t(i) + 2);
            break;
        }
    // The settings menu's RESTART and the updater start this program again with the same arguments.
    std::vector<std::string> start_again_args = args;
    {
        wchar_t buf[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
        const std::u8string exe = fs::path(std::wstring(buf, n)).u8string();
        start_again_args.insert(start_again_args.begin(), std::string(exe.begin(), exe.end()));
    }
    if (args.empty() || args[0].rfind("--", 0) == 0) {  // a double click, `supra` alone or play's flags: play
        if (args.empty() && console_is_own()) {
            g_message_boxes = true;
            FreeConsole();
        }
        args.insert(args.begin(), "play");
    }
    if (args[0] == "help") return usage();
    const std::string& cmd = args[0];
    if (cmd == "compose") return compose(args);  // files only: no disc
    if (cmd == "vdp1") return vdp1(args);
    if (cmd == "default-settings" && args.size() == 2) {  // the settings file play makes, with its comments
        std::string error;
        if (!spe::host::write_file_atomic(args[1], spe::host::settings_text({}, {}), error)) return fail(error);
        return 0;
    }

    std::string path;
    PlaySettings play_settings;
    spe::app::UpdateCheck update;
    if (cmd == "play") {
        // The player's image: --disc, SPE_DISC, supra.ini's disc, a CHD beside the exe, the dev tree's local/.
        play_settings = load_play_settings(args);
        if (!start_again_args.empty())
            spe::host::update::remove_old_program(
                fs::path(std::u8string(start_again_args[0].begin(), start_again_args[0].end())));
        update.start(play_settings.settings, spe::app::played_by_hand(args));
        const char* env = std::getenv("SPE_DISC");
        const auto choice = spe::host::locate_play_disc(disc_arg, env ? env : "", play_settings.settings.disc,
                                                        play_settings.path.parent_path(), exe_dir(), fs::current_path());
        if (!choice.found) {
            const std::string message = spe::host::disc_not_found_message(choice, play_settings.path);
            std::fprintf(stderr, "play: %s", message.c_str());
            if (g_message_boxes || console_is_own())
                MessageBoxA(nullptr, message.c_str(), spe::host::kPortName, MB_OK | MB_ICONERROR);
            return 2;
        }
        path = choice.path.string();
        std::printf("play: disc %s (%s)\n", path.c_str(), choice.rule.c_str());
        std::fflush(stdout);
    } else {
        path = find_disc(disc_arg);
        if (path.empty()) return fail("no disc image: pass --disc <path.chd>, set SPE_DISC, or put the .chd in local/");
    }
    std::string error;
    auto disc = ChdDisc::open(path, error);
    if (!disc) return fail(error);

    if (cmd == "sha1" && args.size() == 2 && args[1].rfind("track:", 0) == 0)
        return track_sha1(*disc, std::atoi(args[1].c_str() + 6));

    auto iso = Iso9660::mount(*disc, error);
    if (!iso) return fail(error);

    if (cmd == "boot" && args.size() == 1) return boot(*disc, *iso);
    if (cmd == "run") return run(*disc, *iso, args);
    if (cmd == "play") return play(*disc, *iso, args, std::move(play_settings), start_again_args, update);
    if (cmd == "info" && args.size() == 1) {
        std::printf("disc: %s\nhunks: %u x %u bytes\n", path.c_str(), disc->hunk_count(), disc->hunk_bytes());
        spe::sat::Machine::CdDrive drive;
        fill_toc(drive, *disc);
        for (const Track& t : disc->tracks()) {
            const auto& toc = drive.toc[std::size_t(t.number) % drive.toc.size()];
            std::printf("track%02d  %-9s frames=%-6u pregap=%-3u pgtype=%-4s start=%-6u fad=%u-%u\n", t.number,
                        t.type.c_str(), t.frames, t.pregap, t.pgtype.c_str(), t.start_frame, toc.start, toc.end);
        }
        std::printf("data track: %u user sectors, %zu files\n", disc->user_sector_count(), iso->files().size());
        return 0;
    }
    if (cmd == "ls" && args.size() == 1) {
        for (const FileEntry& f : iso->files()) std::printf("%7u %10u  %s\n", f.lba, f.size, f.path.c_str());
        return 0;
    }
    if ((cmd == "sha1" && args.size() == 2) || (cmd == "extract" && args.size() == 3)) {
        const FileEntry* f = iso->find(args[1]);
        if (!f) return fail("no file " + args[1] + " on the disc");
        std::vector<std::uint8_t> body;
        if (!iso->read(*f, body, error)) return fail(error);
        if (cmd == "sha1") {
            std::printf("%s  %s\n", Sha1::hex_of(body).c_str(), f->path.c_str());
            return 0;
        }
        std::ofstream out(fs::path(args[2]), std::ios::binary);
        out.write(reinterpret_cast<const char*>(body.data()), std::streamsize(body.size()));
        if (!out) return fail("cannot write " + args[2]);
        std::printf("%s: %u bytes -> %s\n", f->path.c_str(), f->size, args[2].c_str());
        return 0;
    }
    return usage();
}
