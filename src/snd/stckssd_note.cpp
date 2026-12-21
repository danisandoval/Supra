// STCKSD's channel events (68000 0x0AEA-0x194F): note on/off, control change, program change, pitch bend, voice
// allocation and the key-on path. Each event applies to the channel records (A6+0xC40) whose MIDI channel (+1) is
// the event's channel; a note on keys a voice record (A6+0x400) for each of them.
//
// Channel record (0x20 bytes at A6+0xC40 + 0x20 * i, 20 records; bytes 0-15 from the bank's scene, 16-31 the
// driver's): +0 flags (non-zero: in use; bit 0 the priority pool (voices counted in 0xEE1); bit 1 a drum kit
// (program entry 0xFF); bit 4 the long split records (program entry 0x80: MDL, the sound stack, a ramp); bit 6 the
// sustain pedal down), +1 MIDI channel, +2 program, +3 volume (controller 7 * 2 + 1), +4 transpose (controller 0x11),
// +5 fine tune (controller 0x12), +6 the slot's DISDL/DIPAN byte (controllers 0x19 and 10), +7 bend range in 1/16
// semitones (controller 0x13), +8 the slot's LFO word (LFORE, LFOF, PLFOWS, PLFOS, ALFOWS, ALFOS: controllers 0x14,
// 0x18, 1, 0x15, 2), +0xA the level (+3 scaled by the master level 0xEE9), +0xB the velocity curve, +0xC the slot's
// ISEL/IMXL byte (controllers 0x2B and 0x2A), +0x1E the low word of the last split record played.
//
// Voice record (0x20 bytes at A6+0x400 + 0x20 * i, 32 records): +0 slot offset (slot * 0x20), +2 flags (0: free;
// bit 0 the countdown +0xE runs (timer C releases the voice at zero); bit 1 held by the sustain pedal; bit 2 a
// streamed sample (the SH-2 handshake at 0xC24, a buffer bit in 0xED8); bit 3 in the priority pool; bit 4 a drum
// voice not yet given its loop; bit 5 keyed off; bit 6 keyed on; bit 7 a sound stack ramp (A6+0x180)), +3 channel
// record index, +4 MIDI channel, +5 the key byte (octave nibble, semitone nibble), +6 the stream buffer bit, +7 the
// exclusive group, +8 the velocity level, +9 the age (bit 7: the priority pool), +0xA fine pitch, +0xB the priority,
// +0xC the release time (timer C ticks), +0xE the countdown, +0x10 the key (event byte 3, note), +0x14 the channel's
// fine tune at key on.
#include "snd/stckssd.h"

