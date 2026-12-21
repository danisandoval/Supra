#include "snd/effects.h"

#include <algorithm>

namespace spe::snd {

namespace {
// Fingerprints of the four microcode images Sega Rally ships (FNV-1a 64 of MPRO; local/sound/dsp_programs.md).
constexpr std::uint64_t kEchoLowpass = 0x28d193820b672689ull;
constexpr std::uint64_t kRaceMatrix = 0x52eb1a292d71456eull;
constexpr std::uint64_t kRaceMix = 0x6f2865d1e8a26bd6ull;
constexpr std::uint64_t kEchoDrive = 0x537000ac74780188ull;
// Daytona USA's (Hornet's dsp_programs_titan.md): GAMED, SLCTD and OVERD, NAMD, MUSICD's first entry, and the image of
// MUSICD's second entry, MUSIC2D and MUSIC3D (the first without its two EXTS steps).
constexpr std::uint64_t kTitanGame = 0x26e94791cd492f34ull;
constexpr std::uint64_t kTitanSelect = 0xe8aa8e4669cad02dull;
constexpr std::uint64_t kTitanName = 0xcbe703f075a305f9ull;
constexpr std::uint64_t kTitanMusicExts = 0x73646c58f2c36918ull;
constexpr std::uint64_t kTitanMusic = 0x84aef35904595a7full;
// Touring Car's (STCKSD's DSP images 0 and 1; local/sound/STCKSD/dsp_programs.md).
constexpr std::uint64_t kStckMenu = 0xd98d484982e6748dull;
constexpr std::uint64_t kStckRace = 0x2210cc1656b129b2ull;

std::int32_t sat(std::int64_t v) { return std::int32_t(std::clamp<std::int64_t>(v, -0x800000, 0x7fffff)); }
// A coefficient register: 13 bits signed in bits 15-3.
int coef(const std::uint8_t* regs, int k) {
    return std::int16_t(std::uint16_t(regs[0x700 + 2 * k] << 8 | regs[0x701 + 2 * k])) >> 3;
}
std::uint32_t madrs(const std::uint8_t* regs, int k) { return std::uint32_t(regs[0x780 + 2 * k] << 8 | regs[0x781 + 2 * k]); }
// X x Y >> 12, as the multiplier: 24-bit X, 13-bit Y.
std::int64_t mul(std::int32_t x, int c) { return (std::int64_t(x) * c) >> 12; }
// An output register: the 24-bit value >> 8.
std::int32_t out16(std::int32_t v) { return v >> 8; }
}  // namespace

const char* dsp_kind_name(DspKind k) {
    switch (k) {
    case DspKind::none: return "none";
    case DspKind::echo_lowpass: return "echo+lowpass";
    case DspKind::race_matrix: return "race matrix+filters, echo, overdrive";
    case DspKind::race_mix: return "race mix, echo, overdrive";
    case DspKind::echo_drive: return "echo, overdrive";
    case DspKind::titan_game: return "Daytona race: reverb, echo, straight sends";
    case DspKind::titan_select: return "Daytona select: filters, reverb, echo";
    case DspKind::titan_name: return "Daytona name entry: reverb, filtered echo, straight sends";
    case DspKind::titan_music: return "Daytona music: filters, reverb, echo";
    case DspKind::stck_menu: return "Touring Car menus: filtered reverb, overdrive into echo, CD-DA";
    case DspKind::stck_race: return "Touring Car race: two filtered reverbs, CD-DA";
    default: return "unknown";
    }
}

std::uint64_t Effects::fingerprint(const std::uint8_t* mpro) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (int i = 0; i < 0x400; ++i) {
        h ^= mpro[i];
        h *= 0x100000001b3ull;
    }
    return h;
}

