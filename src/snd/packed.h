// The game's packed sound files (SDDRVS.DAT, the sound sets SD*.DAT): a 0x800-byte header of 16-byte entries
// (destination, size, type, add; ended by destination 0), each part stored from the next sector boundary. Types 0
// and 1 are raw; type 2 is byte-pair compressed (the 68000 driver code, which the native driver does not need).
// load_raw_parts() places the raw parts that land in sound RAM (0x25A00000-0x25A7FFFF) as the game's loader
// does, for tests and tools; the game itself loads them through its own loader.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "snd/driver.h"

namespace spe::snd {

// Returns how many raw parts were placed into `ram` (kSoundRamSize bytes).
inline int load_raw_parts(const std::vector<std::uint8_t>& file, std::uint8_t* ram) {
    constexpr std::size_t kSector = 0x800;
    const auto be32 = [&](std::size_t a) {
        return std::uint32_t(file[a]) << 24 | std::uint32_t(file[a + 1]) << 16 | std::uint32_t(file[a + 2]) << 8 | file[a + 3];
    };
    int placed = 0;
    std::size_t offset = kSector;
    for (std::size_t n = 0; n < 0x80 && n * 16 + 16 <= file.size(); ++n) {
        const std::uint32_t dest = be32(n * 16), size = be32(n * 16 + 4);
        const std::uint16_t type = std::uint16_t(file[n * 16 + 8] << 8 | file[n * 16 + 9]);
        if (dest == 0) break;
        const std::uint32_t a = (dest & 0x0FFFFFFF) - 0x05A00000;
        if (type != 2 && a < kSoundRamSize && offset + size <= file.size()) {
            const std::size_t len = std::min<std::size_t>(size, kSoundRamSize - a);
            for (std::size_t i = 0; i < len; ++i) ram[a + i] = file[offset + i];
            ++placed;
        }
        offset += (size + kSector - 1) / kSector * kSector;
    }
    return placed;
}

}  // namespace spe::snd