namespace spe::snd {

namespace {
constexpr std::uint32_t kVoices = 0x3400;    // A6+0x400: 32 voice records of 0x20 bytes
constexpr std::uint32_t kChannels = 0x3c40;  // A6+0xC40: 20 channel records of 0x20 bytes
constexpr std::uint32_t kGuard = 0xc3e;      // A6+: bit 4 = notes at work (timer C keeps off the voices)
}  // namespace

// 0x0AEA (9x): a note on. The event's note goes to 0xEDF, its velocity to 0xEF8, its byte 3 to 0xEDE (the key word
// 0xEDE = byte 3, note); then 0x0B2C runs for each channel record of the event's channel.
void Stckssd::note_on(std::uint32_t a3, std::uint32_t ch)
{
    set_w16(0xede, rd8(a3));
    set_w8(0xef8, rd8(a3 + 1));
    set_w8(0xede, rd8(a3 + 2));
    for (std::uint32_t a0 = kChannels; a0 < kChannels + 20 * 0x20; a0 += 0x20) {
        if (rd8(a0) == 0 || rd8(a0 + 1) != std::uint8_t(ch)) continue;
        set_w8(kGuard, w8(kGuard) | 0x10);
        if (!key_on_channel(a0, a3, ch)) return;  // the driver was reset (a zero divide, 0x0F4A)
        set_w8(kGuard, w8(kGuard) & 0xef);
    }
}

// 0x0B2C: a note on for the channel record A0. Velocity 0 is a note off (0x1234). The velocity curve (the table at
// 0x4028, curve +0xB) gives the level 0xECD; the program's entry in the table at 0x4038 is a drum kit (0xFF: one
// 12-byte record per key, with a 14-bit key range when its +1 is set) or a melodic program (split records of 10, or
// 18 bytes after an 0x80 marker, each for the keys up to its +0). Then the sample header (0x0CE6) and a voice: the
// exclusive group's voice, a free one (0x1156), or for the priority pool (+0 bit 0) one taken from the pool.
// False when the driver was reset.
bool Stckssd::key_on_channel(std::uint32_t a0, std::uint32_t a3, std::uint32_t ch)
{
    if (w8(0xef8) == 0) {
        // 0x1234 with D3 = the note (0x0AEC) and A3 at byte 3.
        note_off_key(a0, std::uint16_t(rd8(a3) | rd8(a3 + 2) << 8), ch);
        return true;
    }
    std::uint32_t d3 = w8(0xedf);  // the note
    const std::uint32_t d4 = w8(0xede);  // byte 3
    const std::uint32_t velocity = w8(0xef8);
    std::uint32_t a1 = rd32(0x4028);
    a1 += rd16(a1 + 2 + (std::uint32_t(rd8(a0 + 0x0b)) << 1));
    set_w8(0xecd, rd8(a1 + velocity));
    std::uint32_t a2 = rd32(0x4038);
    const std::uint16_t entry = rd16(a2 + 2 + (std::uint32_t(rd8(a0 + 2)) << 1));
    if (entry & 0x8000) return true;
    a2 += entry;
    if (rd8(a2) != 0xff) {
        // 0x0C98: a melodic program: the transposed key (+4) must stay below 0x80; the first split record whose top
        // key (+0) is at or above it (128 at most). Its +3 shifts the key for the key byte table at 0x2D2A (0xECE);
        // its +4 is the sample number.
        std::uint8_t key = std::uint8_t(d3 + rd8(a0 + 4));
        if (key & 0x80) return true;
        std::uint32_t stride = 0x0a;
        if (rd8(a2) & 0x80) {
            a2 += 2;
            stride = 0x12;
        }
        bool found = false;
        for (int i = 0; i < 0x80; ++i) {
            if (key <= rd8(a2)) {
                found = true;
                break;
            }
            a2 += stride;
        }
        if (!found) return true;  // 0x113A
        set_w32(0xef4, a2);
        wr16(a0 + 0x1e, std::uint16_t(a2));
        key = std::uint8_t(key + rd8(a2 + 3));
        set_w8(0xece, rd8(0x2d2a + key));
        if (!find_sample(rd16(a2 + 4))) return true;
        std::uint32_t a4;
        if (!allocate_voice(a4)) return true;
        return key_on_voice(a0, a2, a4, ch);
    }
    // A drum kit: 12-byte records from +4.
    if (rd8(a2 + 1) != 0) {
        // 0x0B80: the key is byte 3 * 0x80 + note, up to the word at +2 (signed).
        d3 = std::uint16_t(d3 + std::uint16_t(d4 << 7));
        if (std::int16_t(d3) > std::int16_t(rd16(a2 + 2))) return true;
        a2 += 4;
        d3 = (d3 & 0xffff) * 12;
    } else {
        // 0x0B94: the notes from +2 (a signed compare) to below +3 (unsigned).
        const std::uint8_t low = rd8(a2 + 2), high = rd8(a2 + 3);
        a2 += 4;
        if (std::int8_t(d3) < std::int8_t(low)) return true;
        if (std::uint8_t(d3) >= high) return true;
        d3 = std::uint32_t(std::uint8_t(d3 - low)) * 12;
    }
    // 0x0BAC: the record: +0 the sample number, +2 the key byte, +3 fine pitch, +4 pan, +5 ISEL/IMXL, +6 the slot's
    // rates, +0xA the priority, +0xB the exclusive group.
    a2 += d3;
    set_w32(0xef4, a2);
    wr16(a0 + 0x1e, std::uint16_t(a2));
    const std::uint16_t number = rd16(a2);
    if (number & 0x8000) return true;
    if (!find_sample(number)) return true;
    const std::uint8_t group = rd8(a2 + 0x0b);
    if (group != 0) {
        // 0x0BCC: the channel's voice of the same exclusive group is cut and reused.
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 4) != std::uint8_t(ch) || rd8(a4 + 7) != group) continue;
            release(a4);
            return key_on_voice(a0, a2, a4, ch);
        }
    }
    if (!(rd8(a0) & 0x01)) {
        std::uint32_t a4;  // 0x0D76
        if (!allocate_voice(a4)) return true;
        return key_on_voice(a0, a2, a4, ch);
    }
    // 0x0BF8: the priority pool. D3.b: 0xED6 (non-zero: a sample in RAM), or 0x80 when the streamed voices are
    // below their limit 0x407D; the pool's limit is 0x407C voices (0x407E streamed ones).
    std::uint8_t d3b = w8(0xed6);
    bool scan = false;
    if (d3b == 0) {
        std::uint8_t d0 = w8(0xee3);
        if (std::int8_t(d0) >= std::int8_t(rd8(0x407e))) {
            scan = true;
        } else {
            d0 = std::uint8_t(d0 + w8(0xee2));
            if (std::int8_t(d0) >= std::int8_t(rd8(0x407d))) {
                std::uint32_t a4;
                if (!steal_voice(a4)) return true;
                return key_on_voice(a0, a2, a4, ch);
            }
            d3b = 0x80;
        }
    }
    if (!scan && std::int8_t(rd8(0x407c)) > std::int8_t(w8(0xee1))) {
        std::uint32_t a4;  // 0x0D76
        if (!allocate_voice(a4)) return true;
        return key_on_voice(a0, a2, a4, ch);
    }
    // 0x0C2C: the pool is full: among its voices (+9 bit 7; with D3.b = 0 only the streamed ones), the one of
    // highest priority (+0xB, signed), the youngest (+9, signed) of equal ones, is taken once the limit's count of
    // voices has been seen, if its priority is at least the record's +0xA (unsigned). If no voice was chosen, A1
    // still holds the sample header pointer 0x0CE6 left (0xED0): that is released and keyed (ported literally).
    std::uint8_t d0 = 0;
    std::uint8_t d1 = std::uint8_t(rd8(0x407c) | 0x80);
    std::uint8_t d2 = d3b != 0 ? rd8(0x407c) : rd8(0x407e);
    std::uint32_t chosen = w32(0xed0);
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (!(rd8(a4 + 9) & 0x80)) continue;
        if (d3b == 0 && !(rd8(a4 + 2) & 0x04)) continue;
        const std::uint8_t priority = rd8(a4 + 0x0b);
        if (std::int8_t(d0) < std::int8_t(priority)) {
            d0 = priority;
            d1 = rd8(a4 + 9);
            chosen = a4;
        } else if (d0 == priority && !(std::int8_t(d1) < std::int8_t(rd8(a4 + 9)))) {
            d1 = rd8(a4 + 9);
            chosen = a4;
        }
        d2 = std::uint8_t(d2 - 1);
        if (d2 != 0) continue;
        if (d0 < rd8(a2 + 0x0a)) return true;
        release(chosen);  // 0x0BDE
        return key_on_voice(a0, a2, chosen, ch);
    }
    return true;
}

// 0x0CE6: the sample header (12 bytes) of a sample number: numbers with bit 15 index the fixed headers at 0x5080
// (low 10 bits); others the bank at 0x4000 (numbers up to its +2) or the first of the banks at 0x4004-0x4010 whose
// range (+0 to +2) holds the number (its address in 0xEC8, the sample addresses' base). The header's address goes to
// 0xED0, its first byte to 0xED6 (0: a streamed sample). False (tst.l (SP)+: the caller's note on is dropped) when no
// bank holds the number, or for a streamed sample when the driver has no stream buffers (0x407D = 0).
bool Stckssd::find_sample(std::uint16_t number)
{
    set_w32(0xec8, 0);
    std::uint16_t d1 = number;
    std::uint32_t a1;
    if (d1 & 0x8000) {
        a1 = 0x5080;
        d1 &= 0x3ff;
    } else {
        a1 = rd32(0x4000);
        if ((a1 & 0x80000000u) || std::int16_t(d1) > std::int16_t(rd16(a1 + 2))) {
            bool found = false;
            for (std::uint32_t p = 0x4004; p <= 0x4010; p += 4) {
                const std::uint32_t bank = rd32(p);
                if (bank & 0x80000000u) continue;
                if (d1 < rd16(bank)) continue;
                if (std::int16_t(d1) > std::int16_t(rd16(bank + 2))) continue;
                a1 = bank;
                set_w32(0xec8, a1);  // 0x0D52
                found = true;
                break;
            }
            if (!found) return false;  // 0x0D44
        }
        d1 = std::uint16_t(d1 - rd16(a1));  // 0x0D56
        a1 += 4;
    }
    a1 += std::uint32_t(d1) * 12;  // 0x0D5A
    set_w32(0xed0, a1);
    set_w8(0xed6, rd8(a1));
    if (w8(0xed6) != 0) return true;
    return rd8(0x407d) != 0;  // 0x1138 when 0
}

