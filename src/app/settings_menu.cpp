#include "app/settings_menu.h"

#include <algorithm>
#include <cstdio>

#include "host/atomic_file.h"

namespace spe::app {

namespace {

// sat::Machine::pad bits (as host_window.cpp maps the keyboard and gamepads).
constexpr std::uint16_t kRight = 1u << 15, kLeft = 1u << 14, kDown = 1u << 13, kUp = 1u << 12, kStart = 1u << 11,
                        kA = 1u << 10, kC = 1u << 9, kB = 1u << 8;
constexpr std::uint16_t kDirections = kRight | kLeft | kDown | kUp;

// Auto-repeat of a held direction, in ticks of the hold (about 60 a second).
constexpr int kRepeatDelay = 18, kRepeatEvery = 5;

// The layout on the 640 x 480 canvas (glyphs 16 x 8): the title bar, the list in a panel (names left, a colon, the
// values in a row) and the info lines at the foot.
constexpr int kTitleY = 12;
constexpr int kListTop = 60, kPitch = 20, kVisible = 17;
constexpr int kPanelTop = 52;
constexpr int kHeaderX = 24, kLabelX = 48, kColonX = 264, kValuesX = 296, kValuesChars = 19;
constexpr int kInfoPanelY = 404, kInfoY = 412;  // the note; the status line 20 below; the footer 40 below

std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    return s;
}

}  // namespace

SettingsMenu::SettingsMenu(const std::filesystem::path& ini_path, const host::Settings& file,
                           const host::Settings& in_force, std::vector<std::string> cli_keys, bool may_write)
    : path_(ini_path), file_(file), file_at_open_(file), start_(in_force), in_force_(in_force),
      cli_keys_(std::move(cli_keys)), may_write_(may_write) {
    const auto& rows = host::settings_rows();
    host::SettingsGroup group = host::SettingsGroup::Version;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        if (rows[i].group != group) {
            group = rows[i].group;
            lines_.push_back({Line::Header, -1, group});
        }
        lines_.push_back({Line::Row, int(i), group});
    }
    lines_.push_back({Line::Header, -1, host::SettingsGroup::Version});  // (a blank line)
    lines_.push_back({Line::Restart, -1, group});
    lines_.push_back({Line::Exit, -1, group});
    lines_.push_back({Line::Quit, -1, group});
    for (std::size_t i = 0; i < lines_.size(); ++i)
        if (lines_[i].kind != Line::Header) selectable_.push_back(int(i));
}

bool SettingsMenu::load_font(const cd::Iso9660& iso) {
    std::string error;
    if (font_.load(iso, error)) return true;
    std::fprintf(stderr, "play: %s (no settings menu)\n", error.c_str());
    font_failed_ = true;
    return false;
}

host::Settings SettingsMenu::in_force_of(const host::Settings& file) const {
    host::Settings s = file;
    for (const std::string& key : cli_keys_) host::copy_setting(start_, s, key);
    return s;
}

bool SettingsMenu::from_cli(const host::SettingsRow& row) const {
    return std::find(cli_keys_.begin(), cli_keys_.end(), std::string(row.key)) != cli_keys_.end();
}

bool SettingsMenu::restart_pending() const { return host::needs_restart(start_, in_force_); }

void SettingsMenu::open(bool first_start) {
    if (!font_.loaded()) return;
    open_ = true;
    first_start_ = first_start;
    cursor_ = 0;
    quit_armed_ = false;
    file_at_open_ = file_;
    held_ = {0xffff, 0xffff};  // the press that opened it (and anything held) is not taken as a menu input
    repeat_ = 0;
}

void SettingsMenu::select(int n) {
    cursor_ = std::clamp(n, 0, int(selectable_.size()) - 1);
}

void SettingsMenu::close() {
    if (!open_) return;
    open_ = false;
    save();
}

void SettingsMenu::save() {
    if (!may_write_) return;
    std::vector<std::string> keys;
    for (const std::string& key : host::settings_keys())
        if (host::setting_text(file_, key) != host::setting_text(file_at_open_, key)) keys.push_back(key);
    if (!file_.settings_shown) {
        file_.settings_shown = true;
        keys.push_back("settings_shown");
    }
    if (keys.empty()) return;
    std::string text, error;
    std::error_code ec;
    if (std::filesystem::exists(path_, ec) && !host::read_file(path_, text, error)) {
        std::fprintf(stderr, "play: settings not written: %s\n", error.c_str());
        return;
    }
    if (!host::write_file_atomic(path_, host::settings_text_keys(file_, text, keys), error))
        std::fprintf(stderr, "play: settings not written: %s\n", error.c_str());
    file_at_open_ = file_;
}

