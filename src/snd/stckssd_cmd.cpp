// STCKSD's Ax commands (68000 0x1950-0x24F9, 0x2938-0x2D29; 0x05F2-0x069F, the DSP program loader): the game's
// commands and a sequence's controls. Byte 1 of the event picks the kind: 0x00-0x0F a command (the table at 0x1AD8,
// byte 2 its argument; command 0 a control by byte 2, the table at 0x2174), 0x10-0x5F a song or sequence (group
// byte 1 - 0x10, number byte 2), 0x60-0xFF a note set control (byte 1 & 7) on the note set of the event's channel.
// The 68000 masks its interrupts around some of these (move #0x2300,SR); natively nothing runs between, so not modelled.
//
// The bank's tables (pointers at 0x4000-0x403F; a pointer with bit 31 set: none):
// - 0x4000: sample bank 0: +0 its first sample number, +2 its last (signed), +4 12-byte sample headers (+0 start, bit
//   31: in sound RAM; +4 length, bit 31: looped; +8 loop start, bit 31: 16-bit). 0x4004-0x4010: banks 1-4, the same,
//   numbers +0 to +2, their starts relative to the bank (0xEC8). (0x0CE6 in stckssd_note.cpp.)
// - 0x4014: scenes: +0 the last scene number, +2 the offset of the fixed channel records (0x06E2: a count word, then
//   16-byte records), +4 a word offset (from the table) per scene. A scene: +0 master level (bit 7: kept), +1 effect
//   (bit 7: none), +2 its mixer, +3 sample set (bit 7: kept), +4 unused, +5 the count of channel records, then their
//   first 16 bytes each (stckssd_note.cpp has the channel record).
// - 0x4018: effects: +0 the last effect number, +2 a word offset (from the table) per effect. An effect: +0 a word
//   offset (from the effect) of its mixer record, +2 its packed DSP program (0x05F2). A mixer record: +0 the count N
//   of parameter entries, +2 a word added to MADRS entries with bit 5, +4 the last mixer number (signed), +5 a mixer's
//   size, +6 the offset of the send list inside a mixer, +8 N entries of 4 bytes (+0 type in bits 0-4, bit 5 add the
//   +2 word; +1 a channel (case 9); +2 the COEF byte offset; +3 the MADRS byte offset); then the mixers, each the
//   entries' words in order, and at +6 the send list (a word count - 1, then slot, EFSDL/EFPAN byte pairs).
// - 0x401C: songs: +0 the last group, +2 a word offset (from the table) per group: +0 its last number, +2 a word
//   offset (from the table) per song. A song's first byte, bit 7: a sequence for tracks 1-7 (bit 4: on the track
//   whose id, +0xF, is bits 0-3), its events from the next byte; else a song for track 0: +3 bits 5-6 into the track's
//   flags, bit 0 set: no parts to load; +4 the part list (longs: the first part, then the list track_step reads; in
//   the load loop a first byte 0xFF ends it, 0x80 is skipped, others are part numbers for 0x402C).
// - 0x4020: sample sets: +0 the last set (signed), +2 a word offset per set: +0 a word, count - 1 in bits 0-5, then
//   the sample numbers (bank 0 headers) the SH-2 copies into sound RAM from 0x4034 on.
// - 0x4024: 8 bytes, the note set each of the 8 note set records starts with (0x06E2).
// - 0x4028: velocity curves: +2 + curve * 2 a word offset (from the table) of a 128-byte curve.
// - 0x402C: the song parts' SH-2 addresses (longs; part n from +4n to +4n + 4). 0x4030: where parts load.
// - 0x4034: where sample sets load. 0x4038: programs (stckssd_note.cpp).
// - 0x403C: note sets: +0 the last number (signed), +2 a long per set: +0 a word, its entry count - 1, +2 the default
//   ISEL/IMXL, +3 a default for the record's +4, +4 entries of 0x1E bytes: +0 sample number, +2 the lowest value
//   (bit 7: entry off), +3 the highest value (signed) and the level at +2, +4 DISDL/DIPAN, +5 AR (high nibble) and RR
//   (low nibble), +6 four level points of 4 bytes (+0 a value bound (signed), +1 the level there, +2 the slope word),
//   +0x16 the pitch at value 0 and +0x1C its slope (1/1024 octave units, the OCT/FNS word's form).
//
// The note set records (A6+0x380 + channel * 0x10; channels 8-15 reach into the voice records, ported literally): +0
// the entries playing (bit per entry), +1 the note set, +2 DISDL/DIPAN, +3 ISEL/IMXL, +4 (from the set's +3), +5 the
// level (* 2 + 1), +8 per entry the voice record index.
#include "snd/stckssd.h"

namespace spe::snd {

namespace {
constexpr std::uint32_t kVoices = 0x3400;    // A6+0x400: 32 voice records of 0x20 bytes
constexpr std::uint32_t kChannels = 0x3c40;  // A6+0xC40: 20 channel records of 0x20 bytes
constexpr std::uint32_t kTracks = 0x3300;    // A6+0x300: 8 sequence tracks of 0x10 bytes
constexpr std::uint32_t kNoteSets = 0x3380;  // A6+0x380: the note set records, 0x10 bytes per channel
constexpr std::uint32_t kGuard = 0xc3e;      // A6+: bit 4 = notes at work (timer C keeps off the voices)

// (8,A0,D6.w): a note set entry's voice index byte; the entry number is a word index, sign-extended.
std::uint32_t entry_voice_byte(std::uint32_t a0, std::uint32_t entry)
{
    return a0 + 8 + std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(entry))));
}
}  // namespace

// 0x1950 (Ax): A3 = the event's byte 1, ch = its channel (D5).
void Stckssd::command(std::uint32_t a3, std::uint32_t ch)
{
    const std::uint8_t byte1 = rd8(a3++);
    if (byte1 >= 0x60) {
        note_set_command(a3, ch, byte1);  // 0x2938
        return;
    }
    if (byte1 >= 0x10) {
        start_sequence(a3, ch, byte1);  // 0x1966
        return;
    }
    // 0x1ACA: the table at 0x1AD8 by byte 1, D0 = byte 2, A3 at byte 3.
    const std::uint8_t d0 = rd8(a3++);
    switch (byte1) {
    case 0x0: control_command(a3, ch, d0); return;  // 0x2164
    case 0x1: level_command(d0, ch); return;        // 0x1B70
    case 0x2:                                       // 0x1B2E: the effect level 0x407A, then 0x1B32
        wr8(0x407a, d0);
        effect_level(d0);
        return;
    case 0x3: fade_out_start(d0); return;           // 0x1C16
    case 0x4: fade_in_start(d0); return;            // 0x1B48
    case 0x5: sample_set(d0); return;               // 0x1C3A
    case 0x6: effect_coefficients(d0, ch); return;  // 0x1D10
    case 0x7: scene(d0); return;                    // 0x2034
    case 0x8: {                                     // 0x1D5E
        std::uint32_t r = d0;
        effect_select(r);
        return;
    }
    case 0x9: effect_send(d0, ch); return;          // 0x2108
    case 0xa: effect_pan(d0, ch); return;           // 0x2148
    case 0xb: {                                     // 0x1DE2
        std::uint32_t r = d0;
        mixer_change(r);
        return;
    }
    case 0xc: stream_command(d0, ch); return;       // 0x1FEE
    case 0xe: tempo(d0); return;                    // 0x1AFA
    default: return;                                // 0xD, 0xF: 0x1AF8 (rts)
    }
}

// 0x1966: song byte 2 of group byte 1 - 0x10 (the table at 0x401C; both compares signed). A sequence goes to a free
// track 1-7 (0x1A60); a song to track 0, unless the event's channel is not 0 and track 0 is busy: then the song is
// queued (0x156, its channel 0x157) for command A0 00 15 (0x24C4).
void Stckssd::start_sequence(std::uint32_t a3, std::uint32_t ch, std::uint8_t byte1)
{
    const std::uint16_t group = std::uint16_t(byte1 - 0x10);
    std::uint32_t a4 = rd32(0x401c);
    std::uint32_t a2 = a4;
    if (std::int16_t(group) > std::int16_t(rd16(a4))) return;
    a4 += rd16(a4 + 2 + 2 * std::uint32_t(group));
    const std::uint16_t song = rd8(a3);
    if (std::int16_t(song) > std::int16_t(rd16(a4))) return;
    const std::uint16_t d0 = std::uint16_t(song << 1);  // D0.w, kept for 0x1AAA
    a2 += rd16(a4 + 2 + d0);
    const std::uint8_t head = rd8(a2++);
    if (head & 0x80) {
        start_track(a2, head, d0);
        return;
    }
    if (std::uint8_t(ch) != 0 && w8(0x300) != 0) {
        // 0x1A02
        set_w8(0x157, std::uint8_t(ch));
        set_w8(0x156, std::uint8_t(d0 >> 1));
        return;
    }
    start_song(a2);
}

