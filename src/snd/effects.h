// The sound chip's effects, as native effects (docs/decisions/0003-sound-driver.md, owner's option A). The game
// loads SCSP DSP programs (microcode, coefficients, ring addresses) through the driver; the microcode is never run.
// Each program the game ships was read once (local/sound/dsp_programs.md) and is rebuilt here as a fixed graph of
// native blocks: an echo on the ring buffer (two taps, each damped by a one-pole low-pass in the feedback), a
// biquad low-pass, three-stage two-pole filter chains behind a 4 x 4 send matrix, an overdrive (a gain of about 86
// clipped at full scale), plain gains. The program is recognised by a fingerprint of its microcode; every gain and
// delay is then read live from the coefficient and ring-address registers at the indices the microcode uses, so
// the driver's coefficient presets (command 0x12 / CC80) act on the effect as on the chip.
//
// Numbers follow the chip: inputs MIXS in a 24-bit domain (a 16-bit slot output at IMXL 7 is the sample << 8),
// coefficients 13-bit signed in register bits 15-3 (4096 = 1.0, product >> 12), a write with the shifter's x2 mode
// doubles, every write saturates to 24 bits, an output EFREG is the value >> 8 (16-bit). The ring buffer holds RBL
// 8K/16K/32K/64K words; a tap MADRS reads the word written MADRS samples ago. Not modelled: the 16-bit float format
// of ring memory (its rounding), the ring buffer's place in sound RAM (a native buffer of the same size is used).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace spe::snd {

// The game's DSP programs by microcode (local/sound/dsp_programs.md):
//   echo_lowpass  SDSELECT, SDORGSEL, SDORGSNG, SDENDING, SDCERE: stereo echo of MIXS0 to EFREG0/1, low-pass of
//                 MIXS1 to EFREG2.
//   race_matrix   SDDESERT, SDFOREST: MIXS0-3 through a 4 x 4 send matrix (presets) to a dry and a filtered path
//                 each side (EFREG0/1), echo of MIXS4 (EFREG2/3), overdrive of MIXS5 (EFREG4).
//   race_mix      SDDESE_N, SDFORE_N: MIXS0-3 summed to EFREG0 and 1, echo of MIXS4 (EFREG2/3), overdrive of MIXS5
//                 (EFREG4).
//   echo_drive    SDNAME: stereo echo of MIXS0 (EFREG0/1), overdrive of MIXS5 (EFREG4).
// Daytona USA's programs (Titan banks, the kit's sibling port Hornet, D0003 step d; dsp_programs_titan.md there). They
// share three blocks: the biquad, the echo above (on other ring addresses) and a reverb (a pre-delay into two parallel
// combs, each damped by a one-pole low-pass in its loop, two taps a side); some inputs also pass straight to an output.
//   titan_game    GAMED: reverb of (MIXS0, MIXS1) high-passed (EFREG0/1), echo of MIXS0-3 band-passed (EFREG2/3),
//                 MIXS1 and MIXS2 straight (EFREG4/5), the two high-passed sends (EFREG6/7), EXTS (EFREG14/15).
//   titan_select  SLCTD, OVERD: MIXS0, 2, 3 each through a biquad, summed into the reverb (EFREG0/1); MIXS1
//                 low-passed into the echo (EFREG2/3); EXTS (EFREG14/15).
//   titan_name    NAMD: reverb of (MIXS0, MIXS1) high-passed (EFREG0/1), echo of MIXS0-3 and EXTS, each side
//                 low-passed (EFREG2/3), MIXS1 and MIXS2 straight (EFREG4/5), EXTS (EFREG14/15).
//   titan_music   MUSICD, MUSIC2D, MUSIC3D (two images: one adds EXTS to EFREG14/15): each of MIXS0-3 through its
//                 biquad; MIXS0 into the reverb (EFREG0/1), MIXS1 into the echo (EFREG2/3), MIXS2/3 to EFREG4/5.
// Touring Car's programs (STCKSD's DSP images, D0005; local/sound/STCKSD/dsp_programs.md), built from the same three
// blocks and the overdrive. Both pass EXTS0/1 through two gains to EFREG14/15 (C5 x C6, C7 x C8), and both put one
// input (x C9) through two biquads (C10-C14, C15-C19) into a reverb (ring M0-M9, combs C24-C31, taps C20-C23, wet
// C32, dry C33, outputs C34/C35); the other input (x C36) goes through two more biquads (C37-C41, C42-C46).
//   stck_menu     title and menus (effect 0): MIXS1 into the reverb (EFREG2/3); MIXS0 filtered, then the overdrive
//                 (C47 x 11, C48) into the echo (ring M10-M12, C49-C54; outputs C55/C56: EFREG0/1).
//   stck_race     race (effect 1): MIXS0 into the reverb (EFREG0/1); MIXS1 filtered into a second reverb (ring
//                 M10-M19, combs C51-C58, taps C47-C50, wet C59, dry C60; outputs C61/C62: EFREG2/3).
// EXTS0/1 are the CD-DA inputs (the chip model's CD-DA samples, src/snd/scsp.h). Sega Rally's programs never read
// them.
enum class DspKind : std::uint8_t {
    none, echo_lowpass, race_matrix, race_mix, echo_drive, titan_game, titan_select, titan_name, titan_music,
    stck_menu, stck_race, unknown
};