void SettingsMenu::step(int line, int delta) {
    const Line& l = lines_[std::size_t(line)];
    if (l.kind != Line::Row) return;
    const host::SettingsRow& row = host::settings_rows()[std::size_t(l.row)];
    if (from_cli(row)) return;
    const int n = int(row.values.size());
    int at = host::row_value(row, file_);
    if (at < 0) at = delta > 0 ? 0 : n - 1;  // a value the list lacks: to the list's first or last
    else at = (at + delta + n) % n;
    host::set_row_value(row, file_, at);
    in_force_ = in_force_of(file_);
    changed_ = true;
}

void SettingsMenu::input(const MenuInput& in) {
    if (!open_) return;
    if (in.toggle || in.back) {
        close();
        return;
    }
    const std::uint16_t now = in.pads[0] | in.pads[1];
    // A press is a bit set now and clear at the last tick (after open(): every bit counts as held until released).
    std::uint16_t pressed = now & ~(held_[0] | held_[1]);
    held_ = {now, now};
    // A held direction repeats.
    if (now & kDirections) {
        if (pressed & kDirections) repeat_ = 0;
        else if (++repeat_ >= kRepeatDelay && (repeat_ - kRepeatDelay) % kRepeatEvery == 0) pressed |= now & kDirections;
    } else {
        repeat_ = 0;
    }
    if (pressed == 0) return;
    first_start_ = false;
    const int n = int(selectable_.size());
    if (pressed & kUp) cursor_ = (cursor_ + n - 1) % n;
    if (pressed & kDown) cursor_ = (cursor_ + 1) % n;
    const int line = selectable_[std::size_t(cursor_)];
    const Line::Kind kind = lines_[std::size_t(line)].kind;
    if (pressed & kLeft) step(line, -1);
    if (pressed & kRight) step(line, +1);
    const bool armed = std::exchange(quit_armed_, false);
    if (pressed & (kA | kC | kStart)) {
        if (kind == Line::Exit) close();
        else if (kind == Line::Quit && !(pressed & kDirections)) {
            if (armed) {
                close();
                quit_ = true;
            } else {
                quit_armed_ = true;
            }
        } else if (kind == Line::Restart && restart_pending()) {
            close();
            restart_ = true;
        } else if (kind == Line::Row) {
            step(line, +1);
        }
    }
    if (pressed & kB) close();
}

bool SettingsMenu::take_change(host::Settings& out) {
    if (!changed_) return false;
    changed_ = false;
    out = in_force_;
    return true;
}

