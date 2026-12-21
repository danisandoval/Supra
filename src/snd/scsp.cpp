#include "snd/scsp.h"

#include <algorithm>

namespace spe::snd {

namespace {
// Slot register word offsets.
constexpr int kR0 = 0x00, kSa = 0x02, kLsa = 0x04, kLea = 0x06, kEg1 = 0x08, kEg2 = 0x0A, kTl = 0x0C, kFm = 0x0E,
              kPitch = 0x10, kLfo = 0x12, kSend = 0x16;

// MVOL 0-15 as a gain in 1/256 (master volume curve).
constexpr std::int32_t kMvol[16] = {0, 2, 3, 4, 6, 8, 12, 16, 24, 32, 48, 64, 96, 128, 192, 256};

// OCT: bits 14-11 of the pitch register, 4-bit two's complement.
int signed_oct(std::uint16_t pitch) {
    const int v = (pitch >> 11) & 0x0f;
    return v >= 8 ? v - 16 : v;
}

// LFO wave values at phase p (256 steps a period): ALFO 0..254 (attenuation), PLFO -128..126.
int alfo_wave(int ws, int p, int noise) {
    switch (ws) {
    case 0: return p & 0xfe;
    case 1: return p < 128 ? 0 : 0xfe;
    case 2: return (p < 128 ? 2 * p : 2 * (255 - p)) & 0xfe;
    default: return noise & 0xfe;
    }
}
int plfo_wave(int ws, int p, int noise) {
    switch (ws) {
    case 0: return (p & 0xfe) - 128;
    case 1: return p < 128 ? 126 : -128;
    case 2: return p < 64 ? 2 * p : p < 192 ? 254 - 2 * p : 2 * p - 512;
    default: return int(std::int8_t(noise)) & ~1;
    }
}
}  // namespace

void Scsp::reset() {
    regs_ = {};
    slots_ = {};
    stack_ = {};
    lfsr_ = 1;
    t_ = 0;
    dsp_.reset();
    mpro_dirty_ = false;
}

void Scsp::write8(std::uint32_t a, std::uint8_t v) {
    if (a >= kRegs) return;
    if (a < 0x400 && (a & 0x1f) == 0) {
        regs_[a] = std::uint8_t(v & ~0x10);
        if (v & 0x10) key_execute();
        return;
    }
    if (a >= 0x800 && a < 0xC00 && regs_[a] != v) mpro_dirty_ = true;
    regs_[a] = v;
    // The sound stack (SOUS, 0x600-0x67F: 64 words, sample parity * 32 + slot) is writable by the CPU: a slot with
    // STWINH keeps what was written there (Touring Car's driver sets FM sources this way, and ramps them).
    if (a >= 0x600 && a < 0x680) {
        const std::uint32_t w = a & ~1u;
        stack_[std::size_t((w - 0x600) >> 1)] = std::int16_t(std::uint16_t(regs_[w] << 8 | regs_[w + 1]));
    }
}

void Scsp::write16(std::uint32_t a, std::uint16_t v) {
    write8(a, std::uint8_t(v >> 8));
    write8(a + 1, std::uint8_t(v));
}

void Scsp::write32(std::uint32_t a, std::uint32_t v) {
    write16(a, std::uint16_t(v >> 16));
    write16(a + 2, std::uint16_t(v));
}

// KYONEX: key on the slots with KYONB set that are in release, key off those with KYONB clear that are not.
void Scsp::key_execute() {
    for (int s = 0; s < 32; ++s) {
        const bool kb = (regs_[std::size_t(s) * 0x20] & 0x08) != 0;
        Slot& sl = slots_[std::size_t(s)];
        if (kb && sl.eg == Eg::release) key_on(s);
        else if (!kb && sl.eg != Eg::release) sl.eg = Eg::release;
    }
}

void Scsp::key_on(int s) {
    Slot& sl = slots_[std::size_t(s)];
    sl.pos = 0;
    sl.frac = 0;
    sl.ended = false;
    sl.backward = false;
    sl.eg_acc = 0;
    sl.eg_alt = false;
    // Attack from 0x280, or straight to decay 1 when AR plus key scaling reaches 32.
    const std::uint16_t eg1 = reg(s, kEg1), eg2 = reg(s, kEg2);
    const int krs = (eg2 >> 10) & 0x0f;
    const int ks = krs == 0x0f ? 0 : std::clamp(krs + signed_oct(reg(s, kPitch)), 0, 15);
    if ((eg1 & 0x1f) + ks >= 32) {
        sl.level = 0;
        sl.eg = Eg::decay1;
    } else {
        sl.level = 0x280;
        sl.eg = Eg::attack;
    }
}

Scsp::SlotView Scsp::slot(int n) const {
    const Slot& sl = slots_[std::size_t(n)];
    return {sl.eg, sl.level, !sl.ended && sl.level < 0x3c0, sl.pos};
}

// One EG clock period of a sample. Rates: raw 5-bit rate R plus key scaling, r = min(31, R + KS), index e = 2r into
// the manual's tables. Clocks per sample (4 + (e & 3)) * 2^((e >> 2) - 15): decay steps +1 per clock (the time
// from 0 to 0x3C0 then matches the DR table); attack clocks at most every 2 samples with L -= ceil((L + 1) / 2^s),
// s = 4 up to e = 48 and smaller above (matches the AR table). R = 0 never clocks.
void Scsp::step_eg(int s, int ks) {
    Slot& sl = slots_[std::size_t(s)];
    const std::uint16_t eg1 = reg(s, kEg1), eg2 = reg(s, kEg2);
    if (sl.eg == Eg::decay1 && (sl.level >> 5) == ((eg2 >> 5) & 0x1f)) sl.eg = Eg::decay2;
    int raw = 0;
    switch (sl.eg) {
    case Eg::attack: raw = eg1 & 0x1f; break;
    case Eg::decay1: raw = (eg1 >> 6) & 0x1f; break;
    case Eg::decay2: raw = (eg1 >> 11) & 0x1f; break;
    case Eg::release: raw = eg2 & 0x1f; break;
    }
    if (raw == 0) return;
    const int e = 2 * std::min(31, raw + ks);
    std::uint32_t inc = std::uint32_t(4 + (e & 3)) << (e >> 2);
    if (sl.eg == Eg::attack) inc = std::min<std::uint32_t>(inc, 1u << 14);
    sl.eg_acc += inc;
    const std::uint32_t n = sl.eg_acc >> 15;
    sl.eg_acc &= 0x7fff;
    if (n == 0) return;
    if (sl.eg != Eg::attack) {
        sl.level = std::uint16_t(std::min<std::uint32_t>(0x3ff, sl.level + n));
        return;
    }
    for (std::uint32_t k = 0; k < n && sl.level > 0; ++k) {
        int sh = e <= 48 ? 4 : e <= 50 ? 4 : e <= 52 ? 3 : e <= 54 ? 3 : e <= 56 ? 2 : e <= 58 ? 2 : 1;
        if ((e == 50 || e == 54 || e == 58) && sl.eg_alt) --sh;  // odd r: alternate with the next step size
        sl.eg_alt = !sl.eg_alt;
        const int l = sl.level;
        sl.level = std::uint16_t(std::max(0, l - ((l + 1 + (1 << sh) - 1) >> sh)));
    }
    if (sl.level == 0) sl.eg = Eg::decay1;
}

// A sample of slot s at sample index `index` from SA: 8-bit samples << 8, SBCTL XOR, SSCTL source.
std::int32_t Scsp::sample_at(int s, std::int64_t index) const {
    const std::uint16_t r0 = reg(s, kR0);
    const int ssctl = (r0 >> 7) & 3;
    if (ssctl == 1) return std::int16_t(std::uint16_t((lfsr_ & 0xff) << 8));
    if (ssctl >= 2) return 0;
    const std::uint32_t sa = std::uint32_t(r0 & 0x0f) << 16 | reg(s, kSa);
    std::uint16_t v;
    if (r0 & 0x10) {
        v = std::uint16_t(ram_[std::uint32_t(sa + std::uint32_t(index)) & 0x7ffff] << 8);
    } else {
        const std::uint32_t a = std::uint32_t(sa + 2 * std::uint32_t(index)) & 0x7fffe;
        v = std::uint16_t(ram_[a] << 8 | ram_[a + 1]);
    }
    static constexpr std::uint16_t kXor[4] = {0x0000, 0x7fff, 0x8000, 0xffff};
    return std::int16_t(std::uint16_t(v ^ kXor[(r0 >> 9) & 3]));
}

// The sound stack seen from slot s at sample t: source slot (s + offset) mod 32. Offsets 0x1C-0x3B read the latest
// output of the source (this sample's if it has already been computed, else the previous sample's); the others
// read the generation before that. Generations alternate by sample parity.
std::int32_t Scsp::stack_read(int s, int t, int offset) const {
    const int src = (s + offset) & 31;
    const int latest = src < s ? t : t - 1;
    const int gen = (offset >= 0x1c && offset <= 0x3b) ? latest : latest - 1;
    return stack_[std::size_t((gen & 1) * 32 + src)];
}

// A send: level 1-7 (-36..0 dB in 6 dB steps); pan bits 3-0 attenuate one side 3 dB a step (15 = off), bit 4
// clear the left side, set the right.
void Scsp::mix(std::int32_t x, int level, int pan, std::int64_t& sum_l, std::int64_t& sum_r) {
    const std::int32_t v = x >> (7 - level);
    const int n = pan & 0x0f;
    std::int32_t a = n == 0x0f ? 0 : v >> (n >> 1);
    if (n & 1 && n != 0x0f) a = a * 3 / 4;
    if (pan & 0x10) {
        sum_l += v;
        sum_r += a;
    } else {
        sum_l += a;
        sum_r += v;
    }
}

void Scsp::render(std::int32_t& left, std::int32_t& right, std::int16_t cd_left, std::int16_t cd_right) {
    // Noise generator: 17-bit LFSR, feedback bit 0 ^ bit 5 into bit 16, one step a sample.
    lfsr_ = (lfsr_ >> 1) | (((lfsr_ ^ (lfsr_ >> 5)) & 1) << 16);
    const int t = int(t_ & 0x7fffffff);
    std::int64_t sum_l = 0, sum_r = 0;
    std::array<std::int32_t, 16> mixs{};
    for (int s = 0; s < 32; ++s) {
        Slot& sl = slots_[std::size_t(s)];
        const std::uint16_t tl_reg = reg(s, kTl), lfo = reg(s, kLfo), pitch = reg(s, kPitch);
        const bool sdir = (tl_reg & 0x100) != 0, stwinh = (tl_reg & 0x200) != 0;
        std::int16_t* const stack_slot = &stack_[std::size_t((t & 1) * 32 + s)];

        // LFO: 256 steps a period, each N samples; LFORE holds it at 0.
        if (lfo & 0x8000) {
            sl.lfo_phase = 0;
            sl.lfo_count = 0;
        } else if (sl.lfo_count == 0) {
            const int f = (lfo >> 10) & 0x1f;
            sl.lfo_count = std::uint16_t((((8 - (f & 3)) * 128) >> (f >> 2)) - 4);
            ++sl.lfo_phase;
            sl.lfo_noise = std::uint8_t(lfsr_ >> 3);
        } else {
            --sl.lfo_count;
        }

        if (sl.eg == Eg::release && sl.level >= 0x3c0 && !sdir) {
            if (!stwinh) *stack_slot = 0;
            continue;
        }
        const int oct = signed_oct(pitch);
        const std::uint16_t eg2 = reg(s, kEg2);
        const int krs = (eg2 >> 10) & 0x0f;
        step_eg(s, krs == 0x0f ? 0 : std::clamp(krs + oct, 0, 15));

        // Sample: 6-bit linear interpolation at the play position (plus the FM displacement).
        std::int32_t smp = 0;
        if (!sl.ended) {
            const std::uint16_t fm = reg(s, kFm);
            const int mdl = fm >> 12;
            std::int64_t at = std::int64_t(sl.pos) << 6 | (sl.frac >> 8);
            const std::uint16_t r0 = reg(s, kR0);
            const int lpctl = (r0 >> 5) & 3;
            const std::uint16_t lsa = reg(s, kLsa), lea = reg(s, kLea);
            std::int32_t s0, s1;
            if (mdl >= 5) {
                const std::int64_t xy = std::int64_t(stack_read(s, t, (fm >> 6) & 0x3f)) + stack_read(s, t, fm & 0x3f);
                at += mdl >= 10 ? xy << (mdl - 10) : xy >> (10 - mdl);
                s0 = sample_at(s, at >> 6);
                s1 = sample_at(s, (at >> 6) + 1);
            } else {
                const std::uint32_t i = sl.pos;
                std::uint32_t j = i + 1;
                if (j > lea) j = lpctl == 1 && lea > lsa ? j - (lea - lsa) : lea;
                s0 = sample_at(s, i);
                s1 = sample_at(s, j);
            }
            const int f = int(at & 63);
            smp = (s0 * (64 - f) + s1 * f) >> 6;

            // Advance: step ((1024 + FNS + PLFO) << (OCT + 8)) >> 4 in 1/16384 sample.
            const int fns = pitch & 0x3ff;
            int term = 1024 + fns;
            const int plfos = (lfo >> 5) & 7;
            if (plfos) term += ((plfo_wave((lfo >> 8) & 3, sl.lfo_phase, sl.lfo_noise) >> (7 - plfos)) * (1024 + fns)) >> 10;
            const std::int64_t step = (std::int64_t(std::max(term, 0)) << (oct + 8)) >> 4;
            std::int64_t p = (std::int64_t(sl.pos) << 14 | sl.frac) + (sl.backward ? -step : step);
            const std::int64_t top = std::int64_t(lea) << 14, bottom = std::int64_t(lsa) << 14;
            if (!sl.backward && p > top + 0x3fff) {
                switch (lpctl) {
                case 0: sl.ended = true; p = top; break;
                case 1: p = lea > lsa ? p - (top - bottom) : bottom; break;
                default: sl.backward = true; p = std::max(bottom, 2 * top - p); break;
                }
            } else if (sl.backward && p < bottom) {
                if (lpctl == 3) {
                    sl.backward = false;
                    p = std::min(top, 2 * bottom - p);
                } else {
                    p += top - bottom;
                }
            }
            sl.pos = std::uint32_t(p >> 14);
            sl.frac = std::uint32_t(p & 0x3fff);
            // LPSLNK: the attack ends when the play position enters the loop.
            if (sl.eg == Eg::attack && (eg2 & 0x4000) && sl.pos >= lsa) sl.eg = Eg::decay1;
        }

        // Attenuation: EG (level 0 in attack with EGHOLD) + TL * 4 + ALFO, 3/32 dB a unit; SDIR bypasses it.
        std::int32_t out = smp;
        if (!sdir) {
            if (sl.level >= 0x3c0) {
                out = 0;
            } else {
                int att = (sl.eg == Eg::attack && (reg(s, kEg1) & 0x20)) ? 0 : sl.level;
                att += (tl_reg & 0xff) * 4;
                const int alfos = lfo & 7;
                if (alfos) att += alfo_wave((lfo >> 3) & 3, sl.lfo_phase, sl.lfo_noise) >> (7 - alfos);
                att = std::min(att, 0x3ff);
                out = (smp * (127 - (att & 63))) >> (7 + (att >> 6));
            }
        }
        if (!stwinh) *stack_slot = std::int16_t(std::clamp(out, -32768, 32767));

        // DSP input: IMXL 1-7 = -36..0 dB into input mix ISEL (24-bit: a full-scale output at 0 dB is << 8).
        const std::uint16_t isel = reg(s, 0x14);
        if (effects_on_ && (isel & 7)) mixs[std::size_t((isel >> 3) & 0x0f)] += (out << 8) >> (7 - (isel & 7));

        // Direct send: DISDL 1-7 = -36..0 dB in 6 dB steps; DIPAN attenuates one side 3 dB a step (15 = off),
        // bit 4 clear the left side, set the right.
        const std::uint16_t send = reg(s, kSend);
        const int disdl = send >> 13;
        if (disdl == 0) continue;
        mix(out, disdl, (send >> 8) & 0x1f, sum_l, sum_r);
    }

    // CD-DA: EXTS0/1 (register words 0xEE0/0xEE2), straight out through EFSDL/EFPAN of slots 16/17 on the direct
    // send's scale, and into the DSP below (24-bit domain, as a slot's output at IMXL 7).
    const std::int16_t cd[2] = {cd_left, cd_right};
    for (int n = 0; n < 2; ++n) {
        regs_[0xEE0 + 2 * std::size_t(n)] = std::uint8_t(std::uint16_t(cd[n]) >> 8);
        regs_[0xEE1 + 2 * std::size_t(n)] = std::uint8_t(cd[n]);
        const std::uint8_t r = regs_[std::size_t(16 + n) * 0x20 + 0x17];
        if (r >> 5) mix(cd[n], r >> 5, r & 0x1f, sum_l, sum_r);
    }

    // The effects: the loaded program (recognised again after an MPRO write) on the input mixes and EXTS; its
    // outputs EFREG0-15 return through EFSDL/EFPAN of slots 0-15 (register byte 0x17), on the direct send's scale.
    if (mpro_dirty_) {
        mpro_dirty_ = false;
        dsp_.load(regs_.data());
    }
    if (effects_on_ && dsp_.kind() != DspKind::none) {
        for (auto& m : mixs) m = std::clamp(m, -0x800000, 0x7fffff);
        std::array<std::int32_t, 16> efreg{};
        const std::int32_t exts[2] = {std::int32_t(cd_left) << 8, std::int32_t(cd_right) << 8};
        dsp_.run(regs_.data(), mixs.data(), efreg.data(), exts);
        for (int n = 0; n < 16; ++n) {
            const std::int32_t e = efreg[std::size_t(n)];
            regs_[0xEC0 + 2 * std::size_t(n)] = std::uint8_t(std::uint32_t(e) >> 8);
            regs_[0xEC1 + 2 * std::size_t(n)] = std::uint8_t(e);
            const std::uint8_t r = regs_[std::size_t(n) * 0x20 + 0x17];
            if (r >> 5) mix(e, r >> 5, r & 0x1f, sum_l, sum_r);
        }
    }
    ++t_;
    // The output stage's gain, 27/8: measured against the oracle's audio (Supra D0005 step (f): the CD-DA path and a
    // voice's direct + DSP path both come out exactly 3.375 x this model's at MVOL 15, residual 0 and 0.8%).
    const std::int64_t mv = std::int64_t(kMvol[regs_[0x401] & 0x0f]) * output_gain_;
    left = std::int32_t(std::clamp<std::int64_t>((sum_l * mv) >> 11, -32768, 32767));
    right = std::int32_t(std::clamp<std::int64_t>((sum_r * mv) >> 11, -32768, 32767));
}

}  // namespace spe::snd
