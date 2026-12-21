// Touring Car's own sound driver (STCKSD.DAT, "Ver3.4.4|97 6/1 |StV&Sat byHiroF"), reimplemented natively from its
// 68000 code (docs/decisions/0005-sound-driver-stckssd.md; 68000 addresses in the comments and in the member names).
// It works on the sound RAM image as the 68000 does: its work area at 0x3000 (A6), its tables through the pointers
// at 0x4000-0x403F, the sound chip's registers through the kit's model (A5 = 0x100000 on the 68000). All of its state
// lives in sound RAM, so a snapshot of sound RAM and the chip restores it; this class holds only the timers' phases.
//
// The driver is a MIDI-style player: every command is a 4-byte event in a ring at 0x3800 (count 0x3ECC, write 0x3EC4,
// read 0x3EC6). The SH-2 posts commands one at a time in the word at 0x3C20; timer B's interrupt moves it into the
// ring. The sequencer (timer A) posts the songs' events into the same ring. The main loop takes one event a pass and
// dispatches it on its status byte: 8x note off, 9x note on, Ax the game's commands (and a sequence's controls), Bx
// control change, Cx program change, Ex pitch bend; the low nibble is the channel.
//
// Files: stckssd.cpp (reset, the main loop, the timers and their interrupts, the event ring, release, the
// sequencer), stckssd_note.cpp (the channel events: note on/off, control, program, bend; voice allocation and the
// key-on path), stckssd_cmd.cpp (the Ax commands: 0x1950 and its tables, the mixer and effects, banks).
//
// Not modelled: MIDI in/out and the development station (0x407F = 4 builds); the slot monitor (0x408) reads 0.
#pragma once

#include <cstdint>

#include "snd/scsp.h"

namespace spe::snd {

class Stckssd {
public:
    // True when the sound RAM image holds this driver (its version string at 0x44C).
    static bool recognise(const std::uint8_t* ram);

    // The sound RAM and the chip it works on; set by the owner before each call (the owner is copied by snapshots).
    void bind(std::uint8_t* ram, Scsp* chip) { ram_ = ram, chip_ = chip; }

    // 0x0420: the reset entry, up to the main loop (the chip, the work area, the banks; "OK" at 0x3C2A).
    void reset();

    // The 68000 running alongside the SH-2, as far as the game sees it: timer B's take of the command word (0x08EA)
    // and the main loop (0x04AC: the event dispatch until the ring is empty, the PCM stream check 0x04DE, the
    // transfer handshake on 0x3EFE). Called each field and from the game's waits on the driver.
    void service();

    // One output sample of the driver's time: the three timers count down and their interrupts run (timer A 0x24FA,
    // timers B and C 0x08D2); then the main loop runs if one did.
    void sample();

    // Called with each command the driver takes from the SH-2 (tools: supra run --wav). Not driver state.
    static inline void (*on_command)(std::uint32_t command) = nullptr;

private:
    // Sound RAM (68000 addresses 0-0x7FFFF, big-endian).
    std::uint8_t rd8(std::uint32_t a) const { return ram_[a & 0x7ffff]; }
    std::uint16_t rd16(std::uint32_t a) const;
    std::uint32_t rd32(std::uint32_t a) const;
    void wr8(std::uint32_t a, std::uint8_t v) { ram_[a & 0x7ffff] = v; }
    void wr16(std::uint32_t a, std::uint16_t v);
    void wr32(std::uint32_t a, std::uint32_t v);
    // The work area: A6-relative (A6 = 0x3000).
    std::uint8_t w8(std::uint32_t o) const { return rd8(0x3000 + o); }
    std::uint16_t w16(std::uint32_t o) const { return rd16(0x3000 + o); }
    std::uint32_t w32(std::uint32_t o) const { return rd32(0x3000 + o); }
    void set_w8(std::uint32_t o, std::uint8_t v) { wr8(0x3000 + o, v); }
    void set_w16(std::uint32_t o, std::uint16_t v) { wr16(0x3000 + o, v); }
    void set_w32(std::uint32_t o, std::uint32_t v) { wr32(0x3000 + o, v); }
    // A sound chip register: A5-relative (A5 = 0x100000).
    std::uint8_t chip8(std::uint32_t r) const { return chip_->read8(r); }
    std::uint16_t chip16(std::uint32_t r) const { return chip_->read16(r); }
    void set_chip8(std::uint32_t r, std::uint8_t v) { chip_->write8(r, v); }
    void set_chip16(std::uint32_t r, std::uint16_t v) { chip_->write16(r, v); }
    void set_chip32(std::uint32_t r, std::uint32_t v) { chip_->write32(r, v); }