// 0x199C: the song whose header byte 1 is at A2 on track 0: the record cleared, the tick counter 0x406C cleared,
// header byte 3's bits 5-6 into the flags; unless its bit 0 is set (or on the development station, 0x407F = 4) the
// parts of the list are asked of the SH-2 one after another into sound RAM from 0x4030 (0x1A14); then the first part
// and the list into the track, the fade-out stopped, delta 1, playing with a part list (0x88).
void Stckssd::start_song(std::uint32_t a2)
{
    set_w8(0x156, 0xff);
    const std::uint32_t a4 = kTracks;
    track_clear(a4);
    wr32(0x406c, 0);
    a2 += 2;
    wr8(a4, std::uint8_t(rd8(a4) | (rd8(a2) & 0x60)));
    const bool resident = (rd8(a2++) & 0x01) != 0;
    if (!resident && rd8(0x407f) != 4) {
        std::uint32_t dest = rd32(0x4030);
        for (std::uint32_t a3 = a2; rd8(a3) != 0xff; a3 += 4) {
            if (rd8(a3) != 0x80) dest += load_song_part(rd8(a3), dest);
        }
    }
    set_w8(0xeeb, 0);
    wr32(a4 + 4, rd32(a2));
    a2 += 4;
    wr32(a4 + 8, a2);
    wr16(a4 + 2, 1);
    wr8(a4, rd8(a4) | 0x88);
}

// 0x1A14: the transfer record at 0xC30 (+0 the part's SH-2 address from 0x402C, +4 its length, +8 the destination),
// a sentinel 0x01020304 in the part's last long, and the request -1 in 0xC24; the 68000 waits for the SH-2 to clear
// 0xC24 (0x09EC) and then for its copy to overwrite the sentinel (0x1A4E). Native: no SH-2 side answers; 0xC24 is
// cleared at once and the copy is not waited for (the game's banks have no part table, 0x402C = -1). The length goes
// back in D4.
std::uint32_t Stckssd::load_song_part(std::uint8_t part, std::uint32_t dest)
{
    set_w8(kGuard, w8(kGuard) | 0x10);
    const std::uint32_t entry = rd32(0x402c) + (std::uint32_t(part) << 2);
    const std::uint32_t source = rd32(entry);
    set_w32(0xc30, source);
    const std::uint32_t length = rd32(entry + 4) - source;
    set_w32(0xc34, length);
    wr32(length + dest - 4, 0x01020304);
    set_w32(0xc38, dest);
    set_w32(0xc24, 0xffffffffu);
    set_w32(0xc24, 0);  // native: see above
    set_w8(kGuard, w8(kGuard) & 0xef);
    return length;
}

// 0x1A60: a sequence on tracks 1-7: with head bit 4 the track whose id (+0xF) is head & 0xF, else (or none) the
// first not playing (none: dropped). Its events start at A2, delta 1; the flags take D0.b & 0x60, D0 being the song
// number * 2 (not the header's bits as 0x199C takes them: ported literally), and bit 7.
void Stckssd::start_track(std::uint32_t a2, std::uint8_t head, std::uint16_t d0)
{
    const std::uint8_t id = head & 0x0f;
    std::uint32_t a4 = kTracks + 0x10;
    bool found = false;
    if (head & 0x10) {
        for (int i = 0; i < 7; ++i) {
            if (rd8(a4 + 0x0f) == id) {
                found = true;
                break;
            }
            a4 += 0x10;
        }
        if (!found) a4 = kTracks + 0x10;
    }
    if (!found) {
        int i = 0;
        for (; i < 7; ++i) {
            if (!(rd8(a4) & 0x80)) break;
            a4 += 0x10;
        }
        if (i == 7) return;
    }
    // 0x1A9A
    track_clear(a4);
    wr8(a4 + 0x0f, id);
    wr32(a4 + 4, a2);
    wr16(a4 + 2, 1);
    wr8(a4, std::uint8_t(rd8(a4) | (std::uint8_t(d0) & 0x60)));
    wr8(a4, rd8(a4) | 0x80);
}

// 0x1ABA
void Stckssd::track_clear(std::uint32_t a4)
{
    for (std::uint32_t o = 0; o < 0x10; ++o) wr8(a4 + o, 0);
}

// 0x24C4 (A0 00 15): the song queued by 0x1A02 (0x156, bit 7: none) of group 0 starts on track 0 (0x199C, whatever
// its header's bit 7) when the event's channel is the one it was queued for (0x157).
void Stckssd::queued_song(std::uint32_t ch)
{
    if (w8(0x156) & 0x80) return;
    if (std::uint8_t(ch) != w8(0x157)) return;
    std::uint32_t a4 = rd32(0x401c);
    std::uint32_t a2 = a4;
    a4 += rd16(a4 + 2);
    const std::uint16_t song = w8(0x156);
    if (std::int16_t(song) > std::int16_t(rd16(a4))) return;  // 0x1996
    a2 += rd16(a4 + 2 + 2 * std::uint32_t(song));
    start_song(a2 + 1);
}

// 0x2164 (A0 00 xx): the controls by byte 2 (the word table at 0x2174, 28 entries). The compare with 0x1C is signed:
// values 0x80-0xFF index past the table into code and jump to garbage on the 68000; not modelled (dropped).
void Stckssd::control_command(std::uint32_t a3, std::uint32_t ch, std::uint8_t sub)
{
    if (std::int8_t(sub) >= 0x1c) return;
    if (sub & 0x80) return;
    switch (sub) {
    case 1: stop_all(a3); return;             // 0x227E
    case 2: stop_song(a3); return;            // 0x22FA
    case 3: stop_sequences(a3); return;       // 0x2358
    case 4: pause_toggle(); return;           // 0x2424
    case 5:                                   // 0x2278: the transfer request: 0x3EFE = 0x8000 (the main loop then
        set_w16(0xefe, 0x8000);               // waits for the voices to end and posts 0xFFFF), then 0x227E
        stop_all(a3);
        return;
    case 6: stereo(); return;                 // 0x23DE
    case 7: mono(); return;                   // 0x2400
    case 8: transpose_all(0x01); return;      // 0x220A
    case 9: transpose_all(0xff); return;      // 0x2226
    case 10: tempo_up(); return;              // 0x21BC
    case 11: tempo_down(); return;            // 0x21DC
    case 14: stream_arm(); return;            // 0x222A
    case 16: streams_release(); return;       // 0x225C
    // 0x24B6 / 0x24BE: MIDI thru for the development station's MIDI input (0x2EEA, not modelled): only the flag.
    case 19: set_w8(0xc3f, 1); return;
    case 20: set_w8(0xc3f, 0); return;
    case 21: queued_song(ch); return;         // 0x24C4
    // 0x21AE / 0x21B6: the copy of posted events to MIDI out (0x28C2, not modelled): only the flag.
    case 26: set_w8(0xc3c, 1); return;
    case 27: set_w8(0xc3c, 0); return;
    default: return;                          // 0x21AC (rts): 0, 12, 13, 15, 17, 18, 22-25
    }
}

// 0x1AFA (Ax 0E xx): the tempo fraction 0x154: 0x40 none; above, (value - 0x40) * 4 added each tick (0xEDC = 0);
// below (signed: 0x80-0xFF too), (0x40 - value) * 2 with 0xEDC = 1 (track 0 held back).
void Stckssd::tempo(std::uint8_t d0)
{
    if (d0 == 0x40) {
        set_w8(0x154, 0);
        set_w8(0xedc, 0);
    } else if (std::int8_t(d0) < 0x40) {
        set_w8(0x154, std::uint8_t(std::uint8_t(0x40 - d0) << 1));
        set_w8(0xedc, 1);
    } else {
        set_w8(0x154, std::uint8_t(std::uint8_t(d0 - 0x40) << 2));
        set_w8(0xedc, 0);
    }
}

