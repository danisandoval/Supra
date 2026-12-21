#pragma once

#include "sat/memory.h"

namespace spe::sat {

class ScuDevice final : public Device {
public:
    explicit ScuDevice(Memory& mem);
    std::uint32_t read(std::uint32_t offset, int size) override;
    void write(std::uint32_t offset, int size, std::uint32_t value) override;
    // Starts the enabled transfers whose start factor is `factor` (0 = vblank-in, 1 = vblank-out, 2 = hblank-in,
    // 3 = timer 0, 4 = timer 1, 5 = sound request, 6 = sprite draw end).
    void start_factor(int factor);
    std::uint64_t transfers = 0;

private:
    void transfer(int level);
    void copy(std::uint32_t src, std::uint32_t dst, std::uint32_t count, bool read_add, std::uint32_t write_add);
    Memory& mem_;
};

}  // namespace spe::sat
