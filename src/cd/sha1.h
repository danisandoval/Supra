// SHA-1 (FIPS 180-4), used to check disc data against tools/extract_disc.py's manifest.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

namespace spe::cd {

class Sha1 {
public:
    Sha1();
    void update(std::span<const std::uint8_t> data);
    std::array<std::uint8_t, 20> finish();  // the object must not be updated afterwards
    std::string finish_hex();

    static std::string hex_of(std::span<const std::uint8_t> data);

private:
    void block(const std::uint8_t* p);

    std::uint32_t h_[5];
    std::uint8_t buf_[64];
    std::size_t buf_len_ = 0;
    std::uint64_t total_ = 0;
};

}  // namespace spe::cd
