// SCU registers with DMA (levels 0-2). A transfer started with GO runs to completion at once, so the status
// register (DSTA, 0x7C) always reads idle. Transfers whose start factor is an interrupt (vblank-in, ...) are
// started by the machine when that event happens (start_factor_transfers).
#include "sat/scu.h"

#include <cstdio>

namespace spe::sat {

namespace {
constexpr std::uint32_t kLevelBase[3] = {0x00, 0x20, 0x40};
constexpr std::uint32_t kWriteAdd[8] = {0, 2, 4, 8, 16, 32, 64, 128};

bool on_b_bus(std::uint32_t a) {
    const std::uint32_t p = Memory::physical(a);
    return p >= 0x05A00000 && p < 0x05FE0000;
}
}  // namespace

ScuDevice::ScuDevice(Memory& mem) : Device("SCU", 0xD0), mem_(mem) {}

std::uint32_t ScuDevice::read(std::uint32_t offset, int size) {
    if (offset >= 0x7C && offset < 0x80) return 0;  // DSTA: no transfer in progress
    return reg(offset, size);
}

void ScuDevice::write(std::uint32_t offset, int size, std::uint32_t value) {
    set_reg(offset, size, value);
    for (int level = 0; level < 3; ++level) {
        const std::uint32_t en = kLevelBase[level] + 0x10;
        if (offset <= en + 3 && offset + std::uint32_t(size) > en) {
            const std::uint32_t v = reg(en, 4);
            if ((v & 0x100) && (v & 1) && (reg(kLevelBase[level] + 0x14, 4) & 7) == 7) transfer(level);
            set_reg(en, 4, v & ~1u);  // GO is a trigger
        }
    }
}

void ScuDevice::start_factor(int factor) {
    for (int level = 0; level < 3; ++level) {
        const std::uint32_t md = reg(kLevelBase[level] + 0x14, 4);
        if ((reg(kLevelBase[level] + 0x10, 4) & 0x100) && int(md & 7) == factor) transfer(level);
    }
}

void ScuDevice::copy(std::uint32_t src, std::uint32_t dst, std::uint32_t count, bool read_add, std::uint32_t write_add) {
    // The A-bus/work RAM side reads in 32-bit units; the B bus (VDP, SCSP) is 16 bits wide, and the write-add
    // value is the address step per 16-bit unit there, per 32-bit unit elsewhere.
    const std::uint32_t unit = on_b_bus(dst) ? 2 : 4;
    for (std::uint32_t done = 0; done < count; done += unit) {
        if (unit == 2) mem_.w16(dst, mem_.r16(src));
        else mem_.w32(dst, mem_.r32(src));
        if (read_add) src += unit;
        dst += write_add;
    }
    ++transfers;
}

void ScuDevice::transfer(int level) {
    const std::uint32_t b = kLevelBase[level];
    const std::uint32_t md = reg(b + 0x14, 4);
    const std::uint32_t ad = reg(b + 0x0C, 4);
    const bool read_add = (ad >> 8) & 1;
    const std::uint32_t write_add = kWriteAdd[ad & 7];
    std::uint32_t count = reg(b + 0x08, 4);
    if (level > 0) count &= 0xFFF;
    else count &= 0xFFFFF;
    if (count == 0) count = level == 0 ? 0x100000 : 0x1000;
    if (md & 0x01000000) {
        // Indirect: the write-address register points at a table of (count, write address, read address); the
        // last entry has bit 31 of its read address set.
        std::uint32_t table = reg(b + 0x04, 4);
        for (int guard = 0; guard < 4096; ++guard, table += 12) {
            const std::uint32_t n = mem_.r32(table), dst = mem_.r32(table + 4), src = mem_.r32(table + 8);
            copy(src & 0x7FFFFFFF, dst, n ? n : 0x100000, read_add, write_add);
            if (src & 0x80000000) break;
        }
    } else {
        copy(reg(b + 0x00, 4), reg(b + 0x04, 4), count, read_add, write_add);
    }
}

}  // namespace spe::sat