// 0x0D7A: key the voice A4 for the channel record A0 and the split or drum record A2: the slot keyed off; pan,
// ISEL/IMXL, the voice's counts and age (0xEE0/0xEE2, or 0xEE1/0xEE3 for the priority pool), its key, channel and
// level; TL from the level and the channel's level (+0xA); the pitch (0x135A, with the channel's bend at A6+0x160);
// LFO, rates, the release time (table 0x106A); with +0 bit 4 MDL and the sound stack words and ramp; then the
// sample (0x0F4A). False when the driver was reset.
bool Stckssd::key_on_voice(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t ch)
{
    const std::uint32_t slot = rd16(a4);
    set_chip8(slot + 0x00, 0x10);
    std::uint8_t d2;  // the key byte
    bool pooled = false;
    if (rd8(a0) & 0x02) {
        // A drum record: priority, group, fine pitch; pan from +4 (the channel's if +5 bit 7); ISEL/IMXL from +5
        // (the channel's if 0).
        wr8(a4 + 0x0b, rd8(a2 + 0x0a));
        wr8(a4 + 0x07, rd8(a2 + 0x0b));
        wr8(a4 + 0x0a, rd8(a2 + 0x03));
        std::uint8_t d0 = rd8(a2 + 4);
        if (rd8(a2 + 5) & 0x80) d0 = rd8(a0 + 6);
        voice_pan(slot, d0);
        d0 = rd8(a2 + 5);
        if ((d0 & 0x7f) == 0) d0 = rd8(a0 + 0x0c);
        set_chip8(slot + 0x15, d0 & 0x7f);
        d2 = rd8(a2 + 2);
        wr8(a4 + 2, rd8(a4 + 2) | 0x10);
        if (rd8(a0) & 0x01) {
            wr8(a4 + 9, w8(0xee1));
            wr8(a4 + 9, rd8(a4 + 9) | 0x80);
            set_w8(0xee1, std::uint8_t(w8(0xee1) + 1));
            wr8(a4 + 2, rd8(a4 + 2) | 0x08);
            if (w8(0xed6) == 0) set_w8(0xee3, std::uint8_t(w8(0xee3) + 1));
            pooled = true;
        }
    } else {
        // 0x0E00: a split record: the key byte from 0xECE, fine pitch +2; the channel's pan and ISEL/IMXL.
        d2 = w8(0xece);
        wr8(a4 + 0x0b, 0);
        wr8(a4 + 0x0a, rd8(a2 + 2));
        voice_pan(slot, rd8(a0 + 6));
        set_chip8(slot + 0x15, rd8(a0 + 0x0c));
    }
    if (!pooled) {
        // 0x0E1C
        wr8(a4 + 9, w8(0xee0));
        set_w8(0xee0, std::uint8_t(w8(0xee0) + 1));
        if (w8(0xed6) == 0) set_w8(0xee2, std::uint8_t(w8(0xee2) + 1));
    }
    // 0x0E30
    wr16(a4 + 0x10, w16(0xede));
    wr8(a4 + 5, d2);
    wr8(a4 + 4, rd8(a0 + 1));
    wr8(a4 + 0x14, rd8(a0 + 5));
    const std::uint8_t level = w8(0xecd);
    wr8(a4 + 8, level);
    // TL: 0xFF when (channel level * velocity level) >> 8 is 0, else its complement halved; in mono (0xEFB) plus
    // the pan's attenuation 0xEDD and 3, saturated at 0xFF.
    const std::uint16_t product = std::uint16_t((std::uint32_t(rd8(a0 + 0x0a)) * level) >> 8);
    std::uint8_t tl = product == 0 ? 0xff : std::uint8_t(std::uint8_t(~product) >> 1);
    if (w8(0xefb) != 0) {
        std::uint32_t sum = std::uint32_t(tl) + w8(0xedd);
        if (sum > 0xff) {
            tl = 0xff;
        } else {
            sum += 3;
            tl = sum > 0xff ? 0xff : std::uint8_t(sum);
        }
    }
    set_chip8(slot + 0x0d, tl);
    const PitchResult pitch = set_pitch(a4, w16(0x160 + 2 * ch), d2);
    // 0x0E88: the playing rate for a one-shot's duration: the table at 0x100 (same index as the pitch table)
    // shifted down for octaves 0 and below (key octave nibble + the pitch's carry), 0x7FFF for octaves 1-7.
    const std::uint16_t octave_carry = std::uint16_t((std::uint32_t(std::int32_t(std::int16_t(pitch.carry))) << 5) >> 16);
    const std::uint16_t octave = std::uint16_t(((d2 & 0xf0) >> 4) + octave_carry);
    std::uint16_t rate;
    if (octave != 0 && octave < 8) {
        rate = 0x7fff;
    } else {
        const std::uint32_t shift = std::uint8_t(0x10 - std::uint8_t(octave)) & 0x0f;
        rate = std::uint16_t(rd16(0x100 + std::uint32_t(std::int32_t(std::int16_t(pitch.index)))) >> shift);
    }
    // 0x0EBC
    set_chip16(slot + 0x12, rd16(a0 + 8));
    const std::uint32_t a1 = w32(0xef4);
    set_chip32(slot + 0x08, rd32(a1 + 6));
    wr16(a4 + 0x0c, rd16(0x106a + ((rd8(a1 + 9) & 0x1f) << 1)));
    if (rd8(a0) & 0x10) {
        // A long split record: STWINH, MDL/MDXSL high byte +0xA, the slot's two sound stack words (0x600 + slot * 2
        // and 0x640 + slot * 2) from +0xC and +0xE; a ramp (timer C) when +0xB (its count) is non-zero, step +0x10,
        // next step +0x11 (a next step 0x80 makes the reload 0: the ramp ends after one count).
        set_chip8(slot + 0x0c, 0x02);
        set_chip8(slot + 0x0e, rd8(a1 + 0x0a));
        const std::uint32_t stack = 0x600 + (std::uint16_t(slot) >> 4);
        set_chip16(stack, rd16(a1 + 0x0c));
        set_chip16(stack + 0x40, rd16(a1 + 0x0e));
        std::uint8_t count = rd8(a1 + 0x0b);
        if (count != 0) {
            wr8(a4 + 2, rd8(a4 + 2) | 0x80);
            const std::uint8_t step = rd8(a1 + 0x10), next = rd8(a1 + 0x11);
            const std::uint32_t ramp = 0x3180 + (std::uint16_t(slot) >> 3);
            wr8(ramp + 0, count);
            wr8(ramp + 1, step);
            wr8(ramp + 3, next);
            if (next == 0x80) count = 0;
            wr8(ramp + 2, count);
        }
    } else {
        set_chip16(slot + 0x0e, 0);  // 0x0F42
    }
    return start_sample(a0, w32(0xed0), a4, slot, rate);  // 0x0F46
}

