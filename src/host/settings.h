// The player's settings file, spe.ini (D0004, after Kamata's settings file): read at start, made with the
// defaults and their comments when missing, written atomically. Unknown keys and comments are kept. The command line
// overrides a setting for one run and is never written back.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace spe::host {

struct Settings {
    // [game]
    // The player's disc image (.chd); relative to the settings file's folder. Empty: searched (host/disc_locate.h).
    std::string disc;
    // The settings menu's own memory (D0006): false (default) opens the menu by itself at the next start played by hand,
    // once; closing it writes true. File only.
    bool settings_shown = false;
    // The game's logic rate (D0007): 60 (default since 1.0.1, owner 2026-12-12: its own step every field, with
    // converted constants; no in-between pictures) or 30 (every second field, as on the Saturn). Taken when a race
    // starts; forced to 30 with resolution = original.
    int tick = 60;
    // The races' song (D0010): "game" (0, default: the game's own choice for the race) or one of the disc's songs, held
    // as its entry in the game's sound table (kSongs in settings.cpp). Taken at once, also during a race.
    int music = 0;
    // The unlockable cars, courses and modes (D0010): "earned" (false, default: as the save has them) or "all" (true:
    // open, the save's own unlocks untouched).
    bool bonus = false;
    // The dated event GLOBAL NET EVENT starts on the SATURN SIDE's menu (D0010): "off" (0, default), "christmas" (1),
    // "valentine" (2) or "april" (3).
    int event = 0;
    // The update check (D0008): true (default) asks GitHub for the latest release at a start played by hand and offers
    // a newer one once. File only.
    bool check_updates = true;
    // The release last offered ("1.0.2"), whatever the answer; empty: none yet. File only, written by the check.
    std::string update_notified;
    // [window]
    int scale = 3;           // the window's client area is scale x 320 x 240 (1..8)
    bool fullscreen = true;  // borderless, at the desktop's size (default since 1.0.1, owner 2026-12-12)
    // [video]
    // The display aspect the picture is shown at, width / height: "4:3" (the Saturn's TV), any "W:H" ("16:9" by
    // default, owner 2026-12-04), or "fill" (the whole window). 0 means fill.
    double aspect = 16.0 / 9.0;
    // The internal resolution (D0005; gfx::kResolution*): "original" (0, the Saturn's own picture), "1x".."8x" (N; 1x
    // is the enhanced picture at the Saturn's own size, for the CRT display, worker AQ 2026-12-04),
    // or "window" (-1, default since the owner's 2026-12-04 request: the picture drawn at the size it takes in the
    // window). `run` keeps its own defaults (original unless asked), so proofs and tests are unchanged.
    int resolution = -1;
    // The HUD on a widescreen picture (D0005, as Kamata's display.hud): "race" (0, default: each 2D element anchored
    // left, centre, right or stretched), "fixed" (1: the 4:3 HUD centred), "stretch" (2). Only with a resolution
    // other than original.
    int hud = 0;
    // The enhanced renderer (D0005 decision 8): "modern" (1, default: the 3D scene as GPU triangles with a depth
    // buffer and perspective-correct textures, at the output's size) or "saturn" (0: the VDP1's dots drawn at the
    // scale). Only with a resolution other than original.
    int renderer = 1;
    // The modern renderer's draw distance (D0005): "extended" (2, default since the owner's 2026-12-13 request: the
    // course blocks a few slots along the course past the game's list, faded in at the edge), "full" (1: every course
    // block and its scenery, drawn by the host from read-only copies) or "game" (0: what the game draws). Extended and
    // full both draw the host's geometry (float, the widescreen scenery). No effect with the saturn renderer.
    int draw_distance = 2;
    // The modern renderer's depth path (D0005, gfx::kDepth*): "auto" (0, default: rov when the GPU has
    // rasterizer-ordered views, else fallback), "rov" (1), "fallback" (2: per-pixel fragment lists replayed in draw
    // order, the same picture without ROVs). No effect with the saturn renderer.
    int depth = 0;
    // The modern renderer's texture filter (D0005): "nearest" (0: each texel as the VDP1 draws it, the picture the
    // modern renderer drew before bilinear) or "bilinear" (1, default since the owner's 2026-12-04 request: the shown
    // texels around each point are filtered by their VDP2 colours, with the word's shape and attributes). No effect
    // with the saturn renderer or resolution = original. `run` keeps nearest unless asked (proofs and tests).
    // "anisotropic" (2, worker AK 2026-12-04): bilinear plus taps along the pixel footprint's long axis (vdp1m.hlsl).
    int texture_filter = 1;
    // With texture_filter = anisotropic: the most bilinear taps a pixel takes along its footprint (2..16; D0005).
    int anisotropy = 8;
    // The modern renderer's course geometry (D0005 step 2): "game" (0: the game's own captured copies, as before) or
    // "float" (1: the course blocks drawn from their model data, every polygon, the facing test and the near clip in
    // float). Needs draw_distance = extended or full. Default float (D0005 step 4; the lead's end pass checks it).
    int geometry = 1;
    // The cars' shadow in the enhanced picture (D0008 point 12, owner 2026-12-18): "hd" (1, default: the game's shadow shape,
    // crisp and half dark (Kamata's look, owner 2026-12-21), the host lays on whatever surface lies under each car, in the 3D pass; the game's shadow polygons left out) or
    // "game" (0: the game's own shadow polygons). No effect with the saturn renderer or resolution = original.
    int shadow = 1;
    // The cars' and the course's level of detail (D0010): "best" (1, default: the most detailed models at every
    // distance, D0008 point 11) or "game" (0: the simpler far models the game swaps in, as on the Saturn). No effect with
    // the saturn renderer or resolution = original (the game's own there).
    int detail = 1;
    // How the enhanced picture reaches the screen (D0005, worker AQ 2026-12-04; gfx::kDisplay*): "sharp" (0, default:
    // the box resample) or "crt" (1: scanlines, a phosphor mask and glow at the output's size, from the 1x or 2x
    // picture; a larger internal resolution is drawn at 2x). No effect with resolution = original.
    int display = 0;
    // With display = crt: the internal resolution the CRT pass draws from, "1x" or "2x" (default; D0006): the CRT
    // version's own, so that `resolution` stays the HD version's. A file without the key that has display = crt and
    // resolution = 1x or 2x takes that.
    int crt_resolution = 2;
    // With display = crt: the phosphor mask, "aperture" (1, default), "slot" (2), "shadow" (3) or "none" (0).
    int crt_mask = 1;
    // With display = crt: the depth of the scanlines and the mask, 0..100 (default 70).
    int crt_strength = 70;
    // With display = crt: the beam simulation (ULMB 2-like), "off" (default) or "on": the display's refreshes are the
    // clock (D0005 "CRT beam, rework"); any refresh rate of at least 2 refreshes a field (120 Hz and up), variable
    // refresh (G-Sync, FreeSync) may stay on. Within 0.3% of a whole number of refreshes a field (120, 240 Hz) each
    // field is exactly that many and the game runs 0.1% fast, the sound pitched to match (D0005 "CRT beam, integer
    // lock").
    bool crt_beam = false;
    // With crt_beam = on: the beam's brightness, 25..100 (default 60): the gain on the picture's linear light before the
    // beam's share. Lower strobes brighter areas fully (35 strobes white), 100 keeps the steady brightness where SDR
    // can show the band's peak (bright areas then barely strobe). Owner's look decides the default (proposal 60).
    int crt_beam_brightness = 60;
    // [debug]
    std::string frame_log;  // a CSV of per-field timings is written here when not empty (src/host/frame_log.h)
};

