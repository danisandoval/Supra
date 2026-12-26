#include "host/settings.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <windows.h>

#include "host/atomic_file.h"
#include "host/ini.h"
#include "host/port_identity.h"

namespace spe::host {

namespace fs = std::filesystem;

namespace {

constexpr const char* kHeader =
    "; The game's settings. The settings menu (F1, or the pad's Back / View button) changes most of these too; edit\n"
    "; them by hand while the game is closed. A missing key takes its default. The command line overrides a setting\n"
    "; for one run.\n";

bool parse_bool(const std::string& v, bool& out) {
    if (v == "true" || v == "1" || v == "yes" || v == "on") return out = true, true;
    if (v == "false" || v == "0" || v == "no" || v == "off") return out = false, true;
    return false;
}

}  // namespace

fs::path default_settings_path() {
    wchar_t buf[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(std::wstring(buf, n)).parent_path() / (std::string(kFileStem) + ".ini");
}

std::string aspect_text(double aspect) {
    if (aspect <= 0) return "fill";
    static const struct {
        int w, h;
    } kNamed[] = {{4, 3}, {16, 9}, {16, 10}, {21, 9}, {32, 9}, {5, 4}, {3, 2}};
    for (const auto& n : kNamed)
        if (std::abs(aspect - double(n.w) / double(n.h)) < 1e-4) return std::to_string(n.w) + ":" + std::to_string(n.h);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.6g:1", aspect);
    return buf;
}

bool parse_aspect(const std::string& text, double& aspect) {
    if (text == "fill") return aspect = 0, true;
    const std::size_t colon = text.find(':');
    if (colon == std::string::npos) return false;
    char* end = nullptr;
    const double w = std::strtod(text.c_str(), &end);
    if (end != text.c_str() + colon) return false;
    const double h = std::strtod(text.c_str() + colon + 1, &end);
    if (*end != 0 || !(w > 0) || !(h > 0)) return false;
    aspect = w / h;
    return true;
}

bool parse_resolution(const std::string& text, int& resolution) {
    if (text == "original") return resolution = 0, true;
    if (text == "window") return resolution = -1, true;
    if (text.size() == 2 && text[1] == 'x' && text[0] >= '1' && text[0] <= '8') return resolution = text[0] - '0', true;
    return false;
}

std::string resolution_text(int resolution) {
    if (resolution == -1) return "window";
    if (resolution >= 1 && resolution <= 8) return std::to_string(resolution) + "x";
    return "original";
}

bool parse_hud(const std::string& text, int& hud) {
    if (text == "race") return hud = 0, true;
    if (text == "fixed") return hud = 1, true;
    if (text == "stretch") return hud = 2, true;
    return false;
}

std::string hud_text(int hud) { return hud == 1 ? "fixed" : hud == 2 ? "stretch" : "race"; }

bool parse_renderer(const std::string& text, int& renderer) {
    if (text == "saturn") return renderer = 0, true;
    if (text == "modern") return renderer = 1, true;
    return false;
}

std::string renderer_text(int renderer) { return renderer == 0 ? "saturn" : "modern"; }

bool parse_draw_distance(const std::string& text, int& draw_distance) {
    if (text == "game") return draw_distance = 0, true;
    if (text == "full") return draw_distance = 1, true;
    if (text == "extended") return draw_distance = 2, true;
    return false;
}

std::string draw_distance_text(int draw_distance) {
    return draw_distance == 0 ? "game" : draw_distance == 2 ? "extended" : "full";
}

bool parse_depth(const std::string& text, int& depth) {
    if (text == "auto") return depth = 0, true;
    if (text == "rov") return depth = 1, true;
    if (text == "fallback") return depth = 2, true;
    return false;
}

std::string depth_text(int depth) { return depth == 1 ? "rov" : depth == 2 ? "fallback" : "auto"; }

bool parse_texture_filter(const std::string& text, int& filter) {
    if (text == "nearest") return filter = 0, true;
    if (text == "bilinear") return filter = 1, true;
    if (text == "anisotropic") return filter = 2, true;
    return false;
}

std::string texture_filter_text(int filter) {
    return filter == 1 ? "bilinear" : filter == 2 ? "anisotropic" : "nearest";
}

bool parse_anisotropy(const std::string& text, int& anisotropy) {
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != 0 || n < 2 || n > 16) return false;
    anisotropy = int(n);
    return true;
}

bool parse_geometry(const std::string& text, int& geometry) {
    if (text == "game") return geometry = 0, true;
    if (text == "float") return geometry = 1, true;
    return false;
}

std::string geometry_text(int geometry) { return geometry == 1 ? "float" : "game"; }

bool parse_shadow(const std::string& text, int& shadow) {
    if (text == "game") return shadow = 0, true;
    if (text == "hd") return shadow = 1, true;
    return false;
}

std::string shadow_text(int shadow) { return shadow == 1 ? "hd" : "game"; }

bool parse_detail(const std::string& text, int& detail) {
    if (text == "game") return detail = 0, true;
    if (text == "best") return detail = 1, true;
    return false;
}

std::string detail_text(int detail) { return detail == 0 ? "game" : "best"; }

namespace {
// The disc's songs as SOUND on the OPTIONS screen names them, with their entries in the game's sound table.
constexpr struct {
    const char* name;
    int entry;
} kSongs[] = {{"game", 0},
              {"so-high", 0x23},
              {"are-u-wake-up", 0x25},
              {"dont-drop-me", 0x24},
              {"sonic-drive", 0x2b},
              {"intense", 0x29},
              {"rising-high", 0x2f},
              {"brave-nu-charge", 0x2c},
              {"higher-streamer", 0x2a},
              {"condition-red", 0x26},
              {"inductee", 0x2d},
              {"target", 0x27},
              {"loose-control", 0x28},
              {"cool-tropics", 0x2e},
              {"regen", 0x7c},
              {"conditioned-reflex", 0x7f}};
}  // namespace

bool parse_music(const std::string& text, int& music) {
    for (const auto& s : kSongs)
        if (text == s.name) return music = s.entry, true;
    return false;
}

std::string music_text(int music) {
    for (const auto& s : kSongs)
        if (music == s.entry) return s.name;
    return "game";
}

bool parse_bonus(const std::string& text, bool& all) {
    if (text == "earned") return all = false, true;
    if (text == "all") return all = true, true;
    return false;
}

bool parse_event(const std::string& text, int& event) {
    if (text == "off") return event = 0, true;
    if (text == "christmas") return event = 1, true;
    if (text == "valentine") return event = 2, true;
    if (text == "april") return event = 3, true;
    return false;
}

std::string event_text(int event) {
    return event == 1 ? "christmas" : event == 2 ? "valentine" : event == 3 ? "april" : "off";
}

bool parse_display(const std::string& text, int& display) {
    if (text == "sharp") return display = 0, true;
    if (text == "crt") return display = 1, true;
    return false;
}

std::string display_text(int display) { return display == 1 ? "crt" : "sharp"; }

bool parse_crt_mask(const std::string& text, int& mask) {
    if (text == "none") return mask = 0, true;
    if (text == "aperture") return mask = 1, true;
    if (text == "slot") return mask = 2, true;
    if (text == "shadow") return mask = 3, true;
    return false;
}

std::string crt_mask_text(int mask) {
    return mask == 0 ? "none" : mask == 2 ? "slot" : mask == 3 ? "shadow" : "aperture";
}

bool parse_crt_strength(const std::string& text, int& strength) {
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != 0 || n < 0 || n > 100) return false;
    strength = int(n);
    return true;
}