const char* dsp_kind_name(DspKind k);

class Effects {
public:
    Effects() : ring_(0x10000, 0) {}

    // Every effect silent, the ring buffer and filter states cleared.
    void reset();

    // The program memory changed: recognise it (`regs`: the chip's register file, MPRO at 0x800-0xBFF) and clear
    // the effect state, as the driver's load clears the ring and TEMP.
    void load(const std::uint8_t* regs);
    DspKind kind() const { return kind_; }
    // Tests: run kind `k` on synthetic coefficients, without its microcode.
    void use(DspKind k) {
        reset();
        kind_ = k;
    }

    // The microcode fingerprint (FNV-1a 64 of MPRO's 1024 bytes) and the kind it names (none for all zero).
    static std::uint64_t fingerprint(const std::uint8_t* mpro);
    static DspKind classify(const std::uint8_t* mpro);

    // One sample. `mixs`: the 16 input mixes (24-bit domain); `efreg`: the 16 outputs (16-bit), written; `exts`: the
    // two CD-DA inputs EXTS0/1 (24-bit domain: the 16-bit sample << 8), 0 when null. COEF, MADRS and RBL are read
    // from `regs`.
    void run(const std::uint8_t* regs, const std::int32_t* mixs, std::int32_t* efreg, const std::int32_t* exts = nullptr);

private:
    struct Echo {
        int lp, tap0, tap1, fb, in, wet, dry;  // coefficient indices
        int write = 0, a = 1, b = 2;           // ring address registers (MADRS): the write and the two taps
    };
    struct EchoOut {
        std::int32_t a, b;
    };
    // The reverb: ring address registers (MADRS) of the input write, the pre-delay tap, each comb's write and loop
    // tap, and the output taps (left: comb 1, comb 2; right: comb 1, comb 2); coefficients: `comb` (comb 1's input
    // gain, its two loop-tap gains, its damping; comb 2's at comb + 4), `out` (left comb 1, right comb 1, left comb 2,
    // right comb 2), wet and dry; `state`: which of the two reverbs' damping states (a program with two reverbs runs
    // them on 0 and 1).
    struct Reverb {
        int write, pre, c1w, c1r, c2w, c2r, l1, l2, r1, r2;
        int comb, out, wet, dry;
        int state = 0;
    };
    EchoOut echo(const std::uint8_t* regs, const Echo& e, std::int32_t in);
    EchoOut reverb(const std::uint8_t* regs, const Reverb& r, std::int32_t in);
    std::int32_t biquad(const std::uint8_t* regs, int n, std::int32_t in, int k);
    std::int32_t tap(const std::uint8_t* regs, int madrs, int plus) const;
    std::int32_t drive(const std::uint8_t* regs, std::int32_t v, int gain, int out) const;

    DspKind kind_ = DspKind::none;
    std::vector<std::int32_t> ring_;
    std::uint32_t mask_ = 0x1fff;
    std::uint32_t dec_ = 0;  // the ring's write position, one word down per sample
    std::int32_t lp_a_ = 0, lp_b_ = 0;   // the echo taps' damping states
    std::array<std::int32_t, 2> bx_{}, by_{};  // biquad history (x[n-1], x[n-2]; y[n-1], y[n-2])
    std::array<std::array<std::int32_t, 2>, 6> pole_{};  // the race filter chains' stages (y[n-1], y[n-2])
    struct Biquad {
        std::int32_t x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    };
    std::array<Biquad, 4> bq_{};  // the shared biquads (Daytona's, Touring Car's)
    // The reverbs' comb damping states (comb 1, comb 2), one pair a reverb (Reverb::state).
    std::array<std::array<std::int32_t, 2>, 2> comb_{};
};

}  // namespace spe::snd
