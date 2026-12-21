// The driver's DSP side (ESDDRVS 0x12D8-0x13FA, 0x264C-0x2774, 0x3320-0x3404, 0x350A-0x355A, 0x3CC6-0x3D34,
// 0x4B12-0x4B96, 0x5A6C). It loads the game's DSP programs into the chip's DSP registers as the 68000 does; the
// chip then runs each as a native effect (src/snd/effects.h). The parameter envelopes write their words to the
// program's parameter block in sound RAM, where only microcode would read them: no game program has any.
#include <algorithm>

#include "snd/driver.h"
#include "snd/tables.h"

namespace spe::snd {

namespace {
constexpr std::uint32_t kDspFlags = 0x484;  // (0x412) + 4: the loaded program's feature flags, 0x485-0x487 offsets
constexpr std::uint32_t kAreaMap = 0x500;
constexpr std::uint32_t kRecord = 0x18;     // a parameter record in the program

// 0x467A: a signed rate: byte b >= 0 -> rate(b & 0x7F), b < 0 -> -rate(-b & 0x7F).
std::uint16_t signed_rate(std::uint8_t b) {
    if (b & 0x80) return std::uint16_t(-tables::rate(std::uint8_t(-b) & 0x7f));
    return std::uint16_t(tables::rate(b & 0x7f));
}
}  // namespace

void Driver::dsp_clear(std::uint32_t from, std::uint32_t to) {
    for (std::uint32_t a = from; a < to; ++a) chip_.write8(a, 0);
}

// 0x3320 (command 0x83, CC91): program change. Program n (< 16) is the area-map entry whose first byte is 0x20 | n
// (it must be loaded); the work area is the first DSP work entry (any id, loaded or not), 8 KB aligned, at most
// 0x20040 bytes and at least the ring (0x4000 << RBL bytes) + 0x40 + 0xA00 per parameter byte. Then the effect
// sends fade out over 8 steps before the load (dsp_tick).
void Driver::dsp_program(std::uint8_t n) {
    if (n >= 0x10) return error(0x421, 6);
    std::uint32_t e = kAreaMap;
    int k = 0;
    for (; k < 32 && !(rd8(e) & 0x80); ++k, e += 8)
        if (rd8(e) == (n | 0x20)) break;
    if (k == 32 || (rd8(e) & 0x80)) return error(0x422, 1);
    clear_error(0x422, 1);
    if (!(rd8(e + 4) & 0x80)) return error(0x422, 2);
    clear_error(0x422, 2);
    const std::uint32_t prog = rd32(e) & 0xFFFFF;
    dsp_prog_ = prog;
    std::uint32_t w = kAreaMap;
    for (k = 0; k < 32; ++k, w += 8) {
        if (rd8(w) & 0x80) return error(0x422, 3);
        clear_error(0x422, 3);
        if ((rd8(w) & 0x70) == 0x30) break;
    }
    if (k == 32) return error(0x422, 3);
    const std::uint32_t work = rd32(w);
    if (work & 0x1FFF) return error(0x422, 4);
    clear_error(0x422, 4);
    const std::uint32_t size = rd32(w + 4) & 0xFFFFF;
    if (size >= 0x20041) return error(0x421, 3);
    clear_error(0x421, 3);
    dsp_work_ = work & 0xFE000;
    dsp_size_ = size;
    param_count_ = rd8(prog + 0x22);
    const std::uint32_t need = (0x4000u << (rd8(prog + 0x20) & 3)) + 0x40 + 0xA00u * rd8(prog + 0x21);
    if (size < need) return error(0x422, 5);
    clear_error(0x422, 5);
    fade_ = 8;
}

// 0x12D8, every second timer-A tick: on every fourth, the parameter envelopes, then a pending program change:
// the effect send levels (EFSDL of slots 0-15) one step down; after the 8th step, the load.
void Driver::dsp_tick() {
    if (tick_a_ & 3) return;
    if (param_count_) param_run();
    if (!fade_) return;
    for (int s = 0; s < 16; ++s)
        if (sr8(s, 0x17) & 0xe0) sw8(s, 0x17, std::uint8_t(sr8(s, 0x17) - 0x20));
    if (--fade_ != 0) return;
    dsp_load();
}

// 0x131A: the load. DSP program memory and TEMP cleared; the work area filled with 0x60006000 ((size >> 4) blocks
// of 16 bytes, none when that is 1); the program's flags (header +0x23) to 0x484 with the coefficient offset for
// command 0x12 (+0x24) to 0x485, or the 3D offsets (+0x24, +0x25) to 0x486/0x487 when the flags are 0x40 or more;
// EFREG cleared; RBL (+0x20) and the ring's address to the chip; the 0x500-byte image (COEF, MADRS, MPRO) from +0x40;
// the parameter block after the ring: 0x40 zero bytes, then the program's parameter bytes; the mixer restored.
void Driver::dsp_load() {
    const std::uint32_t prog = dsp_prog_;
    dsp_clear(0x800, 0xE00);
    std::uint32_t blocks = dsp_size_ >> 4;
    if (blocks > 1)
        for (std::uint32_t a = dsp_work_, i = 0; i < blocks * 4; ++i, a += 4) wr32(a, 0x60006000);
    const std::uint8_t flags = rd8(prog + 0x23);
    wr8(kDspFlags, flags);
    if (flags >= 0x40) {
        wr8(0x486, rd8(prog + 0x24));
        wr8(0x487, rd8(prog + 0x25));
    } else {
        wr8(0x485, rd8(prog + 0x24));
    }
    dsp_clear(0xEC0, 0xEE0);
    const int rbl = rd8(prog + 0x20) & 3;
    chip_.write16(0x402, std::uint16_t(rbl << 7 | ((dsp_work_ >> 13) & 0x7f)));
    for (std::uint32_t i = 0; i < 0x500; ++i) chip_.write8(0x700 + i, rd8(prog + 0x40 + i));
    param_block_ = dsp_work_ + (0x4000u << rbl);
    for (std::uint32_t i = 0; i < 0x40; ++i) wr8(param_block_ + i, 0);
    const std::uint32_t longs = std::uint32_t(rd8(prog + 0x21)) >> 2;
    std::uint32_t src = prog + 0x540;
    for (std::uint32_t i = 0; i < longs; ++i, src += 4) wr32(param_block_ + 0x40 + 4 * i, rd32(src));
    records_ = src;
    mixer_apply();
}

// 0x4B12 (command 0x12, CC80): coefficient preset. Only when the program's flags have bit 5 or 4: the 4 words of
// preset (& 0x1F) from the driver's table go to COEF at the program's offset (0x485) + group * 8 bytes, group & 3
// with flag bit 4, else & 7. The table is the driver's own data, read from its image in sound RAM.
void Driver::dsp_preset(std::uint8_t group, std::uint8_t preset) {
    const std::uint8_t flags = rd8(kDspFlags);
    if (!(flags & 0x30)) return;
    const std::uint32_t g = group & ((flags & 0x10) ? 3u : 7u);
    const std::uint32_t table = build_ == Build::menu ? 0x4210 : build_ == Build::race ? 0x4B9A : 0x4D32;
    const std::uint32_t src = table + 8u * (preset & 0x1fu);
    const std::uint32_t dst = 0x700 + rd8(0x485) + 8 * g;
    for (std::uint32_t i = 0; i < 4; ++i) chip_.write16(dst + 2 * i, rd16(src + 2 * i));
}

// 0x4B5E (CC81-83): 3D-sound target, only when the program's flags have bit 7 or 6 (no game program has them):
// x, y, z to 0x488-0x48A, 0x48B = 0x80 (new), 0x48C-0x48E = 0x7F, then the 3D update 0x5B10 (not built).
void Driver::dsp_3d_target(std::uint8_t x, std::uint8_t y, std::uint8_t z) {
    if (!(rd8(kDspFlags) & 0xc0)) return;
    wr8(0x488, x);
    wr8(0x489, y);
    wr8(0x48A, z);
    wr8(0x48B, 0x80);
    wr8(0x48C, 0x7f);
    wr8(0x48D, 0x7f);
    wr8(0x48E, 0x7f);
}

// 0x5A6C (command 0x13): 3D-sound reset of its work at 0x488 and 0x4A8.
void Driver::dsp_3d_reset() {
    for (std::uint32_t i : {0u, 1u, 3u, 4u, 5u, 6u, 8u, 9u}) wr8(0x488 + i, 0);
    wr8(0x48A, 0x20);
    wr8(0x492, 0x20);
    for (std::uint32_t i = 0; i <= 0x2c; i += 2) wr16(0x4A8 + i, 0);
    wr16(0x4A8 + 4, 0x2000);
    wr16(0x4A8 + 0x10, 0x2000);
}

// 0x350A, at every note on (velocity > 0), before the bank check: each parameter record whose channel (+0) is the
// note's starts: mode +1, depth +0x11, rate +0x10 x 48, step 0, level 0.
void Driver::param_note_on(int ch) {
    if (!param_count_) return;
    const int n = ((param_count_ - 1) & 0x1f) + 1;
    for (int i = 0; i < n; ++i) {
        const std::uint32_t r = records_ + kRecord * std::uint32_t(i);
        if (rd8(r) != ch) continue;
        Param& p = params_[std::size_t(i)];
        p.mode = rd8(r + 1);
        p.rec = r;
        p.step = 0;
        p.depth = rd8(r + 0x11);
        p.rate = std::uint16_t(rd8(r + 0x10) * 48);
        p.cur = 0;
    }
}

// 0x3CC6, after a note off: each record of the channel: an LFO (mode 8) stops (rate 0); an envelope (mode above 8)
// goes to its release (step 6) toward level +0xF at rate +0xE, signed toward the target.
void Driver::param_note_off(int ch) {
    if (!param_count_) return;
    const int n = ((param_count_ - 1) & 0x1f) + 1;
    for (int i = 0; i < n; ++i) {
        const std::uint32_t r = records_ + kRecord * std::uint32_t(i);
        if (rd8(r) != ch) continue;
        Param& p = params_[std::size_t(i)];
        const std::uint8_t m = rd8(r + 1);
        if (m == 8) {
            p.rate = 0;
            continue;
        }
        if (m < 8) continue;
        p.step = 6;
        p.target = std::uint16_t((rd8(r + 0xf) << 8) - 0x8000);
        std::uint8_t b = rd8(r + 0xe);
        const bool down = p.cur >= p.target;
        if (down != ((b & 0x80) != 0)) b = std::uint8_t(-b);
        p.rate = signed_rate(b);
    }
}

// 0x264C: each record writes one word of the parameter block (+2i). Envelope (mode & 0xC = 0xC): step 0 starts at
// level +7 and waits rate(+6) / 4 in steps of 8; then segments (rate, level) at +8, +0xA, +0xC, +0xE move the level
// to each target and hold after the last; the release (step 6) moves to its target, then the record holds. LFO
// (8): the phase steps by the rate through the driver's -cos wave, shifted down by the depth (15: silent).
void Driver::param_run() {
    const int n = ((param_count_ - 1) & 0x1f) + 1;
    for (int i = 0; i < n; ++i) {
        Param& p = params_[std::size_t(i)];
        const std::uint32_t out = param_block_ + 2u * std::uint32_t(i);
        const auto next = [&](std::uint16_t level) {  // 0x26DA: at the target, the next segment
            p.cur = level;
            wr16(out, std::uint16_t(level + 0x8000));
            const std::uint32_t d3 = 2u * (p.step & 7);
            p.rate = signed_rate(rd8(p.rec + 6 + d3));
            p.target = std::uint16_t((rd8(p.rec + 7 + d3) << 8) - 0x8000);
            ++p.step;
        };
        switch (p.mode & 0x0c) {
        case 0x0c:
            switch (p.step & 7) {
            case 0: {
                const std::uint16_t v = std::uint16_t(rd8(p.rec + 7) << 8);
                wr16(out, v);
                p.cur = std::uint16_t(v - 0x8000);
                p.delay = std::uint16_t(std::uint16_t(tables::rate(rd8(p.rec + 6))) >> 2);
                ++p.step;
                break;
            }
            case 1:
                if (p.delay >= 8) {
                    p.delay = std::uint16_t(p.delay - 8);
                    break;
                }
                p.delay = std::uint16_t(p.delay - 8);
                next(p.cur);
                break;
            case 2: case 3: case 4: case 6: {
                const std::uint16_t t = p.target;
                std::uint32_t v = p.cur;
                if (!(p.rate & 0x8000)) {
                    v += p.rate;
                    if (v > 0xffff || t <= v) {
                        next(t);
                        break;
                    }
                } else {
                    const std::uint16_t d = std::uint16_t(-p.rate);
                    if (d > v || t >= v - d) {
                        next(t);
                        break;
                    }
                    v -= d;
                }
                p.cur = std::uint16_t(v);
                wr16(out, std::uint16_t(v + 0x8000));
                break;
            }
            default: break;  // 5, 7: hold
            }
            break;
        case 0x08: {
            p.cur = std::uint16_t(p.cur + p.rate);
            std::uint16_t v = tables::param_wave(p.cur >> 8);
            const int s = p.depth & 0x0f;
            if (s == 0x0f) v = 0;
            else v = std::uint16_t(v >> s);
            wr16(out, v);
            break;
        }
        default: break;
        }
    }
}

}  // namespace spe::snd