// 0x1B70 (Ax 01 xx): channel 0 sets the master level (value * 2, + 1 when not 0); other channels set the scale 0xC2E
// and apply the last level 0xC2F again. Then scaled (0x1BFA) and applied (0x1B86).
void Stckssd::level_command(std::uint8_t d0, std::uint32_t ch)
{
    std::uint32_t level;
    if (std::uint8_t(ch) == 0) {
        level = std::uint8_t(d0 << 1);
        if (level != 0) level = std::uint8_t(level + 1);
    } else {
        set_w8(0xc2e, d0);
        level = w8(0xc2f);
    }
    level_apply(level_scale(level));
}

// 0x1BFA: the level D0 (kept in 0xC2F) times 0xC2E * 4, >> 8; a result past 0xFF gives D0 = 0xFFFFFFFF.
std::uint32_t Stckssd::level_scale(std::uint32_t d0)
{
    set_w8(0xc2f, std::uint8_t(d0));
    const std::uint16_t scale = std::uint16_t(w8(0xc2e) << 2);
    d0 = (std::uint32_t(std::uint16_t(d0)) * scale) >> 8;
    if (d0 & 0xff00) d0 = 0xffffffffu;
    return d0;
}

// 0x1B86: the master level 0xEE9 = D0.b; each channel record in use outside the priority pool takes level +0xA =
// (+3 * D0.w) >> 8 (low word), + 1 when not 0 (a saturated D0.w = 0xFFFF makes that 0xFF + 1 = 0: ported literally),
// and its voices' TL (0xFF for a zero product, else its complement halved).
void Stckssd::level_apply(std::uint32_t d0)
{
    set_w8(0xee9, std::uint8_t(d0));
    for (std::uint32_t a1 = kChannels; a1 < kChannels + 20 * 0x20; a1 += 0x20) {
        if (rd8(a1) == 0 || (rd8(a1) & 0x01)) continue;
        const std::uint16_t scaled = std::uint16_t(std::uint16_t(std::uint32_t(rd8(a1 + 3)) * std::uint16_t(d0)) >> 8);
        std::uint8_t level = std::uint8_t(scaled);
        if (scaled != 0) level = std::uint8_t(level + 1);
        wr8(a1 + 0x0a, level);
        for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
            if (rd8(a4 + 2) == 0 || rd8(a1 + 1) != rd8(a4 + 4)) continue;
            const std::uint16_t product = std::uint16_t(std::uint16_t(std::uint32_t(rd8(a4 + 8)) * level) >> 8);
            const std::uint8_t tl = product == 0 ? 0xff : std::uint8_t(std::uint8_t(~std::uint8_t(product)) >> 1);
            set_chip8(rd16(a4) + 0x0d, tl);
        }
    }
}

// 0x1B48 (Ax 04 xx): a fade-in of step period xx (0x25E2), unless a fade runs: channel 0's level 0xEED from 0
// toward half the master level (0xEEE), the effect level 0xEF3 from 0.
void Stckssd::fade_in_start(std::uint8_t d0)
{
    if (w8(0xeeb) != 0 || w8(0xef2) != 0) return;
    set_w8(0xef2, d0);
    set_w8(0xeec, d0);
    set_w8(0xeee, std::uint8_t(w8(0xee9) >> 1));
    set_w8(0xeed, 0);
    set_w8(0xef3, 0);
}

// 0x1C16 (Ax 03 xx): a fade-out of step period xx (0x2576), unless a fade runs: the master level kept in 0xEEE,
// channel 0's level 0xEED from half of it.
void Stckssd::fade_out_start(std::uint8_t d0)
{
    if (w8(0xeeb) != 0 || w8(0xef2) != 0) return;
    set_w8(0xeeb, d0);
    set_w8(0xeec, d0);
    set_w8(0xeee, w8(0xee9));
    set_w8(0xeed, std::uint8_t(w8(0xee9) >> 1));
}

// 0x1C3A (Ax 05 xx): the sample set (table 0x4020; 0x7F none; the current one in 0xC3D). The headers the last set
// patched (0xEEA of them, the first ones in bank 0 with bit 7 of their start, from the bank's start) get their saved
// starts back (A6+0x200) and their loop starts moved with them. Then each sample of the new set: its start saved,
// replaced by the next free address from 0x4034 (bit 7 set: in sound RAM), its loop start moved, and the SH-2 asked to
// copy it there (0xC30 source, 0xC34 length, 0xC38 destination; 0xC24 = -2, waited for at 0x09EC; native: no SH-2
// side, cleared at once); the next address after it, rounded up to even. (The game's banks hold no sets: the table's
// count is 0xFFFF, -1 signed, so only the restore runs.)
void Stckssd::sample_set(std::uint32_t d0)
{
    if (std::uint8_t(d0) == w8(0xc3d)) return;
    const std::uint8_t patched = w8(0xeea);
    if (patched != 0) {
        set_w8(0xeea, 0);
        std::uint32_t a2 = rd32(0x4000) + 4;
        std::uint32_t saved = 0x3200;
        for (std::uint32_t i = 0; i < patched; ++i) {
            while (!(rd8(a2) & 0x80)) a2 += 12;
            const std::uint32_t start = rd32(saved);
            const std::uint32_t was = rd32(a2);
            wr32(a2, start);
            wr32(a2 + 8, rd32(a2 + 8) + start);
            wr32(a2 + 8, rd32(a2 + 8) - (was & 0x7fffffffu));
            saved += 4;
            a2 += 12;
        }
    }
    // 0x1C8C
    set_w8(0xc3d, std::uint8_t(d0));
    if (std::uint8_t(d0) == 0x7f) return;
    std::uint32_t a1 = rd32(0x4020);
    if (std::int16_t(std::uint16_t(d0)) > std::int16_t(rd16(a1))) return;
    a1 += rd16(a1 + 2 + std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(d0 << 1)))));
    const std::uint16_t count = rd16(a1) & 0x3f;
    a1 += 2;
    std::uint32_t dest = rd32(0x4034);
    const std::uint32_t headers = rd32(0x4000) + 4;
    std::uint32_t saved = 0x3200;
    for (std::uint32_t i = 0; i <= count; ++i) {
        const std::uint16_t offset = std::uint16_t(rd16(a1) * 12u);  // mulu.w #12; used as (0,A3,D1.w)
        a1 += 2;
        const std::uint32_t header = headers + std::uint32_t(std::int32_t(std::int16_t(offset)));
        const std::uint32_t start = rd32(header);
        wr32(saved, start);
        saved += 4;
        wr32(header, dest);
        wr8(header, rd8(header) | 0x80);
        set_w8(0xeea, std::uint8_t(w8(0xeea) + 1));
        wr32(header + 8, rd32(header + 8) - start);
        wr32(header + 8, rd32(header + 8) + dest);
        const std::uint32_t length = rd32(header + 4) & 0x7fffffffu;
        set_w32(0xc30, start);
        set_w32(0xc34, length);
        set_w32(0xc38, dest);
        set_w32(0xc24, 0xfffffffeu);
        set_w32(0xc24, 0);  // native: see above
        dest += length + (length & 1);
    }
}

// 0x1D10 (Ax 06 xx): in the selected effect's mixer record, the first entry whose +8 is 0x1C (+0xA its COEF
// offset; the channel's low 2 bits pick one of four groups of 4 coefficients) takes the 4 bytes of value xx (at most
// 0x1E, signed) in the table at 0x4060, each << 7.
void Stckssd::effect_coefficients(std::uint8_t d0, std::uint32_t ch)
{
    std::uint32_t a1;
    if (!mixer_record(a1)) return;
    const std::uint16_t n = std::uint16_t(rd8(a1) - 1);  // a record of no entries runs 0x10000 times (dbf)
    for (std::uint32_t i = 0; i <= n; ++i, a1 += 4) {
        if (rd8(a1 + 8) != 0x1c) continue;
        std::uint32_t reg = 0x700 + rd8(a1 + 0x0a) + std::uint8_t((ch & 3) << 3);
        if (std::int8_t(d0) > 0x1e) return;
        std::uint32_t src = rd32(0x4060) + std::uint8_t(d0 << 2);
        for (int k = 0; k < 4; ++k, reg += 2) set_chip16(reg, std::uint16_t(rd8(src++) << 7));
        return;
    }
}