DspKind Effects::classify(const std::uint8_t* mpro) {
    if (std::all_of(mpro, mpro + 0x400, [](std::uint8_t b) { return b == 0; })) return DspKind::none;
    switch (fingerprint(mpro)) {
    case kEchoLowpass: return DspKind::echo_lowpass;
    case kRaceMatrix: return DspKind::race_matrix;
    case kRaceMix: return DspKind::race_mix;
    case kEchoDrive: return DspKind::echo_drive;
    case kTitanGame: return DspKind::titan_game;
    case kTitanSelect: return DspKind::titan_select;
    case kTitanName: return DspKind::titan_name;
    case kTitanMusicExts:
    case kTitanMusic: return DspKind::titan_music;
    case kStckMenu: return DspKind::stck_menu;
    case kStckRace: return DspKind::stck_race;
    default: return DspKind::unknown;
    }
}

void Effects::reset() {
    kind_ = DspKind::none;
    std::fill(ring_.begin(), ring_.end(), 0);
    dec_ = 0;
    lp_a_ = lp_b_ = 0;
    bx_ = {};
    by_ = {};
    pole_ = {};
    bq_ = {};
    comb_ = {};
}

void Effects::load(const std::uint8_t* regs) {
    reset();
    kind_ = classify(regs + 0x800);
}

// The word written `madrs + plus` samples ago (the chip reads MADRS + the per-sample down counter).
std::int32_t Effects::tap(const std::uint8_t* regs, int k, int plus) const {
    return ring_[(dec_ + madrs(regs, k) + std::uint32_t(plus)) & mask_];
}

// The echo every program builds the same way: two taps (MADRS1, MADRS2), each read as a pair of neighbouring words
// weighted tap0/tap1 and damped by a one-pole low-pass (lp: the previous output's weight); the ring is written
// (at MADRS0 = 0) with fb x (damped A + damped B) + in; outputs: wet x the tap's first word + dry x in. Daytona's and
// Touring Car's programs build the same echo on other address registers (Echo::write, a, b).
Effects::EchoOut Effects::echo(const std::uint8_t* regs, const Echo& e, std::int32_t in) {
    const auto c = [&](int k) { return coef(regs, k); };
    const std::int32_t a0 = tap(regs, e.a, 0), a1 = tap(regs, e.a, 1), b0 = tap(regs, e.b, 0), b1 = tap(regs, e.b, 1);
    lp_a_ = sat(mul(lp_a_, c(e.lp)) + mul(a0, c(e.tap0)) + mul(a1, c(e.tap1)));
    lp_b_ = sat(mul(lp_b_, c(e.lp)) + mul(b0, c(e.tap0)) + mul(b1, c(e.tap1)));
    ring_[(dec_ + madrs(regs, e.write)) & mask_] = sat(mul(lp_a_, c(e.fb)) + mul(lp_b_, c(e.fb)) + mul(in, c(e.in)));
    return {sat(mul(a0, c(e.wet)) + mul(in, c(e.dry))), sat(mul(b0, c(e.wet)) + mul(in, c(e.dry)))};
}

// The reverb (Daytona's, Touring Car's). The input (x C0) is written to the ring and read back after the pre-delay.
// Each comb's loop tap is read as a pair of neighbouring words, weighted and damped by a one-pole low-pass (its state
// the previous output's weight); the comb's write is that damped value plus the pre-delayed input x the comb's input
// gain. The outputs sum one tap of each comb a side, then wet x that + dry x the input. All delays are the
// differences of the address registers (MADRS), read live, as on the chip.
Effects::EchoOut Effects::reverb(const std::uint8_t* regs, const Reverb& r, std::int32_t in) {
    const auto c = [&](int k) { return coef(regs, k); };
    auto& comb = comb_[std::size_t(r.state)];
    ring_[(dec_ + madrs(regs, r.write)) & mask_] = sat(mul(in, c(0)));
    const std::int32_t pre = tap(regs, r.pre, 0);
    const std::int32_t c1a = tap(regs, r.c1r, 0), c1b = tap(regs, r.c1r, 1);
    const std::int32_t c2a = tap(regs, r.c2r, 0), c2b = tap(regs, r.c2r, 1);
    const std::int64_t acc1 = mul(comb[0], c(r.comb + 3)) + mul(c1a, c(r.comb + 1)) + mul(c1b, c(r.comb + 2));
    comb[0] = sat(acc1);
    ring_[(dec_ + madrs(regs, r.c1w)) & mask_] = sat(acc1 + mul(pre, c(r.comb)));
    const std::int64_t acc2 = mul(comb[1], c(r.comb + 7)) + mul(c2a, c(r.comb + 5)) + mul(c2b, c(r.comb + 6));
    comb[1] = sat(acc2);
    ring_[(dec_ + madrs(regs, r.c2w)) & mask_] = sat(acc2 + mul(pre, c(r.comb + 4)));
    const std::int32_t left = sat(mul(tap(regs, r.l1, 0), c(r.out)) + mul(tap(regs, r.l2, 0), c(r.out + 2)));
    const std::int32_t right = sat(mul(tap(regs, r.r1, 0), c(r.out + 1)) + mul(tap(regs, r.r2, 0), c(r.out + 3)));
    return {sat(mul(in, c(r.dry)) + mul(left, c(r.wet))), sat(mul(in, c(r.dry)) + mul(right, c(r.wet)))};
}