// 0x0F4A: the sample header A2 (+0 start, bit 31: in sound RAM; +4 length, bit 31: looped; +8 loop start, bit 31:
// 16-bit) into the voice A4's slot (D4), then the key on (0x1116). A sample in RAM (0x10AA) plays from 0xEC8 + its
// start; a one-shot sets the countdown +0xE to its length over the rate D2 (the voice is released when it ends). A
// streamed sample takes a free 8 KB buffer (below 0x6E000, its bit in 0xED8), fills the transfer record at 0xC00 and
// posts the slot's request at 0xC24 for the SH-2. False when a zero divisor reset the driver (vector 5 -> 0x882).
bool Stckssd::start_sample(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t slot, std::uint16_t rate)
{
    // D2.w >> 5 less an eighth of that: the divisor of the length for the countdown (0x101A, 0x1102).
    const std::uint16_t r = std::uint16_t(rate >> 5);
    const std::uint16_t divisor = std::uint16_t(r - (r >> 3));
    std::uint32_t d7 = rd32(a2);
    if (d7 & 0x80000000u) {
        // 0x10AA: a sample in sound RAM.
        d7 &= 0xfffff;
        const std::uint32_t start = d7;
        d7 += w32(0xec8);
        std::uint32_t d5 = rd32(a2 + 4) - 1;
        if (std::int32_t(d5) < 0) {
            // Looped (or length 0): loop control 1, 8-bit unless +8 bit 31; LEA = length - 1, LSA = loop start.
            d7 |= 0x10200000;
            if (!(rd8(a2 + 8) & 0x80)) d7 |= 0x00100000;
            set_chip32(slot + 0x00, d7);
            set_chip16(slot + 0x06, std::uint16_t(d5));
            const std::uint32_t d1 = (rd32(a2 + 8) & 0x7fffffffu) - start;
            set_chip16(slot + 0x04, std::uint16_t(d1));
            wr8(a4 + 2, rd8(a4 + 2) & 0xef);
        } else {
            // 0x10EE: a one-shot: no loop, always 8-bit (PCM8B set whatever +8 says: ported literally); LSA 0, LEA
            // the length - 1; the countdown (length - 1) / divisor (0 stays 0: no fixup here, unlike 0x1024).
            d7 |= 0x10100000;
            set_chip32(slot + 0x00, d7);
            d5 &= 0xffff;
            set_chip32(slot + 0x04, d5);
            if (divisor == 0) {
                reset();  // divu by zero: vector 5 = 0x882, the reset entry with SP reloaded
                return false;
            }
            wr16(a4 + 0x0e, std::uint16_t(d5 / divisor));
            wr8(a4 + 2, rd8(a4 + 2) | 0x01);
        }
    } else {
        // A streamed sample: the first clear bit of the buffer mask 0xED8 from bit 31 (buffer 0x6C000 for bit 31,
        // 0x2000 lower for each next bit); none free: the note is dropped (0x113A).
        std::uint32_t d0 = 0x6e000, d1 = w32(0xed8), d3 = 0x80000000u;
        std::uint16_t d6 = 0x1f;
        for (;;) {
            const bool carry = (d1 & 0x80000000u) != 0;
            d1 <<= 1;
            if (!carry) break;
            d0 -= 0x2000;
            d3 >>= 1;
            if (d6-- == 0) return true;
        }
        // 0x0F78
        set_w32(0xed8, w32(0xed8) | d3);
        wr8(a4 + 6, std::uint8_t(d6));
        set_chip32(slot + 0x04, 0x1fff);  // LSA 0, LEA 0x1FFF: the buffer
        const std::uint32_t a3 = 0x3c00;  // the transfer record: +4 source, +8 and +0x10 the buffer, +0xC length
        wr32(a3 + 0x04, d7);
        wr32(a3 + 0x08, d0);
        wr32(a3 + 0x10, d0);
        wr8(a3 + 0x00, 0);
        d0 |= 0x10200000;
        if (!(rd8(a2 + 8) & 0x80)) d0 |= 0x00100000;
        set_chip32(slot + 0x00, d0);
        d1 = rd32(a2 + 4);
        const bool looped = (d1 & 0x80000000u) != 0;
        d1 &= 0x7fffffffu;
        if (looped) {
            // The loop start +8 into +0x14 and the loop's length; a loop longer than the buffer's remainder goes in
            // +0x18 as a long, else the loop start within the buffer (+0x14, 0x80 in its first byte when the length
            // passes 0x1000 and the remainder does not) and the remainder - 1 (+0x1A, +0x18 = 0x80).
            d0 = rd32(a2 + 8) & 0x7fffffffu;
            wr32(a3 + 0x14, d0);
            d0 -= d7;
            d7 = d1 - d0;
            const std::uint32_t d2 = d1 & 0x1fff;
            if (std::int32_t(d7) > std::int32_t(d2)) {
                wr32(a3 + 0x18, d7);  // 0x1004
            } else {
                d0 &= 0x1fff;
                wr32(a3 + 0x14, d0);
                const std::uint16_t d2w = std::uint16_t(d2 - 1);
                if (std::int16_t(d1) > 0x1000 && std::int16_t(d2w) <= 0x1000) wr8(a3 + 0x14, 0x80);
                wr16(a3 + 0x1a, d2w);  // 0x0FF8
                wr8(a3 + 0x18, 0x80);
            }
            wr8(a3 + 0x00, rd8(a3 + 0x00) | 0x01);  // 0x1008
            wr8(a4 + 2, rd8(a4 + 2) & 0xef);
        } else {
            // 0x1016: a one-shot: the countdown (length - 1) / divisor, 0 made 1.
            const std::uint32_t dividend = d1 - 1;
            if (divisor == 0) {
                reset();  // divu by zero: vector 5 = 0x882, the reset entry with SP reloaded
                return false;
            }
            const std::uint32_t quotient = dividend / divisor;
            std::uint16_t count;
            if (quotient > 0xffff) {
                // divu overflow: D0 is left as it was and the Z flag bne tests is not set by divu; the sub.l before
                // it left Z clear (the divisor is not 0), so the low word of length - 1 is stored.
                count = std::uint16_t(dividend);
            } else {
                count = quotient == 0 ? 1 : std::uint16_t(quotient);
            }
            wr16(a4 + 0x0e, count);  // 0x1028
            wr8(a4 + 2, rd8(a4 + 2) | 0x01);
        }
        // 0x1032
        wr32(a3 + 0x0c, d1);
        wr8(a3 + 0x01, 0x10);
        wr8(a4 + 2, rd8(a4 + 2) | 0x04);
        wr8(a3 + 0x00, rd8(a3 + 0x00) | 0x80);
        set_w32(0xc24, (a4 & 0xffff0000u) | std::uint16_t(((a4 & 0x3e0) >> 1) + 0x2600));
        // 0x09EC waits for the SH-2 to clear 0xC24, then 0x105C for its answer in 0xC28, which it clears (native:
        // no SH-2 side; done at once, as in release()).
        set_w32(0xc24, 0);
        set_w16(0xc28, 0);
    }
    // 0x1116: LFO reset off, the channel record's index into +3, the voice playing, the slot keyed on.
    set_chip8(slot + 0x12, chip8(slot + 0x12) & 0x7f);
    wr8(a4 + 3, std::uint8_t(std::uint16_t(a0 - kChannels) >> 5));
    wr8(a4 + 2, rd8(a4 + 2) | 0x40);
    set_chip8(slot + 0x00, chip8(slot + 0x00) | 0x18);
    return true;
}