// 0x1D5E (Ax 08 xx): effect xx: 0x7F none (0x1D9C: 0xEF1 = 0xFF, the DSP cleared); the selected one again: nothing;
// else 0x1D76. D0 goes back to the caller as the 68000 leaves it (0x2034 uses it). False when the driver was reset.
bool Stckssd::effect_select(std::uint32_t& d0)
{
    if (std::uint8_t(d0) == 0x7f) {
        set_w8(0xef1, 0xff);
        dsp_clear();
        return true;
    }
    if (std::uint8_t(d0) == w8(0xef1)) return true;
    return effect_load(d0);
}

// 0x1D76: the effect D0 (table 0x4018, the compare signed): the DSP cleared (0x1DA2), 0xEF1 = D0.b, its program
// loaded (0x05F2), which ends with mixer 0 (0x1DE2). False when the driver was reset.
bool Stckssd::effect_load(std::uint32_t& d0)
{
    const std::uint32_t a2 = rd32(0x4018);
    if (a2 & 0x80000000u) return true;
    if (std::int16_t(std::uint16_t(d0)) > std::int16_t(rd16(a2))) return true;
    const std::uint8_t effect = std::uint8_t(d0);
    const std::uint16_t index = std::uint16_t(d0 << 1);
    d0 = (d0 & 0xffff0000u) | rd16(a2 + 2 + std::uint32_t(std::int32_t(std::int16_t(index))));
    dsp_clear();
    set_w8(0xef1, effect);
    return dsp_load(a2, d0);
}

// 0x05F2: the packed DSP program at A2 + D0 (after its first word, the mixer record offset) into the DSP registers
// from 0x700 on, one code byte at a time: 0x00-0x7F a word (this byte and the next); 0x8n n + 1 zero words (0x8F: the
// next byte + 1); 0x9n the word n; 0xAn 0x1n00; 0xBn 0x200n; 0xCn 0x2000 and 1, 2, 0x11 or 0x12 by n & 3, then
// unless n & 8 the next byte and 0; 0xDn the word n of the table at 0x06A0; 0xEn the next two bytes; 0xFn the end:
// mixer 0 (bra 0x1DE2 with D0 = 0). False when the driver was reset.
bool Stckssd::dsp_load(std::uint32_t a2, std::uint32_t& d0)
{
    a2 += d0;
    std::uint32_t reg = 0x700;
    a2 += 2;
    for (;;) {
        const std::uint8_t code = rd8(a2++);
        if (!(code & 0x80)) {
            set_chip8(reg++, code);
            set_chip8(reg++, rd8(a2++));
            continue;
        }
        const std::uint8_t n = code & 0x0f;
        switch ((code >> 4) & 7) {
        case 0: {  // 0x062C
            std::uint16_t count = n;
            if (n == 0x0f) count = rd8(a2++);
            for (std::uint32_t i = 0; i <= count; ++i, reg += 2) set_chip16(reg, 0);
            break;
        }
        case 1:  // 0x063C
            set_chip16(reg, n);
            reg += 2;
            break;
        case 2:  // 0x0640
            set_chip16(reg, std::uint16_t(0x1000 | n << 8));
            reg += 2;
            break;
        case 3:  // 0x064C
            set_chip16(reg, std::uint16_t(0x2000 | n));
            reg += 2;
            break;
        case 4: {  // 0x0654
            set_chip16(reg, 0x2000);
            reg += 2;
            static constexpr std::uint16_t kWord[4] = {0x0001, 0x0002, 0x0011, 0x0012};
            set_chip16(reg, kWord[n & 3]);
            reg += 2;
            if (!(n & 0x08)) {
                set_chip8(reg++, rd8(a2++));
                set_chip8(reg++, 0);
            }
            break;
        }
        case 5:  // 0x0688
            set_chip16(reg, rd16(0x6a0 + 2 * std::uint32_t(n)));
            reg += 2;
            break;
        case 6:  // 0x0698
            set_chip8(reg++, rd8(a2++));
            set_chip8(reg++, rd8(a2++));
            break;
        default:  // 0x0626
            d0 = 0;
            return mixer_change(d0);
        }
    }
}

// 0x1DE2 (Ax 0B xx): mixer D0 of the selected effect (its last number +4, signed; kept in 0xEF0): each parameter
// entry's words into COEF (+2) and MADRS (+3, plus the record's +2 word with entry bit 5) by its type: 1 one COEF; 2
// ten COEF, seven MADRS; 4 three COEF, two MADRS; 0xE and 0x10 five COEF; 0x1C sixteen COEF; 0x16 38 COEF, one MADRS;
// 0xD two COEF; another type resets the driver (bra 0x0884). Then the effect level 0x407A (0x1B32) and the sends
// (0x1F4E). D0 goes back as the 68000 leaves it. False when the driver was reset.
bool Stckssd::mixer_change(std::uint32_t& d0)
{
    std::uint32_t a1;
    if (!mixer_record(a1)) return true;
    const std::uint32_t record = a1;
    if (std::int8_t(std::uint8_t(d0)) > std::int8_t(rd8(record + 4))) return true;
    set_w8(0xef0, std::uint8_t(d0));
    a1 += std::uint16_t(std::uint16_t(rd8(record) + 2) << 2);
    d0 = std::uint32_t(std::uint16_t(d0)) * rd8(record + 5);
    a1 += d0;
    auto word = [&] {
        const std::uint16_t w = rd16(a1);
        a1 += 2;
        return w;
    };
    const std::uint16_t n = std::uint16_t(rd8(record) - 1);  // no entries: 0x10000 (dbf)
    std::uint32_t e = record;
    for (std::uint32_t i = 0; i <= n; ++i, e += 4) {
        const std::uint8_t type = rd8(e + 8) & 0x1f;
        const std::uint32_t coef = 0x700 + rd8(e + 0x0a);
        const std::uint32_t madrs = 0x780 + rd8(e + 0x0b);
        const std::uint16_t base = (rd8(e + 8) & 0x20) ? rd16(record + 2) : 0;
        switch (type) {
        case 0x01:
            set_chip16(coef, word());
            break;
        case 0x02:
            for (std::uint32_t k = 0; k < 10; ++k) set_chip16(coef + 2 * k, word());
            for (std::uint32_t k = 0; k < 7; ++k) set_chip16(madrs + 2 * k, std::uint16_t(word() + base));
            break;
        case 0x04:
            for (std::uint32_t k = 0; k < 3; ++k) set_chip16(coef + 2 * k, word());
            for (std::uint32_t k = 0; k < 2; ++k) set_chip16(madrs + 2 * k, std::uint16_t(word() + base));
            break;
        case 0x0e:
        case 0x10:
            for (std::uint32_t k = 0; k < 5; ++k) set_chip16(coef + 2 * k, word());
            break;
        case 0x1c:
            for (std::uint32_t k = 0; k < 16; ++k) set_chip16(coef + 2 * k, word());
            break;
        case 0x16:
            for (std::uint32_t k = 0; k < 38; ++k) set_chip16(coef + 2 * k, word());
            set_chip16(madrs, std::uint16_t(word() + base));
            break;
        case 0x0d:
            for (std::uint32_t k = 0; k < 2; ++k) set_chip16(coef + 2 * k, word());
            break;
        default:
            reset();  // 0x1FC8: bra 0x0884, the reset entry with SP reloaded
            return false;
        }
    }
    // 0x1F44
    d0 = rd8(0x407a);
    effect_level(d0);
    d0 = rd16(0x2dea + ((d0 << 1) & 0xff));  // D0 as 0x1B32 leaves it
    mixer_sends(d0);
    return true;
}