// Biquad n (coefficients k..k+4: b0, b1, b2, a1, a2): x = in x C0; y = 2 (b0 x + b1 x' + b2 x'' + a1 y' + a2 y'');
// the output adds C2 x before the doubling (as Stratos's low-pass).
std::int32_t Effects::biquad(const std::uint8_t* regs, int n, std::int32_t in, int k) {
    const auto c = [&](int i) { return coef(regs, i); };
    Biquad& b = bq_[std::size_t(n)];
    const std::int32_t x = sat(mul(in, c(0)));
    const std::int64_t acc = mul(b.x2, c(k + 2)) + mul(b.x1, c(k + 1)) + mul(x, c(k)) + mul(b.y1, c(k + 3)) +
                             mul(b.y2, c(k + 4));
    const std::int32_t y = sat(2 * acc);
    b = {x, b.x1, y, b.y1};
    return sat(2 * (acc + mul(x, c(2))));
}

// The overdrive: 11 doublings of v x gain, each saturated to full scale, then x out.
std::int32_t Effects::drive(const std::uint8_t* regs, std::int32_t v, int gain, int out) const {
    const int g = coef(regs, gain);
    for (int i = 0; i < 11; ++i) v = sat(2 * mul(v, g));
    return sat(mul(v, coef(regs, out)));
}

