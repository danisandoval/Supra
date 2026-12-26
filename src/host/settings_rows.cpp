#include "host/settings_rows.h"

#include <algorithm>
#include <cmath>

namespace spe::host {

namespace {

std::vector<SettingsValue> range(int from, int to, int step, const char* suffix = "") {
    std::vector<SettingsValue> v;
    for (int n = from; n <= to; n += step) {
        const std::string text = std::to_string(n);
        v.push_back({text + (*suffix ? std::string(1, *suffix == 'X' ? 'x' : *suffix) : ""), text + suffix});
    }
    return v;
}

bool beam_on(const Settings& s) { return s.crt_beam && s.display == 1 && play_resolution(s) != 0; }

}  // namespace

const std::vector<SettingsRow>& settings_rows() {
    static const std::vector<SettingsRow> rows = [] {
        std::vector<SettingsRow> r;
        r.push_back({SettingsGroup::Version, "display", "VERSION", "HD: SHARP. CRT: AS ON A CRT SCREEN",
                     {{"sharp", "HD"}, {"crt", "CRT"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Game, "music", "MUSIC", "THE RACE SONG. QUALIFYING HAS NONE",
                     {{"game", "GAME"},
                      {"so-high", "SO HIGH"},
                      {"are-u-wake-up", "ARE U WAKE UP"},
                      {"dont-drop-me", "DONT DROP ME"},
                      {"sonic-drive", "SONIC DRIVE"},
                      {"intense", "INTENSE"},
                      {"rising-high", "RISING HIGH"},
                      {"brave-nu-charge", "BRAVE NU CHARGE"},
                      {"higher-streamer", "HIGHER STREAMER"},
                      {"condition-red", "CONDITION RED"},
                      {"inductee", "INDUCTEE"},
                      {"target", "TARGET"},
                      {"loose-control", "LOOSE CONTROL"},
                      {"cool-tropics", "COOL TROPICS"},
                      {"regen", "REGEN"},
                      {"conditioned-reflex", "CONDITIONED REFLEX"}},
                     SettingWhen::Now});
        r.push_back({SettingsGroup::Game, "bonus", "BONUS", "ALL: X OR Z ON SATURN SIDE CARS",
                     {{"earned", "EARNED"}, {"all", "ALL"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Game, "event", "EVENT", "NET EVENT ON THE SATURN SIDE MENU",
                     {{"off", "OFF"}, {"christmas", "XMAS"}, {"valentine", "HIT-RUN"}, {"april", "APRIL"}},
                     SettingWhen::Now});
        std::vector<SettingsValue> hd ={{"window", "WINDOW"}};
        for (const SettingsValue& v : range(2, 8, 1, "X")) hd.push_back(v);
        hd.push_back({"original", "ORIGINAL"});
        r.push_back({SettingsGroup::Hd, "resolution", "RESOLUTION", "THE SIZE THE PICTURE IS DRAWN AT", hd,
                     SettingWhen::Now});
        r.push_back({SettingsGroup::Crt, "crt_resolution", "RESOLUTION", "1X: SATURN DOTS. 2X: LESS SHIMMER",
                     {{"1x", "1X"}, {"2x", "2X"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Crt, "crt_mask", "MASK", "THE PHOSPHOR MASK OF THE SCREEN",
                     {{"aperture", "APERTURE"}, {"slot", "SLOT"}, {"shadow", "SHADOW"}, {"none", "NONE"}},
                     SettingWhen::Now});
        r.push_back({SettingsGroup::Crt, "crt_strength", "STRENGTH", "HOW DEEP THE SCANLINES AND MASK ARE",
                     range(0, 100, 10), SettingWhen::Now});
        r.push_back({SettingsGroup::Crt, "crt_beam", "BEAM", "A CRT BEAM. NEEDS 120 HZ OR MORE",
                     {{"off", "OFF"}, {"on", "ON"}}, SettingWhen::Restart});
        r.push_back({SettingsGroup::Crt, "crt_beam_brightness", "BRIGHTNESS", "THE BEAM LIGHT. LOWER: MORE STROBE",
                     range(25, 100, 5), SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "aspect", "ASPECT", "THE PICTURE SHAPE. WIDER SEES MORE",
                     {{"4:3", "4:3"}, {"16:9", "16:9"}, {"16:10", "16:10"}, {"21:9", "21:9"}, {"fill", "FILL"}},
                     SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "hud", "HUD", "THE HUD ON A WIDE PICTURE",
                     {{"race", "RACE"}, {"fixed", "FIXED"}, {"stretch", "STRETCH"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "renderer", "RENDERER", "MODERN: 3D AT THE FULL SIZE",
                     {{"modern", "MODERN"}, {"saturn", "SATURN"}}, SettingWhen::Restart});
        // Keep all three choices visible in the menu's 19-character value column.
        r.push_back({SettingsGroup::Picture, "texture_filter", "TEXTURES", "NEAREST. BILINEAR. ANISOTROPIC.",
                     {{"nearest", "NEAREST"}, {"bilinear", "BILIN"}, {"anisotropic", "ANISO"}},
                     SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "anisotropy", "ANISOTROPY", "SHARPER ROAD AT A LOW ANGLE",
                     {{"2", "2"}, {"4", "4"}, {"8", "8"}, {"16", "16"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "geometry", "GEOMETRY", "FLOAT: EVERY MODEL DRAWN WHOLE",
                     {{"float", "FLOAT"}, {"game", "GAME"}}, SettingWhen::Restart});
        r.push_back({SettingsGroup::Picture, "shadow", "CAR SHADOWS", "HD: CRISP. ON THE ROAD UNDER THE CAR",
                     {{"hd", "HD"}, {"game", "GAME"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "detail", "DETAIL", "GAME: SIMPLER MODELS FAR AWAY",
                     {{"best", "BEST"}, {"game", "GAME"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Picture, "draw_distance", "DRAW DISTANCE", "EXTENDED: 8 EXTRA BLOCKS EACH WAY",
                     {{"extended", "EXTENDED"}, {"full", "FULL"}, {"game", "GAME"}}, SettingWhen::Restart});
        // (taken when a race starts: the menu sets it now, the next race runs at it; D0007)
        r.push_back({SettingsGroup::Picture, "tick", "GAME LOGIC", "60: EVERY FIELD. FROM THE NEXT RACE",
                     {{"30", "30"}, {"60", "60"}}, SettingWhen::Now});
        r.push_back({SettingsGroup::Window, "fullscreen", "SCREEN", "A WINDOW OR THE FULL SCREEN",
                     {{"false", "WINDOW"}, {"true", "FULL SCREEN"}}, SettingWhen::Now});
        std::vector<SettingsValue> scales;  // the file holds a bare number (scale = 2), the row shows 2X
        for (int n = 1; n <= 8; ++n) scales.push_back({std::to_string(n), std::to_string(n) + "X"});
        r.push_back({SettingsGroup::Window, "scale", "WINDOW SIZE", "1X IS 320 BY 240", scales, SettingWhen::Now});
        return r;
    }();
    return rows;
}

std::string_view group_label(SettingsGroup group) {
    switch (group) {
    case SettingsGroup::Version: return "";
    case SettingsGroup::Game: return "GAME";
    case SettingsGroup::Hd: return "HD VERSION";
    case SettingsGroup::Crt: return "CRT VERSION";
    case SettingsGroup::Picture: return "PICTURE";
    case SettingsGroup::Window: return "WINDOW";
    }
    return "";
}

const std::vector<std::string_view>& file_only_settings() {
    static const std::vector<std::string_view> keys = {"disc",         "settings_shown", "check_updates",
                                                       "update_notified", "depth",        "frame_log"};
    return keys;
}

std::vector<std::string> row_problems() {
    std::vector<std::string> out;
    const auto& rows = settings_rows();
    const auto& only = file_only_settings();
    for (const std::string& key : settings_keys()) {
        const bool in_rows = std::any_of(rows.begin(), rows.end(), [&](const SettingsRow& r) { return r.key == key; });
        const bool in_only = std::find(only.begin(), only.end(), key) != only.end();
        if (in_rows == in_only)
            out.push_back(key + (in_rows ? " is both a row and file-only" : " has no row and is not file-only"));
    }
    const Settings defaults;
    for (const SettingsRow& r : rows) {
        const std::string key(r.key);
        if (std::find(settings_keys().begin(), settings_keys().end(), key) == settings_keys().end())
            out.push_back("row " + std::string(r.label) + " names no key of the file: " + key);
        for (const SettingsValue& v : r.values) {
            Settings s;
            if (!parse_setting(key, v.written, s)) out.push_back(key + " cannot read the row's value " + v.written);
            if (std::count_if(r.values.begin(), r.values.end(), [&](const SettingsValue& o) { return o.written == v.written; }) > 1)
                out.push_back(key + " lists " + v.written + " twice");
        }
        if (row_value(r, defaults) < 0) out.push_back(key + "'s default is not one of the row's values");
        if (r.label.size() > 13) out.push_back(std::string(r.label) + " is longer than 13 characters");
        if (r.description.size() > 36) out.push_back(std::string(r.label) + "'s description is longer than 36 characters");
    }
    return out;
}

int row_value(const SettingsRow& row, const Settings& s) {
    const std::string key(row.key);
    if (key == "aspect") {  // by value: "16:9" and "1.77778:1" are the same aspect
        for (std::size_t i = 0; i < row.values.size(); ++i) {
            double a = 0;
            if (parse_aspect(row.values[i].written, a) && std::abs(a - s.aspect) < 1e-4) return int(i);
        }
        return -1;
    }
    const std::string now = setting_text(s, key);
    for (std::size_t i = 0; i < row.values.size(); ++i)
        if (row.values[i].written == now) return int(i);
    return -1;
}

void set_row_value(const SettingsRow& row, Settings& s, int index) {
    if (index < 0 || std::size_t(index) >= row.values.size()) return;
    parse_setting(std::string(row.key), row.values[std::size_t(index)].written, s);
}

bool row_enabled(const SettingsRow& row, const Settings& s, std::string* why) {
    const auto no = [&](const char* reason) {
        if (why) *why = reason;
        return false;
    };
    const std::string_view k = row.key;
    switch (row.group) {
    case SettingsGroup::Version: return true;
    case SettingsGroup::Game: return true;
    case SettingsGroup::Hd:
        if (s.display == 1) return no("THE CRT VERSION IS CHOSEN");
        return true;
    case SettingsGroup::Crt:
        if (s.display != 1) return no("THE HD VERSION IS CHOSEN");
        if (k == "crt_beam_brightness" && !s.crt_beam) return no("THE BEAM IS OFF");
        return true;
    case SettingsGroup::Picture:
        if (play_resolution(s) == 0) return no("NO EFFECT AT THE ORIGINAL RESOLUTION");
        if (k == "hud" && s.aspect > 0 && s.aspect < 4.0 / 3.0 + 1e-3) return no("NO EFFECT AT 4:3");
        if ((k == "texture_filter" || k == "anisotropy" || k == "geometry" || k == "draw_distance" ||
             k == "shadow" || k == "detail") &&
            s.renderer != 1)
            return no("NEEDS THE MODERN RENDERER");
        if (k == "anisotropy" && s.texture_filter != 2) return no("SET TEXTURES TO ANISO");
        if (k == "geometry" && s.draw_distance == 0) return no("NEEDS THE EXTENDED OR FULL DRAW DISTANCE");
        return true;
    case SettingsGroup::Window:
        if (k == "scale" && s.fullscreen) return no("NO EFFECT IN FULL SCREEN");
        return true;
    }
    return true;
}

bool needs_restart(const Settings& before, const Settings& after) {
    return (play_resolution(before) == 0) != (play_resolution(after) == 0) || before.renderer != after.renderer ||
           before.draw_distance != after.draw_distance || before.geometry != after.geometry ||
           beam_on(before) != beam_on(after);
}

}  // namespace spe::host