// 0x113C: the slot's DISDL/DIPAN byte; in mono (0xEFB) the pan's low nibble goes to 0xEDD (added to TL) and only
// DISDL is kept.
void Stckssd::voice_pan(std::uint32_t slot, std::uint8_t d0)
{
    if (w8(0xefb) != 0) {
        set_w8(0xedd, d0 & 0x0f);
        d0 &= 0xe0;
    }
    set_chip8(slot + 0x16, d0);
}

// 0x1156: a free voice record, scanned from 0xEE4 (wrapping at A6+0x800), the next scan from the one after it. When
// the streamed voices (0xEE2 + 0xEE3, for a streamed sample) reach 0x407D or all 32 are counted, one is stolen
// (0x11A8, false when none). When the scan finds none, the 68000 returns A4 where the scan stopped (0x113A: the
// start again, or A6+0x800, the event ring, when the scan began at the first record): ported literally.
bool Stckssd::allocate_voice(std::uint32_t& a4)
{
    if (w8(0xed6) == 0) {
        const std::uint8_t streamed = std::uint8_t(w8(0xee3) + w8(0xee2));
        if (std::int8_t(streamed) >= std::int8_t(rd8(0x407d))) return steal_voice(a4);
    }
    if (std::uint8_t(w8(0xee0) + w8(0xee1)) == 0x20) return steal_voice(a4);
    std::uint32_t p = w32(0xee4);
    for (int i = 0; i < 32; ++i) {
        if (p == 0x3800) p = kVoices;
        if (rd8(p + 2) == 0) {
            a4 = p;
            set_w32(0xee4, p + 0x20);
            return true;
        }
        p += 0x20;
    }
    a4 = p;
    return true;
}

// 0x11A8: steal a voice (with a sample in RAM any voice, else a streamed one): a keyed-off one (+2 bit 5) of the
// lowest age (+9, unsigned, the last of equal ones) if its age is not 0x20, else the lowest age of all (A1); none:
// false (tst.l (SP)+, the note is dropped). The voice is released (0x0938).
bool Stckssd::steal_voice(std::uint32_t& a4)
{
    std::uint32_t a1 = 0, a3 = 0;
    std::uint8_t d1 = 0x20, d6 = 0x20;
    for (std::uint32_t p = kVoices; p < kVoices + 32 * 0x20; p += 0x20) {
        if (rd8(p + 2) == 0) continue;
        if (w8(0xed6) == 0 && !(rd8(p + 2) & 0x04)) continue;
        if (!(d1 < rd8(p + 9))) {
            d1 = rd8(p + 9);
            a1 = p;
        }
        if (!(rd8(p + 2) & 0x20)) continue;
        if (d6 < rd8(p + 9)) continue;
        d6 = rd8(p + 9);
        a3 = p;
    }
    a4 = a3;
    if (d6 == 0x20) {
        if (std::uint16_t(a1) == 0) return false;
        a4 = a1;
    }
    release(a4);
    return true;
}

// 0x120A (8x): a note off for the first channel record of the event's channel: the key is byte 3, note.
void Stckssd::note_off(std::uint32_t a3, std::uint32_t ch)
{
    for (std::uint32_t a0 = kChannels; a0 < kChannels + 20 * 0x20; a0 += 0x20) {
        if (rd8(a0) == 0 || rd8(a0 + 1) != std::uint8_t(ch)) continue;
        set_w8(kGuard, w8(kGuard) | 0x10);
        note_off_key(a0, std::uint16_t(rd8(a3) | rd8(a3 + 2) << 8), ch);  // 0x122E
        return;
    }
}

