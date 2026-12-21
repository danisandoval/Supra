// Native stand-ins for the SDK library code linked into 0.BIN (docs/porting.md rule 8), after Hornet's src/game/lib.h.
// They keep the library's calling contract (same entry addresses, same arguments and results) and do the work
// natively.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "cd/iso9660.h"
#include "cd/sector_source.h"

namespace spe::game {

// GFS (lib_gfs.cpp) reads files from the disc the game was booted from.
void gfs_attach(cd::SectorSource& disc, const cd::Iso9660& fs);

// The reads GFS has made since the disc was attached (host side, never in game RAM): files opened and sectors
// transferred, for a disc-time model where a screen shows a load's length (B0006, the course map before a round).
struct GfsReads {
    std::uint64_t files = 0, sectors = 0;
};
GfsReads gfs_reads();

// The sound CPU's side of the game's driver handshake, answered at once (lib_snd.cpp); the game's loops that poll
// the driver's words call it, as interrupt-state loops call wait_field().
void sound_cpu_poll();

// Copies host bytes into Saturn memory (any mapped image; devices byte by byte).
void copy_to_saturn(std::uint32_t address, const std::uint8_t* data, std::uint32_t size);

// The BIOS's backup-library init (lib_bup.cpp): installs the native BUP vector table and writes the device
// configuration. bup_init_slot is its BIOS slot 0x358 entry.
void bup_init(std::uint32_t library, std::uint32_t work, std::uint32_t config);
std::uint32_t bup_init_slot(std::uint32_t library, std::uint32_t work, std::uint32_t config, std::uint32_t);

// The backup memories from a save-RAM image (Mednafen's .SaveRAM layout). A missing file is not an error (empty
// internal memory, no cartridge).
bool bup_load_image(const std::string& path, std::string& error);
bool bup_load_bytes(const std::vector<std::uint8_t>& image, std::string& error);

// The saves as a save-RAM image in the layout bup_load_image reads (`run` never writes it).
bool bup_save_image(std::vector<std::uint8_t>& image, std::string& error);

// Called after every change of a save (Format, Write, Delete).
void bup_on_change(std::function<void()> callback);

// Saves on a device (0 internal, 1 cartridge); 0 when the device is absent.
std::size_t bup_save_count(std::uint32_t device);

// The backup memories as part of a state snapshot (with the odd steps' pads below).
void bup_state_part();

// The odd steps' pad entries (Stratos D0007 point 4, step 4; lib_bup.cpp). The game records a replay or a ghost as one
// 8-byte peripheral entry a tick (0x060280BA, into the entry buffer of the record at 0x002D2000; the ghost's copy at
// 0x002E8A00) and plays them back the same way (0x06028192). At tick 60 the race's odd pass reads the pads too: the
// game's buffers and saves keep the even steps' entries as at 30, and each odd step's entry lives here, host side,
// keyed by the address of the even entry it follows. An entry without one (recorded at 30) plays on both steps. The
// store is copied and cleared where the game copies and clears its buffers, and travels with a save made from them in
// a side file beside `play`'s save (bup_side_read / bup_side_write).
using OddPadEntry = std::array<std::uint8_t, 8>;
void odd_pad_set(std::uint32_t at, const OddPadEntry& entry);
bool odd_pad_find(std::uint32_t at, OddPadEntry& out);
void odd_pad_clear(std::uint32_t at, std::uint32_t bytes);
void odd_pad_copy(std::uint32_t from, std::uint32_t to, std::uint32_t bytes);
std::size_t odd_pad_count();
// This tick's pad sources, as the even pass's input (0x060217FA) left them for the odd pass: the entry each player
// played back (0: the live pad) and the entry player 1 recorded (0: none); and whether an odd pass read a player's
// pad since the last even pass (its flags at +0x10 of the player's control record are then the tick's previous).
// And each player's owed ramp steps (code_06020.cpp pay_ramp): for the steering byte and the two button bytes of the
// control record, the byte at the tick's start, the class of input (press direction or none) the tick's step was
// paid for, the byte that step left, and whether the odd pass may still re-pay it.
struct OwedRamp {
    std::uint8_t start = 0;
    std::uint8_t paid = 0;
    std::int8_t cls = 0;
    bool open = false;
};
struct OddPadTick {
    std::uint32_t played[2] = {0, 0};
    std::uint32_t recorded = 0;
    bool odd_read[2] = {false, false};
    OwedRamp owed[2][3] = {};
};
OddPadTick& odd_pad_tick();
// The side file (`play`: supra.pads beside supra.sav; `run --pads-in / --pads-out`): each save's odd entries with a
// hash of its data; a save whose data no longer matches gets none. Read: false when the file is there but not one.
// Written by a temporary file and a rename; with no odd entries at all the file is removed.
bool bup_side_read(const std::string& path);
bool bup_side_write(const std::string& path, std::string& error);

}  // namespace spe::game
