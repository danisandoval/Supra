// Starting the ported game on the port's Saturn (after Hornet's src/game/game.h; D0002 "Boot in the port").
#pragma once

#include <cstdint>
#include <string>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "sat/machine.h"

namespace spe::game {

// The two scene words (D0002): the scene 0x06006200 indexes the table 0x06040A2C, the step 0x06006204 the scene's own.
constexpr std::uint32_t kSceneWord = 0x06006200;
constexpr std::uint32_t kStepWord = 0x06006204;

// Boots like the BIOS (IP.BIN, 0.BIN at 0x06009000), registers the ported code and the native stand-ins, and runs
// 0.BIN from its entry until the machine's stop field, a fatal error, or forever. Returns false and sets error if
// booting fails.
bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error);

// The CD drive's table of contents from the disc: track 1's INDEX 01 is FAD 150; each track's pregap lies before
// its INDEX 01, whether or not the CHD stores it.
void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc);

}  // namespace spe::game
