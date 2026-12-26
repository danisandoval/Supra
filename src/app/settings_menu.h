// The in-game settings menu (D0006, after Stratos's SettingsMenu): a host overlay drawn in the game's own font
// (app/settings_font.h) over the last picture, darkened, while the game is held (app/presenter.h: no field runs while it
// is open). It imitates and replaces no game screen; the game's screens and game RAM are untouched. Its rows are
// host/settings_rows.h; spe.ini stays the one store, written when the menu closes (only the keys it changed, atomically,
// comments, order and line ends kept), and only by a run played by hand.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "app/settings_font.h"
#include "host/settings.h"
#include "host/settings_rows.h"

namespace spe::app {

// What the menu reads of the player's input each tick of the hold.
struct MenuInput {
    std::array<std::uint16_t, 2> pads{};  // sat::Machine::pad words (keyboard on port 1, gamepads)
    bool toggle = false;                  // F1 or the pad's Back / View pressed
    bool back = false;                    // Escape pressed
};

class SettingsMenu {
public:
    // `file`: the values spe.ini holds (before any command-line flag); `in_force`: the values the run started with (the
    // flags applied); `cli_keys`: the keys a flag set (shown, not changed, never written). `may_write`: the run is played
    // by hand (no measuring or scripted flags): the file is written on close, and the menu opens by itself once when
    // settings_shown is false.
    SettingsMenu(const std::filesystem::path& ini_path, const host::Settings& file, const host::Settings& in_force,
                 std::vector<std::string> cli_keys, bool may_write);

    // The font, read from the disc (false: the menu cannot open; said once on stderr).
    bool load_font(const cd::Iso9660& iso);

    bool is_open() const { return open_; }
    // Opens it (the cursor on the first row). `first_start`: the welcome line is shown.
    void open(bool first_start = false);
    // Whether the menu opens by itself at the first field (settings_shown false, may_write).
    bool wants_first_open() const { return may_write_ && !file_.settings_shown && font_.loaded(); }

    // One tick of the hold: moves, changes a value, closes. Closing writes the file (may_write).
    void input(const MenuInput& in);

    // Draws the menu into `canvas` (kWidth x kHeight).
    void draw(Canvas& canvas) const;
    static constexpr int kWidth = 640, kHeight = 480;

    // The values in force changed since the last call (a row was changed): `out` gets them.
    bool take_change(host::Settings& out);
    // The player chose RESTART (once): the file is written; the caller starts Supra again and ends this run.
    bool take_restart() { return std::exchange(restart_, false); }
    // The player chose QUIT TO WINDOWS, confirmed (once): the file is written; the caller ends this run.
    bool take_quit() { return std::exchange(quit_, false); }
    // The font loaded: the menu can open.
    bool available() const { return font_.loaded(); }

    // Developer's shots (play --settings-shot): the cursor on selectable row `n`.
    void select(int n);

private:
    struct Line {
        enum Kind { Header, Row, Restart, Exit, Quit } kind = Row;
        int row = -1;  // settings_rows() index
        host::SettingsGroup group = host::SettingsGroup::Version;
    };
    void close();
    void step(int line, int delta);
    void save();
    host::Settings in_force_of(const host::Settings& file) const;
    bool restart_pending() const;
    bool from_cli(const host::SettingsRow& row) const;

    std::filesystem::path path_;
    host::Settings file_, file_at_open_, start_, in_force_;
    std::vector<std::string> cli_keys_;
    bool may_write_ = false;
    SettingsFont font_;
    std::vector<Line> lines_;
    std::vector<int> selectable_;  // indices into lines_
    int cursor_ = 0;               // into selectable_
    bool open_ = false, first_start_ = false, changed_ = false, restart_ = false, font_failed_ = false;
    bool quit_armed_ = false, quit_ = false;  // QUIT TO WINDOWS pressed once (any other press disarms it); confirmed
    std::array<std::uint16_t, 2> held_{};  // the pads' bits at the last tick
    int repeat_ = 0;                       // ticks a direction has been held
};

}  // namespace spe::app