bool parse_crt_beam_brightness(const std::string& text, int& brightness) {
    char* end = nullptr;
    const long n = std::strtol(text.c_str(), &end, 10);
    if (text.empty() || *end != 0 || n < 25 || n > 100) return false;
    brightness = int(n);
    return true;
}

bool parse_switch(const std::string& text, bool& on) { return parse_bool(text, on); }

namespace {

// The file's keys in order: section, key, the value as written, the comment written above a key the file lacks.
struct KeyEntry {
    const char* section;
    const char* key;
    std::string (*text)(const Settings&);
    const char* comment;
};

const std::vector<KeyEntry>& key_entries() {
    static const std::vector<KeyEntry> entries = {
        {"game", "disc", [](const Settings& s) { return s.disc; },
         "; Your own disc image of the game (.chd), e.g. disc = D:\\Saturn\\Game.chd.\n"
         "; A relative path is read from this file's folder. Empty: the .chd beside the exe."},
        {"game", "settings_shown", [](const Settings& s) { return std::string(s.settings_shown ? "true" : "false"); },
         "; false: the settings menu opens by itself at the next start, once (closing it writes true)."},
        {"game", "tick", [](const Settings& s) { return std::to_string(s.tick); },
         "; The game's logic rate: 60 (a real game step every field, no in-between pictures) or 30 (the game\n"
         "; steps every second field, as on the Saturn). Taken when a race starts. No effect with\n"
         "; resolution = original (always 30 there)."},
        {"game", "music", [](const Settings& s) { return music_text(s.music); },
         "; The races' song: game (the game's own choice for each race) or so-high, are-u-wake-up, dont-drop-me,\n"
         "; sonic-drive, intense, rising-high, brave-nu-charge, higher-streamer, condition-red, inductee, target,\n"
         "; loose-control, cool-tropics, regen or conditioned-reflex (Sega Rally's). The qualifying heat has none."},
        {"game", "bonus", [](const Settings& s) { return std::string(s.bonus ? "all" : "earned"); },
         "; The bonus cars, courses and modes: earned (as your save has them) or all (open; your save's own unlocks\n"
         "; are not changed). On the SATURN SIDE's car select, X or Z picks a bonus car."},
        {"game", "event", [](const Settings& s) { return event_text(s.event); },
         "; The event GLOBAL NET EVENT starts on the SATURN SIDE's menu: off, christmas, valentine or april."},
        {"game", "check_updates", [](const Settings& s) { return std::string(s.check_updates ? "true" : "false"); },
         "; true: at a start, the game asks GitHub for its latest release and, when there is a newer one, offers once\n"
         "; to download and install it (your settings and saves are kept). false: no check."},
        {"game", "update_notified", [](const Settings& s) { return s.update_notified; },
         "; The release the update check last offered (written by it; not asked about again)."},
        {"window", "scale", [](const Settings& s) { return std::to_string(s.scale); },
         "; The window is scale x 240 pixels high (1 to 8); scale x 320 wide, or wider to fit a wider aspect\n"
         "; when the resolution is not original."},
        {"window", "fullscreen", [](const Settings& s) { return std::string(s.fullscreen ? "true" : "false"); },
         "; true: borderless full screen at the desktop's size."},
        {"video", "aspect", [](const Settings& s) { return aspect_text(s.aspect); },
         "; The picture's display aspect: 4:3 (the Saturn's TV), any W:H, or fill (the whole window). With a\n"
         "; resolution other than original, a wider aspect widens the 3D view (widescreen, Hor+: the vertical\n"
         "; field of view stays the game's). With resolution = original it has no effect: the 4:3 picture."},
        {"video", "resolution", [](const Settings& s) { return resolution_text(s.resolution); },
         "; The HD version's internal resolution (display = sharp): original (the Saturn's own picture), 1x to 8x,\n"
         "; or window (drawn at the size it takes in the window). The CRT version's is crt_resolution."},
        {"video", "hud", [](const Settings& s) { return hud_text(s.hud); },
         "; The HUD on a widescreen picture: race (each element at its own proportions, kept centred or at its\n"
         "; distance to the nearer edge), fixed (the whole 4:3 HUD centred) or stretch (stretched with the\n"
         "; picture). No effect with resolution = original or a 4:3 aspect."},
        {"video", "renderer", [](const Settings& s) { return renderer_text(s.renderer); },
         "; The enhanced picture's renderer: modern (the 3D scene as triangles at the picture's size, with a\n"
         "; depth buffer and perspective-correct textures; HUD, menus and backgrounds as the Saturn draws them)\n"
         "; or saturn (the Saturn's dots drawn at the scale). No effect with resolution = original."},
        {"video", "draw_distance", [](const Settings& s) { return draw_distance_text(s.draw_distance); },
         "; With the modern renderer: extended (the course a few blocks past what the game draws, the edge fading in:\n"
         "; no pop-in near the car and no far road in the sky), full (the whole course and its scenery) or game\n"
         "; (what the game itself draws). No effect with the saturn renderer or resolution = original."},
        {"video", "depth", [](const Settings& s) { return depth_text(s.depth); },
         "; The modern renderer's depth test: auto (rov when the GPU has rasterizer-ordered views, else\n"
         "; fallback), rov, or fallback (the same picture without them, at more GPU time and memory)."},
        {"video", "texture_filter", [](const Settings& s) { return texture_filter_text(s.texture_filter); },
         "; The modern renderer's texture filter: bilinear (the default: the shown texels around each point are\n"
         "; filtered by their colours; the shapes stay the same), anisotropic (bilinear, plus up to `anisotropy`\n"
         "; bilinear taps along the long axis of a pixel's footprint: sharper road and walls at a grazing angle)\n"
         "; or nearest (each texel as the VDP1 draws it). bilinear and anisotropic also smooth the sky plane.\n"
         "; No effect with the saturn renderer or resolution = original."},
        {"video", "anisotropy", [](const Settings& s) { return std::to_string(s.anisotropy); },
         "; With texture_filter = anisotropic: the most bilinear taps a pixel takes along its footprint (2 to 16)."},
        {"video", "geometry", [](const Settings& s) { return geometry_text(s.geometry); },
         "; The modern renderer's geometry: float (the default: the course, the objects and the cars drawn from their\n"
         "; model data, back faces culled and the near plane cut in float; scenery depth-tested plain; cars and\n"
         "; shadows keep the game's order within 2 units) or game (the game's own captured polygons, as the Saturn\n"
         "; culls them). Needs draw_distance = full. No effect with the saturn renderer or resolution = original."},
        {"video", "shadow", [](const Settings& s) { return shadow_text(s.shadow); },
         "; The cars' shadows with the modern renderer: hd (the default: the game's shadow shape, crisp and half dark,\n"
         "; laid on the surface under each car, following its slope and kerbs) or game (the game's own shadow\n"
         "; polygons). No effect with the saturn renderer or resolution = original."},
        {"video", "detail", [](const Settings& s) { return detail_text(s.detail); },
         "; The level of detail with the modern renderer: best (the default: the most detailed models at every\n"
         "; distance) or game (simpler models far away, as on the Saturn). No effect with the saturn renderer or\n"
         "; resolution = original."},
        {"video", "display", [](const Settings& s) { return display_text(s.display); },
         "; The version (D0006): sharp (the HD version: the picture scaled to the window, every dot square, at\n"
         "; `resolution`) or crt (the CRT version: a CRT's picture at the window's size, scanlines, a phosphor mask\n"
         "; and glow, drawn from the Saturn-sized picture at crt_resolution)."},
        {"video", "crt_resolution", [](const Settings& s) { return resolution_text(s.crt_resolution); },
         "; With display = crt: 1x (the Saturn's own dots) or 2x (each line drawn twice as fine, then averaged:\n"
         "; less shimmer)."},
        {"video", "crt_mask", [](const Settings& s) { return crt_mask_text(s.crt_mask); },
         "; With display = crt: the phosphor mask, aperture (stripes, as a Trinitron), slot (stripes cut in\n"
         "; slots, as most TVs), shadow (dots) or none. Below about 1080 lines only the scanlines are drawn."},
        {"video", "crt_strength", [](const Settings& s) { return std::to_string(s.crt_strength); },
         "; With display = crt: how deep the scanlines and the mask are, 0 to 100."},
        {"video", "crt_beam", [](const Settings& s) { return std::string(s.crt_beam ? "on" : "off"); },
         "; With display = crt: on draws each field as a CRT's beam does, a band rolling down over the display's\n"
         "; refreshes (4 a field at 240 Hz, 2 at 120 Hz) with the phosphor fading behind it, for a CRT's motion\n"
         "; clarity. Needs 120 Hz or more; G-Sync / FreeSync may stay on. At 120 or 240 Hz the game then runs\n"
         "; 0.1% fast (60.00 fields a second), the sound pitched to match. Dimmer than off, and it can flicker as\n"
         "; a CRT did; on a display that cannot pace it, it falls back to off (said once)."},
        {"video", "crt_beam_brightness", [](const Settings& s) { return std::to_string(s.crt_beam_brightness); },
         "; With crt_beam = on: the beam's brightness, 25 to 100. Lower makes bright areas strobe as fully as dark\n"
         "; ones (35: white too) but dims the picture; 100 keeps the brightness, and bright areas barely strobe."},
        {"debug", "frame_log", [](const Settings& s) { return s.frame_log; },
         "; A CSV of per-field timings is written to this file when set (empty: none)."},
    };
    return entries;
}

}  // namespace

