// The MIDI event queue and the voice engine: channels, note on / off with layer selection and voice allocation,
// velocity curves, pitch (key, bend, PLFO, PEG), controllers (ESDDRVS 0x13FC-0x1660, 0x1A8A-0x1C9A,
// 0x2CC0-0x3D96). The DSP parameter envelopes that note on and off also drive (0x1830 entries) are not built.
#include <cstdint>
#include <utility>

#include "snd/driver.h"
#include "snd/tables.h"

namespace spe::snd {

namespace {
// 0x469A: a rate byte as sign and magnitude (bit 7 negative).
std::int16_t rate_sm(std::uint8_t b) {
    const std::int32_t r = tables::rate(b & 0x7f);
    return std::int16_t((b & 0x80) ? -r : r);
}
// 0x48B8: a level byte, signed.
std::int16_t level_s(std::uint8_t b) {
    return std::int16_t((b & 0x80) ? -tables::level((-b) & 0x7f) : tables::level(b));
}
std::uint32_t sxt(std::uint16_t w) { return std::uint32_t(std::int32_t(std::int16_t(w))); }
}  // namespace

// 0x1EF4 / 0x1E90 / 0x5588: one event into the queue (no overflow check, as on the 68000).
void Driver::queue(std::uint8_t status, std::uint8_t chan, std::uint8_t d1, std::uint8_t d2) {
    queue_[q_write_++] = {status, chan, d1, d2};
}

// Main loop 0x10B4: every queued event.
void Driver::drain() {
    while (q_read_ != q_write_) {
        const auto e = queue_[q_read_++];
        process(e.data());
    }
}

// 0x2CC0: [0] event kind (status >> 4 & 7), [1] bits 7-5 control number, bits 4-0 channel, [2]/[3] data. (The
// copy to the development station's MIDI out ring at 0x9000 is not built.)
void Driver::process(const std::uint8_t* e) {
    cur_ctrl_ = std::uint16_t((e[1] & 0xe0) << 4);
    const int ch = e[1] & 0x1f;
    if (ch >= 16) return error(0x416, 1);
    cur_chan_ = std::uint16_t(cur_ctrl_ + (ch << 5));
    switch (e[0] & 7) {
    case 0: return note_off(ch, e[2], e[3]);
    case 1: return note_on(ch, e[2], e[3]);
    case 2: return error(0x417, 2);  // polyphonic pressure
    case 3: return controller(ch, e[2], e[3]);
    case 4: return program_change(ch, e[2]);
    case 5: return error(0x417, 3);  // channel pressure
    case 6: return pitch_bend(ch, e[2], e[3]);
    default: return error(0x417, 4);
    }
}

// 0x34FA: note on. The tone bank's voice for the channel's program; every layer whose key range holds the note
// is keyed on its own slot. Mono voices (mode bits 6-4) first reuse the channel's sounding slots, poly voices the
// slots playing the same note; the rest come from the voice ring, the oldest stolen when none is free.
void Driver::note_on(int ch, std::uint8_t note, std::uint8_t vel) {
    if (vel == 0) return note_off(ch, note, vel);
    d0_high_ = 0;
    param_note_on(ch);
    Channel& c = channel();
    if (c.bank == 0) return error(0x421, 1);
    const std::uint32_t bank = c.bank;
    const std::uint32_t voice = bank + sxt(rd16(bank + 8 + 2u * c.program));
    const std::uint8_t count = rd8(voice + 2);
    if (count & 0x80) return error(0x417, 5);
    int n = 0;
    for (int i = 0; i <= (count & 0x7f); ++i) {
        const std::uint32_t l = voice + 4 + 0x20u * std::uint32_t(i);
        if (note < rd8(l) || note > rd8(l + 1)) continue;
        layers_[std::size_t(n)] = {l, 0, std::uint16_t(i)};
        if (++n >= 0x21) return error(0x417, 6);
    }
    layer_left_ = layer_count_ = n;
    if (n == 0) return error(0x421, 0);
    c.velocity = vel;
    c.stack[2] = c.stack[1];
    c.stack[1] = c.stack[0];
    c.stack[0] = note;
    c.bias = rd8(voice + 3);
    mode_ = rd8(voice) & 0x70;
    layer_cursor_ = 0;

    const bool mono = mode_ != 0;
    if (mono) c.flags |= 0x80;
    else c.stack[0] = 0;
    const int used = 32 - free_;
    std::uint16_t pos = release_;
    for (int k = 0; k < used; ++k, pos = std::uint16_t(pos + 2)) {
        const std::uint16_t so = std::uint16_t(ring_[std::size_t((pos & 0x3e) >> 1)] & 0x7c0);
        const Voice& v = voices_[std::size_t(so >> 6)];
        if ((v.pcm & 0x80) || (v.flags & 0x80)) continue;
        if (v.ch != ch || (!mono && v.note != note) || v.ctrl != cur_ctrl_) continue;
        key_layer(ch, note, vel, so, bank);
        if (--layer_left_ == 0) return key_on_layers();
    }
    pos = alloc_;
    for (int k = 0; k < 32; ++k, pos = std::uint16_t(pos + 2)) {
        if (free_ == 0) release_ = std::uint16_t(release_ + 2);
        else --free_;
        const std::uint16_t so = std::uint16_t(ring_[std::size_t((pos & 0x3e) >> 1)] & 0x7c0);
        alloc_ = std::uint16_t(alloc_ + 2);
        const Voice& v = voices_[std::size_t(so >> 6)];
        if ((v.pcm & 0x80) || (v.flags & 0x80)) continue;
        key_layer(ch, note, vel, so, bank);
        if (--layer_left_ == 0) break;
    }
    key_on_layers();
}

// 0x3736: KYONB on every keyed layer's slot (with KYONEX each when the voice mode has bit 5), the FM sources
// into MDXSL/MDYSL, then one KYONEX.
void Driver::key_on_layers() {
    for (int i = 0; i < layer_count_; ++i) {
        const LayerEntry& e = layers_[std::size_t(i)];
        const int s = e.slot >> 6;
        std::uint8_t r = std::uint8_t(sr8(s, 0) & 7);
        if (mode_ & 0x20) r |= 0x18;
        sw8(s, 0, std::uint8_t(r | 0x08));
        std::uint16_t fm = rd16(e.layer + 0x10);
        if (fm == 0) continue;
        fm = std::uint16_t(fm | fm_source(rd8(e.layer + 0x1b), e.slot));
        fm = std::uint16_t(fm | (fm_source(rd8(e.layer + 0x1c), e.slot) >> 6));
        sw16(s, 0x0E, fm);
    }
    sw8(0, 0, std::uint8_t(sr8(0, 0) | 0x10));
}

// 0x37A0: the stack offset (MDXSL position, bits 11-6) of the slot that keyed layer `src & 0x7F`, relative to
// `slot_off`; bit 7 of `src` selects the other sample generation. The 68000 searches the layer table without a
// bound; this search stops at its 33 entries and returns 0 when no entry matches.
std::uint16_t Driver::fm_source(std::uint8_t src, std::uint16_t slot_off) const {
    const std::uint8_t key = src & 0x7f;
    for (const LayerEntry& e : layers_) {
        if ((e.index & 0xff) != key) continue;
        std::uint16_t d = std::uint16_t((e.slot - slot_off) & 0x7c0);
        if (d >= 0x700) d = std::uint16_t(d + 0x800);
        if (src & 0x80) d = std::uint16_t(d + 0x800);
        return std::uint16_t(d & 0xfc0);
    }
    return 0;
}

// 0x37D6: one layer on one slot: key off, the layer's registers, send level and pan, total level (by the
// velocity curve when the layer asks for it), PLFO, PEG, pitch.
void Driver::key_layer(int ch, std::uint8_t note, std::uint8_t vel, std::uint16_t slot_off, std::uint32_t bank) {
    const int s = slot_off >> 6;
    Voice& v = voices_[std::size_t(s)];
    key_off_slot(s);
    v.state |= 0x0a;
    v.ctrl = cur_ctrl_;
    v.ch = std::uint8_t(ch);
    v.note = note;
    v.vel = vel;
    LayerEntry& e = layers_[std::size_t(layer_cursor_)];
    e.slot = slot_off;
    const std::uint32_t layer = e.layer;
    v.layer = layer;
    sw32(s, 0x00, rd32(layer + 2) + bank);
    sw16(s, 0x0E, rd16(layer + 0x10));
    sw32(s, 0x04, rd32(layer + 6));
    sw32(s, 0x08, rd32(layer + 0x0a));
    const std::uint8_t b = rd8(layer + 0x0e);
    std::uint16_t lfo = rd16(layer + 0x14);
    sw8(s, 0x0C, b);
    if (b & 0x80) lfo &= 0xff18;  // LFO depths from the mod wheel (CC1)
    sw16(s, 0x12, lfo);
    sw16(s, 0x14, rd16(layer + 0x16));
    Channel& c = channel();
    std::uint8_t send = rd8(layer + 0x18);
    if (mono_ & 0x80) send &= 0xe0;
    else if (c.pan & 0xc0) send = std::uint8_t((send & 0xe0) | (c.pan & 0x1f));
    sw8(s, 0x16, send);
    v.send = send;

    std::uint8_t tl;
    if ((rd8(layer + 2) & 0x20) || (rd8(layer + 0x17) & 7) || (rd8(layer + 0x18) & 0xe0)) {
        v.state |= 1;
        // The velocity curve: type 0, then up to three {from, offset, type} segments.
        std::uint32_t cur = bank + sxt(rd16(bank + 2)) + 10u * rd8(layer + 0x1d);
        std::uint8_t x0 = 0, off = 0, type = rd8(cur++);
        for (int k = 0; k < 3 && vel > rd8(cur); ++k, cur += 3) {
            x0 = rd8(cur);
            off = rd8(cur + 1);
            type = rd8(cur + 2);
        }
        const std::uint8_t x = std::uint8_t(vel - x0);
        const int sh = type >> 4;
        const auto scaled = [&] {
            if (!(type & 8)) return std::uint8_t(std::uint32_t(x) << sh);
            return std::uint8_t(std::uint16_t(std::uint32_t((x & 0x7f) * 12) << sh) >> 3);
        };
        std::uint8_t r = off;
        switch (type & 7) {
        case 1: r = std::uint8_t(scaled() + off); break;
        case 2: r = std::uint8_t(x + off); break;
        case 3: r = std::uint8_t((x >> sh) + off); break;
        case 5: r = std::uint8_t(off - (x >> sh)); break;
        case 6: r = std::uint8_t(off - x); break;
        case 7: r = std::uint8_t(off - scaled()); break;
        default: break;  // 0, 4: the offset
        }
        if (r & 0x80) r = (r & 0x40) ? 0 : 0x7f;
        const std::uint16_t level = std::uint16_t(
            (std::uint16_t(((r & 0x7f) + 1) * (256 - rd8(layer + 0x0f)) - 1) >> 8) + 1);
        v.level = std::uint8_t(level);
        std::uint8_t d = std::uint8_t(std::uint16_t(std::uint16_t(level * c.chvol) - 1) >> 6);
        const std::uint8_t bias = c.bias;
        const unsigned sum = unsigned(d) + bias;
        if (bias & 0x80) d = sum > 0xff ? std::uint8_t(sum) : 0;
        else d = sum > 0xff ? 0xff : std::uint8_t(sum);
        tl = std::uint8_t(~d);
    } else {
        tl = rd8(layer + 0x0f);
        v.state &= std::uint8_t(~1);
    }
    sw8(s, 0x0D, tl);

    v.flags &= std::uint8_t(~0x20);
    if (rd8(layer + 2) & 0x40) plfo_init(v, bank, layer);
    std::int16_t mod = 0;
    v.flags &= std::uint8_t(~0x40);
    if (rd8(layer + 2) & 0x80) peg_init(v, bank, layer, mod);
    set_pitch(s, mod);
    sw8(s, 0x12, std::uint8_t(sr8(s, 0x12) & 0x7f));
    ++layer_cursor_;
}

// 0x3A28: OCT/FNS of a slot from its note, the layer's base note (+0x19) and fine tune (+0x1A), and `mod`
// (1/256 semitone). Semitone indices past the octave table read the FNS bytes that follow it; FNS indices past
// its table are clamped (the 68000 reads on into the next table).
void Driver::set_pitch(int slot, std::int16_t mod) {
    const Voice& v = voices_[std::size_t(slot)];
    const std::uint32_t layer = v.layer;
    const std::uint16_t m = std::uint16_t(mod + std::int8_t(rd8(layer + 0x1a)));
    const int idx = ((m >> 8) + v.note + 0x60 - rd8(layer + 0x19)) & 0xff;
    const std::uint16_t oc = std::uint16_t(tables::octave_code(idx) << 7);
    const std::uint16_t k = std::uint16_t((((oc << 1) & 0xff00) | (m & 0xff)) & 0xffe) >> 1;
    sw16(slot, 0x10, std::uint16_t((oc & 0x7800) | tables::fns(k)));
}

// 0x3A98: PLFO from the bank's PLFO table (+6), entry layer[0x1F]: delay, step, depth, fade.
void Driver::plfo_init(Voice& v, std::uint32_t bank, std::uint32_t layer) {
    const std::uint32_t e = bank + rd16(bank + 6) + 4u * rd8(layer + 0x1f);
    v.plfo_value = 0;
    v.plfo_delay = std::uint16_t(tables::rate(rd8(e)) >> 2);
    v.plfo_base = std::int32_t(std::uint32_t(tables::rate(rd8(e + 1))) << 8);
    const std::uint16_t depth = std::uint16_t(tables::rate(rd8(e + 2)) >> 4);
    v.plfo_depth = depth;
    const std::uint16_t f = std::uint16_t(tables::rate(rd8(e + 3)) >> 6);
    v.plfo_count = f ? depth : std::uint16_t(depth >> 1);
    v.plfo_fade = f ? std::uint16_t(2 * f - 1) : 0;
    v.plfo_step = v.plfo_base;
    v.flags |= 0x20;
    d0_high_ = v.plfo_fade;
}

// 0x1486: one timer-A step of the PLFO (4 sub-steps): a triangle of `depth` sub-steps per half period whose
// step grows by the base for `fade` half periods. Returns the pitch offset (value bits 31-16).
std::int16_t Driver::plfo_run(Voice& v) {
    if (v.plfo_delay) {
        v.plfo_delay = v.plfo_delay < 4 ? 0 : std::uint16_t(v.plfo_delay - 4);
        return 0;
    }
    const std::int16_t c = std::int16_t(v.plfo_count - 4);
    std::uint32_t value = std::uint32_t(v.plfo_value), step = std::uint32_t(v.plfo_step);
    if (c >= 0) {
        v.plfo_count = std::uint16_t(c);
        value += 4 * step;
    } else {
        v.plfo_count = std::uint16_t(c + v.plfo_depth);
        std::uint32_t d1 = 0;
        if (v.plfo_fade) {
            --v.plfo_fade;
            d1 = std::uint32_t(v.plfo_base);
            v.plfo_base = std::int32_t(0u - std::uint32_t(v.plfo_base));
        }
        const int k = (c + 4) & 3;
        for (int i = 0; i < k; ++i) value += step;
        step = 0u - (step + d1);
        for (int i = k; i < 4; ++i) value += step;
        v.plfo_step = std::int32_t(step);
    }
    v.plfo_value = std::int32_t(value);
    return std::int16_t(value >> 16);
}

// 0x3B26: PEG from the bank's PEG table (+4), entry layer[0x1E] (10 bytes: delay, start level, then rate/level
// pairs for attack, decay 1, decay 2, release). The start level the 68000 stores is the high word of its D0 at
// that point (0, or the PLFO fade count or PEG start level of an earlier layer of the same note), not the
// entry's; the entry's start level is what the next layer then gets.
void Driver::peg_init(Voice& v, std::uint32_t bank, std::uint32_t layer, std::int16_t& mod) {
    v.peg_state = 1;
    const std::uint32_t e = bank + rd16(bank + 4) + 10u * rd8(layer + 0x1e);
    v.peg_entry = e;
    v.peg_delay = std::uint16_t(tables::rate(rd8(e)) >> 2);
    v.peg_level = std::int32_t(std::uint32_t(d0_high_) << 16);
    mod = std::int16_t(d0_high_);
    d0_high_ = std::uint16_t(level_s(rd8(e + 1)));
    v.flags |= 0x40;
}

// 0x152C: one timer-A step of the PEG. Returns the pitch offset (level bits 31-16).
std::int16_t Driver::peg_run(Voice& v) {
    constexpr std::uint32_t kBias = 0x80000000u;
    // Moves the level by the rate; true when it reached the target (the level is then the target).
    const auto move = [&] {
        std::uint32_t d0 = std::uint32_t(v.peg_level) + kBias;
        const std::uint32_t d2 = std::uint32_t(v.peg_target) + kBias;
        d0 += std::uint32_t(v.peg_rate);
        const bool reached = v.peg_rate < 0 ? !(d2 < d0) : !(d0 < d2);
        v.peg_level = std::int32_t(reached ? d2 - kBias : d0 - kBias);
        return reached;
    };
    for (;;) {
        std::uint32_t a = 0;
        switch (v.peg_state & 7) {
        case 0: return 0;
        case 1:
            if (v.peg_delay >= 4) {
                v.peg_delay = std::uint16_t(v.peg_delay - 4);
                return std::int16_t(std::uint32_t(v.peg_level) >> 16);
            }
            v.peg_delay = std::uint16_t(v.peg_delay - 4);
            a = v.peg_entry + 2;
            break;
        case 2:
        case 3:
        case 4:
            if (!move()) return std::int16_t(std::uint32_t(v.peg_level) >> 16);
            a = v.peg_entry + 2u * v.peg_state;
            break;
        case 6:
            if (move()) ++v.peg_state;
            return std::int16_t(std::uint32_t(v.peg_level) >> 16);
        default: return std::int16_t(std::uint32_t(v.peg_level) >> 16);  // 5, 7: hold
        }
        // The next pair: a zero rate byte skips to the next byte; two zero bytes go to the next state at once.
        ++v.peg_state;
        std::uint8_t r = rd8(a++);
        if (r == 0) {
            r = rd8(a++);
            if (r == 0) continue;
        }
        v.peg_rate = std::int32_t(rate_sm(r)) * 4096;  // (rate << 16) >> 4
        v.peg_target = std::int32_t(std::uint32_t(std::uint16_t(level_s(rd8(a)))) << 16);
        return std::int16_t(std::uint32_t(v.peg_level) >> 16);
    }
}

// 0x3D36: PEG release (note off): toward the release pair's level at its rate, signed toward it.
void Driver::peg_release(Voice& v) {
    v.peg_state = 6;
    const std::uint32_t a = v.peg_entry + 8;
    const std::uint8_t r = rd8(a);
    if (r == 0) {
        ++v.peg_state;
        return;
    }
    std::int32_t rate = std::int32_t(rate_sm(r)) * 4096;
    const std::uint32_t target = std::uint32_t(std::uint16_t(level_s(rd8(a + 1)))) << 16;
    v.peg_target = std::int32_t(target);
    const std::uint32_t t = target + 0x80000000u, l = std::uint32_t(v.peg_level) + 0x80000000u;
    if (t == l) {
        ++v.peg_state;
        return;
    }
    if ((t > l) != (rate >= 0)) rate = -rate;
    v.peg_rate = rate;
}

// 0x13FC (timer A): the pitch of one group of 8 slots (the groups rotate): channel bend + PLFO + PEG, written
// when it changed.
void Driver::pitch_modulation() {
    group_ = std::uint16_t((group_ + 0x100) & 0x300);
    for (int i = 0; i < 8; ++i) {
        const int s = group_ / 0x20 + i;
        Voice& v = voices_[std::size_t(s)];
        if ((v.pcm & 0x80) || (v.flags & 0x80)) continue;
        std::int16_t mod = channels_[std::size_t((v.ctrl >> 5) + v.ch)].bend;
        if (v.layer == 0) continue;
        if (v.flags & 0x20) mod = std::int16_t(mod + plfo_run(v));
        if (v.flags & 0x40) mod = std::int16_t(mod + peg_run(v));
        if (mod == v.last_pitch) continue;
        v.last_pitch = mod;
        set_pitch(s, mod);
    }
}

// Release the ring entry at `pos` (byte offset): it moves down to the release position, which then advances, so
// the freed slot is the last to be allocated again (0x3C7E / 0x310A).
void Driver::ring_release(int pos) {
    const int stop = release_ & 0x3e;
    int p = pos & 0x3e;
    while (p != stop) {
        const int q = (p - 2) & 0x3e;
        std::swap(ring_[std::size_t(p >> 1)], ring_[std::size_t(q >> 1)]);
        p = q;
    }
    release_ = std::uint16_t(release_ + 2);
}

// 0x3B9A: note off. Mono channels step back through their 3-note stack (the previous note is played again);
// otherwise every slot of the channel playing the note is released, unless the channel holds (CC64).
void Driver::note_off(int ch, std::uint8_t note, std::uint8_t vel) {
    (void)vel;
    Channel& c = channel();
    if (c.flags & 0x80) {
        const std::uint8_t s0 = c.stack[0];
        if (s0 == 0 || s0 != note) {
            // A newer note is still held: drop this one from the stack. (The 68000 also compares the third
            // entry against a byte through an unrelated address register; that never matches here.)
            if (s0 != 0 && c.stack[1] == note) {
                c.stack[1] = c.stack[2];
                c.stack[2] = 0;
            }
            return error(0x416, 0);
        }
        const std::uint8_t s1 = c.stack[1];
        if (s1 != 0) {
            const std::uint8_t v = c.velocity & 0x7f;
            c.stack[0] = c.stack[2];
            c.stack[1] = 0;
            c.stack[2] = 0;
            return note_on(ch, s1, v);
        }
        c.stack[0] = 0;
    }
    if (free_ == 32) return error(0x416, 2);
    const int used = 32 - free_;
    std::uint16_t pos = release_;
    for (int k = 0; k < used; ++k, pos = std::uint16_t(pos + 2)) {
        const std::uint16_t so = std::uint16_t(ring_[std::size_t((pos & 0x3e) >> 1)] & 0x7c0);
        Voice& v = voices_[std::size_t(so >> 6)];
        if ((v.pcm & 0x80) || (v.flags & 0x80)) continue;
        if (v.ch != ch || v.note != note || v.ctrl != cur_ctrl_) continue;
        v.state &= std::uint8_t(~8);
        if (channel().flags & 0x40) continue;
        v.state &= std::uint8_t(~2);
        ++free_;
        if (v.flags & 0x40) peg_release(v);
        key_off_slot(so >> 6);
        ring_release(pos);
    }
    param_note_off(ch);  // 0x3CC6
}

// 0x2DAC: control change.
void Driver::controller(int ch, std::uint8_t cc, std::uint8_t value) {
    Channel& c = channel();
    switch (cc & 0x7f) {
    case 1: {  // 0x3024: mod wheel: LFO depths of the channel's mod-wheel layers on (>= 64) or off
        const bool on = (value & 0x40) != 0;
        for (int s = 0; s < 32; ++s) {
            const Voice& v = voices_[std::size_t(s)];
            if (v.ch != ch || v.ctrl != cur_ctrl_) continue;
            if (!(rd8(v.layer + 0x0e) & 0x80)) continue;
            std::uint8_t d = rd8(v.layer + 0x15);
            if (!on) d &= 0x18;
            sw8(s, 0x13, d);
        }
        return;
    }
    case 7:
    case 11: return channel_volume(ch, cc, value);
    case 10: {  // 0x31D8: pan
        std::uint8_t pan = pan_of(value);
        c.pan |= 0x80;
        if (c.pan & 0x40) {
            if (!(mono_ & 0x80)) return;
            pan = 0;
        } else if (mono_ & 0x80) {
            pan = 0;
        } else {
            c.pan = std::uint8_t(pan | 0x80);
            pan &= 0x1f;
        }
        // The 68000 compares the slots' control number with the channel offset (control << 9 | channel << 5):
        // only channel 0 slots ever match.
        for (int s = 0; s < 32; ++s) {
            const Voice& v = voices_[std::size_t(s)];
            if (v.ch != ch || v.ctrl != cur_chan_ || (v.pcm & 0x80) || (v.flags & 0x80)) continue;
            sw8(s, 0x16, std::uint8_t((sr8(s, 0x16) & 0xe0) | pan));
        }
        return;
    }
    case 16: {  // 0x1AD0: mixer from the channel's tone bank
        if (c.bank == 0) {
            error(0x423, 3);
            return clear_mixer();
        }
        mixer_bank_ = c.bank;
        mixer_no_ = value & 0x7f;
        return mixer_select(mixer_bank_, mixer_no_);
    }
    case 17: {  // 0x2FC2: effect pan of slot `ch`
        std::uint8_t pan = pan_of(value);
        if (mono_ & 0x80) pan &= 0xe0;
        std::uint8_t& m = mixer_[std::size_t(ch)];
        m = std::uint8_t((m & 0xe0) | pan);
        sw8(ch, 0x17, m);
        return;
    }
    case 18:  // 0x1938: engine speed, through the table at 0x196E (v * 0x45; entry 68 repeats entry 69)
        if (engine_bank_) wr16(0x7C2, std::uint16_t(((value & 0x7f) == 68 ? 69 : (value & 0x7f)) * 0x45));
        return;
    case 19:  // 0x1954: engine load
        if (engine_bank_) wr32(0x7C4, std::uint32_t((value & 0x78) >> 3));
        return;
    case 32: {  // 0x1C1A: tone bank select: volume reset, program 0
        std::uint32_t bank = 0;
        if (!find_bank(value, bank)) return;
        c.bank = bank;
        c.chvol = c.cc7 = c.cc11 = 0x80;
        return program_change(ch, 0);
    }
    case 64: {  // 0x3268: hold
        if (value & 0x40) {
            c.flags |= 0x40;
            return;
        }
        c.flags &= std::uint8_t(~0x40);
        const int used = 32 - free_;
        std::uint16_t pos = release_;
        for (int k = 0; k < used; ++k, pos = std::uint16_t(pos + 2)) {
            const std::uint16_t so = std::uint16_t(ring_[std::size_t((pos & 0x3e) >> 1)] & 0x7c0);
            const Voice& v = voices_[std::size_t(so >> 6)];
            if (v.ch != ch || v.ctrl != cur_ctrl_) continue;
            if (!(v.state & 2) || (v.state & 8)) continue;
            note_off(ch, v.note, v.vel);
        }
        return;
    }
    case 71:  // 0x2FFA: effect send level of slot `ch`
        if (ch < 0x12) {
            std::uint8_t& m = mixer_[std::size_t(ch)];
            m = std::uint8_t(((value & 0x70) << 1) | (m & 0x1f));
            sw8(ch, 0x17, m);
        }
        return;
    case 80: return dsp_preset(std::uint8_t(ch), value);  // 0x34A4: group = channel
    case 81:                                               // 0x34AE-0x34DE: 3D target x, y, z
        xyz_[0] = value;
        return dsp_3d_target(xyz_[0], xyz_[1], xyz_[2]);
    case 82:
        xyz_[1] = value;
        return dsp_3d_target(xyz_[0], xyz_[1], xyz_[2]);
    case 83:
        xyz_[2] = value;
        return dsp_3d_target(xyz_[0], xyz_[1], xyz_[2]);
    case 91: return dsp_program(value);  // 0x3320
    case 120: case 123:                  // all sound off / all notes off: nothing on the 68000
        return;
    default: return error(0x422, 6);
    }
}

// 0x3148 / 0x3166: CC7 / CC11, channel volume = CC7 x CC11; the channel's velocity-level slots get the new TL.
void Driver::channel_volume(int ch, std::uint8_t which, std::uint8_t value) {
    Channel& c = channel();
    const std::uint8_t nv = std::uint8_t((value & 0x7f) + 1);
    std::uint8_t other;
    if (which == 7) c.cc7 = nv, other = c.cc11;
    else c.cc11 = nv, other = c.cc7;
    const std::uint16_t vol = std::uint16_t((std::uint16_t(nv * other - 1) >> 7) + 1);
    c.chvol = std::uint8_t(vol);
    for (int s = 0; s < 32; ++s) {
        const Voice& v = voices_[std::size_t(s)];
        if (v.ctrl != cur_ctrl_ || v.ch != ch || (v.pcm & 0x80) || (v.flags & 0x80) || !(v.state & 1)) continue;
        sw8(s, 0x0D, std::uint8_t(~std::uint8_t(std::uint16_t(std::uint16_t(v.level * vol) - 1) >> 6)));
    }
}

// 0x1C46: program change (bend reset; the CC10 pan flag cleared unless the control pan holds it).
void Driver::program_change(int ch, std::uint8_t program) {
    (void)ch;
    Channel& c = channel();
    const std::uint8_t p = program & 0x7f;
    if (c.bank == 0) return error(0x423, 4);
    if (std::uint16_t(8 + 2 * p) >= rd16(c.bank)) return error(0x423, 5);
    c.program = p;
    c.bend = 0;
    if (!(c.pan & 0x40)) c.pan &= 0x7f;
}

// 0x3406: pitch bend, scaled by the voice's bend range (voice byte 0 bits 3-0) in shifts and adds.
void Driver::pitch_bend(int ch, std::uint8_t lsb, std::uint8_t msb) {
    (void)ch;
    Channel& c = channel();
    const std::int16_t b = std::int16_t(((lsb & 0x7f) | ((msb & 0x7f) << 7)) - 0x2000);
    const std::uint32_t voice = c.bank + sxt(rd16(c.bank + 8 + 2u * c.program));
    const auto sh = [](std::int16_t x, int n) { return std::int16_t(x >> n); };
    std::int16_t r = 0;
    switch (rd8(voice) & 0x0f) {
    case 0x0: r = 0; break;
    case 0x1: r = sh(b, 5); break;
    case 0x2: r = sh(b, 4); break;
    case 0x3: { const auto t = sh(b, 4); r = std::int16_t(t + sh(t, 1)); break; }
    case 0x4: r = sh(b, 3); break;
    case 0x5: { const auto t = sh(b, 3); r = std::int16_t(t + sh(t, 2)); break; }
    case 0x6: { const auto t = sh(b, 3); r = std::int16_t(t + sh(t, 1)); break; }
    case 0x7: { const auto t = sh(b, 3); r = std::int16_t(t + sh(t, 1) + sh(sh(t, 1), 1)); break; }
    case 0x8: r = sh(b, 2); break;
    case 0x9: { const auto t = sh(b, 2); r = std::int16_t(t + sh(t, 3)); break; }
    case 0xA: { const auto t = sh(b, 2); r = std::int16_t(t + sh(t, 2)); break; }
    case 0xB: { const auto t = sh(b, 2); r = std::int16_t(t + sh(t, 2) + sh(sh(t, 2), 1)); break; }
    case 0xC: { const auto t = sh(b, 2); r = std::int16_t(t + sh(t, 1)); break; }
    case 0xD: { const auto t = sh(b, 1); r = std::int16_t(t + sh(t, 1)); break; }
    case 0xE: r = std::int16_t(b + sh(std::int16_t((msb & 0x7f) << 7), 1)); break;  // as the 68000 does
    default: r = std::int16_t(b + sh(b, 2) + sh(sh(b, 2), 1)); break;
    }
    c.bend = r;
}

}  // namespace spe::snd
