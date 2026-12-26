// The settings menu's rows as data (D0006, after Kamata's host/settings_rows.h): for each setting the menu shows, its
// group, label, one-line description, the values it offers (as spe.ini writes them, with the label of each) and
// when a change takes effect. No drawing, no window and no file here. Every key of the file (host::settings_keys) has a
// row or is file-only, and every value a row offers reads through that key's own parser: row_problems says where not.
//
// Labels and descriptions use only what the menu's font draws (app/settings_font.h): capitals, digits, the space, '.',
// '-' and ':' (test_menu checks every row's text).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "host/settings.h"

namespace spe::host {

// The menu's groups, in the order shown. Version chooses between the HD and the CRT version (`display`): the rows of
// the version not chosen are greyed (owner, 2026-12-04). Picture: the enhanced renderer's rows, used by both versions.
// Game: the player's extras (D0010), with both versions and at every resolution.
enum class SettingsGroup : std::uint8_t { Version, Game, Hd, Crt, Picture, Window };

// When a changed value takes effect: on the next picture, or when the game is started again.
enum class SettingWhen : std::uint8_t { Now, Restart };

// One value a row offers: `written` is the text spe.ini holds, `label` what the menu shows.
struct SettingsValue {
    std::string written, label;
};

struct SettingsRow {
    SettingsGroup group = SettingsGroup::Version;
    std::string_view key;          // settings_keys()
    std::string_view label;        // at most 13 characters
    std::string_view description;  // at most 36 characters
    std::vector<SettingsValue> values;
    SettingWhen when = SettingWhen::Now;
};

// The rows in the order shown.
const std::vector<SettingsRow>& settings_rows();

// The group's heading ("HD VERSION").
std::string_view group_label(SettingsGroup group);

// The keys in spe.ini only: `disc` (a wrong one stops the game starting, which a menu inside it could not repair),
// `settings_shown` (the menu's own memory), `check_updates` and `update_notified` (the update check's, Stratos D0008),
// `depth` and `frame_log` (a developer's).
const std::vector<std::string_view>& file_only_settings();

// Where the rows and the file's keys disagree, each as a sentence; empty when they agree.
std::vector<std::string> row_problems();

// The index in row.values of the value `s` holds; -1 when it holds one the list lacks (a hand-edited 3:2).
int row_value(const SettingsRow& row, const Settings& s);

// Sets the row's key in `s` to row.values[index].
void set_row_value(const SettingsRow& row, Settings& s, int index);

// Whether the row has an effect with `s` (false: drawn greyed); `why` (may be null) gets a short reason, at most 36
// characters, when not.
bool row_enabled(const SettingsRow& row, const Settings& s, std::string* why = nullptr);

// Whether changing from `before` to `after` (the values in force) needs a restart: the capture of the enhanced picture
// (original against any other resolution), the renderer, the draw distance, the geometry, the CRT beam. (The logic
// rate, D0007, needs none: it counts from the next race.)
bool needs_restart(const Settings& before, const Settings& after);

}  // namespace spe::host