// The default file beside the exe: spe.ini.
std::filesystem::path default_settings_path();

// Reads `path` into `out` (defaults for what is missing or invalid; each invalid line is one entry of `problems`).
// A missing file is made with the defaults and their comments. False and `error` set only when the file cannot be
// read or made.
bool load_settings(const std::filesystem::path& path, Settings& out, std::vector<std::string>& problems,
                   std::string& error);

// Writes `s` into the text of an existing file `ini` (kept otherwise), or into the default text when `ini` is empty.
std::string settings_text(const Settings& s, const std::string& ini);

// As settings_text, but only the keys named in `keys` (as "key", e.g. "resolution"); the other lines stay as they are
// (the settings menu writes what it changed, D0006).
std::string settings_text_keys(const Settings& s, const std::string& ini, const std::vector<std::string>& keys);

// Every key of the file in its order (D0006: the menu's rows and its file-only list cover them all).
const std::vector<std::string>& settings_keys();

// The value `s` holds for `key` as the file writes it ("" for an unknown key).
std::string setting_text(const Settings& s, const std::string& key);

// Reads `text` as the value of `key` into `s` with that key's own parser; false (s unchanged) when it is not valid.
bool parse_setting(const std::string& key, const std::string& text, Settings& s);

// Copies the setting `key` from `from` to `to` (the command line's values over the file's).
void copy_setting(const Settings& from, Settings& to, const std::string& key);

