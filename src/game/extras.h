// The player's extras (D0010): the game's own music, unlocks and dated events chosen from the settings menu. Host side,
// never in game RAM or the save: with every option at its default each helper returns what the game would have read, so
// `run`, the oracle gates and an untouched play are unchanged. The options are set by play() and by the settings menu.
#pragma once

#include "game/port.h"

namespace spe::game::extras {

struct Options {
    int music = 0;       // a sound table entry (0x0603DEB0) played in every race; 0: the game's own choice
    bool bonus = false;  // the unlockable cars, courses and modes open (the save's own unlock bytes untouched)
    int event = 0;       // the dated event on the Saturn side's menu: 1 Christmas, 2 Valentine, 3 April; 0 none
};

void set(const Options& options);
const Options& options();

// The unlock bytes 0x06004E14..17 as the checks that open content read them (what a won game has with `bonus`). The
// places that award them, or tell the player of an award, read the save's own bytes.
signed char unlock_arcade_course();  // 0x06004E14
signed char unlock_saturn_course();  // 0x06004E15
signed char unlock_arcade();         // 0x06004E16
signed char unlock_saturn();         // 0x06004E17

// Whether the Exhibition plays Sega Rally's song: a Sega Rally save found (0x06006950), or `bonus`.
bool rally_song();

// A race's song: `entry` is the game's choice; returns the player's when there is one (the attract demo keeps its own).
// race_music_start notes that the song is about to start (0x06022C56), so a later change of the setting is seen.
uint race_music(uint entry);
uint race_music_start(uint entry);
// The qualifying heat runs with no song (0x0601CB84 stops it): a change of the setting starts none there.
void race_music_none();
// Once a main loop pass: when the setting changed during a race, starts the new song.
void race_music_poll();

// The side menus' entries (0x060630EA.. and 0x060630FC..) as the menu is set up (0x06065140), so that a change of the
// settings shows the next time the menu opens. Does nothing while the options have never been on.
void refresh_menu();
// The event picked for a confirm of GLOBAL NET EVENT with none of its buttons held (0 none).
int menu_event();

}  // namespace spe::game::extras