std::string settings_text(const Settings& s, const std::string& ini) {
    std::vector<IniProblem> ignored;
    IniDocument doc = IniDocument::parse(ini.empty() ? std::string(kHeader) : ini, ignored);
    for (const KeyEntry& e : key_entries()) doc.set(e.section, e.key, e.text(s), e.comment);
    return doc.text();
}

std::string settings_text_keys(const Settings& s, const std::string& ini, const std::vector<std::string>& keys) {
    std::vector<IniProblem> ignored;
    IniDocument doc = IniDocument::parse(ini.empty() ? std::string(kHeader) : ini, ignored);
    for (const KeyEntry& e : key_entries())
        if (std::find(keys.begin(), keys.end(), e.key) != keys.end()) doc.set(e.section, e.key, e.text(s), e.comment);
    return doc.text();
}

const std::vector<std::string>& settings_keys() {
    static const std::vector<std::string> keys = [] {
        std::vector<std::string> k;
        for (const KeyEntry& e : key_entries()) k.push_back(e.key);
        return k;
    }();
    return keys;
}

std::string setting_text(const Settings& s, const std::string& key) {
    for (const KeyEntry& e : key_entries())
        if (key == e.key) return e.text(s);
    return {};
}

void copy_setting(const Settings& from, Settings& to, const std::string& key) {
    if (key == "disc") to.disc = from.disc;
    else if (key == "settings_shown") to.settings_shown = from.settings_shown;
    else if (key == "tick") to.tick = from.tick;
    else if (key == "music") to.music = from.music;
    else if (key == "bonus") to.bonus = from.bonus;
    else if (key == "event") to.event = from.event;
    else if (key == "detail") to.detail = from.detail;
    else if (key == "check_updates") to.check_updates = from.check_updates;
    else if (key == "update_notified") to.update_notified = from.update_notified;
    else if (key == "scale") to.scale = from.scale;
    else if (key == "fullscreen") to.fullscreen = from.fullscreen;
    else if (key == "aspect") to.aspect = from.aspect;
    else if (key == "resolution") to.resolution = from.resolution;
    else if (key == "hud") to.hud = from.hud;
    else if (key == "renderer") to.renderer = from.renderer;
    else if (key == "draw_distance") to.draw_distance = from.draw_distance;
    else if (key == "depth") to.depth = from.depth;
    else if (key == "texture_filter") to.texture_filter = from.texture_filter;
    else if (key == "anisotropy") to.anisotropy = from.anisotropy;
    else if (key == "geometry") to.geometry = from.geometry;
    else if (key == "shadow") to.shadow = from.shadow;
    else if (key == "display") to.display = from.display;
    else if (key == "crt_resolution") to.crt_resolution = from.crt_resolution;
    else if (key == "crt_mask") to.crt_mask = from.crt_mask;
    else if (key == "crt_strength") to.crt_strength = from.crt_strength;
    else if (key == "crt_beam") to.crt_beam = from.crt_beam;
    else if (key == "crt_beam_brightness") to.crt_beam_brightness = from.crt_beam_brightness;
    else if (key == "frame_log") to.frame_log = from.frame_log;
}