void Effects::run(const std::uint8_t* regs, const std::int32_t* mixs, std::int32_t* efreg, const std::int32_t* exts) {
    std::fill(efreg, efreg + 16, 0);
    if (kind_ == DspKind::none || kind_ == DspKind::unknown) return;
    const auto c = [&](int k) { return coef(regs, k); };
    const std::int32_t ext0 = exts ? exts[0] : 0, ext1 = exts ? exts[1] : 0;
    const int rbl = ((regs[0x402] << 8 | regs[0x403]) >> 7) & 3;  // RBL: bits 8-7 of the word at 0x402
    mask_ = (0x2000u << rbl) - 1;

    switch (kind_) {
    case DspKind::echo_lowpass: {
        const std::int32_t in = sat(mul(mixs[0], c(5)));
        const EchoOut e = echo(regs, {8, 6, 7, 9, 0, 10, 11}, in);
        efreg[0] = out16(sat(mul(e.a, c(12))));
        efreg[1] = out16(sat(mul(e.b, c(13))));
        // Biquad on MIXS1: y = 2 (C15 x + C16 x' + C17 x'' + C18 y' + C19 y''), output + 2 C2 x.
        const std::int32_t x = sat(mul(sat(mul(mixs[1], c(14))), c(0)));
        const std::int64_t acc = mul(bx_[1], c(17)) + mul(bx_[0], c(16)) + mul(x, c(15)) + mul(by_[0], c(18)) +
                                 mul(by_[1], c(19));
        const std::int32_t y = sat(2 * acc);
        const std::int32_t o = sat(2 * (acc + mul(x, c(2))));
        bx_ = {x, bx_[0]};
        by_ = {y, by_[0]};
        efreg[2] = out16(sat(mul(o, c(20))));
        break;
    }
    case DspKind::race_matrix: {
        std::array<std::int32_t, 6> m{};
        for (int i = 0; i < 6; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        // The send matrix: input g to A (filtered, left) C11+4g, B (dry, left) C12+4g, C (dry, right) C13+4g,
        // D (filtered, right) C14+4g. The presets (command 0x12, group g) rewrite these four.
        std::int64_t sa = 0, sb = 0, sc = 0, sd = 0;
        for (int g = 0; g < 4; ++g) {
            sa += mul(m[std::size_t(g)], c(11 + 4 * g));
            sb += mul(m[std::size_t(g)], c(12 + 4 * g));
            sc += mul(m[std::size_t(g)], c(13 + 4 * g));
            sd += mul(m[std::size_t(g)], c(14 + 4 * g));
        }
        // Two chains of three two-pole stages, y = 2 (b x + a1 y' + a2 y''): C27-C35 on A, C36-C44 on D.
        const auto stage = [&](int s, std::int32_t x, int k) {
            auto& p = pole_[std::size_t(s)];
            const std::int32_t y = sat(2 * (mul(p[1], c(k + 2)) + mul(p[0], c(k + 1)) + mul(x, c(k))));
            p = {y, p[0]};
            return y;
        };
        const std::int32_t fa = stage(2, stage(1, stage(0, sat(sa), 27), 30), 33);
        const std::int32_t fd = stage(5, stage(4, stage(3, sat(sd), 36), 39), 42);
        const std::int32_t left = sat(mul(fa, c(0)) + mul(sat(sb), c(0)));
        const std::int32_t right = sat(mul(fd, c(0)) + mul(sat(sc), c(0)));
        const EchoOut e = echo(regs, {47, 45, 46, 48, 0, 49, 50}, m[4]);
        const std::int32_t od = drive(regs, m[5], 51, 52);
        efreg[0] = out16(sat(mul(left, c(53))));
        efreg[1] = out16(sat(mul(right, c(54))));
        efreg[2] = out16(sat(mul(e.a, c(55))));
        efreg[3] = out16(sat(mul(e.b, c(56))));
        efreg[4] = out16(sat(mul(od, c(57))));
        break;
    }
    case DspKind::race_mix: {
        std::array<std::int32_t, 6> m{};
        for (int i = 0; i < 6; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        const std::int32_t sum = sat(mul(m[0], c(11)) + mul(m[1], c(12)) + mul(m[2], c(13)) + mul(m[3], c(14)));
        const EchoOut e = echo(regs, {17, 15, 16, 18, 0, 19, 20}, m[4]);
        const std::int32_t od = drive(regs, m[5], 21, 22);
        efreg[0] = out16(sat(mul(sum, c(23))));
        efreg[1] = out16(sat(mul(sum, c(24))));
        efreg[2] = out16(sat(mul(e.a, c(25))));
        efreg[3] = out16(sat(mul(e.b, c(26))));
        efreg[4] = out16(sat(mul(od, c(27))));
        break;
    }
    case DspKind::echo_drive: {
        const std::int32_t d = sat(mul(mixs[5], c(5)));
        const std::int32_t in = sat(mul(mixs[0], c(6)));
        const EchoOut e = echo(regs, {9, 7, 8, 10, 0, 11, 12}, in);
        efreg[0] = out16(sat(mul(e.a, c(13))));
        efreg[1] = out16(sat(mul(e.b, c(14))));
        efreg[4] = out16(sat(mul(drive(regs, d, 15, 16), c(17))));
        break;
    }
    // Daytona's programs (Hornet's dsp_programs_titan.md). EXTS0/1 are the CD-DA inputs (the chip's CD-DA sample << 8,
    // as a slot's output at IMXL 7 in MIXS).
    case DspKind::titan_game: {
        std::array<std::int32_t, 4> m{};
        for (int i = 0; i < 4; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        const std::int32_t s1 = sat(mul(m[0], c(11)) + mul(m[1], c(12)));
        const std::int32_t s2 = sat(mul(m[0], c(13)) + mul(m[1], c(14)) + mul(m[2], c(15)) + mul(m[3], c(16)));
        const std::int32_t h1 = biquad(regs, 0, s1, 17);  // high-pass
        const EchoOut rv = reverb(regs, {0, 3, 1, 4, 2, 7, 5, 8, 6, 9, 26, 22, 34, 35}, h1);
        const std::int32_t h2 = biquad(regs, 1, s2, 36);  // high-pass
        const std::int32_t band = biquad(regs, 2, h2, 48);  // low-pass
        const EchoOut e = echo(regs, {55, 53, 54, 56, 0, 57, 58, 10, 11, 12}, band);
        efreg[0] = out16(sat(mul(rv.a, c(41))));
        efreg[1] = out16(sat(mul(rv.b, c(42))));
        efreg[4] = out16(sat(mul(m[1], c(43))));
        efreg[5] = out16(sat(mul(m[2], c(44))));
        efreg[14] = out16(sat(mul(sat(mul(ext0, c(9))), c(45))));
        efreg[15] = out16(sat(mul(sat(mul(ext1, c(10))), c(46))));
        efreg[6] = out16(sat(mul(h1, c(47))));
        efreg[7] = out16(sat(mul(h2, c(59))));
        efreg[2] = out16(sat(mul(e.a, c(60))));
        efreg[3] = out16(sat(mul(e.b, c(61))));
        break;
    }
    case DspKind::titan_select: {
        const std::int32_t m0 = sat(mul(mixs[0], c(5))), m2 = sat(mul(mixs[2], c(6)));
        const std::int32_t m3 = sat(mul(mixs[3], c(7))), m1 = sat(mul(mixs[1], c(8)));
        const std::int32_t f0 = biquad(regs, 0, m0, 11);
        const std::int32_t f2 = biquad(regs, 1, m2, 16);
        const std::int32_t f3 = biquad(regs, 2, m3, 21);
        const std::int32_t f1 = biquad(regs, 3, m1, 26);  // low-pass
        const std::int32_t sum = sat(mul(f0, c(31)) + mul(f2, c(32)) + mul(f3, c(33)));
        const EchoOut rv = reverb(regs, {0, 3, 1, 4, 2, 7, 5, 8, 6, 9, 38, 34, 46, 47}, sum);
        efreg[0] = out16(sat(mul(rv.a, c(48))));
        efreg[1] = out16(sat(mul(rv.b, c(49))));
        efreg[14] = out16(sat(mul(sat(mul(ext0, c(9))), c(50))));
        efreg[15] = out16(sat(mul(sat(mul(ext1, c(10))), c(51))));
        const EchoOut e = echo(regs, {54, 52, 53, 55, 0, 56, 57, 10, 11, 12}, f1);
        efreg[2] = out16(sat(mul(e.a, c(58))));
        efreg[3] = out16(sat(mul(e.b, c(59))));
        break;
    }
    case DspKind::titan_name: {
        std::array<std::int32_t, 4> m{};
        for (int i = 0; i < 4; ++i) m[std::size_t(i)] = sat(mul(mixs[i], c(5 + i)));
        const std::int32_t x0 = sat(mul(ext0, c(9))), x1 = sat(mul(ext1, c(10)));
        const std::int32_t s1 = sat(mul(m[0], c(11)) + mul(m[1], c(12)));
        const std::int32_t s2 = sat(mul(m[0], c(13)) + mul(m[1], c(14)) + mul(m[2], c(15)) + mul(m[3], c(16)) +
                                    mul(x0, c(17)) + mul(x1, c(18)));
        const std::int32_t h = biquad(regs, 0, s1, 19);  // high-pass
        const EchoOut e = echo(regs, {26, 24, 25, 27, 0, 28, 29}, s2);
        const EchoOut rv = reverb(regs, {3, 6, 4, 7, 5, 10, 8, 11, 9, 12, 34, 30, 42, 43}, h);
        const std::int32_t el = biquad(regs, 1, e.a, 44);  // low-pass
        const std::int32_t er = biquad(regs, 2, e.b, 49);  // low-pass
        efreg[2] = out16(sat(mul(el, c(54))));
        efreg[3] = out16(sat(mul(er, c(55))));
        efreg[1] = out16(sat(mul(rv.b, c(56))));
        efreg[4] = out16(sat(mul(m[1], c(57))));
        efreg[5] = out16(sat(mul(m[2], c(58))));
        efreg[0] = out16(sat(mul(rv.a, c(59))));
        efreg[14] = out16(sat(mul(x0, c(60))));
        efreg[15] = out16(sat(mul(x1, c(61))));
        break;
    }
    case DspKind::titan_music: {
        const std::int32_t f0 = biquad(regs, 0, sat(mul(mixs[0], c(5))), 6);
        const EchoOut rv = reverb(regs, {0, 3, 1, 4, 2, 7, 5, 8, 6, 9, 15, 11, 23, 24}, f0);
        efreg[0] = out16(sat(mul(rv.a, c(25))));
        efreg[1] = out16(sat(mul(rv.b, c(26))));
        const std::int32_t f1 = biquad(regs, 1, sat(mul(mixs[1], c(27))), 28);
        const EchoOut e = echo(regs, {35, 33, 34, 36, 0, 37, 38, 10, 11, 12}, f1);
        efreg[2] = out16(sat(mul(e.a, c(39))));
        efreg[3] = out16(sat(mul(e.b, c(40))));
        efreg[4] = out16(sat(mul(biquad(regs, 2, sat(mul(mixs[2], c(41))), 42), c(47))));
        efreg[5] = out16(sat(mul(biquad(regs, 3, sat(mul(mixs[3], c(48))), 49), c(54))));
        // The EXTS image only (C55-C58 are 0 in the other).
        efreg[14] = out16(sat(mul(sat(mul(ext0, c(55))), c(56))));
        efreg[15] = out16(sat(mul(sat(mul(ext1, c(57))), c(58))));
        break;
    }
    // Touring Car's programs (local/sound/STCKSD/dsp_programs.md), in the microcode's order. The first half is the
    // same in both: EXTS through two gains each to EFREG14/15 (steps 0-7); one input x C9 through two biquads (C10-C14,
    // C15-C19; steps 8-25) into the reverb on M0-M9 (steps 26-59).
    case DspKind::stck_menu:
    case DspKind::stck_race: {
        const bool race = kind_ == DspKind::stck_race;
        efreg[14] = out16(sat(mul(sat(mul(ext0, c(5))), c(6))));
        efreg[15] = out16(sat(mul(sat(mul(ext1, c(7))), c(8))));
        const std::int32_t f1 = biquad(regs, 0, sat(mul(mixs[race ? 0 : 1], c(9))), 10);
        const std::int32_t f2 = biquad(regs, 1, f1, 15);
        const EchoOut rv = reverb(regs, {0, 3, 1, 4, 2, 7, 5, 8, 6, 9, 24, 20, 32, 33, 0}, f2);
        efreg[race ? 0 : 2] = out16(sat(mul(rv.a, c(34))));
        efreg[race ? 1 : 3] = out16(sat(mul(rv.b, c(35))));
        // The other input x C36 through two more biquads (C37-C41, C42-C46; steps 60-77).
        const std::int32_t g1 = biquad(regs, 2, sat(mul(mixs[race ? 1 : 0], c(36))), 37);
        const std::int32_t g2 = biquad(regs, 3, g1, 42);
        if (race) {
            // A second reverb on M10-M19 (steps 78-111): combs C51-C58, taps C47-C50, wet C59, dry C60.
            const EchoOut rv2 = reverb(regs, {10, 13, 11, 14, 12, 17, 15, 18, 16, 19, 51, 47, 59, 60, 1}, g2);
            efreg[2] = out16(sat(mul(rv2.a, c(61))));
            efreg[3] = out16(sat(mul(rv2.b, c(62))));
        } else {
            // The overdrive (11 doublings of x C47, then x C48; steps 78-101) into the echo on M10-M12 (steps
            // 102-125): damping C51, tap pair C49/C50, feedback C52, input C0, wet C53, dry C54.
            const std::int32_t od = drive(regs, g2, 47, 48);
            const EchoOut e = echo(regs, {51, 49, 50, 52, 0, 53, 54, 10, 11, 12}, od);
            efreg[0] = out16(sat(mul(e.a, c(55))));
            efreg[1] = out16(sat(mul(e.b, c(56))));
        }
        break;
    }
    default: break;
    }
    --dec_;
}

}  // namespace spe::snd
