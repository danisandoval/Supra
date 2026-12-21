// The sound chip's 32 slots, rendered natively from the registers the driver writes (docs/decisions/0003-sound-
// driver.md). The driver port programs slot registers at the same offsets as the 68000 does at 0x100000 (slot n at
// 0x20 n, big-endian words; MVOL in the common register at 0x401), so its read-modify-writes and its key-on
// sequences (KYONB per slot, one KYONEX for all) port one to one. What a slot then does is synthesised to the chip's
// documented behaviour (local/sound/scsp_spec.md, matched to the oracle's sound core): envelope generator (attack,
// decay 1, decay 2, release; KRS, DL, EGHOLD, LPSLNK; rate timing to the manual's AR/DR tables), TL/ALFO
// attenuation, 14-bit phase with 6-bit linear interpolation, loop modes 0-3, 8/16-bit samples, SBCTL/SSCTL, PLFO/
// ALFO, FM through the 64-entry sound stack (also written by the CPU at 0x600-0x67F), direct send level and pan,
// master volume.
//
// Effects: each slot's output also goes, at its input level (IMXL, same scale as DISDL), into input mix ISEL of
// the DSP; the DSP program the driver loaded runs as a native effect (src/snd/effects.h), and its outputs EFREG0-15
// return through the effect send level and pan (EFSDL/EFPAN) of slots 0-15. The DSP's registers (COEF, MADRS, MPRO,
// TEMP, EFREG at 0x700-0xEDF) are kept as written; a write to MPRO makes the effect recognise the program again.
//
// CD-DA: the two CD-DA inputs (left, right; 16-bit) of each sample enter as the chip's do: straight to the output
// through the effect send level and pan (EFSDL/EFPAN) of slots 16/17, and into the DSP as EXTS0/1 (the register words
// at 0xEE0/0xEE2), which Daytona's and Touring Car's programs read. Both paths are this one render, so they stay
// sample-aligned and nothing is counted twice: what the program does with EXTS returns through its EFREG's slot like
// any effect.
#pragma once

#include <array>
#include <cstdint>

#include "snd/effects.h"

namespace spe::snd {

class Scsp {
public:
    // `ram`: sound RAM (0x80000 bytes, big-endian samples), read by the slots.
    explicit Scsp(const std::uint8_t* ram) : ram_(ram) { reset(); }

    // Power-on: every register 0, every slot idle in release.
    void reset();

    // Register access, byte addresses relative to 0x100000: 0x000-0x3FF slots, 0x400-0x42F common registers,
    // 0x700-0xEE3 the DSP (COEF, MADRS, MPRO, TEMP, MEMS, MIXS, EFREG, EXTS).
    // A byte write to a slot's register 0 high byte with bit 4 set (KYONEX) executes key on / key off on all 32
    // slots by their KYONB bits; KYONEX itself is not stored. Word and long writes are big-endian, high part first.
    std::uint8_t read8(std::uint32_t a) const { return regs_[a % kRegs]; }
    std::uint16_t read16(std::uint32_t a) const { return std::uint16_t(read8(a) << 8 | read8(a + 1)); }
    void write8(std::uint32_t a, std::uint8_t v);
    void write16(std::uint32_t a, std::uint16_t v);
    void write32(std::uint32_t a, std::uint32_t v);

    // One output sample: the direct mix plus the effect returns plus CD-DA (`cd_left`, `cd_right`: this sample's
    // CD-DA inputs), times MVOL, clamped to 16 bits.
    void render(std::int32_t& left, std::int32_t& right, std::int16_t cd_left = 0, std::int16_t cd_right = 0);

    // The effects off: inputs and returns skipped (a dry render, for comparison; CD-DA's direct path stays). On by
    // default.
    void set_effects(bool on) { effects_on_ = on; }
    // The output stage's gain in 1/8, applied with MVOL: 27 (x 3.375, measured against the oracle; scsp.cpp render).
    // Tests of the chip's own laws set 8 (x 1).
    void set_output_gain(int eighths) { output_gain_ = eighths; }
    // The program the effect recognised in MPRO (recognised again on the next sample after an MPRO write).
    DspKind dsp_kind() const { return dsp_.kind(); }

    // Slot state for the driver (CA: bits 15-12 of the play position, as read through MSLC) and for tests.
    enum class Eg : std::uint8_t { attack, decay1, decay2, release };
    struct SlotView {
        Eg eg;
        std::uint16_t level;  // EG attenuation, 0 loudest, 0x3FF silent
        bool sounding;        // sample output running and the level under 0x3C0
        std::uint32_t pos;    // sample index from SA
    };
    SlotView slot(int n) const;
    std::uint8_t ca(int n) const { return std::uint8_t((slots_[std::size_t(n)].pos >> 12) & 0x0f); }

private:
    static constexpr std::uint32_t kRegs = 0xEE4;

    struct Slot {
        Eg eg = Eg::release;
        std::uint16_t level = 0x3ff;
        std::uint32_t eg_acc = 0;   // EG clock accumulator, 2^-15 clocks
        bool eg_alt = false;        // odd attack rates alternate two step sizes
        bool ended = false;         // loop mode 0 passed LEA: no more sample output
        bool backward = false;      // reverse / alternating loop going down
        std::uint32_t pos = 0;      // integer sample index from SA
        std::uint32_t frac = 0;     // 14-bit phase fraction
        std::uint8_t lfo_phase = 0;
        std::uint16_t lfo_count = 0;
        std::uint8_t lfo_noise = 0;
    };

    std::uint16_t reg(int s, int r) const { return read16(std::uint32_t(s) * 0x20 + std::uint32_t(r)); }
    void key_execute();
    void key_on(int s);
    std::int32_t sample_at(int s, std::int64_t index) const;
    std::int32_t stack_read(int s, int t, int offset) const;
    void step_eg(int s, int ks);
    static void mix(std::int32_t x, int level, int pan, std::int64_t& sum_l, std::int64_t& sum_r);

    const std::uint8_t* ram_;
    std::array<std::uint8_t, kRegs> regs_{};
    std::array<Slot, 32> slots_{};
    std::array<std::int16_t, 64> stack_{};  // sound stack: generation (sample parity) * 32 + slot
    std::uint32_t lfsr_ = 1;
    std::uint32_t t_ = 0;  // sample count (stack generation)
    Effects dsp_;
    bool mpro_dirty_ = false;
    bool effects_on_ = true;
    int output_gain_ = 27;
};

}  // namespace spe::snd
