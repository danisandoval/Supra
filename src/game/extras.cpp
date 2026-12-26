#include "game/extras.h"

#include "game/functions.h"
#include "sat/machine.h"

namespace spe::game::extras {

namespace {

Options g_options;
bool g_bonus_shown = false, g_event_shown = false;  // the menu's entries were last set up with these on

// The race's song: the game's own choice, the entry sent last and the field it was started at.
uint g_song = 0, g_sent = 0;
std::uint64_t g_started = 0;

signed char at_least(uint address, signed char value) {
    const signed char own = G<signed char>(address);
    return g_options.bonus && own < value ? value : own;
}

}  // namespace

void set(const Options& options) { g_options = options; }
const Options& options() { return g_options; }

signed char unlock_arcade_course() { return at_least(0x06004e14, 1); }
signed char unlock_saturn_course() { return at_least(0x06004e15, 1); }
signed char unlock_arcade() { return at_least(0x06004e16, 4); }
signed char unlock_saturn() { return at_least(0x06004e17, 4); }

bool rally_song() { return g_options.bonus || G<int>(0x06006950) == 1; }

uint race_music(uint entry) {
    return g_options.music != 0 && G<int>(0x06006ba8) == 0 ? uint(g_options.music) : entry;
}

uint race_music_start(uint entry) {
    g_song = entry;
    g_sent = race_music(entry);
    g_started = sat::machine().field;
    return g_sent;
}

void race_music_none() { g_song = 0; }

void race_music_poll() {
    if (g_song == 0) return;
    const uint wanted = race_music(g_song);
    if (wanted == g_sent) return;
    // Only while a race is driven: scene 1 step 5, player 1 racing (0x0600677C: 2 the start, 3 the pit, 1 and 4 the
    // finish), not paused, and past the 15-field delay of the song's own start.
    if (G<int>(0x06006200) != 1 || G<int>(0x06006204) != 5 || G<int>(0x0600677c) != 0) return;
    if (G<int>(0x06006ba8) != 0 || G<char>(0x06006208) != 0) return;
    if (sat::machine().field < g_started + 60) return;
    g_sent = wanted;
    f_060254fe(int(wanted));
}

void refresh_menu() {
    if (!g_options.bonus && !g_bonus_shown && g_options.event == 0 && !g_event_shown) return;
    if (g_options.bonus || g_bonus_shown) {
        // As the front end's set-up 0x06064B80, but clearing too: the setting may have been turned off.
        g_bonus_shown = g_options.bonus;
        G<uchar>(0x060630eb) = unlock_arcade() >= 2 ? 1 : 0;
        G<uchar>(0x060630ec) = unlock_arcade() >= 1 ? 1 : 0;
        G<uchar>(0x060630f3) = unlock_saturn() >= 1 ? 1 : 0;
        const bool more = unlock_saturn() >= 2;
        G<uchar>(0x0606310c) = more ? 1 : 0;
        G<uchar>(0x0606310d) = more && G<int>(0x0600694c) != -3 ? 1 : 0;
    }
    if (g_options.event != 0 || g_event_shown) {
        // 0x06006BF9 is what the button code on OPTIONS sets: the game's own way to the events after their dates.
        g_event_shown = g_options.event != 0;
        G<uchar>(0x06006bf9) = g_event_shown ? 1 : 0;
    }
    // An entry that is gone may not keep the cursor.
    for (int page = 0; page < 2; ++page) {
        const int cursor = G<signed char>(0x060752a1 + page);
        const bool event = page == 1 && cursor == 7 && G<char>(0x06006bf9) != 1 && G<char>(0x06006b90) == 0;
        if (cursor > 0 && (event || G<uchar>(0x060630ea + page * 8 + cursor) == 0)) G<uchar>(0x060752a1 + page) = 0;
    }
}

int menu_event() { return g_options.event; }

}  // namespace spe::game::extras