// 0x1F4E: the current mixer's (0xEF0) send list into the slots' EFSDL/EFPAN (0xE0 each in mono, 0xEFB); then when
// 0x4078 or 0x4079 is set, slots 14 and 15's sends from them (in mono both (0x4078 & 0xE0) - 0x20). D0 goes back as
// the 68000 leaves it (the last slot * 0x20, its low byte replaced).
void Stckssd::mixer_sends(std::uint32_t& d0)
{
    std::uint32_t a1;
    if (!mixer_record(a1)) return;
    const std::uint32_t record = a1;
    a1 += std::uint16_t(std::uint16_t(rd8(record) + 2) << 2);
    a1 += std::uint32_t(w8(0xef0)) * rd8(record + 5);
    a1 += rd8(record + 6);
    const std::uint16_t n = rd16(a1);
    a1 += 2;
    for (std::uint32_t i = 0; i <= n; ++i) {
        d0 = std::uint32_t(rd8(a1++)) << 5;
        std::uint8_t send = rd8(a1++);
        if (w8(0xefb) != 0) send = 0xe0;
        set_chip8(0x17 + d0, send);
    }
    const std::uint8_t cd = std::uint8_t(rd8(0x4078) | rd8(0x4079));
    d0 = (d0 & 0xffffff00u) | cd;
    if (cd == 0) return;
    if (w8(0xefb) == 0) {
        set_chip8(0x1d7, rd8(0x4078));
        set_chip8(0x1f7, rd8(0x4079));
        return;
    }
    const std::uint8_t mono = std::uint8_t((rd8(0x4078) & 0xe0) - 0x20);
    d0 = (d0 & 0xffffff00u) | mono;
    set_chip8(0x1d7, mono);
    set_chip8(0x1f7, mono);
}

// 0x1FCC: the mixer record of the selected effect (0xEF1): the effect's entry in the table at 0x4018 plus its first
// word. No table or no effect (bit 7): tst.l (SP)+, the caller returns at once (false).
bool Stckssd::mixer_record(std::uint32_t& a1)
{
    a1 = rd32(0x4018);
    if (a1 & 0x80000000u) return false;
    const std::uint8_t effect = w8(0xef1);
    if (effect & 0x80) return false;
    a1 += rd16(a1 + 2 + 2 * std::uint32_t(effect));
    a1 += rd16(a1);
    return true;
}

// 0x1FEE (Ax 0C xx): the PCM stream's levels. Channel 2: the stream volume 0x4041 = 0x7F - xx (0xFF for 0); channel
// 3: the second volume 0x158 = 0x7F - xx (applied unless 0x4041 is 0xFF); both then set TL of slots 0 and 1 to
// (0x4041 * 0x158 * 4) >> 8 in a 16-bit product (0x4041 = 0xFF multiplies by 0xFFFF: ported literally). Other
// channels: the stream's ISEL/IMXL 0x4068.
void Stckssd::stream_command(std::uint8_t d0, std::uint32_t ch)
{
    std::uint32_t d1;
    if (std::uint8_t(ch) == 2) {
        d1 = std::uint8_t(0x7f - d0);
        if (d0 == 0) d1 = 0xffffffffu;
        wr8(0x4041, std::uint8_t(d1));
    } else if (std::uint8_t(ch) == 3) {
        wr8(0x158, std::uint8_t(0x7f - d0));
        d1 = rd8(0x4041);
        if (d1 & 0x80) return;
    } else {
        wr8(0x4068, d0);
        return;
    }
    // 0x2002
    const std::uint16_t scale = std::uint16_t(rd8(0x158) << 2);
    const std::uint16_t tl = std::uint16_t(std::uint16_t(std::uint32_t(std::uint16_t(d1)) * scale) >> 8);
    set_chip8(0x0d, std::uint8_t(tl));
    set_chip8(0x2d, std::uint8_t(tl));
}

// 0x2034 (Ax 07 xx; 0x06E2 with D0 = 0): scene D0 of the table at 0x4014 (the compare signed): the master level
// (0x1BFA into 0xEE9; the channels are not rescaled here), the effect and its mixer (0x1D5E, 0x1DE2: the mixer index
// is kept in 0xEF4 meanwhile), or no effect; the sample set (0x1C3A); then, when the scene has channel records, the
// records outside the priority pool freed and the scene's records copied from the first record on (over any, in use
// or not; their driver halves cleared), each given its level +0xA from +3 and the master level (0xFF in the pool).
void Stckssd::scene(std::uint32_t d0)
{
    std::uint32_t a0 = rd32(0x4014);
    if (std::int16_t(std::uint16_t(d0)) > std::int16_t(rd16(a0))) return;
    a0 += rd16(a0 + 4 + std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(d0 << 1)))));
    std::uint32_t d = rd8(a0++);
    if (!(d & 0x80)) {
        d = std::uint8_t((d << 1) + 1);
        set_w8(0xee9, std::uint8_t(level_scale(d)));
    }
    d = rd8(a0++);  // 0x2058
    set_w8(0xef4, rd8(a0++));
    if (!(d & 0x80)) {
        if (!effect_select(d)) return;
        // 0x206C: move.b into D0: the rest of D0 as 0x1D5E left it goes into 0x1DE2's multiply (ported literally).
        d = (d & 0xffffff00u) | w8(0xef4);
        if (!mixer_change(d)) return;
    } else {
        d = 0x7f;  // 0x207A
        if (!effect_select(d)) return;
    }
    d = rd8(a0++);  // 0x208A
    if (!(d & 0x80)) sample_set(d);
    a0++;  // 0x209C: byte 4 unused
    const std::uint32_t count = rd8(a0++);
    if (count == 0) return;
    for (std::uint32_t a3 = kChannels; a3 < kChannels + 20 * 0x20; a3 += 0x20) {
        if (!(rd8(a3) & 0x01)) wr8(a3, 0);
    }
    std::uint32_t a3 = kChannels;
    for (std::uint32_t i = 0; i < count; ++i) {
        for (int b = 0; b < 16; ++b) wr8(a3++, rd8(a0++));
        for (int b = 0; b < 16; ++b) wr8(a3++, 0);
    }
    std::uint32_t a2 = kChannels;
    for (std::uint32_t i = 0; i < count; ++i, a2 += 0x20) {
        const std::uint16_t master = (rd8(a2) & 0x01) ? 0x00ff : w8(0xee9);
        const std::uint16_t scaled = std::uint16_t(std::uint16_t(std::uint32_t(rd8(a2 + 3)) * master) >> 8);
        std::uint8_t level = std::uint8_t(scaled);
        if (scaled != 0) level = std::uint8_t(level + 1);
        wr8(a2 + 0x0a, level);
    }
}

// 0x2108 (Ax 09 xx): in the selected effect's mixer record, from the third parameter entry on, the first of type
// byte 1 for the event's channel (+1) takes the level word of value xx (the table at 0x2DEA) in its COEF (+2).
void Stckssd::effect_send(std::uint8_t d0, std::uint32_t ch)
{
    std::uint32_t a1;
    if (!mixer_record(a1)) return;
    const std::uint16_t n = std::uint16_t(rd8(a1) - 3);  // fewer than 3 entries: up to 0x10000 (dbf)
    for (std::uint32_t i = 0; i <= n; ++i, a1 += 4) {
        if (rd8(a1 + 0x10) != 0x01 || rd8(a1 + 0x11) != std::uint8_t(ch & 0x0f)) continue;
        set_chip16(0x700 + rd8(a1 + 0x12), rd16(0x2dea + std::uint8_t(d0 << 1)));
        return;
    }
}

// 0x2148 (Ax 0A xx): in stereo, EFPAN of the slot numbered by the event's channel from the pan code of xx (0x176A).
void Stckssd::effect_pan(std::uint8_t d0, std::uint32_t ch)
{
    if (w8(0xefb) != 0) return;
    const std::uint32_t reg = ((ch & 0x0f) << 5) + 0x17;
    set_chip8(reg, chip8(reg) & 0xe0);
    set_chip8(reg, chip8(reg) | pan_code(d0));
}

// 0x21BC (A0 00 0A): faster: the tempo fraction 0x154 up by 2 (wrapping to 0 makes it 0xFE), or while track 0 is
// held back (0xEDC) the hold 0x154 down by 1, released at 0.
void Stckssd::tempo_up()
{
    if (w8(0xedc) == 0) {
        set_w8(0x154, std::uint8_t(w8(0x154) + 2));
        if (w8(0x154) == 0) set_w8(0x154, 0xfe);
        return;
    }
    set_w8(0x154, std::uint8_t(w8(0x154) - 1));
    if (w8(0x154) == 0) set_w8(0xedc, 0);
}