bool parse_setting(const std::string& key, const std::string& text, Settings& s) {
    Settings t = s;
    bool ok = false;
    if (key == "disc") t.disc = text, ok = true;
    else if (key == "settings_shown") ok = parse_bool(text, t.settings_shown);
    else if (key == "tick") ok = parse_tick(text, t.tick);
    else if (key == "music") ok = parse_music(text, t.music);
    else if (key == "bonus") ok = parse_bonus(text, t.bonus);
    else if (key == "event") ok = parse_event(text, t.event);
    else if (key == "detail") ok = parse_detail(text, t.detail);
    else if (key == "check_updates") ok = parse_bool(text, t.check_updates);
    else if (key == "update_notified") t.update_notified = text, ok = true;
    else if (key == "scale") {
        char* end = nullptr;
        const long n = std::strtol(text.c_str(), &end, 10);
        ok = !text.empty() && *end == 0 && n >= 1 && n <= 8;
        if (ok) t.scale = int(n);
    } else if (key == "fullscreen") ok = parse_bool(text, t.fullscreen);
    else if (key == "aspect") ok = parse_aspect(text, t.aspect);
    else if (key == "resolution") ok = parse_resolution(text, t.resolution);
    else if (key == "hud") ok = parse_hud(text, t.hud);
    else if (key == "renderer") ok = parse_renderer(text, t.renderer);
    else if (key == "draw_distance") ok = parse_draw_distance(text, t.draw_distance);
    else if (key == "depth") ok = parse_depth(text, t.depth);
    else if (key == "texture_filter") ok = parse_texture_filter(text, t.texture_filter);
    else if (key == "anisotropy") ok = parse_anisotropy(text, t.anisotropy);
    else if (key == "geometry") ok = parse_geometry(text, t.geometry);
    else if (key == "shadow") ok = parse_shadow(text, t.shadow);
    else if (key == "display") ok = parse_display(text, t.display);
    else if (key == "crt_resolution") ok = parse_crt_resolution(text, t.crt_resolution);
    else if (key == "crt_mask") ok = parse_crt_mask(text, t.crt_mask);
    else if (key == "crt_strength") ok = parse_crt_strength(text, t.crt_strength);
    else if (key == "crt_beam") ok = parse_bool(text, t.crt_beam);
    else if (key == "crt_beam_brightness") ok = parse_crt_beam_brightness(text, t.crt_beam_brightness);
    else if (key == "frame_log") t.frame_log = text, ok = true;
    if (ok) s = t;
    return ok;
}

