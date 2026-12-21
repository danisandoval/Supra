// STCKSD's reset, main loop, timers, event ring, release and sequencer (68000 0x0420-0x0A86, 0x1B32, 0x1DA2,
// 0x24FA-0x2936; docs/decisions/0005-sound-driver-stckssd.md).
#include "snd/stckssd.h"

#include <cstring>

namespace spe::snd {

namespace {
constexpr std::uint32_t kVoices = 0x3400;    // A6+0x400: 32 voice records of 0x20 bytes (+0 the slot offset)
constexpr std::uint32_t kTracks = 0x3300;    // A6+0x300: 8 sequence tracks of 0x10 bytes
constexpr std::uint32_t kRing = 0x3800;      // A6+0x800: the event ring (0x400 bytes)
constexpr std::uint32_t kCommand = 0xc20;    // A6+: the SH-2's command word (sound RAM 0x3C20)
constexpr std::uint32_t kGuard = 0xc3e;      // A6+: bit 0 timer B, 1 timer C, 2 timer A at work; 4 quiesce; 0x10 notes
constexpr std::uint32_t kRingWrite = 0xec4, kRingRead = 0xec6, kRingCount = 0xecc;  // A6+
constexpr std::uint32_t kReady = 0xefe;      // A6+: the transfer handshake word (sound RAM 0x3EFE)
constexpr std::uint16_t kTimerA = 0x418, kTimerB = 0x41a, kTimerC = 0x41c, kSciEnable = 0x41e, kSciAck = 0x422;
constexpr std::uint16_t kEnable[3] = {0x0040, 0x0080, 0x0100};  // SCIEB bits of timers A, B, C
// 0x05DE: the chip's timer and interrupt registers 0x418-0x42B as the reset writes them: TIMA, TIMB, TIMC, SCIEB,
// SCIPD, SCIRE, SCILV0-2 (timer A level 3 = vec_1b; timers B and C level 2 = vec_1a), MCIEB.
constexpr std::uint16_t kTimerInit[10] = {0x00ce, 0x00a0, 0x03c6, 0x01c8, 0x0000, 0x01c8, 0x0041, 0x00c0, 0x0008, 0x0020};
}  // namespace

bool Stckssd::recognise(const std::uint8_t* ram)
{
    return std::memcmp(ram + 0x400, "Ver3.4.4|", 9) == 0 && std::memcmp(ram + 0x412, "StV&Sat byHiroF", 15) == 0;
}

std::uint16_t Stckssd::rd16(std::uint32_t a) const
{
    return std::uint16_t(rd8(a) << 8 | rd8(a + 1));
}

std::uint32_t Stckssd::rd32(std::uint32_t a) const
{
    return std::uint32_t(rd16(a)) << 16 | rd16(a + 2);
}

void Stckssd::wr16(std::uint32_t a, std::uint16_t v)
{
    wr8(a, std::uint8_t(v >> 8));
    wr8(a + 1, std::uint8_t(v));
}

void Stckssd::wr32(std::uint32_t a, std::uint32_t v)
{
    wr16(a, std::uint16_t(v >> 16));
    wr16(a + 2, std::uint16_t(v));
}

// 0x0420: the reset entry. (0x046E/0x05C0: the development station's build, 0x407F = 4, is not modelled.)
void Stckssd::reset()
{
    set_chip8(0x401, 0);
    set_chip16(0x400, 0x0300);
    set_chip16(0x402, 0x0138);
    work_clear();
    set_w16(0xc2a, 0x4f4b);  // "OK": the SH-2 waits for it after the load
    dsp_clear();
    slots_init();
    voices_init();
    bank_init();
    set_chip8(0x401, 0x0f);  // MVOL 15
    set_w8(0x156, 0xff);
    wr8(0x158, 0x40);
    for (std::uint32_t& c : timer_count_) c = 0;
    parked_ = false;
}

// 0x06D2: the work area from A6+0x150 to A6+0xEFF.
void Stckssd::work_clear()
{
    for (std::uint32_t o = 0x150; o < 0x150 + 4 * 0x36c; ++o) set_w8(o, 0);
}

// 0x06C0: the effect send level and pan (byte 0x17) of slots 0-17: the DSP returns and the CD-DA inputs off.
void Stckssd::sends_clear()
{
    for (std::uint32_t s = 0; s < 18; ++s) set_chip8(0x20 * s + 0x17, 0);
}

// 0x1DA2: sends off, the DSP's registers 0x700-0xBFF cleared, the DSP ring 0x70000-0x7FFFF filled with 0x6000.
void Stckssd::dsp_clear()
{
    sends_clear();
    for (std::uint32_t r = 0x700; r < 0xc00; r += 4) set_chip32(r, 0);
    for (std::uint32_t a = 0x70000; a < 0x80000; a += 4) wr32(a, 0x60006000);
}

// 0x0566: each slot's input select stepped through 0-15 (IMXL 0), rates and TL 0xFF, the slot keyed off; then the
// timers and interrupt registers. (The four reads of MIBUF, 0x405, that empty the MIDI input are not modelled.)
void Stckssd::slots_init()
{
    for (std::uint32_t s = 0; s < 32; ++s) {
        const std::uint32_t r = 0x20 * s;
        for (std::uint32_t i = 0; i < 16; ++i) set_chip8(r + 0x15, std::uint8_t(8 * i));
        set_chip32(r + 0x0c, 0);
        set_chip32(r + 0x12, 0);
        set_chip8(r + 0x0b, 0xff);
        set_chip8(r + 0x0d, 0xff);
        set_chip8(r + 0x00, 0x10);
    }
    for (std::uint32_t i = 0; i < 10; ++i) set_chip16(0x418 + 2 * i, kTimerInit[i]);
    set_w8(0xef9, 1);
}

// 0x0844: voice record i drives slot i; the voice-limit mask 0xFFFFFFFF >> (0x407D); channel level 0x40, bank 0x7F,
// no effect selected (0xEF1 = 0xFF).
void Stckssd::voices_init()
{
    for (std::uint32_t i = 0; i < 32; ++i) wr16(kVoices + 0x20 * i, std::uint16_t(0x20 * i));
    set_w32(0xed8, rd8(0x407d) >= 32 ? 0 : 0xffffffffu >> rd8(0x407d));
    set_w8(0xc2e, 0x40);
    set_w8(0xc3d, 0x7f);
    set_w8(0xef1, 0xff);
}

// 0x06E2: the bank's defaults. The note masks at A6+0x380 (8 records of 16 bytes) from the lists at 0x4024 and
// 0x403C; the PCM stream slots when the bank has a stream (0x4040); the channel table's last records (A6+0xC40, the
// table at 0x4014's header); voices from 0x3400; then the bank's scene 0 (0x2034).
void Stckssd::bank_init()
{
    for (std::uint32_t o = 0x380; o < 0x400; ++o) set_w8(o, 0);
    const std::uint32_t notes = rd32(0x403c);
    if (!(notes & 0x80000000u)) {
        std::uint32_t a2 = 0x3380, a1 = rd32(0x4024);
        for (int i = 0; i < 8; ++i, a2 += 0x10) {
            const std::uint8_t d0 = rd8(a1++);
            if (d0 & 0x80) continue;
            wr8(a2 + 1, d0);
            const std::uint32_t a4 = rd32(notes + 2 + 4 * std::uint32_t(d0));
            if (a4 & 0x80000000u) continue;
            wr8(a2 + 3, rd8(a4 + 2));
            wr8(a2 + 4, rd8(a4 + 3));
            wr8(a2 + 5, 0xff);
        }
    }
    if (rd8(0x4040) != 0) {
        // 0x0736: the stream's slots (0, and 1 for stereo): key off with loop, 8-bit unless 0x4040 bit 0, the
        // stream's start address (0x4048 / 0x404C), loop end 0x4046, rates 0x1F, TL from 0x4041; then the ring's two
        // 'sega' sentinels the SH-2 overwrites.
        std::uint32_t d0 = 0x10200000;
        if (!(rd8(0x4040) & 0x01)) d0 |= 0x00100000;
        const std::uint32_t d1 = 0x001f001f, d3 = rd16(0x4046);
        const std::uint32_t a1 = kVoices;
        set_w8(0xee1, std::uint8_t(w8(0xee1) + 1));
        wr8(a1 + 0x02, 0x48);
        wr8(a1 + 0x1f, 0x80);
        wr8(a1 + 0x04, 0xff);
        wr8(a1 + 0x09, 0x80);
        set_chip32(0x00, d0 | rd32(0x4048));
        set_chip32(0x04, d3);
        set_chip32(0x08, d1);
        set_chip8(0x0c, 0);
        set_chip8(0x0d, rd8(0x4041));
        set_chip16(0x0e, 0);
        set_chip16(0x12, 0);
        if (rd8(0x4040) & 0x02) {
            set_w8(0xee1, std::uint8_t(w8(0xee1) + 1));
            wr8(a1 + 0x22, 0x48);
            wr8(a1 + 0x3f, 0x80);
            wr8(a1 + 0x24, 0xff);
            wr8(a1 + 0x29, 0x80);
            set_chip32(0x20, d0 | rd32(0x404c));
            set_chip32(0x24, d3);
            set_chip32(0x28, d1);
            set_chip8(0x2c, 0);
            set_chip8(0x2d, rd8(0x4041));
            set_chip16(0x2e, 0);
            set_chip16(0x32, 0);
        }
        set_chip8(0x408, 0);
        wr32(0x6fffc, 0x73656761);
        wr32(0x6fff8, 0x73656761);
    }
    // 0x07F4: the fixed channel records at the end of the channel table (20 of 0x20 bytes at A6+0xC40).
    std::uint32_t a1 = rd32(0x4014);
    a1 += rd16(a1 + 2);
    const std::uint32_t n = rd16(a1);
    a1 += 2;
    if (n != 0) {
        std::uint32_t a2 = 0x3c40 + std::uint32_t(0x280 - std::uint16_t(n << 5));
        for (std::uint32_t i = 0; i < n; ++i) {
            for (int b = 0; b < 16; ++b) wr8(a2++, rd8(a1++));
            for (int b = 0; b < 16; ++b) wr8(a2++, 0);
        }
    }
    set_w32(0xee4, kVoices);
    set_w8(0xee9, 0xff);
    scene(0);
}

// 0x04AC: the main loop, as far as one call goes: one event a pass, the PCM stream check, and the transfer
// handshake (0x04BC): when the SH-2 has asked for a transfer (0x3EFE non-zero, set by command A0 00 05) and no voice
// is counted in 0xEE0/0xEE1, the driver writes 0xFFFF and waits until the SH-2 clears the word; then the bank's
// defaults again (0x06E2), since the transfer replaced the bank.
void Stckssd::main_loop()
{
    if (parked_) {
        if (w16(kReady) != 0) return;
        parked_ = false;
        bank_init();
    }
    for (;;) {
        const bool took = dispatch();
        if (rd8(0x4040) != 0) pcm_stream_check();
        if (w16(kReady) != 0 && std::uint8_t(w8(0xee0) + w8(0xee1)) == 0) {
            set_w16(kReady, 0xffff);
            parked_ = true;
            return;
        }
        if (!took) return;
    }
}

void Stckssd::service()
{
    take_command();
    main_loop();
}

// 0x08F6-0x092C (timer B): when no timer A or main-loop work is in progress (0xC3E bits 2 and 3), a command word
// with a non-zero low byte goes into the ring and the word is cleared.
void Stckssd::take_command()
{
    if (w8(kGuard) & 0x0c) return;
    const std::uint32_t command = w32(kCommand);
    if ((command & 0xff) == 0) return;
    if (on_command) on_command(command);
    set_w8(kGuard, w8(kGuard) | 0x01);
    set_w32(kCommand, 0);
    const std::uint16_t at = std::uint16_t(w16(kRingWrite) & 0x3ff);
    wr32(kRing + at, command);
    set_w16(kRingWrite, std::uint16_t(w16(kRingWrite) + 4));
    set_w8(kRingCount, std::uint8_t(w8(kRingCount) + 1));
    set_w8(kGuard, w8(kGuard) & 0xfe);
}

// 0x28C2: an event into the ring. (The copy to MIDI out when 0xC3C is set, a development feature, is not modelled.)
void Stckssd::post(std::uint32_t event)
{
    const std::uint16_t at = std::uint16_t(w16(kRingWrite) & 0x3ff);
    wr32(kRing + at, event);
    set_w16(kRingWrite, std::uint16_t(w16(kRingWrite) + 4));
    set_w8(kRingCount, std::uint8_t(w8(kRingCount) + 1));
}

// 0x0A88: one event from the ring, dispatched on its status byte's high nibble (bit 7 ignored); D5 = the channel.
bool Stckssd::dispatch()
{
    const std::uint8_t count = w8(kRingCount);
    if (count == 0) return false;
    if (count >= w8(0xefa)) set_w8(0xefa, count);  // the ring's high-water mark
    set_w8(kRingCount, std::uint8_t(count - 1));
    const std::uint32_t a3 = kRing + (w16(kRingRead) & 0x3ff);
    set_w16(kRingRead, std::uint16_t(w16(kRingRead) + 4));
    const std::uint8_t status = rd8(a3);
    const std::uint32_t ch = status & 0x0f;
    switch ((status >> 4) & 7) {
    case 0: note_off(a3 + 1, ch); break;
    case 1: note_on(a3 + 1, ch); break;
    case 2: command(a3 + 1, ch); break;
    case 3: control(a3 + 1, ch); break;
    case 4: program(a3 + 1, ch); break;
    case 6: bend(a3 + 1, ch); break;
    default: break;  // 5 (Dx) and 7 (Fx): nothing
    }
    return true;
}

// 0x04DE: a PCM stream armed by command A0 00 0E (0x4040 bit 6) starts when the SH-2 has overwritten both 'sega'
// sentinels at the ring's end: slot 0 (and 1 for stereo) take the pitch 0x4042 and are keyed on.
void Stckssd::pcm_stream_check()
{
    if (rd8(0x4040) & 0x40) {
        if (rd32(0x6fff8) == 0x73656761 || rd32(0x6fffc) == 0x73656761) return;
        wr8(0x4040, rd8(0x4040) & 0xbf);
        set_chip16(0x10, rd16(0x4042));
        set_chip8(0x16, 0xc0);
        set_chip8(0x15, rd8(0x4068));
        std::uint8_t key = 0x18;
        if (rd8(0x4040) & 0x02) {
            set_chip8(0x20, chip8(0x20) | 0x08);
            set_chip16(0x30, rd16(0x4042));
            if (w8(0xefb) != 0) {
                set_chip8(0x16, 0xc0);
                set_chip8(0x36, 0xc0);
            } else {
                set_chip8(0x16, 0xcf);
                set_chip8(0x36, 0xdf);
            }
            set_chip8(0x35, rd8(0x4068));
        }
        set_chip8(0x00, chip8(0x00) | key);
    }
    wr8(0x4045, std::uint8_t((chip16(0x408) >> 7) & 0x0f));
}

std::uint32_t Stckssd::timer_period(std::uint16_t word) const
{
    return (1u << ((word >> 8) & 7)) * (256u - (word & 0xff));
}

// One output sample of the driver's time. A timer's interrupt runs when its count reaches zero and SCIEB enables
// it; the timer then counts again from its register, which the handler rewrites. The main loop runs after them.
void Stckssd::sample()
{
    bool fired = false;
    for (int i = 0; i < 3; ++i) {
        const std::uint16_t reg = std::uint16_t(kTimerA + 2 * i);
        if (timer_count_[i] == 0) timer_count_[i] = timer_period(chip16(reg));
        if (--timer_count_[i] != 0) continue;
        if (chip16(kSciEnable) & kEnable[i]) {
            fired = true;
            if (i == 0) timer_a();
            else if (i == 1) timer_b();
            else timer_c();
        }
        timer_count_[i] = timer_period(chip16(reg));
    }
    if (fired) main_loop();
}

// 0x08EA (vec_1a, timer B): reload TIMB, acknowledge, take the command word.
void Stckssd::timer_b()
{
    set_chip16(kTimerB, 0x00a0);
    set_chip16(kSciAck, 0x0080);
    take_command();
}

// 0x09F4 (vec_1a, timer C): reload TIMC, acknowledge; unless the quiesce or timer C itself is at work (0xC3E bits 1
// and 4), each voice record counts its countdown (+0x0E, when +2 bit 0) and is released at zero; a voice with a
// stack ramp (+2 bit 7) steps it: the ramp record at A6+0x180 + slot * 4 (+0 count, +1 step, +2 reload, +3 next
// step) adds its step to the slot's sound stack word (0x600 + slot * 2) each time its count runs out, the step
// negated at each turn, or replaced once by +3; a reload of 0 ends the ramp.
void Stckssd::timer_c()
{
    set_chip16(kTimerC, 0x03c6);
    set_chip16(kSciAck, 0x0100);
    if (w8(kGuard) & 0x12) return;
    set_w8(kGuard, w8(kGuard) | 0x02);
    for (std::uint32_t i = 0; i < 32; ++i) {
        const std::uint32_t v = kVoices + 0x20 * i;
        if (rd8(v + 2) & 0x01) {
            const std::uint16_t left = std::uint16_t(rd16(v + 0x0e) - 1);
            wr16(v + 0x0e, left);
            if (left == 0) release(v);
        }
        if (!(rd8(v + 2) & 0x80)) continue;
        const std::uint32_t d6 = rd16(v) >> 3;  // slot * 4
        const std::uint32_t ramp = 0x3180 + d6;
        std::int8_t step;
        const std::uint8_t count = std::uint8_t(rd8(ramp) - 1);
        wr8(ramp, count);
        if (count != 0) {
            step = std::int8_t(rd8(ramp + 1));
        } else {
            const std::uint8_t reload = rd8(ramp + 2);
            if (reload == 0) {
                wr8(v + 2, rd8(v + 2) & 0x7f);
                continue;
            }
            wr8(ramp, reload);
            const std::uint8_t next = rd8(ramp + 3);
            if (next != 0) {
                wr8(ramp + 1, next);
                wr8(ramp + 2, 0);
                step = std::int8_t(next);
            } else {
                wr8(ramp + 1, std::uint8_t(-rd8(ramp + 1)));
                step = std::int8_t(rd8(ramp + 1));
            }
        }
        const std::uint32_t reg = 0x600 + ((d6 & 0xff) >> 1);
        set_chip16(reg, std::uint16_t(chip16(reg) + std::int16_t(step)));
    }
    set_w8(kGuard, w8(kGuard) & 0xfd);
}

// 0x0938: release the voice record A4: its slot to release rate 0x1F and keyed off; with +2 bit 2 (a voice that
// held the slot handshake), the slot's handshake at 0xC24 is posted and waited for (0x09EC; native: at once) and
// the slot's bit cleared in the limit mask 0xED8. Then the record is freed (+2 = 0x00FF), and the voice counts and
// the other voices' ages (+9) step down: 0xEE0 (and 0xEE2 for +2 bit 2) for ordinary voices, 0xEE1 (0xEE3) for the
// ones with +9 bit 7.
void Stckssd::release(std::uint32_t a4)
{
    const std::uint32_t slot = rd16(a4);
    set_chip8(slot + 0x0b, 0x1f);
    set_chip8(slot + 0x00, 0x10);
    if (rd8(a4 + 2) & 0x04) {
        set_w16(0xc00, 0);
        set_w32(0xc24, ((a4 & 0x3e0) >> 1) + 0x2600);
        set_w32(0xc24, 0);  // 0x09EC: the 68000 waits for the SH-2 to clear it (native: no SH-2 side; done)
        const std::uint32_t bit = rd8(a4 + 6) & 31;
        const std::uint32_t mask = ~(1u << bit);  // ROL.L of 0xFFFFFFFE by D2
        set_w32(0xed8, w32(0xed8) & mask);
    }
    const std::uint8_t flags = rd8(a4 + 2);
    wr16(a4 + 2, 0x00ff);
    wr32(a4 + 0x0c, 0);
    wr8(a4 + 0x0b, 0);
    wr8(a4 + 0x07, 0);
    const std::uint8_t age = rd8(a4 + 9);
    wr8(a4 + 9, 0);
    if (!(age & 0x80)) {
        set_w8(0xee0, std::uint8_t(w8(0xee0) - 1));
        if (flags & 0x04) set_w8(0xee2, std::uint8_t(w8(0xee2) - 1));
        for (std::uint32_t i = 0; i < 32; ++i) {
            const std::uint32_t a = kVoices + 0x20 * i + 9;
            const std::uint8_t b = rd8(a);
            if (!(b & 0x80) && age < b) wr8(a, std::uint8_t(b - 1));
        }
    } else {
        set_w8(0xee1, std::uint8_t(w8(0xee1) - 1));
        if (flags & 0x04) set_w8(0xee3, std::uint8_t(w8(0xee3) - 1));
        for (std::uint32_t i = 0; i < 32; ++i) {
            const std::uint32_t a = kVoices + 0x20 * i + 9;
            const std::uint8_t b = rd8(a);
            if ((b & 0x80) && age < b) wr8(a, std::uint8_t(b - 1));
        }
    }
}

// 0x1B32: the effect level: DSP coefficients 0x70C and 0x710 from the word table at 0x2DEA, index (D0 * 2) & 0xFF.
void Stckssd::effect_level(std::uint32_t d0)
{
    const std::uint16_t v = rd16(0x2dea + ((d0 << 1) & 0xff));
    set_chip16(0x70c, v);
    set_chip16(0x710, v);
}

// 0x24FA (vec_1b, timer A): the tick counter 0x406C; TIMA from the tempo word 0x406A, nudged by 0x30 while 0x406E
// counts toward zero; acknowledge. Unless timer A, B or the quiesce is at work (0xC3E bits 0, 2, 3) or the ring is
// nearly full, the two fades and the eight sequence tracks.
void Stckssd::timer_a()
{
    wr16(0x406c, std::uint16_t(rd16(0x406c) + 1));
    std::uint16_t d0 = rd16(0x406a);
    const std::int16_t nudge = std::int16_t(rd16(0x406e));
    if (nudge > 0) {
        wr16(0x406e, std::uint16_t(nudge - 1));
        d0 = std::uint16_t(d0 - 0x30);
    } else if (nudge < 0) {
        wr16(0x406e, std::uint16_t(nudge + 1));
        d0 = std::uint16_t(d0 + 0x30);
    }
    set_chip16(kTimerA, d0);
    set_chip16(kSciAck, 0x0040);
    if (w8(kGuard) & 0x0d) return;
    if (std::int8_t(w8(kRingCount)) <= -4) return;
    set_w8(kGuard, w8(kGuard) | 0x04);
    fade_out(kTracks);
    fade_in();
    track0(kTracks);
    for (std::uint32_t i = 1; i < 8; ++i) track(kTracks + 0x10 * i);
    set_w8(kGuard, w8(kGuard) & 0xfb);
}

// 0x2576: the fade-out started by AF 03 xx (0xEEB = its step period): every 0xEEB ticks, the effect level 0x407A
// down by 2 and channel 0's level 0xEED down by 4 (event A0 01 xx); when both are done, A0 00 02, the level 0xEE9
// back to 0xEEE, and track 0 stopped.
void Stckssd::fade_out(std::uint32_t a2)
{
    if (w8(0xeeb) == 0) return;
    set_w8(0xeec, std::uint8_t(w8(0xeec) - 1));
    if (w8(0xeec) != 0) return;
    set_w8(0xeec, w8(0xeeb));
    std::uint32_t d0 = std::uint8_t(rd8(0x407a) - 2);
    if (!(d0 & 0x80)) {
        wr8(0x407a, std::uint8_t(d0));
        effect_level(d0);
    } else {
        d0 = 0;
        wr8(0x407a, 0);
        set_chip16(0x70c, 0);
        set_chip16(0x710, 0);
    }
    const std::uint32_t d1 = std::uint8_t(w8(0xeed) - 4);
    if (!(d1 & 0x80)) {
        set_w8(0xeed, std::uint8_t(d1));
        post((d1 << 8) | 0xa0010000u);
        return;
    }
    if (d0 != 0) return;
    post(0xa0000200u);
    set_w8(0xee9, w8(0xeee));
    wr8(a2, 0);
    set_w8(0xeeb, 0);
}

// 0x25E2: the fade-in started by A0 04 xx / Ax 74 xx (0xEF2 = its step period): the effect level 0xEF3 up by 2
// toward 0x407A and channel 0's level 0xEED up by 4 toward 0xEEE.
void Stckssd::fade_in()
{
    if (w8(0xef2) == 0) return;
    set_w8(0xeec, std::uint8_t(w8(0xeec) - 1));
    if (w8(0xeec) != 0) return;
    set_w8(0xeec, w8(0xef2));
    std::uint32_t d0 = std::uint8_t(w8(0xef3) + 2);
    if (d0 < rd8(0x407a)) {
        set_w8(0xef3, std::uint8_t(d0));
        effect_level(d0);
    } else {
        effect_level(rd8(0x407a));
        d0 = 0;
    }
    const std::uint32_t d1 = std::uint8_t(w8(0xeed) + 4);
    if (d1 < w8(0xeee)) {
        set_w8(0xeed, std::uint8_t(d1));
        post((d1 << 8) | 0xa0010000u);
        return;
    }
    if (d0 != 0) return;
    set_w8(0xef2, 0);
    post((std::uint32_t(w8(0xeee)) << 8) | 0xa0010000u);
}

// 0x2652: track 0, the song's tempo track: its delta counts down once a tick, and once more each time the tempo
// fraction (0x152 += 0x154) carries, unless 0xEDC holds it.
void Stckssd::track0(std::uint32_t a2)
{
    if (!(rd8(a2) & 0x80)) return;
    set_w16(0x152, std::uint16_t(w16(0x152) + w8(0x154)));
    auto down = [&] {
        const std::int16_t d = std::int16_t(rd16(a2 + 2) - 1);
        wr16(a2 + 2, std::uint16_t(d));
        return d <= 0;
    };
    if (w8(0x152) == 0) {
        if (down()) track_step(a2);
        return;
    }
    set_w8(0x152, 0);
    if (w8(0xedc) != 0) return;
    set_w8(0x155, std::uint8_t(w8(0x155) + 1));
    if (down()) {
        track_step(a2);
        return;
    }
    for (;;) {
        if (down()) {
            set_w8(0x155, std::uint8_t(w8(0x155) - 1));
            track_step(a2);
            return;
        }
        set_w8(0x155, std::uint8_t(w8(0x155) - 1));
        if (w8(0x155) == 0) return;
    }
}

// 0x269A: tracks 1-7: the delta counts down once a tick.
void Stckssd::track(std::uint32_t a2)
{
    if (!(rd8(a2) & 0x80)) return;
    const std::int16_t d = std::int16_t(rd16(a2 + 2) - 1);
    wr16(a2 + 2, std::uint16_t(d));
    if (d <= 0) track_step(a2);
}

// 0x26AA: a track's events due now. The track record: +0 flags (bit 7 playing, bit 0 another event at the same time,
// bit 3 a list of parts at +8, bit 5 MIDI out), +1 running status, +2 the delta to the next event, +4 the read
// pointer, +8 the list pointer. Each event goes to the ring as status, data bytes; a data byte with bit 7 marks
// another event at the same time. Then a delta (one byte, or two with bit 7 for 14 bits; 0 = at once). FF 2F (or an
// unknown Fx) ends the part: the next from the list (+8), whose entries are part pointers, an event 0x80xxxxxx, a
// jump (-15: the list goes on at the next long), the end (-1) or a stop of every track (-14).
void Stckssd::track_step(std::uint32_t a2)
{
    std::uint32_t a3 = rd32(a2 + 4);
    std::uint32_t a0 = rd32(a2 + 8);
    for (;;) {
        if (a3 & 0x80000000u) {
            // 0x2860
            if ((a3 & 0xff000000u) == 0x80000000u) {
                post((a3 << 8) | 0x80);
                a0 = rd32(a2 + 8);
                a3 = rd32(a0);
                a0 += 4;
                wr32(a2 + 8, a0);
                continue;
            }
            if (a3 == 0xffffffffu) {
                wr8(a2, 0);
                return;
            }
            if (a3 == 0xfffffff1u) {
                a0 = rd32(a0);
                a3 = rd32(a0);
                a0 += 4;
                wr32(a2 + 8, a0);
                continue;
            }
            if (a3 == 0xfffffff2u) {
                for (std::uint32_t o = 0; o < 0x80; ++o) wr8(kTracks + o, 0);
                return;
            }
            wr32(a2 + 8, a0);
            // A part pointer with its high bit set: played as it is (0x289E).
        }
        wr8(a2, rd8(a2) & 0xfe);
        std::uint32_t d1 = rd8(a3++);
        if (!(d1 & 0x80)) {
            d1 = rd8(a2 + 1);
            --a3;
        }
        wr8(a2 + 1, std::uint8_t(d1));
        auto data = [&](std::uint32_t& d0) {  // a data byte: bit 7 marks another event at once
            d0 = rd8(a3++);
            if (d0 & 0x80) {
                d0 &= 0x7f;
                wr8(a2, rd8(a2) | 0x01);
            }
        };
        std::uint32_t d0 = 0;
        bool end = false;
        switch ((d1 >> 2) & 0x1c) {
        case 0x00:  // 0x277C: 8x note off: note, velocity 0x7F
            d1 <<= 8;
            data(d0);
            d1 |= d0;
            d1 = ((d1 << 8) | 0x7f) << 8;
            post(d1);
            break;
        case 0x08:  // 0x26F8: Ax: two data bytes; a level command (01) while a fade runs posts Ax 00 00 80 and
                    // leaves its value byte in the stream
            d1 <<= 8;
            d0 = rd8(a3++);
            d1 |= d0;
            d1 <<= 8;
            if (d0 == 1 && (w8(0xeeb) != 0 || w8(0xef2) != 0)) {
                d1 &= 0xffff00ffu;
                d0 = 0;
            } else {
                d0 = rd8(a3++);
            }
            if (d0 & 0x80) {
                d0 &= 0x7f;
                wr8(a2, rd8(a2) | 0x01);
            }
            d1 = ((d1 | d0) << 8) | 0x80;
            post(d1);
            break;
        case 0x04:  // 0x273A: 9x note on
        case 0x0c:  // Bx control change
            d1 <<= 8;
            d1 |= rd8(a3++);
            d1 <<= 8;
            data(d0);
            d1 = (d1 | d0) << 8;
            post(d1);
            break;
        case 0x18:  // 0x275C: Ex pitch bend: one data byte, in byte 2
            d1 <<= 16;
            data(d0);
            d1 = (d1 | d0) << 8;
            post(d1);
            break;
        case 0x10:  // 0x2762: Cx program change
            d1 <<= 8;
            data(d0);
            d1 = (d1 | d0) << 16;
            post(d1);
            break;
        case 0x14:  // 0x279E: Dx: a note on with three data bytes (status as 9x)
            d1 &= 0x9f;
            d1 = (d1 << 8) | rd8(a3++);
            d1 = (d1 << 8) | rd8(a3++);
            d1 <<= 8;
            data(d0);
            d1 |= d0;
            post(d1);
            break;
        case 0x1c:  // 0x27C6: Fx
            if (d1 == 0xf7 || d1 == 0xf0) {
                // A system exclusive: its length (a variable-length number) and bytes, sent to MIDI out (bit 5;
                // not modelled), skipped.
                std::uint32_t len = 0;
                for (;;) {
                    const std::uint8_t b = rd8(a3++);
                    if (!(b & 0x80)) {
                        len |= b;
                        break;
                    }
                    len = (len | (b & 0x7f)) << 7;
                }
                a3 += ((len - 1) & 0xffff) + 1;
            } else if (d1 == 0xff) {
                if (rd8(a3++) == 0x2f) {
                    end = true;
                } else {
                    const std::uint32_t n = rd8(a3++);
                    a3 += n;
                }
            } else {
                end = true;
            }
            break;
        }
        if (end) {
            // 0x2850: the end of a part.
            if (!(rd8(a2) & 0x08)) {
                wr8(a2, 0);
                return;
            }
            a0 = rd32(a2 + 8);
            a3 = rd32(a0);
            a0 += 4;
            if (!(a3 & 0x80000000u)) {
                wr32(a2 + 8, a0);
                continue;
            }
            // A negative entry: 0x2860 with this A0.
            if ((a3 & 0xff000000u) == 0x80000000u) {
                post((a3 << 8) | 0x80);
                a0 = rd32(a2 + 8);
                a3 = rd32(a0);
                a0 += 4;
                wr32(a2 + 8, a0);
                continue;
            }
            if (a3 == 0xffffffffu) {
                wr8(a2, 0);
                return;
            }
            if (a3 == 0xfffffff1u) {
                a0 = rd32(a0);
                a3 = rd32(a0);
                a0 += 4;
                wr32(a2 + 8, a0);
                continue;
            }
            if (a3 == 0xfffffff2u) {
                for (std::uint32_t o = 0; o < 0x80; ++o) wr8(kTracks + o, 0);
                return;
            }
            wr32(a2 + 8, a0);
            continue;
        }
        // 0x282A: another event at once, or the delta.
        if (rd8(a2) & 0x01) continue;
        std::uint32_t delta = rd8(a3++);
        if (delta == 0) continue;
        if (delta & 0x80) delta = ((delta & 0x7f) << 7) | rd8(a3++);
        wr16(a2 + 2, std::uint16_t(delta));
        wr32(a2 + 4, a3);
        return;
    }
}

}  // namespace spe::snd
