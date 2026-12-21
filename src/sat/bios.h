// Native stand-ins for what the Saturn BIOS does for the game: the boot load (IP.BIN and the first program file
// from the disc) and the BIOS calls the game makes through the function table at 0x06000200-0x060003FF.
#pragma once

#include <cstdint>
#include <string>

#include "cd/iso9660.h"
#include "sat/machine.h"

namespace spe::sat {

struct BootInfo {
    std::uint32_t ip_size = 0;
    std::uint32_t first_read_address = 0;  // where the first program file was loaded (0x06004000 here)
    std::string first_file;
    std::uint32_t first_file_size = 0;
};

// Loads IP.BIN to 0x06002000 and the first file of the root directory to the IP's first-read address, fills the
// BIOS function table with native routines, and sets the interrupt mask as the BIOS leaves it.
bool boot_load(Machine& m, cd::SectorSource& disc, const cd::Iso9660& fs, BootInfo& info, std::string& error);

// The port's BIOS ROM is not mapped; a game read of its exception vector table (0x00000000-0x000003FF, a read-only
// device: devices.cpp) gets these words. The power-on and manual reset vectors (0 and 2) hold the ROM's entry
// 0x20000200; their stack pointers (1 and 3) the master stack top, the same 0x06002000 the game loads into r15 at its
// entry (literal at 0x060040AC). Other vectors read 0. SRCRSLTU's title bar 0x06088FE8 reads its layout entry from
// address 8 once, before its set-up has set the table pointer 0x0608A4F0 (after Round 3: oracle frame 24748): the
// entry's height byte (address 9) is 0, so it draws nothing.
constexpr std::uint32_t kMasterStackTop = 0x06002000;
constexpr std::uint32_t kBiosRomEntry = 0x20000200;
constexpr std::uint32_t bios_rom_vector(std::uint32_t index) {
    return index == 0 || index == 2 ? kBiosRomEntry : index == 1 || index == 3 ? kMasterStackTop : 0;
}

// Code address the BIOS table slot at `slot` (0x06000200..0x060003FC) points to.
constexpr std::uint32_t bios_routine_address(std::uint32_t slot) { return 0x00001000 + (slot - 0x06000200); }

}  // namespace spe::sat