// 0x1234: every voice of the channel playing the key (+2: keyed on, not keyed off, not a drum voice without its
// loop, not held; +0x10 the key) is keyed off (0x126E) with the channel record A0's pedal; then notes at rest.
void Stckssd::note_off_key(std::uint32_t a0, std::uint16_t key, std::uint32_t ch)
{
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (((rd8(a4 + 2) & 0x72) ^ 0x40) != 0) continue;
        if (rd16(a4 + 0x10) != key) continue;
        if (rd8(a4 + 4) != std::uint8_t(ch)) continue;
        release_note(a0, a4);
    }
    set_w8(kGuard, w8(kGuard) & 0xef);
}

// 0x126E: with the pedal down (channel +0 bit 6) the voice is only marked held (+2 bit 1); else its slot keyed off,
// +2 bits 0 and 5, and the countdown +0xE set to the release time +0xC if that is shorter (or the countdown unset);
// a release time 0 makes the countdown 1.
void Stckssd::release_note(std::uint32_t a0, std::uint32_t a4)
{
    if (rd8(a0) & 0x40) {
        wr8(a4 + 2, rd8(a4 + 2) | 0x02);
        return;
    }
    const std::uint32_t slot = rd16(a4);
    set_chip8(slot + 0x00, 0x10);
    wr8(a4 + 2, rd8(a4 + 2) | 0x01);
    wr8(a4 + 2, rd8(a4 + 2) | 0x20);
    const std::uint16_t time = rd16(a4 + 0x0c);
    if (time == 0) {
        wr32(a4 + 0x0c, 1);
        return;
    }
    if (rd16(a4 + 0x0e) == 0 || time < rd16(a4 + 0x0e)) wr16(a4 + 0x0e, time);
}

// 0x12B6 (Ex): pitch bend for the first channel record of the event's channel: the 14-bit value (byte 1 + byte 2 *
// 0x80) >> 5, scaled by the bend range (+7) into semitones (high byte) and 1/16 semitones (low byte), negative below
// the centre; into 0xED4 and the channel's bend word (A6+0x160 + channel * 2), then into each of its voices' pitch.
void Stckssd::bend(std::uint32_t a3, std::uint32_t ch)
{
    std::uint32_t a0 = 0;
    for (std::uint32_t p = kChannels; p < kChannels + 20 * 0x20; p += 0x20) {
        if (rd8(p) != 0 && rd8(p + 1) == std::uint8_t(ch)) {
            a0 = p;
            break;
        }
    }
    if (a0 == 0) return;
    std::uint16_t d2 = std::uint16_t((rd8(a3) | std::uint16_t(rd8(a3 + 1)) << 7) >> 5);
    const std::uint16_t up = d2 & 0x100;
    if (up == 0) {
        std::uint8_t b = std::uint8_t(-std::uint8_t(d2));
        if (b == 0) b = 0xff;
        d2 = std::uint16_t((d2 & 0xff00) | b);
    }
    const std::uint8_t range = rd8(a0 + 7);
    if (range == 0) return;
    const std::uint16_t d0 = std::uint16_t(((d2 & 0xff) * std::uint32_t(range)) >> 8);
    std::uint8_t semitones = std::uint8_t((d0 & 0xf0) >> 4);
    if (up == 0) semitones = std::uint8_t(-semitones);
    std::uint8_t fraction = std::uint8_t(d0 & 0x0f);
    if (up == 0) fraction = std::uint8_t(-fraction);
    const std::uint16_t word = std::uint16_t(semitones << 8 | fraction);
    set_w16(0xed4, word);
    const std::uint8_t index = std::uint8_t(rd8(a0 + 1) << 1);  // lsl.b: the channel's bit 7 is lost
    set_w16(0x160 + index, word);
    const std::uint8_t channel = std::uint8_t(index >> 1);
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (rd8(a4 + 4) == channel && rd8(a4 + 2) != 0) bend_voice(a4);
    }
}

// 0x1352: the bend 0xED4 into the voice A4's pitch with its key byte (+5).
void Stckssd::bend_voice(std::uint32_t a4)
{
    set_pitch(a4, w16(0xed4), rd8(a4 + 5));
}

// 0x135A: the voice A4's OCT/FNS from its key byte (octave nibble, semitone nibble) plus the bend's semitones (high
// byte), and its fine pitches (+0xA, +0x14, the bend's low byte, in 1/16 semitones, signed byte sum): the semitone
// * 0x20 + fine * 2 is a byte offset into the FNS table at 0x280 (0x180 an octave), wrapped once into the octave
// with a carry of +-0x800 into OCT (out-of-range sums index past the table: ported literally).
Stckssd::PitchResult Stckssd::set_pitch(std::uint32_t a4, std::uint16_t bend, std::uint8_t key)
{
    const std::uint8_t semitones = std::uint8_t(bend >> 8);
    const std::uint8_t fine = std::uint8_t(rd8(a4 + 0x0a) + rd8(a4 + 0x14) + std::uint8_t(bend));
    const std::int32_t d3 = std::int32_t(std::int8_t(fine)) * 2;
    const std::uint8_t note = std::uint8_t((key & 0x0f) + semitones);
    const std::int32_t d0 = std::int32_t(std::int8_t(note)) * 32 + d3;
    std::uint16_t index, carry = 0;
    if (d0 < 0) {
        index = std::uint16_t(d0 + 0x180);
        carry = 0xf800;
    } else if (std::uint32_t(d0) >= 0x180) {
        index = std::uint16_t(d0 - 0x180);
        carry = 0x0800;
    } else {
        index = std::uint16_t(d0);
    }
    const std::uint16_t fns = rd16(0x280 + std::uint32_t(std::int32_t(std::int16_t(index))));
    const std::uint16_t word = std::uint16_t((std::uint16_t((key & 0xf0) << 7) + carry + fns) & 0x7bff);
    set_chip16(rd16(a4) + 0x10, word);
    return {index, carry};
}

// 0x1648: the channel record A0's LFO word (+8, LFORE off) into the slots of its voices (+3 = its index).
void Stckssd::channel_lfo(std::uint32_t a0)
{
    const std::uint8_t index = std::uint8_t(std::uint16_t(a0 - kChannels) >> 5);
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (rd8(a4 + 3) != index) continue;
        set_chip16(rd16(a4) + 0x12, rd16(a0 + 8) & 0x7fff);
    }
}

