// The lookup tables of the sound driver, computed (they are the same in SDDRVS, ESDDRVS and P2SDDRVS; the data
// test compares them with the images). 68000 addresses are ESDDRVS's.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace spe::snd::tables {

// 0x46B8: PEG/PLFO rates, i * i (256 words; signed users index 0-127).
inline std::int32_t rate(int i) { return (i & 0xff) * (i & 0xff); }

// 0x48D0: PEG levels (128 words): steps of 32 (0-31), 64 (32-63), 128 (64-79), 256 (80-111), 512 (112-119),
// 1024 (120-), the last clamped to 0x5FFF.
inline std::int32_t level(int i) {
    static const std::array<std::int32_t, 128> t = [] {
        std::array<std::int32_t, 128> a{};
        std::int32_t v = 0;
        for (int k = 0; k < 128; ++k) {
            a[std::size_t(k)] = std::min(v, 0x5fff);
            v += k < 32 ? 32 : k < 64 ? 64 : k < 80 ? 128 : k < 112 ? 256 : k < 120 ? 512 : 1024;
        }
        return a;
    }();
    return t[std::size_t(i & 0x7f)];
}

// 0x4074: FNS per 1/128 semitone above a whole semitone k (k = semitone * 128 + fraction / 2, 0x600 entries):
// floor(1024 * (2^(k / 1536) - 1)). The driver stores the low byte and adds 0x100 per threshold crossed (0x1EF,
// 0x383, 0x4D9); this is the full value.
inline std::uint16_t fns(int k) {
    static const std::array<std::uint16_t, 0x600> t = [] {
        std::array<std::uint16_t, 0x600> a{};
        for (int i = 0; i < 0x600; ++i) a[std::size_t(i)] = std::uint16_t(std::floor(1024.0 * (std::exp2(i / 1536.0) - 1.0)));
        return a;
    }();
    return t[std::size_t(std::min(k, 0x5ff))];
}

// 0x2776 (SDDRVS 0x221A, P2SDDRVS 0x290E): the DSP parameter LFO's wave, 256 words: -cos, full scale 0x7FFF,
// rounded; the image has 28150 for 28105 at the four phases 22, 106, 150, 234 (a typo kept).
inline std::uint16_t param_wave(int i) {
    i &= 0xff;
    long v = std::lround(-32767.0 * std::cos(6.283185307179586 * i / 256.0));
    if ((i & 0x7f) == 22 || (i & 0x7f) == 106) v += v < 0 ? -45 : 45;
    return std::uint16_t(std::int16_t(v));
}

// 0x3FB4: OCT (bits 7-4, signed) and semitone (bits 3-0) per semitone index, 0x60 = octave 0 semitone 0. The table
// has 0xC0 entries; indices past it read the start of the FNS byte table that follows it in the image.
inline std::uint8_t octave_code(int idx) {
    idx &= 0xff;
    if (idx < 0xc0) return std::uint8_t((((idx / 12) - 8) & 0x0f) << 4 | (idx % 12));
    return std::uint8_t(fns(idx - 0xc0) & 0xff);
}

}  // namespace spe::snd::tables