// The video settings `play` runs with (D0006): with display = crt the internal resolution is crt_resolution (the CRT
// version), else resolution (the HD version); display = crt needs no resolution other than original any more.
int play_resolution(const Settings& s);

// The window's client size for `s`: scale x 240 high; scale x 320 wide, or wider by an aspect wider than 4:3 when the
// resolution is not original (a 16:9 picture fills a 16:9 window).
void window_size(const Settings& s, int& width, int& height);

// The logic rate `play` runs a race at (D0007): `tick`, but 30 with the original resolution (play_resolution 0).
int play_tick(const Settings& s);

// "30" -> 30, "60" -> 60 (Settings::tick); false otherwise.
bool parse_tick(const std::string& text, int& tick);

// "1x" -> 1, "2x" -> 2 (Settings::crt_resolution); false otherwise.
bool parse_crt_resolution(const std::string& text, int& resolution);

// "4:3" -> 1.333..., "fill" -> 0; false when it is neither.
bool parse_aspect(const std::string& text, double& aspect);
std::string aspect_text(double aspect);

// "original" -> 0, "1x".."8x" -> 1..8, "window" -> -1 (Settings::resolution); false when it is none of these.
bool parse_resolution(const std::string& text, int& resolution);
std::string resolution_text(int resolution);

// "race" -> 0, "fixed" -> 1, "stretch" -> 2 (Settings::hud); false when it is none of these.
bool parse_hud(const std::string& text, int& hud);
std::string hud_text(int hud);

// "saturn" -> 0, "modern" -> 1 (Settings::renderer); false when it is neither.
bool parse_renderer(const std::string& text, int& renderer);
std::string renderer_text(int renderer);

// "game" -> 0, "full" -> 1, "extended" -> 2 (Settings::draw_distance); false otherwise.
bool parse_draw_distance(const std::string& text, int& draw_distance);
std::string draw_distance_text(int draw_distance);

// "auto" -> 0, "rov" -> 1, "fallback" -> 2 (Settings::depth); false when it is none of these.
bool parse_depth(const std::string& text, int& depth);
std::string depth_text(int depth);

// "nearest" -> 0, "bilinear" -> 1, "anisotropic" -> 2 (Settings::texture_filter); false when it is none of these.
bool parse_texture_filter(const std::string& text, int& filter);
std::string texture_filter_text(int filter);

// "2".."16" (Settings::anisotropy); false otherwise.
bool parse_anisotropy(const std::string& text, int& anisotropy);

// "game" -> 0, "float" -> 1 (Settings::geometry); false when it is neither.
bool parse_geometry(const std::string& text, int& geometry);
std::string geometry_text(int geometry);

// "game" -> 0, "hd" -> 1 (Settings::shadow); false when it is neither.
bool parse_shadow(const std::string& text, int& shadow);
std::string shadow_text(int shadow);

// "game" -> 0, "best" -> 1 (Settings::detail); false when it is neither.
bool parse_detail(const std::string& text, int& detail);
std::string detail_text(int detail);

// "game" -> 0, a song's name -> its entry (Settings::music); false when it is none of these.
bool parse_music(const std::string& text, int& music);
std::string music_text(int music);

// "earned" -> false, "all" -> true (Settings::bonus); false when it is neither.
bool parse_bonus(const std::string& text, bool& all);

// "off", "christmas", "valentine", "april" -> 0..3 (Settings::event); false when it is none of these.
bool parse_event(const std::string& text, int& event);
std::string event_text(int event);

// "sharp" -> 0, "crt" -> 1 (Settings::display); false when it is neither.
bool parse_display(const std::string& text, int& display);
std::string display_text(int display);

// "none" -> 0, "aperture" -> 1, "slot" -> 2, "shadow" -> 3 (Settings::crt_mask); false when it is none of these.
bool parse_crt_mask(const std::string& text, int& mask);
std::string crt_mask_text(int mask);

// "0".."100" (Settings::crt_strength); false otherwise.
bool parse_crt_strength(const std::string& text, int& strength);

// "25".."100" (Settings::crt_beam_brightness); false otherwise.
bool parse_crt_beam_brightness(const std::string& text, int& brightness);

// "on" / "off" (and true/false, 1/0, yes/no; Settings::crt_beam); false otherwise.
bool parse_switch(const std::string& text, bool& on);

}  // namespace spe::host