// 0x21DC (A0 00 0B): slower: the fraction 0x154 down by 2, from 0 into a hold of 1 (0xEDC = 1); a hold up by 1, at
// most 0x80.
void Stckssd::tempo_down()
{
    if (w8(0xedc) == 0) {
        if (w8(0x154) != 0) {
            set_w8(0x154, std::uint8_t(w8(0x154) - 2));
            return;
        }
        set_w8(0x154, 1);
        set_w8(0xedc, 1);
        return;
    }
    set_w8(0x154, std::uint8_t(w8(0x154) + 1));
    if (!(w8(0x154) & 0x80)) return;
    set_w8(0x154, 0x80);
    set_w8(0xedc, 1);
}

// 0x220A / 0x2226 (A0 00 08 / 09): the transpose (+4) of every channel record outside the priority pool, by +1 / -1.
void Stckssd::transpose_all(std::uint8_t step)
{
    for (std::uint32_t a1 = kChannels; a1 < kChannels + 20 * 0x20; a1 += 0x20) {
        if (!(rd8(a1) & 0x01)) wr8(a1 + 4, std::uint8_t(rd8(a1 + 4) + step));
    }
}

// 0x222A (A0 00 0E): the PCM stream armed: slot 0 (and 1 for stereo) keyed off, the two 'sega' sentinels at the end
// of the stream buffer for the SH-2 to overwrite, 0x4040 bit 6 (0x04DE starts the stream), 0x4044 cleared.
void Stckssd::stream_arm()
{
    set_chip8(0x00, 0x10);
    if (rd8(0x4040) & 0x02) set_chip8(0x20, 0x10);
    wr32(0x6fffc, 0x73656761);
    wr32(0x6fff8, 0x73656761);
    wr8(0x4040, rd8(0x4040) | 0x40);
    wr16(0x4044, 0);
}

// 0x225C (A0 00 10): every voice of a streamed sample (+2 bit 2) released.
void Stckssd::streams_release()
{
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (rd8(a4 + 2) & 0x04) release(a4);
    }
}

// 0x227E (A0 00 01; 0x2278 for A0 00 05): everything stopped: unless byte 3 is 0x80, the note sets (0x23C2) and all
// eight tracks cleared; every voice released but the PCM stream's (+0x1F bit 7); the voice counts 0xEE0-0xEE3 and
// the channels' bends cleared, every pedal up; the effect loaded again (0x1D76 with 0xEF1).
void Stckssd::stop_all(std::uint32_t a3)
{
    set_w8(kGuard, w8(kGuard) | 0x10);
    if (rd8(a3) != 0x80) {
        note_sets_clear();
        for (std::uint32_t o = 0; o < 0x80; ++o) wr8(kTracks + o, 0);
    }
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (rd8(a4 + 2) != 0 && !(rd8(a4 + 0x1f) & 0x80)) release(a4);
    }
    set_w32(0xee0, 0);
    for (std::uint32_t o = 0x160; o < 0x180; ++o) set_w8(o, 0);
    for (std::uint32_t a4 = kChannels; a4 < kChannels + 20 * 0x20; a4 += 0x20) wr8(a4, rd8(a4) & 0xbf);
    std::uint32_t d0 = w8(0xef1);
    if (!effect_load(d0)) return;
    set_w8(kGuard, w8(kGuard) & 0xef);
}

// 0x22FA (A0 00 02): the song stopped: unless byte 3 is 0x80, track 0 cleared; every voice outside the priority pool
// (+9 bit 7) released with its channel's bend and LFO reset (0x239C); every pedal up; the master level applied again
// (0x1B86).
void Stckssd::stop_song(std::uint32_t a3)
{
    set_w8(kGuard, w8(kGuard) | 0x10);
    if (rd8(a3) != 0x80) {
        for (std::uint32_t o = 0; o < 0x10; ++o) wr8(kTracks + o, 0);
    }
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (rd8(a4 + 2) == 0 || (rd8(a4 + 9) & 0x80)) continue;
        voice_controls_reset(a4);
        release(a4);
    }
    for (std::uint32_t a4 = kChannels; a4 < kChannels + 20 * 0x20; a4 += 0x20) wr8(a4, rd8(a4) & 0xbf);
    level_apply(w8(0xee9));
    set_w8(kGuard, w8(kGuard) & 0xef);
}

// 0x2358 (A0 00 03): the sequences stopped: unless byte 3 is 0x80, the note sets cleared (0x23C2); tracks 1-7
// cleared; every voice of the priority pool (+2 bit 3) but the PCM stream's released with 0x239C.
void Stckssd::stop_sequences(std::uint32_t a3)
{
    set_w8(kGuard, w8(kGuard) | 0x10);
    if (rd8(a3) != 0x80) note_sets_clear();
    for (std::uint32_t o = 0x10; o < 0x80; ++o) wr8(kTracks + o, 0);
    for (std::uint32_t a4 = kVoices; a4 < kVoices + 32 * 0x20; a4 += 0x20) {
        if (!(rd8(a4 + 2) & 0x08) || (rd8(a4 + 0x1f) & 0x80)) continue;
        voice_controls_reset(a4);
        release(a4);
    }
    set_w8(kGuard, w8(kGuard) & 0xef);
}

// 0x239C: for a voice of a MIDI channel (+4, bit 7: none), the channel's bend word cleared and its channel record's
// (+3) LFO word cut to & 0x7F18.
void Stckssd::voice_controls_reset(std::uint32_t a4)
{
    const std::uint8_t ch = rd8(a4 + 4);
    if (ch & 0x80) return;
    set_w16(0x160 + 2 * std::uint32_t(ch), 0);
    const std::uint32_t record = kChannels + (std::uint32_t(rd8(a4 + 3)) << 5);
    wr16(record + 8, rd16(record + 8) & 0x7f18);
}

// 0x23C2: with a note set table, the first 8 note set records' playing masks and 0xEFC cleared.
void Stckssd::note_sets_clear()
{
    if (rd32(0x403c) & 0x80000000u) return;
    for (std::uint32_t i = 0; i < 8; ++i) wr8(kNoteSets + 0x10 * i, 0);
    set_w8(0xefc, 0);
}

// 0x23DE (A0 00 06): stereo: a stereo PCM stream's slots panned left and right; the sends again (0x1F4E).
void Stckssd::stereo()
{
    if (rd8(0x4040) != 0 && (rd8(0x4040) & 0x02)) {
        set_chip8(0x16, 0xcf);
        set_chip8(0x36, 0xdf);
    }
    set_w8(0xefb, 0);
    std::uint32_t d0 = 0;  // D0 is the table word here; 0x1F4E's result is not used
    mixer_sends(d0);
}

// 0x2400 (A0 00 07): mono: a stereo PCM stream's slots centred; the sends again (0x1F4E).
void Stckssd::mono()
{
    if (rd8(0x4040) != 0 && (rd8(0x4040) & 0x02)) {
        set_chip8(0x16, 0xc0);
        set_chip8(0x36, 0xc0);
    }
    set_w8(0xefb, 1);
    std::uint32_t d0 = 0;
    mixer_sends(d0);
}

// 0x2424 (A0 00 04): pause / resume. Pause (0xED7 = 0): the fade-out held (0xEEB into 0xEEF), every slot's input
// set to zero (SSCTL bit 1, slot byte 0 bit 0), track 0 stopped (0xED7 = 0x80 if it played, else 0x10), and the
// bank's pause event 0x4074 posted. Resume: track 0 back if it played, the fade-out back, slot byte 0 & 0x1E, the
// resume event 0x4076 posted. Each event goes into the ring as A0, the word's high byte, its low byte, 0 (0x2460:
// the ring write inline, as post()).
void Stckssd::pause_toggle()
{
    std::uint32_t d0;
    if (w8(0xed7) == 0) {
        set_w8(0xeef, w8(0xeeb));
        set_w8(0xeeb, 0);
        for (std::uint32_t s = 0; s < 32; ++s) set_chip8(0x20 * s, chip8(0x20 * s) | 0x01);
        set_w8(0xed7, 0x80);
        const bool played = (w8(0x300) & 0x80) != 0;
        set_w8(0x300, w8(0x300) & 0x7f);
        if (!played) set_w8(0xed7, 0x10);
        d0 = rd16(0x4074);
    } else {
        if (w8(0xed7) & 0x80) set_w8(0x300, w8(0x300) | 0x80);
        set_w8(0xed7, 0);
        set_w8(0xeeb, w8(0xeef));
        for (std::uint32_t s = 0; s < 32; ++s) set_chip8(0x20 * s, chip8(0x20 * s) & 0x1e);
        d0 = rd16(0x4076);
    }
    post((d0 << 8) | 0xa0000000u);
    set_w8(kGuard, w8(kGuard) & 0xef);
}