void SettingsMenu::draw(Canvas& c) const {
    c.reset(kWidth, kHeight);
    // The title and the Options screen's line under it; the panels the rows and the notes sit on.
    c.fill(0, 0, kWidth, 32, 0, 0, 0, 170);
    font_.draw(c, 16, kTitleY, "SETTINGS", Ink::Yellow);
    font_.draw(c, kWidth - 16 - 5 * SettingsFont::kAdvance, kTitleY, "SUPRA", Ink::Grey);
    c.fill(0, 30, kWidth, 1, 40, 120, 160, 255);
    c.fill(0, 31, kWidth, 1, 120, 210, 230, 255);
    c.fill(0, 32, kWidth, 1, 40, 120, 160, 255);
    c.fill(8, kPanelTop, kWidth - 16, kVisible * kPitch + 8, 0, 0, 0, 190);
    c.fill(8, kInfoPanelY, kWidth - 16, kHeight - kInfoPanelY - 8, 0, 0, 0, 200);

    const auto& rows = host::settings_rows();
    const int cursor_line = selectable_.empty() ? 0 : selectable_[std::size_t(cursor_)];
    const int total = int(lines_.size());
    const int top = std::clamp(cursor_line - kVisible / 2, 0, std::max(0, total - kVisible));
    std::string note, status;
    Ink status_ink = Ink::Grey;
    for (int i = top; i < std::min(total, top + kVisible); ++i) {
        const Line& l = lines_[std::size_t(i)];
        const int y = kListTop + (i - top) * kPitch;
        const bool selected = i == cursor_line;
        if (l.kind == Line::Header) {
            const std::string_view label = host::group_label(l.group);
            if (label.empty()) continue;
            // A version's heading is greyed with its rows.
            const bool on = l.group == host::SettingsGroup::Hd   ? in_force_.display != 1
                            : l.group == host::SettingsGroup::Crt ? in_force_.display == 1
                                                                  : true;
            font_.draw(c, kHeaderX, y, label, on ? Ink::White : Ink::Grey, on ? 255 : 110);
            continue;
        }
        if (selected) c.fill(12, y - 4, kWidth - 24, 16, 255, 255, 255, 28);
        if (l.kind == Line::Quit) {
            font_.draw(c, kLabelX, y, "QUIT TO WINDOWS", selected ? (quit_armed_ ? Ink::Orange : Ink::Yellow) : Ink::White);
            if (selected) {
                note = "ENDS SUPRA. AN UNFINISHED RACE IS LOST";
                status = quit_armed_ ? "PRESS A AGAIN TO QUIT" : "PRESS A OR START";
                if (quit_armed_) status_ink = Ink::Yellow;
            }
            continue;
        }
        if (l.kind == Line::Restart || l.kind == Line::Exit) {
            const bool restart = l.kind == Line::Restart;
            const bool on = !restart || restart_pending();
            font_.draw(c, kLabelX, y, restart ? "RESTART" : "BACK TO THE GAME",
                       !on ? Ink::Grey : selected ? Ink::Yellow : Ink::White, on ? 255 : 110);
            if (selected) {
                note = restart ? "STARTS SUPRA AGAIN WITH THESE" : "CLOSES THIS MENU";
                status = restart ? (on ? "PRESS A OR START" : "NOTHING WAITS FOR A RESTART") : "PRESS A. B OR F1 ALSO CLOSE";
            }
            continue;
        }
        const host::SettingsRow& row = rows[std::size_t(l.row)];
        std::string why;
        const bool cli = from_cli(row);
        const bool on = host::row_enabled(row, in_force_, &why) && !cli;
        const std::uint8_t alpha = on ? 255 : 110;
        font_.draw(c, kLabelX, y, row.label, !on ? Ink::Grey : selected ? Ink::Yellow : Ink::White, alpha);
        font_.draw(c, kColonX, y, ":", on ? Ink::White : Ink::Grey, alpha);
        // The values in a row, the chosen one lit; a window of them around it when they do not all fit.
        const host::Settings& shown = cli ? in_force_ : file_;
        std::vector<std::string> labels;
        for (const host::SettingsValue& v : row.values) labels.push_back(v.label);
        int chosen = host::row_value(row, shown);
        if (chosen < 0) {  // a hand-edited value the list lacks: shown first
            labels.insert(labels.begin(), upper(host::setting_text(shown, std::string(row.key))));
            chosen = 0;
        }
        int from = chosen, to = chosen;  // [from, to]
        int width = int(labels[std::size_t(chosen)].size());
        for (bool grew = true; grew;) {
            grew = false;
            if (to + 1 < int(labels.size()) && width + 1 + int(labels[std::size_t(to + 1)].size()) <= kValuesChars)
                width += 1 + int(labels[std::size_t(++to)].size()), grew = true;
            if (from > 0 && width + 1 + int(labels[std::size_t(from - 1)].size()) <= kValuesChars)
                width += 1 + int(labels[std::size_t(--from)].size()), grew = true;
        }
        int x = kValuesX;
        for (int k = from; k <= to; ++k) {
            const Ink ink = !on ? Ink::Grey : k == chosen ? (selected ? Ink::Orange : Ink::Yellow) : Ink::Grey;
            x += font_.draw(c, x, y, labels[std::size_t(k)], ink, alpha) + SettingsFont::kAdvance;
        }
        if (selected) {
            note = std::string(row.description);
            if (cli) {
                status = "SET BY THE COMMAND LINE";
            } else if (!on) {
                status = why;
            } else if (row.when == host::SettingWhen::Restart) {
                status = "APPLIES AFTER A RESTART";
                status_ink = Ink::Yellow;
            } else {
                // (the HD resolution to or from original, and the version then, wait for a restart: the line below)
                status = "APPLIES NOW";
            }
        }
    }
    if (first_start_) {
        note = "F1 OR BACK OPENS THIS MENU AT ANY TIME";
        status = "UP DOWN: CHOOSE. LEFT RIGHT: CHANGE";
        status_ink = Ink::White;
    }
    if (note.size() > 38) note.resize(38);
    font_.draw(c, 16, kInfoY, note, Ink::White);
    font_.draw(c, 16, kInfoY + 20, status, status_ink);
    font_.draw(c, 16, kInfoY + 40, restart_pending() ? "RESTART TO APPLY ALL" : "B OR F1: BACK TO THE GAME",
               restart_pending() ? Ink::Orange : Ink::Grey);
}

}  // namespace spe::app