// 0x176A: a MIDI pan (0-0x7F) as DIPAN: left half 0x1F down to 0x10 (0x10-0x1F: left), right half 0-0xF.
std::uint8_t Stckssd::pan_code(std::uint8_t d0)
{
    d0 = std::uint8_t(d0 >> 2);
    if (d0 < 0x10) return std::uint8_t((std::uint8_t(-d0) - 1) & 0x1f);
    return d0 & 0x0f;
}

// 0x13CC (Bx): control change, byte 1 the controller, byte 2 the value, through the word table at 0x13E6
// (controllers 0-0x50). The compare with 0x50 is signed: controllers 0x80-0xFF index past the table into code and
// jump to garbage on the 68000; not modelled (dropped).
void Stckssd::control(std::uint32_t a3, std::uint32_t ch)
{
    const std::uint8_t cc = rd8(a3);
    if (std::int8_t(cc) > 0x50) return;
    if (cc & 0x80) return;
    std::uint8_t v = rd8(a3 + 1);
    const auto match = [&](std::uint32_t a0) { return rd8(a0) != 0 && rd8(a0 + 1) == std::uint8_t(ch); };
    constexpr std::uint32_t kEnd = kChannels + 20 * 0x20;
    switch (cc) {
    case 0x01: {
        // 0x1592 modulation: PLFOS (+9 bits 7-5) = value * 2 & 0xE0 (kept in 0xECD), limited by the program's
        // entry (table 0x4038: +1 bits 7-5 the limit, bits 0-2 added to it, saturating at 0xE0). An unchanged
        // depth, or a program without an entry, ends the event (not only that record).
        set_w8(0xecd, std::uint8_t(v << 1) & 0xe0);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            std::uint8_t d0 = w8(0xecd);
            std::uint32_t a1 = rd32(0x4038);
            const std::uint16_t entry = rd16(a1 + 2 + (std::uint32_t(rd8(a0 + 2)) << 1));
            if (entry & 0x8000) return;
            a1 += entry;
            bool limit = true;
            if (rd8(a1) & 0x80) {
                limit = rd16(a1) == 0x8000;
                a1 += 2;
            }
            if (limit) {
                const std::uint8_t b = rd8(a1 + 1);
                const std::uint8_t top = b & 0xe0;
                if (d0 >= top) d0 = top;
                const std::uint32_t sum = std::uint32_t(d0) + std::uint8_t((b & 0x07) << 5);
                d0 = sum > 0xff ? 0xe0 : std::uint8_t(sum);
            }
            if (d0 == (rd8(a0 + 9) & 0xe0)) return;  // 0x15F0
            wr8(a0 + 9, std::uint8_t((rd8(a0 + 9) & 0x1f) | d0));
            channel_lfo(a0);
        }
        return;
    }
    case 0x02:
        // 0x1612 ALFOS (+9 bits 2-0) = value >> 4 (bit 3 spills into ALFOWS); an unchanged value ends the event.
        v = std::uint8_t(v >> 4);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            if (v == (rd8(a0 + 9) & 0x07)) return;
            wr8(a0 + 9, std::uint8_t((rd8(a0 + 9) & 0xf8) | v));
            channel_lfo(a0);
        }
        return;
    case 0x07: {
        // 0x1678 volume: +3 = value * 2 (+1 when non-zero); +0xA = that scaled by the master level 0xEE9 (0xFF for
        // the priority pool), +1 when non-zero. The last matching record's level sets TL of the channel's voices
        // (0xFF when level * velocity level is 0, else the complement of its high byte halved; no mono attenuation).
        std::uint8_t d1 = std::uint8_t(v << 1);
        if (d1 != 0) d1 = std::uint8_t(d1 + 1);
        std::uint16_t d0 = 0;
        bool any = false;
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            any = true;
            d0 = d1;
            wr8(a0 + 3, std::uint8_t(d0));
            if (d0 != 0) {
                const std::uint16_t master = (rd8(a0) & 0x01) ? 0xff : w8(0xee9);
                d0 = std::uint16_t((std::uint32_t(master) * d0) >> 8);
                if (d0 != 0) d0 = std::uint8_t(d0 + 1);
            }
            wr8(a0 + 0x0a, std::uint8_t(d0));
        }
        if (!any) return;
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 4) != std::uint8_t(ch) || rd8(a4 + 2) == 0) continue;
            const std::uint32_t product = std::uint32_t(rd8(a4 + 8)) * d0;
            const std::uint8_t tl = product == 0 ? 0xff : std::uint8_t(std::uint8_t(~(product >> 8)) >> 1);
            set_chip8(rd16(a4) + 0x0d, tl);
        }
        return;
    }
    case 0x0a: {
        // 0x1706 pan (stereo only): DIPAN (+6 bits 4-0) from the pan code (0x176A); the last matching record's +6
        // into the slots of its voices (+3 its index; no busy check).
        if (w8(0xefb) != 0) return;
        v = pan_code(v);
        std::uint32_t last = 0xffffffffu;
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            last = a0;
            wr8(a0 + 6, std::uint8_t((rd8(a0 + 6) & 0xe0) | v));
        }
        if (last == 0xffffffffu) return;
        const std::uint8_t index = std::uint8_t(std::uint16_t(last - kChannels) >> 5);
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 3) == index) set_chip8(rd16(a4) + 0x16, rd8(last + 6));
        }
        return;
    }
    case 0x11:  // 0x148A transpose: +4 = value - 0x40
    case 0x12:  // 0x14B2 fine tune: +5 = value - 0x40
    case 0x13: {  // 0x14BC bend range: +7 = min(value, 12) (signed) * 16 as a byte
        std::uint32_t field;
        if (cc == 0x13) {
            if (!(std::int8_t(v) < 0x0c)) v = 0x0c;
            v = std::uint8_t(v << 4);
            field = 7;
        } else {
            v = std::uint8_t(v - 0x40);
            field = cc == 0x11 ? 4 : 5;
        }
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (match(a0)) wr8(a0 + field, v);
        }
        return;
    }
    case 0x14:
        // 0x14CC PLFOWS (+8 bits 1-0) for values below 3 (signed: 0x80-0xFF are ORed whole).
        if (std::int8_t(v) >= 3) return;
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            wr8(a0 + 8, std::uint8_t((rd8(a0 + 8) & 0xfc) | v));
            channel_lfo(a0);
        }
        return;
    case 0x15:
        // 0x14FC ALFOWS (+9 bits 4-3) for values below 4 (signed).
        if (std::int8_t(v) >= 4) return;
        v = std::uint8_t(v << 3);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            wr8(a0 + 9, std::uint8_t((rd8(a0 + 9) & 0xe7) | v));
            channel_lfo(a0);
        }
        return;
    case 0x18:
        // 0x152E LFOF (+8 bits 6-2), at most 0x1F (signed).
        if (std::int8_t(v) > 0x1f) v = 0x1f;
        v = std::uint8_t(v << 2);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            wr8(a0 + 8, std::uint8_t((rd8(a0 + 8) & 0x83) | v));
            channel_lfo(a0);
        }
        return;
    case 0x19:
        // 0x1562 DISDL (+6 bits 7-5), at most 7 (signed); the slots are not written.
        if (std::int8_t(v) > 7) v = 7;
        v = std::uint8_t(v << 5);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (match(a0)) wr8(a0 + 6, std::uint8_t((rd8(a0 + 6) & 0x1f) | v));
        }
        return;
    case 0x2a:
        // 0x1782 IMXL (+0xC bits 2-0), at most 7 (signed: 0x80-0xFF are ORed whole).
        if (std::int8_t(v) > 7) v = 7;
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (match(a0)) wr8(a0 + 0x0c, std::uint8_t((rd8(a0 + 0x0c) & 0x78) | v));
        }
        return;
    case 0x2b:
        // 0x17B0 ISEL (+0xC bits 6-3).
        v = std::uint8_t(v << 3) & 0x78;
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (match(a0)) wr8(a0 + 0x0c, std::uint8_t((rd8(a0 + 0x0c) & 0x07) | v));
        }
        return;
    case 0x40:
        // 0x17DC sustain: the pedal (+0 bit 6) is up when the value equals 0x407B, else down. Either way the
        // channel's held voices (+2 bit 1) are keyed off with their release countdown, and bit 1 stays set
        // (ported literally).
        set_w8(kGuard, w8(kGuard) | 0x10);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            if (v == rd8(0x407b)) wr8(a0, rd8(a0) & 0xbf);
            else wr8(a0, rd8(a0) | 0x40);
        }
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 4) != std::uint8_t(ch) || !(rd8(a4 + 2) & 0x02)) continue;
            set_chip8(rd16(a4) + 0x00, 0x10);
            const std::uint16_t time = rd16(a4 + 0x0c);
            if (time == 0) wr32(a4 + 0x0c, 1);
            else if (rd16(a4 + 0x0e) == 0 || time < rd16(a4 + 0x0e)) wr16(a4 + 0x0e, time);
            wr8(a4 + 2, rd8(a4 + 2) | 0x01);  // 0x1850
            wr8(a4 + 2, rd8(a4 + 2) | 0x20);
        }
        set_w8(kGuard, w8(kGuard) & 0xef);
        return;
    case 0x50:
        // 0x186C reset the channel: pedal up, the LFO word cut to LFOF bits 4-3 / PLFOS-free bits (& 0x7F18), the
        // bend 0, every voice of the channel released (0x0938).
        set_w8(kGuard, w8(kGuard) | 0x10);
        for (std::uint32_t a0 = kChannels; a0 < kEnd; a0 += 0x20) {
            if (!match(a0)) continue;
            wr8(a0, rd8(a0) & 0xbf);
            wr16(a0 + 8, rd16(a0 + 8) & 0x7f18);
        }
        set_w16(0x160 + 2 * ch, 0);
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 2) != 0 && rd8(a4 + 4) == std::uint8_t(ch)) release(a4);
        }
        set_w8(kGuard, w8(kGuard) & 0xef);
        return;
    default:
        return;  // 0x1488
    }
}

