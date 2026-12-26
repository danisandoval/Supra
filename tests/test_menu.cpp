// Question: does the settings menu (D0006) draw in the game's own font, and is every text it shows drawable by that
// font? The rows' text needs no disc; the font's glyphs and a drawn label need the owner's disc (1.BIN, MOJICG.BIN and
// MOJIPAL.BIN from local/) and skip (77) without it.
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "app/settings_font.h"
#include "app/settings_menu.h"
#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "check.h"
#include "host/atomic_file.h"
#include "host/settings.h"
#include "host/settings_rows.h"

using namespace spe::app;
using namespace spe::cd;
namespace fs = std::filesystem;

int main() {
    // Every text the rows show is drawable: the labels, the descriptions and the values' labels (capitals, digits, the
    // space, '.', '-' and ':').
    int bad = 0;
    const auto drawable = [&](const std::string& text, const char* what) {
        for (const char c : text)
            if (!SettingsFont::has(c)) {
                std::fprintf(stderr, "%s: '%c' is not in the font: %s\n", what, c, text.c_str());
                ++bad;
                break;
            }
    };
    for (const spe::host::SettingsRow& row : spe::host::settings_rows()) {
        drawable(std::string(row.label), "label");
        drawable(std::string(row.description), "description");
        for (const spe::host::SettingsValue& v : row.values) drawable(v.label, "value");
    }
    CHECK_EQ(bad, 0);
    CHECK(spe::host::row_problems().empty());

    // The glyph list: a space, A-Z, 0-9, '.' 37, '-' 38 (1.BIN's text printer order).
    CHECK_EQ(SettingsFont::glyph(' '), 0);
    CHECK_EQ(SettingsFont::glyph('A'), 1);
    CHECK_EQ(SettingsFont::glyph('z'), 26);
    CHECK_EQ(SettingsFont::glyph('0'), 27);
    CHECK_EQ(SettingsFont::glyph('9'), 36);
    CHECK_EQ(SettingsFont::glyph('.'), 37);
    CHECK_EQ(SettingsFont::glyph('-'), 38);
    CHECK_EQ(SettingsFont::glyph('?'), -1);
    CHECK(SettingsFont::has(':'));

    // With the disc: the font loads and a label draws ink.
    std::vector<fs::path> found;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(fs::path(SPE_SOURCE_DIR) / "local", ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) {
        std::printf("skipped: no .chd in local/ (the font is read from the disc)\n");
        return bad || spe::test::failures ? 1 : 77;
    }
    std::sort(found.begin(), found.end());
    std::string error;
    auto disc = ChdDisc::open(found.front().string(), error);
    CHECK(disc != nullptr);
    if (!disc) return 1;
    auto iso = Iso9660::mount(*disc, error);
    CHECK(iso.has_value());
    if (!iso) return 1;

    SettingsFont font;
    CHECK(font.load(*iso, error));
    if (!font.loaded()) {
        std::fprintf(stderr, "font: %s\n", error.c_str());
        return 1;
    }
    Canvas canvas;
    canvas.reset(160, 32);
    const int advanced = font.draw(canvas, 0, 0, "A:", Ink::White);
    CHECK_EQ(advanced, 2 * SettingsFont::kAdvance);
    int inked = 0;
    for (std::size_t i = 3; i < canvas.rgba.size(); i += 4) inked += canvas.rgba[i] != 0;
    CHECK(inked > 40);  // a letter and two full stops: the font's dots, not a blank cell
    std::printf("font: A and ':' drew %d dots\n", inked);

    // The menu played by hand, by its inputs: open, release, Right on the first row, Back. It closes, the values in
    // force change, and the file gets the changed key and settings_shown, its own comment kept.
    const fs::path ini = fs::temp_directory_path() / "supra_test_menu.ini";
    CHECK(spe::host::write_file_atomic(ini, spe::host::settings_text({}, {}) + "; the player's own note\n", error));
    spe::host::Settings file;
    std::vector<std::string> problems;
    CHECK(spe::host::load_settings(ini, file, problems, error));
    CHECK(problems.empty());
    SettingsMenu menu(ini, file, file, {}, true);
    CHECK(menu.load_font(*iso));
    CHECK(menu.wants_first_open());
    menu.open(true);
    CHECK(menu.is_open());
    MenuInput in;
    menu.input(in);  // everything released
    in.pads[0] = 1u << 15;  // Right
    menu.input(in);
    in.pads[0] = 0;
    menu.input(in);
    spe::host::Settings now;
    CHECK(menu.take_change(now));
    in.back = true;
    menu.input(in);
    CHECK(!menu.is_open());
    std::string text;
    CHECK(spe::host::read_file(ini, text, error));
    CHECK(text.find("; the player's own note") != std::string::npos);
    CHECK(text.find("settings_shown = true") != std::string::npos);
    spe::host::Settings after;
    CHECK(spe::host::load_settings(ini, after, problems, error));
    int changed = 0;
    for (const std::string& key : spe::host::settings_keys())
        if (key != "settings_shown" && spe::host::setting_text(after, key) != spe::host::setting_text(file, key)) {
            std::printf("menu: %s %s -> %s\n", key.c_str(), spe::host::setting_text(file, key).c_str(),
                        spe::host::setting_text(after, key).c_str());
            ++changed;
        }
    CHECK_EQ(changed, 1);
    // From the default bilinear filter, one Right selects anisotropic. The
    // next row then controls its tap limit. Both values must survive a restart.
    SettingsMenu filters(ini, file, file, {}, true);
    CHECK(filters.load_font(*iso));
    filters.open(false);
    filters.input({});
    const auto press = [&](std::uint16_t button) {
        MenuInput input;
        input.pads[0] = button;
        filters.input(input);
        filters.input({});
    };
    for (const auto& row : spe::host::settings_rows()) {
        if (row.key == "texture_filter") {
            std::size_t width = row.values.size() - 1;
            for (const auto& value : row.values) width += value.label.size();
            CHECK(width <= 19);
            break;
        }
        press(1u << 13);
    }
    press(1u << 15);
    CHECK(filters.take_change(now));
    CHECK_EQ(now.texture_filter, 2);
    press(1u << 13);
    press(1u << 15);
    CHECK(filters.take_change(now));
    CHECK_EQ(now.anisotropy, 16);
    filters.input(in);  // Back
    CHECK(spe::host::load_settings(ini, after, problems, error));
    CHECK_EQ(after.texture_filter, 2);
    CHECK_EQ(after.anisotropy, 16);
    // QUIT TO WINDOWS (D0010), the last line: one press asks again, another key takes it back, two in a row quit.
    SettingsMenu quit(ini, file, file, {}, true);
    CHECK(quit.load_font(*iso));
    quit.open(false);
    quit.input({});
    const auto key = [&](std::uint16_t button) {
        MenuInput input;
        input.pads[0] = button;
        quit.input(input);
        quit.input({});
    };
    key(1u << 12);  // Up from the first row: the last line
    key(1u << 10);  // A
    CHECK(quit.is_open() && !quit.take_quit());
    key(1u << 12);  // Up: away
    key(1u << 13);  // Down: back on it
    key(1u << 10);
    CHECK(quit.is_open() && !quit.take_quit());
    key(1u << 10);
    CHECK(!quit.is_open());
    CHECK(quit.take_quit());
    CHECK(!quit.take_quit());
    fs::remove(ini, ec);
    return spe::test::failures ? 1 : 0;
}
