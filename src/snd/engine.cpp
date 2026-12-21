// The race builds' engine block (ESDDRVS 0x1720-0x192A): up to 16 looped engine layers on the 8 reserved slots
// 24-31, pitch and level from the car tables at 0x7F000 (16 entries of 0x80 bytes the game loads) by engine
// speed (word 0x7C2, its high byte the table index 0-0x22; 0 = engine off) and load (long 0x7C4, 0-15).
//
// Entry layout: +0 layer address (set by the driver), +4 slot register offset, +6 bit 7 sounding, +7 level per
// speed (35 bytes), +0x2A level offset per load (16 signed bytes), +0x3A pitch per speed (35 words; 0 = this
// layer is silent at that speed; bits 13-0 = 0x2000 + OCT << 10 | FNS).
#include <cstdint>

#include "snd/driver.h"

namespace spe::snd {

namespace {
constexpr std::uint32_t kSpeed = 0x7C2;  // word
constexpr std::uint32_t kLoad = 0x7C4;   // long
constexpr std::uint32_t kTable = 0x7D8;  // long: the entry table address (0x7F000)
}  // namespace

// 0x18C0 (map change): tone bank 0's program 0 is the engine voice; its layers go to the 16 entries in order;
// slots 24-31 are reserved for the engine. Nothing when bank 0 is not loaded.
void Driver::engine_init() {
    std::uint32_t bank = 0;
    if (!find_bank(0, bank)) return;
    engine_rpm_ = 0xff;
    engine_bank_ = bank;
    std::uint32_t layer = bank + std::uint32_t(std::int32_t(std::int16_t(rd16(bank + 8)))) + 4;
    const std::uint32_t table = rd32(kTable);
    for (std::uint32_t i = 0; i < 16; ++i, layer += 0x20) {
        const std::uint32_t e = table + 0x80 * i;
        wr32(e, layer);
        wr16(e + 4, 0);
        wr8(e + 6, 0);
    }
    for (int i = 0; i < 8; ++i) {
        voices_[std::size_t(24 + i)].flags |= 0x80;
        engine_slots_[std::size_t(i)] = std::uint16_t(0x300 + 0x20 * i);
    }
}

// 0x1720 (timer A): when speed or load changed, every entry again.
void Driver::engine_tick() {
    if (engine_bank_ == 0) return;
    const std::uint32_t table = rd32(kTable);
    if (rd16(kSpeed) == 0) {  // 0x1882: engine off: every entry silent, every engine slot keyed off and free
        engine_rpm_ = 0xff;
        for (std::uint32_t i = 0; i < 16; ++i) {
            wr8(table + 0x80 * i + 6, 0);
            wr16(table + 0x80 * i + 4, 0);
        }
        for (std::uint16_t& w : engine_slots_) {
            if (!(w & 0x8000)) continue;
            w &= 0x7fff;
            key_off_slot(w / 0x20);
        }
        return;
    }
    std::uint8_t r = rd8(kSpeed);
    if (r == engine_rpm_) {
        const std::uint8_t load = rd8(kLoad + 3);
        if (load == engine_load_) return;
        engine_load_ = load & 0x0f;
    } else {
        // The 68000 stores a stale register as the load here; the current load is stored instead.
        engine_load_ = rd8(kLoad + 3) & 0x0f;
    }
    if (r >= 0x23) r = 0x22;
    engine_rpm_ = r;
    for (std::uint32_t i = 0; i < 16; ++i) engine_entry(table + 0x80 * i, r);
}

// 0x1780: one entry at speed `r`.
void Driver::engine_entry(std::uint32_t e, std::uint8_t r) {
    const std::int8_t load_off = std::int8_t(rd8(e + 0x2a + (rd32(kLoad) & 0x0f)));
    const std::uint8_t level = rd8(e + 7 + r);
    const std::uint16_t pitch = rd16(e + 0x3a + 2u * r);
    const auto set_pitch_tl = [&](int slot) {
        // 0x1836: bits 13-10 of (pitch - 0x2000) to OCT, 9-0 to FNS.
        const std::uint16_t d = std::uint16_t((pitch & 0x3fff) - 0x2000);
        sw16(slot, 0x10, std::uint16_t(((d & 0x3c00) << 1) | (d & 0x3ff)));
        // 0x1818: TL = level - load offset - 1, clamped to 0-255.
        const int t = int(level) - load_off - 1;
        sw8(slot, 0x0D, std::uint8_t(t < 0 ? 0 : t > 0xff ? 0xff : t));
    };
    if (pitch == 0) {  // 0x1856: silent at this speed: key off
        const std::uint8_t f = rd8(e + 6);
        if (!(f & 0x80)) return;
        wr8(e + 6, f & 0x7f);
        key_off_slot(rd16(e + 4) / 0x20);
        // The 68000 frees the slot table entry at ((offset & 0xE0) >> 8), always entry 0, not this slot's.
        engine_slots_[0] &= 0x7fff;
        return;
    }
    if (rd8(e + 6) & 0x80) return set_pitch_tl(rd16(e + 4) / 0x20);
    for (std::uint16_t& w : engine_slots_) {
        if (w & 0x8000) continue;
        w |= 0x8000;
        const std::uint16_t off = std::uint16_t(w & 0x7fff);
        wr16(e + 4, off);
        const int slot = off / 0x20;
        const std::uint32_t layer = rd32(e);
        sw32(slot, 0x00, (rd32(layer + 2) & 0x07ffffff) + engine_bank_);
        sw32(slot, 0x04, rd32(layer + 6));
        sw32(slot, 0x08, rd32(layer + 0x0a));
        sw8(slot, 0x0D, 0xff);
        sw32(slot, 0x12, rd32(layer + 0x14));
        sw16(slot, 0x16, rd16(layer + 0x18));
        set_pitch_tl(slot);
        wr8(e + 6, std::uint8_t(rd8(e + 6) | 0x80));
        sw8(slot, 0, std::uint8_t(sr8(slot, 0) | 0x18));
        return;
    }
}

}  // namespace spe::snd