// 0x2938 (Ax 60-FF xx): the note set record of the event's channel (A0 = A6+0x380 + channel * 0x10; 0xECF = channel
// * 0x10), by byte 1 & 7: 0 play value xx, 1 pan, 2 IMXL, 3 ISEL, 4 select note set xx, 5 level; 6 and 7 nothing.
// Nothing without a note set table (0x403C).
void Stckssd::note_set_command(std::uint32_t a3, std::uint32_t ch, std::uint8_t byte1)
{
    if (rd32(0x403c) & 0x80000000u) return;
    const std::uint16_t d5 = std::uint16_t((ch & 0x0f) << 4);
    const std::uint32_t a0 = kNoteSets + d5;
    set_w8(0xecf, std::uint8_t(d5));
    switch (byte1 & 7) {
    case 0: note_set_play(a0, a3); return;   // 0x2980
    case 1: note_set_pan(a0, rd8(a3)); return;  // 0x2C08
    case 2: {                                // 0x2C48: IMXL, at most 7
        std::uint8_t v = rd8(a3);
        if (v >= 7) v = 7;
        note_set_input(a0, v, 0x78);
        return;
    }
    case 3:                                  // 0x2C8E: ISEL
        note_set_input(a0, std::uint8_t((rd8(a3) & 0x0f) << 3), 0x07);
        return;
    case 4: note_set_select(a0, rd8(a3)); return;  // 0x2C9C
    case 5: note_set_level(a0, rd8(a3)); return;   // 0x2CD6
    default: return;                         // 0x297A
    }
}

// 0x2980: value xx (A3 at byte 2) on the record's note set: 0 keys off every playing entry (0x2BEE). Else for each
// entry (0x1E bytes; +2 bit 7: off): outside its range (+2 unsigned, +3 signed) a playing entry is keyed off
// (0x2BC8); inside, a playing entry follows the value (0x2B4C), another starts: its sample (banks 0-4, as 0x0CE6 but
// with the slips below), a voice of the priority pool when 0x407C allows (0x1156), the slot set up from the entry
// and the record, and the sample keyed (0x0F4A); a one-shot is not kept in the playing mask.
void Stckssd::note_set_play(std::uint32_t a0, std::uint32_t a3)
{
    std::uint16_t d0 = rd8(a0 + 1);
    std::uint32_t a2 = rd32(0x403c);
    if (std::int16_t(d0) > std::int16_t(rd16(a2))) return;
    d0 = std::uint16_t(d0 << 2);
    a2 = rd32(a2 + 2 + d0);
    if (a2 & 0x80000000u) return;
    // D0.w: the note set * 4's high byte stays above the value (it reaches 0x2B4C's multiplies: ported literally).
    d0 = std::uint16_t((d0 & 0xff00) | rd8(a3));
    const std::uint8_t value = std::uint8_t(d0);
    const std::uint16_t count = rd16(a2);
    a2 += 4;
    if (value == 0) {
        // 0x2BEE
        for (std::uint32_t e = 0; e <= count; ++e) {
            if (rd8(a0) & (1u << (e & 7))) note_set_off(a0, e);
        }
        return;
    }
    std::uint32_t last_bank = a3 + 1;  // A3: the event's byte 3 (later entries leave other values; see below)
    std::uint16_t entry = 0;
    for (std::uint32_t n = 0; n <= count; ++n, a2 += 0x1e, entry = std::uint16_t(entry + 1)) {
        const std::uint8_t bit = std::uint8_t(1u << (entry & 7));  // btst Dn on memory: the bit number mod 8
        const std::uint8_t low = rd8(a2 + 2);
        if (low & 0x80) continue;
        if (value < low || std::int8_t(value) > std::int8_t(rd8(a2 + 3))) {
            if (rd8(a0) & bit) note_set_off(a0, entry);  // 0x2B38 / 0x2B32
            continue;
        }
        if (rd8(a0) & bit) {
            const std::uint32_t a4 = kVoices + (std::uint32_t(rd8(entry_voice_byte(a0, entry)) & 0x1f) << 5);
            note_set_voice(a0, a2, a4, rd16(a4), d0);
            continue;
        }
        // 0x29E6: the sample's bank. Bank 0 (0x4000) holds numbers up to its +2 (signed) and is the base 0 (0xEC8 =
        // 0); banks 1 and 2 (0x4004, 0x4008) numbers from +0 (unsigned) to +2 (signed). For banks 3 and 4 (0x400C,
        // 0x4010) the 68000 compares D1.w, not the number, and loads the bank into A1 while 0x2A4C takes A3, the last
        // of banks 0-2 present (or A3 as left before): ported with the number (D1 is not tracked) and A3. The game's
        // banks have 0x400C = 0x4010 = -1, so this does not run. No bank: the event ends (0x2A46).
        set_w32(0xec8, 0);
        const std::uint16_t number = rd16(a2);
        bool found = false, base0 = false;
        std::uint32_t p = rd32(0x4000);
        if (!(p & 0x80000000u)) {
            last_bank = p;
            if (std::int16_t(number) <= std::int16_t(rd16(p + 2))) found = base0 = true;
        }
        for (std::uint32_t q = 0x4004; q <= 0x4008 && !found; q += 4) {
            p = rd32(q);
            if (p & 0x80000000u) continue;
            last_bank = p;
            if (number >= rd16(p) && std::int16_t(number) <= std::int16_t(rd16(p + 2))) found = true;
        }
        for (std::uint32_t q = 0x400c; q <= 0x4010 && !found; q += 4) {
            p = rd32(q);
            if (p & 0x80000000u) continue;
            if (number >= rd16(p) && std::int16_t(number) <= std::int16_t(rd16(p + 2))) found = true;
        }
        if (!found) return;
        if (!base0) set_w32(0xec8, last_bank);  // 0x2A4C
        // 0x2A50
        const std::uint32_t header =
            last_bank + 4 + std::uint32_t(std::uint16_t(number - rd16(last_bank))) * 12;
        set_w32(0xed0, header);
        set_w8(0xed6, rd8(header));
        if (std::int8_t(rd8(0x407c)) <= std::int8_t(w8(0xee1))) continue;
        std::uint32_t a4;
        if (!allocate_voice(a4)) {
            // 0x2A70 pushed D7.w, D6.w and D0.w before bsr 0x1156; a steal that finds no voice (0x11A8, reached by a
            // branch from 0x1156) returns with tst.l (SP)+; rts, which drops 0x2A74's return address and returns to
            // the long made of the pushed D0.w and D6.w: address (value << 16) | entry on the 24-bit bus. An odd
            // entry is an address error (vector 3, 0x087E: the reset); an even one runs sound RAM (sample data) at
            // that address, which ends in an exception (reset) or worse. Ported as the reset; the event ends.
            reset();
            return;
        }
        // 0x2A7C
        wr8(a4 + 2, 0x08);
        const std::uint32_t slot = rd16(a4);
        set_chip8(slot + 0x00, 0x10);
        wr8(entry_voice_byte(a0, entry), std::uint8_t(std::uint16_t(slot) >> 5));
        wr8(a0, rd8(a0) | bit);
        wr8(a4 + 5, std::uint8_t(entry));
        wr8(a4 + 6, w8(0xecf));
        wr8(a4 + 4, 0xff);
        wr8(a4 + 9, w8(0xee1));
        wr8(a4 + 9, rd8(a4 + 9) | 0x80);
        set_w8(0xee1, std::uint8_t(w8(0xee1) + 1));
        if (w8(0xed6) == 0) set_w8(0xee3, std::uint8_t(w8(0xee3) + 1));
        note_set_voice(a0, a2, a4, slot, d0);  // 0x2AC2
        const std::uint16_t rate = w16(0xede);  // D2.w for 0x0F4A: the pitch word 0x2B4C left
        set_chip8(slot + 0x0c, 0);
        set_chip16(slot + 0x0e, 0);
        set_chip16(slot + 0x12, 0);
        set_chip8(slot + 0x15, rd8(a0 + 3));
        const std::uint8_t pan = rd8(a2 + 4);
        set_chip8(slot + 0x16, pan);
        wr8(a0 + 2, pan);
        // 0x2AEC: AR from +5's high nibble (* 2 + 1, the word's low bits), RR from its low nibble; the release
        // time +0xC from the table at 0x106A by RR.
        const std::uint8_t rates = rd8(a2 + 5);
        set_chip16(slot + 0x08, std::uint8_t(((rates & 0xf0) >> 3) + 1));
        const std::uint8_t rr = std::uint8_t(((rates & 0x0f) << 1) + 1);
        set_chip16(slot + 0x0a, rr);
        wr16(a4 + 0x0c, rd16(0x106a + (std::uint32_t(rr) << 1)));
        const std::uint32_t sample = w32(0xed0);
        if (!(rd8(sample + 4) & 0x80)) wr8(a0, std::uint8_t(rd8(a0) & ~bit));
        if (!start_sample(a0, sample, a4, slot, rate)) return;  // 0x2B28; the driver was reset
    }
}