    // ---- stckssd.cpp ----
    void work_clear();           // 0x06D2: work area 0x3150-0x3EFF cleared
    void sends_clear();          // 0x06C0: EFSDL/EFPAN of slots 0-17 cleared
    void dsp_clear();            // 0x1DA2: sends cleared, DSP area 0x700-0xBFF cleared, ring 0x70000-0x7FFFF = 0x6000
    void slots_init();           // 0x0566: every slot keyed off, TL/rates 0xFF; timers and interrupt levels
    void voices_init();          // 0x0844: voice records' slot offsets; voice limit mask; defaults
    void bank_init();            // 0x06E2: per-track defaults from the bank; PCM stream slots; channel table; 0x2034
    bool dispatch();             // 0x0A88: one event from the ring; false when it is empty
    void post(std::uint32_t event);  // 0x28C2: an event into the ring
    void pcm_stream_check();     // 0x04DE
    void timer_a();              // 0x24FA (vec_1b): tempo, fades, the eight sequence tracks
    void timer_b();              // 0x08D2 path B: the command word into the ring
    void timer_c();              // 0x09F4 path C: voice countdowns, the stack ramps
    void release(std::uint32_t voice);  // 0x0938: key off a voice record (A4) and free it
    // The sequencer (timer A).
    void fade_out(std::uint32_t track);  // 0x2576
    void fade_in();                      // 0x25E2
    void track0(std::uint32_t track);    // 0x2652: the first track, with the tempo fraction
    void track(std::uint32_t track);     // 0x269A
    void track_step(std::uint32_t track);  // 0x26AA: the events due now, then the next delta
    std::uint32_t timer_period(std::uint16_t word) const;
    void take_command();         // 0x08F6-0x092C: the word at 0x3C20 into the ring
    void main_loop();            // 0x04AC-0x04DC
    void effect_level(std::uint32_t d0);  // 0x1B32: DSP coefficients 0x70C and 0x710 from the table at 0x2DEA

    // ---- stckssd_note.cpp: channel events (A3 = the event's byte 1, D5 = its channel) ----
    void note_off(std::uint32_t a3, std::uint32_t ch);        // 0x120A (8x)
    void note_on(std::uint32_t a3, std::uint32_t ch);         // 0x0AEA (9x)
    void control(std::uint32_t a3, std::uint32_t ch);         // 0x13CC (Bx)
    void program(std::uint32_t a3, std::uint32_t ch);         // 0x18CA (Cx)
    void bend(std::uint32_t a3, std::uint32_t ch);            // 0x12B6 (Ex)
#include "snd/stckssd_note.inc"

    // ---- stckssd_cmd.cpp: the Ax commands ----
    void command(std::uint32_t a3, std::uint32_t ch);         // 0x1950 (Ax)
    void scene(std::uint32_t d0);                           // 0x2034: the bank's scene record D0 (case 7)
#include "snd/stckssd_cmd.inc"

    std::uint8_t* ram_ = nullptr;
    Scsp* chip_ = nullptr;
    std::uint32_t timer_count_[3] = {};  // samples left to each timer's interrupt (0: not started)
    bool parked_ = false;  // in the main loop's wait at 0x04D2 (the ready word 0xFFFF posted, not yet cleared)
};

}  // namespace spe::snd
