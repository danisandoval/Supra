// A source of 2048-byte user-data sectors (the view the Saturn's CD block gives the game for a MODE1 track).
// The CHD disc implements it; tests use an in-memory image.
#pragma once

#include <cstdint>
#include <span>

namespace spe::cd {

constexpr std::uint32_t kUserSectorBytes = 2048;

class SectorSource {
public:
    virtual ~SectorSource() = default;
    virtual std::uint32_t user_sector_count() const = 0;
    // Reads sector `lba` (counted from the data track's first user sector) into out (2048 bytes).
    virtual bool read_user_sector(std::uint32_t lba, std::span<std::uint8_t, kUserSectorBytes> out) = 0;
};

}  // namespace spe::cd