// 0x18CA (Cx): program change, for programs up to the count at the table 0x4038's head (signed): each channel
// record of the channel takes the program (+2) and its kind from the program's entry: 0xFF a drum kit (+0 bit 1, LFO
// word & 0x7F18 | 0x8000), 0x80 the long split records (+0 bit 4); the entry's +1 (after the 0x80 marker) gives
// LFORE (bit 3) and bits ORed into +9 (<< 5; +9 is not cleared first: ported literally). A program without an entry
// reads the table's own head word as its +0.
void Stckssd::program(std::uint32_t a3, std::uint32_t ch)
{
    const std::uint8_t prog = rd8(a3);
    if (std::int16_t(prog) > std::int16_t(rd16(rd32(0x4038)))) return;
    for (std::uint32_t a0 = kChannels; a0 < kChannels + 20 * 0x20; a0 += 0x20) {
        if (rd8(a0) == 0 || rd8(a0 + 1) != std::uint8_t(ch)) continue;
        std::uint32_t a1 = rd32(0x4038);
        wr8(a0, rd8(a0) & 0xc1);
        const std::uint16_t entry = rd16(a1 + 2 + (std::uint32_t(prog) << 1));
        bool drum = false;
        if (!(entry & 0x8000)) {
            a1 += entry;
            if (rd8(a1) == 0xff) {
                wr8(a0, rd8(a0) | 0x02);
                wr16(a0 + 8, rd16(a0 + 8) & 0x7f18);
                wr8(a0 + 8, rd8(a0 + 8) | 0x80);
                drum = true;
            } else if (rd8(a1) == 0x80) {
                wr8(a0, rd8(a0) | 0x10);
                a1 += 2;
            }
        }
        if (!drum) {
            // 0x1926
            wr16(a0 + 8, rd16(a0 + 8) & 0x7f18);
            const std::uint8_t d0 = rd8(a1 + 1);
            if (d0 & 0x08) wr8(a0 + 8, rd8(a0 + 8) | 0x80);
            wr8(a0 + 9, std::uint8_t(rd8(a0 + 9) | std::uint8_t(d0 << 5)));
        }
        wr8(a0 + 2, prog);  // 0x1942
    }
}

}  // namespace spe::snd
