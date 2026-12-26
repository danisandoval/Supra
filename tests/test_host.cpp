// Question: does the host's platform code (D0004) keep its contracts? The ini keeps comments and order when a value
// is set; settings read their defaults, values and bad lines as documented, and a missing file is made; an atomic
// write replaces a file whole and leaves no temporary file; the field pacer keeps exact 1001/60 ms deadlines and
// restarts after a stall; the frame log writes its header and rows as documented; play finds the disc image in the
// documented order (host/disc_locate.h) and says where it looked when there is none.
#include <process.h>

#include <filesystem>
#include <string>
#include <vector>

#include "check.h"
#include "host/atomic_file.h"
#include "host/beam_clock.h"
#include "host/disc_locate.h"
#include "host/field_pacer.h"
#include "host/frame_log.h"
#include "host/ini.h"
#include "host/settings.h"
#include "host/settings_rows.h"

namespace fs = std::filesystem;
using namespace spe::host;

namespace {

void test_ini() {
    std::vector<IniProblem> problems;
    IniDocument doc = IniDocument::parse("; top\r\n[Window]\r\nScale = 2\r\n\r\n[video]\naspect=4:3\nbroken line\n",
                                         problems);
    CHECK_EQ(problems.size(), std::size_t(1));
    if (!problems.empty()) CHECK_EQ(problems[0].line, std::size_t(7));
    CHECK(doc.value("window", "scale") == std::optional<std::string>("2"));
    CHECK(doc.value("VIDEO", "Aspect") == std::optional<std::string>("4:3"));
    CHECK(!doc.value("video", "scale"));
    doc.set("window", "scale", "4");
    doc.set("window", "fullscreen", "true", "; comment");
    doc.set("debug", "frame_log", "x.csv");
    // The first line ends with CRLF: every line is written with CRLF (D0006).
    CHECK_EQ(doc.text(), std::string("; top\r\n[Window]\r\nscale = 4\r\n; comment\r\nfullscreen = true\r\n\r\n[video]\r\n"
                                     "aspect=4:3\r\nbroken line\r\n\r\n[debug]\r\nframe_log = x.csv\r\n"));
    IniDocument lf = IniDocument::parse("[a]\nk = 1\n", problems);
    lf.set("a", "j", "2", "; two\n; lines");
    CHECK_EQ(lf.text(), std::string("[a]\nk = 1\n; two\n; lines\nj = 2\n"));
}

void test_aspect() {
    double a = 0;
    CHECK(parse_aspect("16:9", a) && a > 1.777 && a < 1.778);
    CHECK(parse_aspect("fill", a) && a == 0);
    CHECK(!parse_aspect("16x9", a));
    CHECK(!parse_aspect("0:3", a));
    CHECK(!parse_aspect("4:3x", a));
}

void test_settings(const fs::path& dir) {
    const fs::path path = dir / "spe.ini";
    Settings s;
    std::vector<std::string> problems;
    std::string error;
    CHECK(load_settings(path, s, problems, error));  // missing: made with the defaults
    CHECK(fs::exists(path));
    CHECK_EQ(s.scale, 3);
    CHECK(s.fullscreen);    // (owner, 2026-12-12: 1.0.1)
    CHECK_EQ(s.tick, 60);  // (owner, 2026-12-12: 1.0.1)
    CHECK(s.aspect > 1.7777 && s.aspect < 1.7778);  // 16:9 (owner, 2026-12-04)
    CHECK(problems.empty());
    std::string text;
    CHECK(read_file(path, text, error));
    CHECK(text.find("scale = 3") != std::string::npos);
    CHECK(text.find("aspect = 16:9") != std::string::npos);
    CHECK_EQ(s.resolution, -1);  // window: the enhanced picture by default (owner, 2026-12-04; D0005)
    CHECK(text.find("resolution = window") != std::string::npos);
    int r = 0;
    CHECK(parse_resolution("4x", r) && r == 4);
    CHECK(parse_resolution("window", r) && r == -1);
    CHECK(!parse_resolution("9x", r) && !parse_resolution("0x", r) && !parse_resolution("4", r));
    CHECK(parse_resolution("1x", r) && r == 1 && resolution_text(1) == "1x");  // (D0005, the CRT display)
    CHECK_EQ(s.crt_beam_brightness, 60);  // (D0005 "CRT beam, rework", worker AR)
    CHECK(text.find("crt_beam_brightness = 60") != std::string::npos);
    CHECK(parse_crt_beam_brightness("25", r) && r == 25 && parse_crt_beam_brightness("100", r) && r == 100);
    CHECK(!parse_crt_beam_brightness("24", r) && !parse_crt_beam_brightness("101", r) &&
          !parse_crt_beam_brightness("6o", r));
    CHECK_EQ(resolution_text(3), std::string("3x"));
    CHECK_EQ(s.draw_distance, 2);  // extended (owner, 2026-12-13; full before)
    CHECK(text.find("draw_distance = extended") != std::string::npos);
    CHECK(parse_draw_distance("game", r) && r == 0 && !parse_draw_distance("far", r));
    CHECK(parse_draw_distance("extended", r) && r == 2 && draw_distance_text(2) == "extended");
    CHECK(parse_draw_distance("full", r) && r == 1 && draw_distance_text(1) == "full");
    // The extras (D0010): by default the game's own music, unlocks and events, and the best detail.
    CHECK_EQ(s.music, 0);
    CHECK(!s.bonus);
    CHECK_EQ(s.event, 0);
    CHECK_EQ(s.detail, 1);
    CHECK(parse_music("conditioned-reflex", r) && r == 0x7f && music_text(0x7f) == "conditioned-reflex");
    CHECK(!parse_music("rally", r));
    CHECK(parse_event("april", r) && r == 3 && event_text(3) == "april");
    CHECK_EQ(s.depth, 0);  // auto (D0005, worker AF)
    CHECK(text.find("depth = auto") != std::string::npos);
    CHECK(parse_depth("fallback", r) && r == 2 && parse_depth("rov", r) && r == 1 && !parse_depth("zbuffer", r));
    CHECK_EQ(depth_text(2), std::string("fallback"));
    CHECK_EQ(s.texture_filter, 1);  // bilinear (owner, 2026-12-04; D0005 bilinear, worker AH)
    CHECK(text.find("texture_filter = bilinear") != std::string::npos);
    CHECK(parse_texture_filter("bilinear", r) && r == 1 && parse_texture_filter("nearest", r) && r == 0);
    CHECK(!parse_texture_filter("trilinear", r));
    CHECK_EQ(texture_filter_text(1), std::string("bilinear"));
    CHECK(parse_texture_filter("anisotropic", r) && r == 2);  // (D0005, worker AK)
    CHECK_EQ(texture_filter_text(2), std::string("anisotropic"));
    CHECK_EQ(s.anisotropy, 8);
    CHECK(text.find("anisotropy = 8") != std::string::npos);
    CHECK(parse_anisotropy("16", r) && r == 16 && parse_anisotropy("2", r) && r == 2);
    CHECK(!parse_anisotropy("1", r) && !parse_anisotropy("17", r) && !parse_anisotropy("8x", r));

    CHECK(write_file_atomic(path, "; mine\n[window]\nscale = 9\nfullscreen = yes\n[video]\naspect = fill\n"
                                  "[debug]\nframe_log = f.csv\n[other]\nkept = 1\n", error));
    CHECK(load_settings(path, s, problems, error));
    CHECK_EQ(s.scale, 3);  // 9 is out of range
    CHECK_EQ(problems.size(), std::size_t(1));
    CHECK(s.fullscreen);
    CHECK(s.aspect == 0);
    CHECK_EQ(s.frame_log, std::string("f.csv"));
    s.scale = 5;
    CHECK(read_file(path, text, error));
    const std::string written = settings_text(s, text);
    CHECK(written.find("; mine") == 0);
    CHECK(written.find("scale = 5") != std::string::npos);
    CHECK(written.find("kept = 1") != std::string::npos);

    // D0006: the menu writes only the keys it changed; settings_shown; crt_resolution taken over from resolution.
    const std::string only = settings_text_keys(s, text, {"scale"});
    CHECK(only.find("scale = 5") != std::string::npos);
    CHECK(only.find("aspect = fill") != std::string::npos);
    CHECK(only.find("resolution") == std::string::npos);
    CHECK(write_file_atomic(path, "[game]\r\nsettings_shown = true\r\n[video]\r\ndisplay = crt\r\nresolution = 1x\r\n",
                            error));
    CHECK(load_settings(path, s, problems, error));
    CHECK(s.settings_shown);
    CHECK_EQ(s.crt_resolution, 1);
    CHECK_EQ(play_resolution(s), 1);
    CHECK(read_file(path, text, error));
    CHECK(settings_text_keys(s, text, {"crt_resolution"}).find("crt_resolution = 1x\r\n") != std::string::npos);
}

void test_settings_rows() {
    for (const std::string& p : row_problems()) std::fprintf(stderr, "settings rows: %s\n", p.c_str());
    CHECK(row_problems().empty());
    Settings s;
    for (const SettingsRow& r : settings_rows()) {
        const int at = row_value(r, s);
        CHECK(at >= 0);
        Settings t = s;
        set_row_value(r, t, at);
        CHECK_EQ(setting_text(t, std::string(r.key)), setting_text(s, std::string(r.key)));
    }
    Settings crt = s;
    crt.display = 1;
    CHECK(!needs_restart(s, crt));  // window -> 2x: both enhanced
    Settings original = s;
    original.resolution = 0;
    CHECK(needs_restart(original, crt));  // the capture changes
}

void test_atomic(const fs::path& dir) {
    const fs::path path = dir / "sub" / "save.bin";
    std::string error, text;
    CHECK(write_file_atomic(path, std::string("first\0x", 7), error));
    CHECK(read_file(path, text, error) && text == std::string("first\0x", 7));
    CHECK(write_file_atomic(path, "second", error));
    CHECK(read_file(path, text, error) && text == "second");
    int files = 0;
    for (const auto& e : fs::directory_iterator(path.parent_path())) files += e.is_regular_file() ? 1 : 0;
    CHECK_EQ(files, 1);  // no temporary file left
    CHECK(!write_file_atomic(dir, "x", error));  // a folder in the way: fails, nothing left
    CHECK(!error.empty());
}

void test_pacer() {
    FieldPacer p(1000);
    auto s = p.next(1000);
    CHECK_EQ(s.deadline_ns, std::int64_t(1000 + 16683333));
    CHECK(!s.resync);
    for (int i = 2; i <= 60000; ++i) s = p.next(s.deadline_ns);
    CHECK_EQ(s.deadline_ns, std::int64_t(1000 + 1001000000000ll));  // 60000 fields = 1001 s exactly, no drift
    // A stall: the next deadline is more than 100 ms past, so the clock restarts from now.
    const std::int64_t late = s.deadline_ns + 500'000'000;
    s = p.next(late);
    CHECK(s.resync);
    CHECK_EQ(s.deadline_ns, late);
    s = p.next(late);
    CHECK_EQ(s.deadline_ns, late + 16683333);
    // Running late by less than the stall limit keeps the schedule (the next fields come sooner to catch up).
    const std::int64_t due = p.next(late).deadline_ns;
    CHECK_EQ(p.next(due + 50'000'000).deadline_ns, late + 50050000);
}

// The beam's field clock (D0005 "CRT beam, rework"): fractional fields, phases in (-1, Nf - 1], misses in the span.
void test_beam_clock() {
    BeamClock c(2.5);
    int counts[4] = {};
    for (int f = 0; f < 4; ++f) {
        c.start_field();
        while (c.has_refresh()) {
            const BeamClock::Refresh r = c.take();
            CHECK(r.phase > -1.0 && r.phase <= 1.5 && r.span == 1.0);
            ++counts[f];
        }
    }
    CHECK(counts[0] == 2 && counts[1] == 3 && counts[2] == 2 && counts[3] == 3);  // 2.5 a field: 2, 3, 2, 3
    BeamClock d(4.004);
    for (int f = 0; f < 1000; ++f) {
        d.start_field();
        while (d.has_refresh()) d.take();
    }
    CHECK(d.refreshes() >= 4002 && d.refreshes() <= 4004);  // 1000 fields of 4.004 refreshes
    CHECK(d.long_fields() >= 3 && d.long_fields() <= 4);     // a 5-refresh field about every 250
    BeamClock e(4.0);
    e.start_field();
    e.take();
    e.miss(1);
    const BeamClock::Refresh r = e.take();
    CHECK(r.phase == 1.0 && r.span == 2.0 && e.missed() == 1);
    CHECK(e.has_refresh() && e.take().phase == 3.0 && !e.has_refresh());  // the field's light ends on time
    // The integer lock (D0005 "CRT beam, integer lock"): from a fractional start, the next field starts at phase 0 and
    // every field is 4 whole refreshes; a span past the field's end starts the next field a refresh late, at phase 0.
    BeamClock l(4.004);
    for (int f = 0; f < 3; ++f) {
        l.start_field();
        while (l.has_refresh()) l.take();
    }
    l.lock(4);
    CHECK(l.locked() && l.refreshes_per_field() == 4.0);
    l.set_refreshes_per_field(4.004);  // (ignored when locked)
    bool whole = true;
    for (int f = 0; f < 300; ++f) {
        l.start_field();
        int k = 0;
        while (l.has_refresh()) {
            const double phase = l.take().phase;  // (taken always: the loop must end)
            whole = whole && phase == double(k++);
        }
        whole = whole && k == 4;
    }
    CHECK(whole && l.long_fields() == 0 && l.refreshes_per_field() == 4.0);
    l.start_field();
    l.take(), l.take(), l.take();
    l.miss(1);
    const BeamClock::Refresh end = l.take();
    CHECK(end.phase == 3.0 && end.span == 2.0 && end.repeat && !l.has_refresh());  // the miss rule: span 2 less the repeat
    l.start_field();
    CHECK(l.late_starts() == 1 && l.take().phase == 0.0);
    l.rebase();  // the settings menu's close
    l.start_field();
    CHECK(l.take().phase == 0.0 && !l.take().repeat);
    // Two or more missed: the field starts again at phase 0 at the next refresh, no span; its 4 refreshes follow.
    l.miss(3);
    const BeamClock::Refresh again = l.take();
    CHECK(again.phase == 0.0 && again.span == 1.0 && !again.repeat && l.restarts() == 1 && l.restarted());
    int rest = 0;
    while (l.has_refresh()) rest += l.take().phase == double(rest + 1) ? 1 : 100;
    CHECK(rest == 3);
    // ... except when the refresh shown after the gap was the field's first: the field already started after it.
    l.start_field();
    CHECK(l.take().phase == 0.0);
    l.miss(2);
    CHECK(l.take().phase == 1.0 && l.restarts() == 1);
}

void test_frame_log(const fs::path& dir) {
    FrameLogRecord r;
    r.field = 7;
    r.start_ns = 100;
    r.game_ns = 2;
    r.events_ns = 3;
    r.present_ns = 4;
    r.deadline_ns = 16683333;
    r.wake_ns = 16683400;
    r.late_ns = 67;
    r.interval_ns = -5;
    r.resync = true;
    r.shown_ns = 16690000;  // (version 2: the steady present, D0005)
    r.spin_ns = 800;
    r.missed = 0;
    r.presents = 1;
    // (version 4: gpu_ns, -1 when not measured)
    CHECK_EQ(format_frame_log_row(r), std::string("7,100,2,3,4,16683333,16683400,67,-5,1,16690000,800,0,1,-1"));
    CHECK(frame_log_header().find(",presents,gpu_ns") != std::string::npos);
    r.gpu_ns = 712000;
    const fs::path path = dir / "frames.csv";
    std::string error, text;
    {
        auto log = FrameLog::open(path.string(), error);
        CHECK(log != nullptr);
        if (log) log->append(r);
    }
    CHECK(read_file(path, text, error));
    CHECK_EQ(text, frame_log_header() + "\n7,100,2,3,4,16683333,16683400,67,-5,1,16690000,800,0,1,712000\n");
    CHECK(!FrameLog::open((dir / "no" / "such" / "x.csv").string(), error));
    // Version 3 (D0005 "CRT beam, integer lock"): a beam log has five more columns; a log without the beam is unchanged.
    r.lock = 4, r.phase = 0.0, r.span = 2.0, r.restart = true, r.audio_queued = 3;
    CHECK_EQ(format_frame_log_row(r), std::string("7,100,2,3,4,16683333,16683400,67,-5,1,16690000,800,0,1,712000"));
    CHECK_EQ(format_frame_log_row(r, true),
             std::string("7,100,2,3,4,16683333,16683400,67,-5,1,16690000,800,0,1,712000,4,0.0000,2.0000,1,3"));
    CHECK_EQ(frame_log_header(true), frame_log_header() + ",lock,phase,span,restart,audio_q");
    {
        auto log = FrameLog::open(path.string(), error, true);
        CHECK(log != nullptr);
        if (log) log->append(r);
    }
    CHECK(read_file(path, text, error));
    CHECK_EQ(text, frame_log_header(true) + "\n" + format_frame_log_row(r, true) + "\n");
}

void test_disc_locate(const fs::path& dir) {
    // A portable folder (exe, ini) inside a dev tree whose local/ holds the image; empty files stand in for CHDs.
    const fs::path tree = dir / "tree", exe = tree / "local" / "dist" / "Stratos", other = dir / "elsewhere";
    fs::create_directories(exe);
    fs::create_directories(other);
    std::string error;
    // The kit sets no image name (src/host/port_identity.h): the dev tree's first .chd in local/ is taken. A port that
    // sets kDiscFileName names its image here (Stratos's tests/test_host.cpp).
    const fs::path dev_disc = tree / "local" / (*kDiscFileName ? kDiscFileName : "game.chd");
    CHECK(write_file_atomic(dev_disc, "", error));
    CHECK(write_file_atomic(other / "mine.chd", "", error));

    // Explicit paths win in order and stop the search when missing.
    auto c = locate_play_disc("", "", "", exe, exe, other);
    CHECK(c.found && c.rule == "dev tree" && c.path == dev_disc);
    c = locate_play_disc("", "", "../../../../elsewhere/mine.chd", exe, exe, other);  // relative to the ini's folder
    CHECK(c.found && c.rule == "settings" && c.path == (other / "mine.chd").lexically_normal());
    c = locate_play_disc("", "", "missing.chd", exe, exe, other);
    CHECK(!c.found && c.rule == "settings" && !c.note.empty());
    c = locate_play_disc("", (other / "mine.chd").string(), "missing.chd", exe, exe, other);
    CHECK(c.found && c.rule == "SPE_DISC");
    c = locate_play_disc((other / "nope.chd").string(), (other / "mine.chd").string(), "", exe, exe, other);
    CHECK(!c.found && c.rule == "--disc");

    // Beside the exe: the only CHD, then the named one among several, and several unnamed ones stop the search.
    CHECK(write_file_atomic(exe / "Game.CHD", "", error));
    c = locate_play_disc("", "", "", exe, exe, other);
    CHECK(c.found && c.rule == "beside the exe" && c.path == exe / "Game.CHD");
    CHECK(write_file_atomic(exe / "b.chd", "", error));
    c = locate_play_disc("", "", "", exe, exe, other);
    CHECK(!c.found && !c.note.empty());
    if (*kDiscFileName) {
        CHECK(write_file_atomic(exe / kDiscFileName, "", error));
        c = locate_play_disc("", "", "", exe, exe, other);
        CHECK(c.found && c.path == exe / kDiscFileName);
    }

    // Nothing anywhere: not found, every place listed in the message.
    const fs::path bare = dir / "bare";
    fs::create_directories(bare);
    c = locate_play_disc("", "", "", bare, bare, bare);
    CHECK(!c.found && c.tried.size() >= 3);
    const std::string m = disc_not_found_message(c, bare / "spe.ini");
    CHECK(m.find("disc =") != std::string::npos && m.find((bare / "*.chd").string()) != std::string::npos);
}

void test_settings_disc(const fs::path& dir) {
    const fs::path path = dir / "disc.ini";
    Settings s;
    std::vector<std::string> problems;
    std::string error, text;
    CHECK(load_settings(path, s, problems, error));
    CHECK(s.disc.empty());
    CHECK(read_file(path, text, error));
    CHECK(text.find("[game]\n") != std::string::npos && text.find("disc = \n") != std::string::npos);
    CHECK(write_file_atomic(path, "[game]\ndisc = \"D:\\Saturn\\Sega Rally.chd\"\n", error));
    CHECK(load_settings(path, s, problems, error));
    CHECK_EQ(s.disc, std::string("D:\\Saturn\\Sega Rally.chd"));  // quotes of a copied path dropped
}

}  // namespace

int main() {
    const fs::path dir = fs::temp_directory_path() / ("spe_test_host_" + std::to_string(::_getpid()));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    test_ini();
    test_aspect();
    test_pacer();
    test_beam_clock();
    test_settings(dir);
    test_settings_rows();
    test_atomic(dir);
    test_frame_log(dir);
    test_disc_locate(dir);
    test_settings_disc(dir);
    fs::remove_all(dir, ec);
    return spe::test::result();
}