// 0x2B4C: a note set voice following value D0.b: the level from the entry's four points (below a point's bound
// (signed): (value - the previous bound) * the point's slope >> 8 + the previous level; the first point's previous
// bound and level are the entry's +2 and +3; above all, the last level) into the voice's +8; TL from the velocity
// curve 0 (0x4028) at level / 2 and the record's level (+5); the pitch word (value * the slope +0x1C, signed, >> 8,
// + the base +0x16) into 0xEDE and the slot's OCT/FNS (octave = word >> 10, + 8). D0.w's high byte (left from the
// note set number) goes into the multiplies and the curve index: ported literally.
void Stckssd::note_set_voice(std::uint32_t a0, std::uint32_t a2, std::uint32_t a4, std::uint32_t slot, std::uint16_t d0)
{
    std::uint32_t point = a2 + 6;
    std::uint16_t level = 0;
    bool below = false;
    for (int i = 0; i < 4; ++i, point += 4) {
        if (!(std::int8_t(std::uint8_t(d0)) < std::int8_t(rd8(point)))) continue;
        const std::uint16_t x = std::uint16_t((d0 & 0xff00) | std::uint8_t(std::uint8_t(d0) - rd8(point - 4)));
        const std::uint16_t w = std::uint16_t(std::uint16_t(std::uint32_t(x) * rd16(point + 2)) >> 8);
        level = std::uint16_t((w & 0xff00) | std::uint8_t(std::uint8_t(w) + rd8(point - 3)));
        below = true;
        break;
    }
    if (!below) level = std::uint16_t((d0 & 0xff00) | rd8(point - 3));
    wr8(a4 + 8, std::uint8_t(level));
    // 0x2B7A
    level = std::uint16_t((level & 0xff00) | (std::uint8_t(level) >> 1));
    std::uint32_t curve = rd32(0x4028);
    curve += std::uint32_t(std::int32_t(std::int16_t(rd16(curve + 2))));
    level = std::uint16_t((level & 0xff00) | rd8(curve + std::uint32_t(std::int32_t(std::int16_t(level)))));
    const std::uint32_t product = (std::uint32_t(rd8(a0 + 5)) * level) >> 8;
    const std::uint8_t tl = std::uint8_t(std::uint8_t(~std::uint8_t(product + 1)) >> 1);
    set_chip8(slot + 0x0d, tl);
    // 0x2B9C
    const std::int32_t bent = std::int32_t(std::int16_t(d0)) * std::int32_t(std::int16_t(rd16(a2 + 0x1c)));
    const std::uint16_t pitch = std::uint16_t((std::uint32_t(bent) >> 8) + rd16(a2 + 0x16));
    set_w16(0xede, pitch);
    const std::uint16_t octave = std::uint16_t((std::uint16_t(pitch << 1) + 0x4000) & 0x7800);
    set_chip16(slot + 0x10, std::uint16_t((pitch & 0x3ff) | octave));
}

// 0x2BC8: entry D6's voice keyed off (its record index is also its slot: voice i drives slot i), its countdown set
// to the release time (+0xE = +0xC; timer C releases it), the entry's bit cleared.
void Stckssd::note_set_off(std::uint32_t a0, std::uint32_t entry)
{
    const std::uint32_t offset = std::uint32_t(rd8(entry_voice_byte(a0, entry)) & 0x1f) << 5;
    set_chip8(offset + 0x00, 0x10);
    const std::uint32_t a4 = kVoices + offset;
    wr8(a4 + 2, rd8(a4 + 2) | 0x01);
    wr8(a0, std::uint8_t(rd8(a0) & ~(1u << (entry & 7))));
    wr16(a4 + 0x0e, rd16(a4 + 0x0c));
}

// 0x2C08: the record's DIPAN (+2 bits 4-0) from the pan code of xx (0x176A); +2 into the playing entries' slots.
void Stckssd::note_set_pan(std::uint32_t a0, std::uint8_t d0)
{
    wr8(a0 + 2, std::uint8_t((rd8(a0 + 2) & 0xe0) | pan_code(d0)));
    const std::uint8_t pan = rd8(a0 + 2);
    for (std::uint32_t e = 0; e < 8; ++e) {
        if (!(rd8(a0) & (1u << e))) continue;
        const std::uint32_t slot = rd16(kVoices + (std::uint32_t(rd8(a0 + 8 + e) & 0x1f) << 5));
        set_chip8(slot + 0x16, pan);
    }
}

// 0x2C56: the record's ISEL/IMXL byte (+3): the bits in `keep` kept, D0 ORed; into the playing entries' slots.
void Stckssd::note_set_input(std::uint32_t a0, std::uint8_t d0, std::uint8_t keep)
{
    const std::uint8_t input = std::uint8_t((rd8(a0 + 3) & keep) | d0);
    wr8(a0 + 3, input);
    for (std::uint32_t e = 0; e < 8; ++e) {
        if (!(rd8(a0) & (1u << e))) continue;
        const std::uint32_t slot = rd16(kVoices + (std::uint32_t(rd8(a0 + 8 + e) & 0x1f) << 5));
        set_chip8(slot + 0x15, input);
    }
}

// 0x2C9C: while no entry plays, note set xx (at most the table's last, signed) for the record: +1, +2 = 0, and from
// the set (when present) +3 and +4 from its +2 and +3, +5 = 0xFF.
void Stckssd::note_set_select(std::uint32_t a0, std::uint8_t d0)
{
    if (rd8(a0) != 0) return;
    std::uint32_t a2 = rd32(0x403c);
    if (std::int16_t(std::uint16_t(d0)) > std::int16_t(rd16(a2))) return;
    wr8(a0 + 1, d0);
    wr8(a0 + 2, 0);
    a2 = rd32(a2 + 2 + (std::uint32_t(d0) << 2));
    if (a2 & 0x80000000u) return;
    wr8(a0 + 3, rd8(a2 + 2));
    wr8(a0 + 4, rd8(a2 + 3));
    wr8(a0 + 5, 0xff);
}

// 0x2CD6: the record's level +5 = xx * 2 + 1; the playing entries' TL from the velocity curve 0 at their level / 2.
void Stckssd::note_set_level(std::uint32_t a0, std::uint8_t d0)
{
    const std::uint8_t level = std::uint8_t((d0 << 1) + 1);
    wr8(a0 + 5, level);
    for (std::uint32_t e = 0; e < 8; ++e) {
        if (!(rd8(a0) & (1u << e))) continue;
        const std::uint32_t a4 = kVoices + (std::uint32_t(rd8(a0 + 8 + e) & 0x1f) << 5);
        const std::uint32_t slot = rd16(a4);
        std::uint32_t curve = rd32(0x4028);
        curve += std::uint32_t(std::int32_t(std::int16_t(rd16(curve + 2))));
        const std::uint16_t velocity = rd8(curve + (rd8(a4 + 8) >> 1));
        const std::uint32_t product = (std::uint32_t(velocity) * level) >> 8;
        const std::uint8_t tl = std::uint8_t(std::uint8_t(~std::uint8_t(product + 1)) >> 1);
        set_chip8(slot + 0x0d, tl);
    }
}

}  // namespace spe::snd