int play_resolution(const Settings& s) {
    return s.display == 1 ? (s.crt_resolution == 1 ? 1 : 2) : s.resolution;
}

int play_tick(const Settings& s) { return s.tick == 60 && play_resolution(s) != 0 ? 60 : 30; }

bool parse_tick(const std::string& text, int& tick) {
    if (text == "30") return tick = 30, true;
    if (text == "60") return tick = 60, true;
    return false;
}

void window_size(const Settings& s, int& width, int& height) {
    width = 320 * s.scale, height = 240 * s.scale;
    if (play_resolution(s) != 0 && s.aspect > 4.0 / 3.0) width = int(std::lround(240.0 * s.scale * s.aspect));
}

bool parse_crt_resolution(const std::string& text, int& resolution) {
    if (text == "1x") return resolution = 1, true;
    if (text == "2x") return resolution = 2, true;
    return false;
}

bool load_settings(const fs::path& path, Settings& out, std::vector<std::string>& problems, std::string& error) {
    out = Settings{};
    std::error_code ec;
    if (!fs::exists(path, ec)) return write_file_atomic(path, settings_text(out, {}), error);
    std::string text;
    if (!read_file(path, text, error)) return false;
    std::vector<IniProblem> lines;
    const IniDocument doc = IniDocument::parse(text, lines);
    for (const IniProblem& p : lines)
        problems.push_back(path.string() + ":" + std::to_string(p.line) + ": " + p.message);
    const auto bad = [&](const char* key, const std::string& v) {
        problems.push_back(path.string() + ": " + key + " = " + v + " is not valid; the default is used");
    };
    if (auto v = doc.value("game", "disc")) {
        out.disc = *v;  // a path copied with its quotes (Explorer's "Copy as path") is taken without them
        if (out.disc.size() >= 2 && out.disc.front() == '"' && out.disc.back() == '"')
            out.disc = out.disc.substr(1, out.disc.size() - 2);
    }
    if (auto v = doc.value("window", "scale")) {
        const int scale = std::atoi(v->c_str());
        if (scale >= 1 && scale <= 8) out.scale = scale;
        else bad("scale", *v);
    }
    if (auto v = doc.value("window", "fullscreen"); v && !parse_bool(*v, out.fullscreen)) bad("fullscreen", *v);
    if (auto v = doc.value("video", "aspect"); v && !parse_aspect(*v, out.aspect)) bad("aspect", *v);
    if (auto v = doc.value("video", "resolution"); v && !parse_resolution(*v, out.resolution)) bad("resolution", *v);
    if (auto v = doc.value("video", "hud"); v && !parse_hud(*v, out.hud)) bad("hud", *v);
    if (auto v = doc.value("video", "renderer"); v && !parse_renderer(*v, out.renderer)) bad("renderer", *v);
    if (auto v = doc.value("video", "draw_distance"); v && !parse_draw_distance(*v, out.draw_distance))
        bad("draw_distance", *v);
    if (auto v = doc.value("video", "depth"); v && !parse_depth(*v, out.depth)) bad("depth", *v);
    if (auto v = doc.value("video", "texture_filter"); v && !parse_texture_filter(*v, out.texture_filter))
        bad("texture_filter", *v);
    if (auto v = doc.value("video", "anisotropy"); v && !parse_anisotropy(*v, out.anisotropy)) bad("anisotropy", *v);
    if (auto v = doc.value("video", "geometry"); v && !parse_geometry(*v, out.geometry)) bad("geometry", *v);
    if (auto v = doc.value("video", "shadow"); v && !parse_shadow(*v, out.shadow)) bad("shadow", *v);
    if (auto v = doc.value("video", "detail"); v && !parse_detail(*v, out.detail)) bad("detail", *v);
    if (auto v = doc.value("game", "music"); v && !parse_music(*v, out.music)) bad("music", *v);
    if (auto v = doc.value("game", "bonus"); v && !parse_bonus(*v, out.bonus)) bad("bonus", *v);
    if (auto v = doc.value("game", "event"); v && !parse_event(*v, out.event)) bad("event", *v);
    if (auto v = doc.value("video", "display"); v && !parse_display(*v, out.display)) bad("display", *v);
    if (auto v = doc.value("video", "crt_mask"); v && !parse_crt_mask(*v, out.crt_mask)) bad("crt_mask", *v);
    if (auto v = doc.value("video", "crt_strength"); v && !parse_crt_strength(*v, out.crt_strength))
        bad("crt_strength", *v);
    if (auto v = doc.value("video", "crt_beam"); v && !parse_bool(*v, out.crt_beam)) bad("crt_beam", *v);
    if (auto v = doc.value("video", "crt_beam_brightness");
        v && !parse_crt_beam_brightness(*v, out.crt_beam_brightness))
        bad("crt_beam_brightness", *v);
    if (auto v = doc.value("debug", "frame_log")) out.frame_log = *v;
    if (auto v = doc.value("game", "settings_shown"); v && !parse_bool(*v, out.settings_shown)) bad("settings_shown", *v);
    if (auto v = doc.value("game", "tick"); v && !parse_tick(*v, out.tick)) bad("tick", *v);
    if (auto v = doc.value("game", "check_updates"); v && !parse_bool(*v, out.check_updates)) bad("check_updates", *v);
    if (auto v = doc.value("game", "update_notified")) out.update_notified = *v;
    if (auto v = doc.value("video", "crt_resolution")) {
        if (!parse_crt_resolution(*v, out.crt_resolution)) bad("crt_resolution", *v);
    } else if (out.display == 1 && (out.resolution == 1 || out.resolution == 2)) {
        out.crt_resolution = out.resolution;  // a file from before D0006: its CRT drew from this
    }
    return true;
}

}  // namespace spe::host
