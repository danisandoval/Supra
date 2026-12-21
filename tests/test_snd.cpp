// Questions: does the native sound driver (src/snd) keep the game's mailbox, command log, area map change,
// sequence state words and PCM stream words; do the sound chip's slots follow the documented envelope timing,
// key on/off and FM; and does the ported 68000 music path (voice allocation and stealing, layers, velocity and
// volume levels, bend, sequencer events and end, engine block) program the slots as the 68000 does? All on a
// synthetic sound RAM: a tone bank, a sequence bank and a song built here. Also: do the native effects (Sega Rally's,
// Touring Car's stck_menu / stck_race) give the gains and delays their microcode does, and do the chip's CD-DA inputs
// (direct path, EXTS, the driver's queue and the host's pacing) play each frame once?
#include <algorithm>
#include <array>
#include <cstdio>
#include <initializer_list>
#include <utility>
#include <vector>

#include "check.h"
#include "snd/driver.h"
#include "snd/scsp.h"
#include "snd/tables.h"

using spe::snd::Driver;
using spe::snd::Scsp;
namespace tables = spe::snd::tables;

namespace {

struct Ram {
    std::vector<std::uint8_t> b = std::vector<std::uint8_t>(spe::snd::kSoundRamSize);
    void w8(std::uint32_t a, std::uint8_t v) { b[a] = v; }
    void w16(std::uint32_t a, std::uint16_t v) { b[a] = std::uint8_t(v >> 8), b[a + 1] = std::uint8_t(v); }
    void w32(std::uint32_t a, std::uint32_t v) { w16(a, std::uint16_t(v >> 16)), w16(a + 2, std::uint16_t(v)); }
    void bytes(std::uint32_t a, std::initializer_list<std::uint8_t> v) {
        for (std::uint8_t x : v) b[a++] = x;
    }
    std::uint16_t r16(std::uint32_t a) const { return std::uint16_t(b[a] << 8 | b[a + 1]); }
    // A command in slot n.
    void command(int n, std::initializer_list<std::uint8_t> v) { bytes(0x700 + 16 * std::uint32_t(n), v); }
    void request() { b[0x4E0] |= 0x80; }
};

void send(Ram& ram, Driver& d, std::initializer_list<std::uint8_t> v) {
    ram.command(0, v);
    ram.request();
    d.service();
}
// A MIDI event through command 0x09: kind (status >> 4 & 7), channel byte, data.
void midi(Ram& ram, Driver& d, std::uint8_t kind, std::uint8_t chan, std::uint8_t d1, std::uint8_t d2) {
    send(ram, d, {0x09, 0x00, kind, chan, d1, d2});
}

std::uint16_t reg(const Driver& d, int slot, int r) { return d.chip().read16(std::uint32_t(slot) * 0x20 + std::uint32_t(r)); }

// ---------------------------------------------------------------------------------------------------------------
// The sound chip alone.

// A looped 16-bit sample of 0x4000 at 0x10000, 256 samples, on slot `s`: AR/D1R/D2R, KRS 15, DL, RR 31, TL 0,
// DISDL 7 centred.
void program_slot(Scsp& c, int s, std::uint16_t eg1, std::uint16_t eg2) {
    const std::uint32_t a = std::uint32_t(s) * 0x20;
    c.write8(a, 0x00);
    c.write8(a + 1, 0x21);  // LPCTL 1, 16-bit, SA 0x1xxxx
    c.write16(a + 2, 0x0000);
    c.write16(a + 4, 0x0000);
    c.write16(a + 6, 0x00FF);
    c.write16(a + 8, eg1);
    c.write16(a + 0x0A, eg2);
    c.write16(a + 0x0C, 0);
    c.write16(a + 0x10, 0);
    c.write16(a + 0x16, 0xE000);
}

void chip_tests() {
    Ram ram;
    for (std::uint32_t i = 0; i < 0x200; i += 2) ram.w16(0x10000 + i, 0x4000);
    Scsp c(ram.b.data());
    c.set_output_gain(8);  // the chip's own laws at x 1 (the output stage is tested in cdda_tests)
    c.write8(0x401, 0x0F);

    // KYONEX keys on the slots with KYONB set that are in release, and keys off those without it.
    program_slot(c, 1, 0x001F, 0x3C1F);
    c.write8(0x20, 0x08);
    CHECK(c.slot(1).eg == Scsp::Eg::release);  // KYONB alone does nothing
    c.write8(0x40, 0x10);                      // KYONEX through another slot
    CHECK(c.slot(1).eg == Scsp::Eg::attack);
    CHECK(c.slot(2).eg == Scsp::Eg::release);
    CHECK_EQ(int(c.read8(0x40) & 0x10), 0);  // KYONEX is not stored
    c.write8(0x20, 0x10);
    CHECK(c.slot(1).eg == Scsp::Eg::release);

    // Attack time, AR 10 (index 20 of the manual's AR table: 380 ms from 0x280 to 0).
    c.reset();
    c.write8(0x401, 0x0F);
    program_slot(c, 0, 0x000A, 0x3C1F);
    c.write8(0x00, 0x18);
    int n = 0;
    std::int32_t l = 0, r = 0;
    while (c.slot(0).eg == Scsp::Eg::attack && n < 200000) c.render(l, r), ++n;
    const double want_attack = 0.380 * 44100;
    CHECK(n > want_attack * 0.95 && n < want_attack * 1.05);
    // At level 0 the slot plays the sample at full scale: 0x4000 * 127/128, DISDL 7.
    for (int i = 0; i < 4; ++i) c.render(l, r);
    CHECK(l == r && l > 0x3F00 && l <= 0x4000);

    // Decay 1, D1R 10 (DR table index 20: 5500 ms from 0 to 0x3C0), DL 31 so decay 1 runs all the way.
    c.reset();
    c.write8(0x401, 0x0F);
    program_slot(c, 0, 0x001F | (10 << 6), 0x3C00 | (31 << 5) | 31);
    c.write8(0x00, 0x18);
    while (c.slot(0).eg == Scsp::Eg::attack) c.render(l, r);
    n = 0;
    while (c.slot(0).level < 0x3C0 && n < 400000) c.render(l, r), ++n;
    const double want_decay = 5.5 * 44100;
    CHECK(n > want_decay * 0.95 && n < want_decay * 1.05);
    CHECK(!c.slot(0).sounding);

    // TL: 0x40 (TL * 4 = 0x100, 24 dB) divides the output by 16.
    c.reset();
    c.write8(0x401, 0x0F);
    program_slot(c, 0, 0x001F, 0x3C1F);
    c.write8(0x0D, 0x40);
    c.write8(0x00, 0x18);
    for (int i = 0; i < 64; ++i) c.render(l, r);
    CHECK(l > 0x3F0 && l <= 0x400);

    // FM: a ramp on slot 1 modulated (MDL 10) by slot 0's constant output reads elsewhere in the ramp than the
    // same slot unmodulated. Slot 0 sends nothing directly.
    for (std::uint32_t i = 0; i < 0x200; i += 2) ram.w16(0x12000 + i, std::uint16_t(i * 32));
    std::int32_t plain = 0, modulated = 0;
    for (int pass = 0; pass < 2; ++pass) {
        c.reset();
        c.write8(0x401, 0x0F);
        program_slot(c, 0, 0x001F, 0x3C1F);
        c.write16(0x16, 0);
        program_slot(c, 1, 0x001F, 0x3C1F);
        c.write16(0x22, 0x2000);  // SA 0x12000
        if (pass) c.write16(0x2E, std::uint16_t(0xA000 | (0x1F << 6) | 0x1F));  // MDL 10, X = Y = slot 0 (-1)
        c.write8(0x00, 0x08);
        c.write8(0x20, 0x18);
        for (int i = 0; i < 40; ++i) c.render(l, r);
        (pass ? modulated : plain) = l;
    }
    CHECK(plain > 0 && modulated != plain);
}

// ---------------------------------------------------------------------------------------------------------------
// The driver on a synthetic image.
//
// Area map 0: tone bank 0 at 0x20000, sequence bank 0 at 0x30000, both loaded.
// Tone bank: +0 0x10 (programs 0-3 at +8), +2 0x40 (velocity curves), +4 0x80 (PEG), +6 0xA0 (PLFO).
//   Program 0: poly, bend range 2, one layer, key range 0-127, base note 60, sample at bank + 0x1000.
//   Program 1: as 0 with the velocity level flag; curve 0 is linear (type 2, offset 0).
//   Program 2: mono (mode 0x10).
// Sequence bank: one song at +6: timebase 96, events at +0x10, tempo 500000 us per beat; note 60 (gate 96,
//   delta 0), note 64 (gate 48, delta 96), end.
constexpr std::uint32_t kBank = 0x20000, kSeqBank = 0x30000;

void build_image(Ram& ram) {
    ram.w8(0x4E1, 0x80);  // the game turns the handshake on
    ram.bytes(0xA000, {0x00, 0x02, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00,   // tone bank 0
                       0x10, 0x03, 0x00, 0x00, 0x80, 0x00, 0x01, 0x00,   // sequence bank 0
                       0xFF});
    ram.w16(kBank + 0, 0x10);
    ram.w16(kBank + 2, 0x40);
    ram.w16(kBank + 4, 0x80);
    ram.w16(kBank + 6, 0xA0);
    ram.bytes(kBank + 0x40, {0x02, 0xFF, 0, 0, 0xFF, 0, 0, 0xFF, 0, 0});  // curve 0: x + 0
    const std::uint32_t voices[3] = {0x100, 0x200, 0x300};
    const std::uint8_t modes[3] = {0x02, 0x02, 0x12};
    for (int p = 0; p < 3; ++p) {
        ram.w16(kBank + 8 + 2u * std::uint32_t(p), std::uint16_t(voices[p]));
        const std::uint32_t v = kBank + voices[p];
        ram.bytes(v, {modes[p], 0x00, 0x00, 0x00});
        const std::uint32_t l = v + 4;
        ram.bytes(l, {0, 127});
        ram.w32(l + 2, std::uint32_t(p == 1 ? 0x2020 : 0x0020) << 16 | 0x1000);  // LPCTL 1, 16-bit; +0x1000
        ram.w16(l + 6, 0);
        ram.w16(l + 8, 0xFF);
        ram.w16(l + 0x0A, 0x001F);  // AR 31
        ram.w16(l + 0x0C, 0x3C1F);  // KRS 15, RR 31
        ram.w8(l + 0x18, 0xE0);     // DISDL 7, centre
        ram.w8(l + 0x19, 60);       // base note
    }
    for (std::uint32_t i = 0; i < 0x200; i += 2) ram.w16(kBank + 0x1000 + i, 0x4000);
    // Sequence bank and song.
    ram.w16(kSeqBank, 1);
    ram.w32(kSeqBank + 2, 6);
    const std::uint32_t song = kSeqBank + 6;
    ram.w16(song, 96);
    ram.w16(song + 2, 0);
    ram.w16(song + 4, 0x10);
    ram.w16(song + 6, 0);
    ram.w32(song + 8, 0);
    ram.w32(song + 12, 500000);
    ram.bytes(song + 0x10, {0x00, 60, 100, 96, 0, 0x00, 64, 100, 48, 96, 0x83});
}

void mailbox_tests() {
    Ram ram;
    build_image(ram);
    Driver d(ram.b.data());
    d.set_output_gain(8);
    d.start();
    CHECK(d.build() == Driver::Build::menu);

    // No request flag: nothing is taken.
    ram.command(0, {0x08, 0x00, 0x00});
    d.service();
    CHECK(ram.b[0x700] == 0x08 && d.commands() == 0);

    // Map change to map 0, then the song on control 3 in slot 1.
    ram.command(1, {0x01, 0x00, 0x03, 0x00, 0x00, 0x10});
    ram.request();
    d.service();
    CHECK_EQ(int(ram.b[0x4E0] & 0x80), 0);
    CHECK(ram.r16(0x700) == 0 && ram.r16(0x710) == 0);
    CHECK(ram.b[0x500] == 0x00 && ram.b[0x501] == 0x02 && ram.b[0x508] == 0x10);
    CHECK_EQ(int(ram.b[0x786]), 1);
    CHECK_EQ(int(ram.b[0x787]), 0);
    CHECK_EQ(d.commands(), std::uint64_t(2));
    CHECK(ram.b[0x800] == 0x08 && ram.b[0x810] == 0x01 && ram.b[0x812] == 0x03);
    CHECK(ram.r16(0x41A) == 0x20 && ram.b[0x820] == 0xFF && ram.b[0x82F] == 0xFF);

    // Song out of range: error flag 0x421 bit 2, no state change.
    send(ram, d, {0x01, 0x00, 0x04, 0x00, 0x02});
    CHECK(ram.b[0x788] == 0 && (ram.b[0x421] & 4));

    // Pause, resume; elapsed time counts from the first timer-B tick, then every 50.
    send(ram, d, {0x03, 0x00, 0x03});
    CHECK_EQ(int(ram.b[0x786]), 3);
    send(ram, d, {0x04, 0x00, 0x03});
    CHECK_EQ(int(ram.b[0x786]), 1);
    d.advance(88 * 51);
    CHECK_EQ(int(ram.r16(0x7B6)), 2);
    send(ram, d, {0x02, 0x00, 0x03});
    CHECK_EQ(int(ram.b[0x786]), 0);

    // A mono 8-bit PCM stream as the game starts it: stream 0, DISDL 6 centred, 0x7D000, 8192 samples, OCT -2.
    for (std::uint32_t i = 0; i < 0x2000; ++i) ram.w8(0x7D000 + i, 0x40);
    std::vector<std::int16_t> out(2 * 44100);
    d.take(out.data(), out.size() / 2);
    send(ram, d, {0x85, 0x00, 0x10, 0xC0, 0x7D, 0x00, 0x20, 0x00, 0x70, 0x00, 0x00, 0x00, 0x00});
    const std::uint16_t r0 = reg(d, 0, 0);
    CHECK_EQ(int(r0 & 0x7F), 0x37);  // LPCTL 1, 8-bit, SA 0x7xxxx
    CHECK_EQ(int(reg(d, 0, 2)), 0xD000);
    CHECK_EQ(int(reg(d, 0, 6)), 0x1FFF);
    CHECK(d.chip().slot(0).sounding);
    d.advance(4096 * 4 + 704);  // 4096 samples at a quarter rate, then a position update
    CHECK_EQ(int(ram.b[0x7A0]), 1);
    const std::size_t n = d.take(out.data(), out.size() / 2);
    CHECK_EQ(n, std::size_t(4096 * 4 + 704));
    CHECK(out[400] > 0 && out[400] == out[401]);
    CHECK(out[400] > 0x1F00 && out[400] < 0x2100);  // 0x4000 at DISDL 6: 6 dB down
    d.advance(4096 * 4);
    CHECK_EQ(int(ram.b[0x7A0]), 0);  // looped back to the first half
    send(ram, d, {0x86, 0x00, 0x00});
    CHECK(d.chip().slot(0).eg == Scsp::Eg::release);

    // CD-DA level and pan.
    ram.command(0, {0x80, 0x00, 0xC0, 0xC0});
    ram.command(1, {0x81, 0x00, 0x0F, 0x1F});
    ram.request();
    d.service();
    CHECK(d.cd_level(0) == 6 && d.cd_level(1) == 6 && d.cd_pan(0) == 0x0F && d.cd_pan(1) == 0x1F);
}

void voice_tests() {
    Ram ram;
    build_image(ram);
    Driver d(ram.b.data());
    d.start();
    send(ram, d, {0x08, 0x00, 0x00});

    // Note on, channel 0, program 0, the base note: slot 0 (the ring's first), OCT 0 FNS 0, TL from the layer.
    midi(ram, d, 1, 0x00, 60, 100);
    Driver::VoiceView v = d.voice(0);
    CHECK(v.keyed && v.ch == 0 && v.note == 60 && v.ctrl == 0);
    CHECK_EQ(d.free_voices(), 31);
    CHECK(d.chip().slot(0).eg != Scsp::Eg::release);
    CHECK_EQ(int(reg(d, 0, 0x10)), 0);
    CHECK_EQ(int(reg(d, 0, 0) & 0x0F), 2);     // SA = bank + 0x1000
    CHECK_EQ(int(reg(d, 0, 2)), 0x1000);
    // A semitone up on the next slot of the ring (slot 8): FNS floor(1024 * (2^(1/12) - 1)) = 60.
    midi(ram, d, 1, 0x00, 61, 100);
    CHECK(d.voice(8).keyed && d.voice(8).note == 61);
    CHECK_EQ(int(reg(d, 8, 0x10)), 60);
    // An octave down (control 1, channel 2): OCT -1.
    midi(ram, d, 1, 0x22, 48, 100);
    CHECK(d.voice(16).keyed && d.voice(16).ctrl == 1 && d.voice(16).ch == 2);
    CHECK_EQ(int(reg(d, 16, 0x10)), 0x7800);
    // Note off: released, back in the free count.
    midi(ram, d, 0, 0x00, 61, 0);
    CHECK(!d.voice(8).keyed && d.chip().slot(8).eg == Scsp::Eg::release);
    CHECK_EQ(d.free_voices(), 30);
    // A note-on with velocity 0 is a note off.
    midi(ram, d, 1, 0x00, 60, 0);
    CHECK(!d.voice(0).keyed);
    midi(ram, d, 0, 0x22, 48, 0);
    CHECK_EQ(d.free_voices(), 32);

    // Pitch bend, range 2: full up = 0x1FFF >> 4 = 0x1FF (1/256 semitone), applied by timer A's group of slots.
    // The next free slot is ring position 3: slot 24.
    midi(ram, d, 1, 0x00, 60, 100);
    CHECK(d.voice(24).keyed);
    midi(ram, d, 6, 0x00, 0x7F, 0x7F);
    d.advance(178 * 4);  // four timer-A ticks: every group once
    CHECK_EQ(int(reg(d, 24, 0x10)), int(tables::fns((1 << 7) | (0xFF >> 1))));
    midi(ram, d, 0, 0x00, 60, 0);

    // Velocity level (program 1): curve x + 0, TL byte 0: level L = vel + 1, TL = ~(2L - 1) at channel volume
    // 0x80; CC7 63 -> volume 64 -> TL = ~(L - 1).
    midi(ram, d, 4, 0x01, 1, 0);
    midi(ram, d, 1, 0x01, 60, 100);
    int s = -1;
    for (int i = 0; i < 32; ++i)
        if (d.voice(i).keyed && d.voice(i).ch == 1) s = i;
    CHECK(s >= 0);
    if (s >= 0) {
        CHECK_EQ(int(reg(d, s, 0x0C) & 0xFF), int(std::uint8_t(~201)));
        midi(ram, d, 3, 0x01, 7, 63);
        CHECK_EQ(int(reg(d, s, 0x0C) & 0xFF), int(std::uint8_t(~100)));
    }
    midi(ram, d, 3, 0x01, 7, 127);
    midi(ram, d, 0, 0x01, 60, 0);

    // Hold (CC64): note off while held keeps the slot keyed; releasing the pedal releases it.
    const int free_before = d.free_voices();
    midi(ram, d, 3, 0x00, 64, 127);
    midi(ram, d, 1, 0x00, 72, 100);
    midi(ram, d, 0, 0x00, 72, 0);
    CHECK_EQ(d.free_voices(), free_before - 1);
    midi(ram, d, 3, 0x00, 64, 0);
    CHECK_EQ(d.free_voices(), free_before);

    // Mono (program 2 on channel 3): a second note reuses the channel's slot; its note off plays the first again.
    midi(ram, d, 4, 0x03, 2, 0);
    midi(ram, d, 1, 0x03, 60, 100);
    s = -1;
    for (int i = 0; i < 32; ++i)
        if (d.voice(i).keyed && d.voice(i).ch == 3) s = i;
    CHECK(s >= 0);
    const int free_mono = d.free_voices();
    midi(ram, d, 1, 0x03, 67, 100);
    if (s >= 0) CHECK(d.voice(s).keyed && d.voice(s).note == 67);
    CHECK_EQ(d.free_voices(), free_mono);
    midi(ram, d, 0, 0x03, 67, 0);
    if (s >= 0) CHECK(d.voice(s).keyed && d.voice(s).note == 60);
    midi(ram, d, 0, 0x03, 60, 0);
    if (s >= 0) CHECK(!d.voice(s).keyed);

    // Stealing: 32 notes fill every slot; the 33rd takes the oldest voice's slot (no free voice left).
    Ram ram2;
    build_image(ram2);
    Driver e(ram2.b.data());
    e.start();
    send(ram2, e, {0x08, 0x00, 0x00});
    for (int k = 0; k < 32; ++k) midi(ram2, e, 1, 0x00, std::uint8_t(20 + k), 100);
    CHECK_EQ(e.free_voices(), 0);
    CHECK(e.voice(0).note == 20 && e.voice(31).note == 51);
    midi(ram2, e, 1, 0x00, 90, 100);
    CHECK_EQ(e.voice(0).note, std::uint8_t(90));
    CHECK_EQ(e.free_voices(), 0);
    CHECK_EQ(e.voice(8).note, std::uint8_t(21));
}

// The song: note 60 at the first timer-B tick, note 64 one beat later, the end once its note-off timer runs out.
// Step = 0x7D000 / (500000 / 96) = 98 (ticks << 8 a timer-B tick): note 60's gate (96 << 8) runs out at tick 251,
// note 64 starts at tick 251 with 12266 left of its gate, which runs out at tick 377: state 1 -> 0.
void song_tests() {
    Ram ram;
    build_image(ram);
    Driver d(ram.b.data());
    d.start();
    send(ram, d, {0x08, 0x00, 0x00});
    send(ram, d, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    CHECK_EQ(int(ram.b[0x780]), 1);
    const auto find = [&](std::uint8_t note) {
        for (int i = 0; i < 32; ++i)
            if (d.voice(i).keyed && d.voice(i).note == note) return i;
        return -1;
    };
    CHECK_EQ(find(60), -1);
    d.advance(88);
    CHECK(find(60) >= 0);
    d.advance(88 * 249);  // tick 250
    CHECK(find(60) >= 0 && find(64) < 0);
    d.advance(88);  // tick 251
    CHECK(find(60) < 0 && find(64) >= 0);
    d.advance(88 * 125);  // tick 376
    CHECK(find(64) >= 0);
    CHECK_EQ(int(ram.b[0x780]), 1);
    CHECK_EQ(int(ram.r16(0x7B0)), 8);  // ticks 1, 51, ..., 351
    d.advance(88);  // tick 377
    CHECK(find(64) < 0);
    CHECK_EQ(int(ram.b[0x780]), 0);
    CHECK_EQ(int(ram.b[0x781]), 0);
    CHECK_EQ(d.free_voices(), 32);

    // Volume: a fade from state 1 (to 0x3F over 2 steps of 50 ticks) is state 2 until it is done, then state 1.
    send(ram, d, {0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    send(ram, d, {0x05, 0x00, 0x00, 0x3F, 0x02});
    CHECK_EQ(int(ram.b[0x780]), 2);
    d.advance(88 * 50 * 3);
    CHECK_EQ(int(ram.b[0x780]), 1);
    send(ram, d, {0x02, 0x00, 0x00});
    CHECK_EQ(int(ram.b[0x780]), 0);

    // A song with a bad timebase: status 0x80, the state stays 1 (as on the 68000).
    ram.w16(kSeqBank + 6, 4);
    send(ram, d, {0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00});
    CHECK(ram.b[0x782] == 1 && ram.b[0x783] == 0x80);
}

// The race build's engine block: speed 5 (CC18 or word 0x7C2), load 2; entry 0 plays on slot 24.
void engine_tests() {
    Ram ram;
    build_image(ram);
    Driver d(ram.b.data());
    d.set_build(Driver::Build::race);
    d.start();  // no ID string in this image: the build set above stays
    send(ram, d, {0x08, 0x00, 0x00});
    for (int s = 24; s < 32; ++s) CHECK(d.voice(s).reserved);
    CHECK(!d.voice(23).reserved);
    const std::uint32_t e = 0x7F000;
    CHECK_EQ(ram.r16(e) << 16 | ram.r16(e + 2), int(kBank + 0x104));  // entry 0: program 0's first layer
    ram.w8(e + 7 + 5, 0x40);                                   // level at speed 5
    ram.w8(e + 0x2A + 2, 0x10);                                // load 2 offset
    ram.w16(e + 0x3A + 2 * 5, std::uint16_t(0x2000 + (1 << 10) + 0x123));  // OCT 1, FNS 0x123
    midi(ram, d, 3, 0x00, 18, 5);
    CHECK_EQ(ram.r16(0x7C2), std::uint16_t(5 * 0x45));
    ram.w16(0x7C2, 0x0500);
    ram.w32(0x7C4, 2);
    d.advance(178);
    CHECK_EQ(int(reg(d, 24, 0x10)), (1 << 11) | 0x123);
    CHECK_EQ(int(reg(d, 24, 0x0C) & 0xFF), 0x40 - 0x10 - 1);
    CHECK(d.chip().slot(24).eg != Scsp::Eg::release);
    CHECK_EQ(int(ram.b[e + 6] & 0x80), 0x80);
    CHECK_EQ(int(ram.r16(e + 4)), 0x300);
    // Load 3 (offset 0x50, more than the level): TL 0 (clamped).
    ram.w8(e + 0x2A + 3, 0x50);
    ram.w32(0x7C4, 3);
    d.advance(178);
    CHECK_EQ(int(reg(d, 24, 0x0C) & 0xFF), 0);
    // A music note never lands on the engine slots.
    for (int k = 0; k < 40; ++k) midi(ram, d, 1, 0x00, std::uint8_t(30 + k), 100);
    CHECK(d.voice(24).ch == 0 && d.voice(24).note == 0);
    // Engine off: slot 24 released.
    ram.w16(0x7C2, 0);
    d.advance(178);
    CHECK(d.chip().slot(24).eg == Scsp::Eg::release);
    CHECK_EQ(int(ram.b[e + 6]), 0);
    // CC18 table quirk: value 68 gives entry 69's word.
    midi(ram, d, 3, 0x00, 18, 68);
    CHECK_EQ(ram.r16(0x7C2), std::uint16_t(69 * 0x45));
}

// ---------------------------------------------------------------------------------------------------------------
// The native effects (src/snd/effects.h) on synthetic coefficients: an impulse gives the expected tap times and
// gains.

struct DspRegs {
    std::vector<std::uint8_t> r = std::vector<std::uint8_t>(0xEE4);
    void coef(int k, int v) {  // v / 4096, 13-bit in bits 15-3
        const std::uint16_t w = std::uint16_t(v << 3);
        r[0x700 + 2 * std::size_t(k)] = std::uint8_t(w >> 8), r[0x701 + 2 * std::size_t(k)] = std::uint8_t(w);
    }
    void madrs(int k, int v) {
        r[0x780 + 2 * std::size_t(k)] = std::uint8_t(v >> 8), r[0x781 + 2 * std::size_t(k)] = std::uint8_t(v);
    }
};

// Runs `n` samples with an impulse of `x` on input `in` at sample 0; returns EFREG[out] per sample.
std::vector<int> impulse(spe::snd::Effects& e, const DspRegs& g, int in, int out, int n, int x = 0x100000) {
    std::vector<int> r;
    for (int t = 0; t < n; ++t) {
        std::int32_t mixs[16] = {}, ef[16] = {};
        if (t == 0) mixs[in] = x;
        e.run(g.r.data(), mixs, ef);
        r.push_back(ef[out]);
    }
    return r;
}

int first_nonzero(const std::vector<int>& v, int from = 0) {
    for (int i = from; i < int(v.size()); ++i)
        if (v[std::size_t(i)] != 0) return i;
    return -1;
}

void effect_tests() {
    using spe::snd::DspKind;
    using spe::snd::Effects;
    // x = 0x100000 (1/8 of full scale); through two gains of 4095/4096 and >> 8: 4094.
    {
        // Echo + low-pass: taps at 100 and 60, each read as a pair averaged (C6 = C7 = 1/2), no damping (C8 0),
        // feedback 1/2 (C9), wet 1 (C10), no dry (C11).
        DspRegs g;
        for (int k : {0, 5, 10, 12, 13}) g.coef(k, 4095);
        g.coef(6, 2048), g.coef(7, 2048), g.coef(9, 2048);
        g.madrs(1, 100), g.madrs(2, 60);
        Effects e;
        e.use(DspKind::echo_lowpass);
        const std::vector<int> l = impulse(e, g, 0, 0, 400);
        e.use(DspKind::echo_lowpass);
        const std::vector<int> r = impulse(e, g, 0, 1, 400);
        CHECK_EQ(first_nonzero(l), 100);
        CHECK_EQ(first_nonzero(r), 60);
        CHECK(l[100] >= 4090 && l[100] <= 4095);
        CHECK(r[60] >= 4090 && r[60] <= 4095);
        // The ring is written with 1/2 x (damped A + damped B): B's pair puts in/4 at 60 and 61, read by A 100
        // later; A's pair puts in/4 at 100 and 101, read by B 60 later.
        CHECK_EQ(first_nonzero(l, 101), 160);
        CHECK(l[160] >= 1018 && l[160] <= 1024 && l[161] >= 1018 && l[161] <= 1024);
        CHECK_EQ(first_nonzero(r, 61), 120);
        CHECK(r[120] >= 1018 && r[120] <= 1024);
        CHECK_EQ(first_nonzero(r, 122), 160);  // A's echo at 100 and 101, read by B at 160 and 161
        // The low-pass on MIXS1 (EFREG2): y = 2 (C15 x + C18 y'): C15 = 1/2, C18 = 1/4 -> y[n] = x (1/2)^n.
        DspRegs b;
        for (int k : {0, 14, 20}) b.coef(k, 4095);
        b.coef(15, 2048), b.coef(18, 1024);
        e.use(DspKind::echo_lowpass);
        const std::vector<int> y = impulse(e, b, 1, 2, 8);
        CHECK(y[0] >= 4088 && y[0] <= 4096);
        for (int i = 1; i < 6; ++i) CHECK(std::abs(2 * y[std::size_t(i)] - y[std::size_t(i - 1)]) <= 2);
        // Biquad numerator: x'' alone (C17) appears 2 samples late.
        DspRegs b2;
        for (int k : {0, 14, 20}) b2.coef(k, 4095);
        b2.coef(17, 2048);
        e.use(DspKind::echo_lowpass);
        CHECK_EQ(first_nonzero(impulse(e, b2, 1, 2, 8)), 2);
    }
    {
        // Overdrive (SDNAME's graph): 11 doublings of x 3/4 (a gain of 1.5^11 = 86.5), clipped at full scale.
        DspRegs g;
        for (int k : {5, 16, 17}) g.coef(k, 4095);
        g.coef(15, 3072);
        Effects e;
        e.use(DspKind::echo_drive);
        const int small = impulse(e, g, 5, 4, 1, 0x1000)[0];
        CHECK(small >= 1370 && small <= 1385);  // 0x1000 x 86.5 >> 8 = 1384
        e.use(DspKind::echo_drive);
        CHECK(impulse(e, g, 5, 4, 1, 0x100000)[0] >= 32750);  // clipped: 0x7FFFFF >> 8
        // Its echo: MIXS0, taps at MADRS1 / MADRS2 to EFREG0 / EFREG1, wet C11, outputs C13 / C14.
        DspRegs h;
        for (int k : {0, 6, 11, 13, 14}) h.coef(k, 4095);
        h.madrs(1, 300), h.madrs(2, 200);
        e.use(DspKind::echo_drive);
        CHECK_EQ(first_nonzero(impulse(e, h, 0, 0, 400)), 300);
        e.use(DspKind::echo_drive);
        CHECK_EQ(first_nonzero(impulse(e, h, 0, 1, 400)), 200);
    }
    {
        // Race matrix: input g's four sends (C11+4g .. C14+4g): A and D through three two-pole stages (here each
        // y = 2 x 1/2 x: unity) to EFREG0 and EFREG1, B and C dry to EFREG0 and EFREG1.
        Effects e;
        for (int g = 0; g < 4; ++g) {
            for (int path = 0; path < 4; ++path) {
                DspRegs r;
                for (int k : {0, 5, 6, 7, 8, 53, 54}) r.coef(k, 4095);
                for (int k : {27, 30, 33, 36, 39, 42}) r.coef(k, 2048);
                r.coef(11 + 4 * g + path, 4095);
                e.use(DspKind::race_matrix);
                const std::vector<int> left = impulse(e, r, g, 0, 4);
                e.use(DspKind::race_matrix);
                const std::vector<int> right = impulse(e, r, g, 1, 4);
                const bool to_left = path == 0 || path == 1;
                CHECK((to_left ? left[0] : right[0]) >= 4080);
                CHECK_EQ(to_left ? right[0] : left[0], 0);
            }
        }
        // A filter stage's feedback: C28 = 1/4 -> 2 x 1/4: y[n] = y[n-1] / 2 through the first stage of A.
        DspRegs r;
        for (int k : {0, 5, 11, 53}) r.coef(k, 4095);
        for (int k : {27, 30, 33}) r.coef(k, 2048);
        r.coef(28, 1024);
        e.use(DspKind::race_matrix);
        const std::vector<int> y = impulse(e, r, 0, 0, 6);
        for (int i = 1; i < 5; ++i) CHECK(std::abs(2 * y[std::size_t(i)] - y[std::size_t(i - 1)]) <= 4);
        // Echo of MIXS4 to EFREG2/3 (C45/C46 pair, wet C49, outputs C55/C56), overdrive of MIXS5 to EFREG4.
        DspRegs q;
        for (int k : {0, 9, 49, 55, 56}) q.coef(k, 4095);
        q.coef(45, 2048), q.coef(46, 2048);
        q.madrs(1, 50), q.madrs(2, 70);
        e.use(DspKind::race_matrix);
        CHECK_EQ(first_nonzero(impulse(e, q, 4, 2, 100)), 50);
        e.use(DspKind::race_matrix);
        CHECK_EQ(first_nonzero(impulse(e, q, 4, 3, 100)), 70);
        // The mix variant: MIXS0-3 x C11-C14 summed to EFREG0 and EFREG1 (C23, C24).
        DspRegs m;
        for (int k : {5, 6, 7, 8, 13, 23, 24}) m.coef(k, 4095);
        e.use(DspKind::race_mix);
        CHECK(impulse(e, m, 2, 0, 1)[0] >= 4080);
        e.use(DspKind::race_mix);
        CHECK(impulse(e, m, 2, 1, 1)[0] >= 4080);
        e.use(DspKind::race_mix);
        CHECK_EQ(impulse(e, m, 1, 0, 1)[0], 0);
    }
    {
        // The ring size: RBL 0 = 8K words; a tap of 0x2000 + 5 wraps to 5.
        DspRegs g;
        for (int k : {0, 5, 10, 12}) g.coef(k, 4095);
        g.coef(6, 4095);
        g.madrs(1, 0x2005);
        Effects e;
        e.use(DspKind::echo_lowpass);
        CHECK_EQ(first_nonzero(impulse(e, g, 0, 0, 20)), 5);
        g.r[0x403] = 0x80;  // RBL 1 (word 0x402 bits 8-7): 16K words
        e.use(DspKind::echo_lowpass);
        CHECK_EQ(first_nonzero(impulse(e, g, 0, 0, 0x2010)), 0x2005);
    }
}

// The chip: a slot's output goes into its input mix at IMXL, and the effect's outputs come back through EFSDL/
// EFPAN of slots 0-15; MPRO that is no game program gives no effect.
void chip_effect_tests() {
    std::vector<std::uint8_t> ram(spe::snd::kSoundRamSize);
    for (std::uint32_t i = 0; i < 0x200; i += 2) ram[0x10000 + i] = 0x40;
    Scsp c(ram.data());
    c.write8(0x401, 0x0F);
    program_slot(c, 0, 0x001F, 0x3C1F);
    c.write8(0x16, 0x00);  // no direct send
    c.write8(0x15, 0x07);  // input mix 0 at 0 dB
    c.write8(0x17, 0xE0);  // EFREG0 returned at 0 dB
    c.write8(0x00, 0x18);  // key on
    c.write8(0x800, 0x12);
    std::int32_t l = 0, r = 0;
    c.render(l, r);
    CHECK(c.dsp_kind() == spe::snd::DspKind::unknown);
    CHECK(l == 0 && r == 0);  // no direct send, no effect for an unknown program
    c.write8(0x800, 0x00);
    c.render(l, r);
    CHECK(c.dsp_kind() == spe::snd::DspKind::none);
    // A DSP register write no longer reaches a slot: MPRO byte 0xB00 with bit 4 used to act as KYONEX on slot 18,
    // keying off slot 0 once its KYONB is cleared.
    c.write8(0x00, 0x00);
    c.write8(0xB00, 0x10);
    CHECK(c.slot(0).eg != Scsp::Eg::release);
    c.write8(0xB00, 0x00);
}

// Touring Car's two programs (stck_menu, stck_race; local/sound/STCKSD/dsp_programs.md) on synthetic coefficients.
// Runs `n` samples with `mix` on the input mixes and `ext` on EXTS0/1 at sample 0; returns every EFREG per sample.
std::vector<std::array<int, 16>> run_all(spe::snd::Effects& e, const DspRegs& g, std::initializer_list<std::pair<int, int>> mix,
                                         std::array<int, 2> ext, int n) {
    std::vector<std::array<int, 16>> r;
    for (int t = 0; t < n; ++t) {
        std::int32_t mixs[16] = {}, ef[16] = {}, exts[2] = {};
        if (t == 0) {
            for (const auto& [in, x] : mix) mixs[in] = x;
            exts[0] = ext[0], exts[1] = ext[1];
        }
        e.run(g.r.data(), mixs, ef, exts);
        std::array<int, 16> o{};
        for (int k = 0; k < 16; ++k) o[std::size_t(k)] = ef[k];
        r.push_back(o);
    }
    return r;
}
std::vector<int> column(const std::vector<std::array<int, 16>>& v, int k) {
    std::vector<int> c;
    for (const auto& o : v) c.push_back(o[std::size_t(k)]);
    return c;
}

void stck_effect_tests() {
    using spe::snd::DspKind;
    using spe::snd::Effects;
    // Both: EXTS0 x C5 x C6 to EFREG14, EXTS1 x C7 x C8 to EFREG15 (x = 0x100000 through two gains of 4095/4096 and
    // >> 8: 4094), nothing else; one sample, no memory.
    for (DspKind k : {DspKind::stck_menu, DspKind::stck_race}) {
        DspRegs g;
        for (int i : {5, 6, 7, 8}) g.coef(i, 4095);
        Effects e;
        e.use(k);
        const auto o = run_all(e, g, {}, {0x100000, -0x80000}, 3);
        CHECK_EQ(o[0][14], 4094);
        CHECK(o[0][15] <= -2046 && o[0][15] >= -2048);
        for (int i = 0; i < 14; ++i) CHECK_EQ(o[0][std::size_t(i)], 0);
        CHECK(o[1][14] == 0 && o[1][15] == 0);
        e.use(k);
        g.coef(6, 0);  // the second gain
        CHECK_EQ(run_all(e, g, {}, {0x100000, 0}, 1)[0][14], 0);
    }
    // The two biquads at pass-through (b0 = 1/2, doubled: y = x) and the reverb's dry path: an impulse comes out at
    // once at about unity; menu: MIXS1 to EFREG2/3, race: MIXS0 to EFREG0/1.
    for (DspKind k : {DspKind::stck_menu, DspKind::stck_race}) {
        const bool race = k == DspKind::stck_race;
        DspRegs g;
        for (int i : {0, 9, 33, 34, 35}) g.coef(i, 4095);
        g.coef(10, 2048), g.coef(15, 2048);
        Effects e;
        e.use(k);
        const auto o = run_all(e, g, {{race ? 0 : 1, 0x100000}}, {0, 0}, 4);
        const int l = o[0][race ? 0 : 2], r = o[0][race ? 1 : 3];
        CHECK(l >= 4085 && l <= 4095 && r == l);
        CHECK_EQ(o[0][race ? 2 : 0], 0);
        CHECK_EQ(o[1][race ? 0 : 2], 0);  // no feedback in the pass-through filters
        // The biquad's x'' (C12) alone: 2 samples late.
        g.coef(10, 0), g.coef(12, 2048);
        e.use(k);
        CHECK_EQ(first_nonzero(column(run_all(e, g, {{race ? 0 : 1, 0x100000}}, {0, 0}, 6), race ? 0 : 2)), 2);
        // The other input does not reach this reverb.
        e.use(k);
        g.coef(10, 2048), g.coef(12, 0);
        CHECK_EQ(first_nonzero(column(run_all(e, g, {{race ? 1 : 0, 0x100000}}, {0, 0}, 4), race ? 0 : 2)), -1);
    }
    // The reverb's delays (wet only): the input is written at M0 and read after the pre-delay M3 - M0; comb 1 (input
    // gain C24) writes at M1, read on the left at M5 (C20); comb 2 (C28) writes at M2, read on the right at M6 (C21).
    {
        DspRegs g;
        for (int i : {0, 9, 24, 28, 20, 21, 32, 34, 35}) g.coef(i, 4095);
        g.coef(10, 2048), g.coef(15, 2048);
        g.madrs(0, 0), g.madrs(3, 10), g.madrs(1, 100), g.madrs(5, 130), g.madrs(2, 200), g.madrs(6, 260);
        g.madrs(10, 7000);  // the echo's write (after the reverb's in the sample), off the reverb's words
        Effects e;
        e.use(DspKind::stck_menu);
        const auto o = run_all(e, g, {{1, 0x100000}}, {0, 0}, 300);
        CHECK_EQ(first_nonzero(column(o, 2)), 40);
        CHECK_EQ(first_nonzero(column(o, 3)), 70);
        CHECK(o[40][2] >= 4070 && o[40][2] <= 4095);
    }
    {
        // Menu, the second input: MIXS0 x C36 through two biquads (C37, C42 at pass-through), then the overdrive
        // (11 doublings of x C47 = 3/4: a gain of 86.5; x C48) into the echo's dry path (C54) to EFREG0/1 (C55/C56).
        DspRegs g;
        for (int i : {0, 36, 48, 54, 55, 56}) g.coef(i, 4095);
        g.coef(37, 2048), g.coef(42, 2048), g.coef(47, 3072);
        Effects e;
        e.use(DspKind::stck_menu);
        const int small = run_all(e, g, {{0, 0x1000}}, {0, 0}, 1)[0][0];
        CHECK(small >= 1355 && small <= 1390);  // 0x1000 x 86.5 >> 8 = 1384, less the 4095/4096 gains
        e.use(DspKind::stck_menu);
        CHECK(run_all(e, g, {{0, 0x100000}}, {0, 0}, 1)[0][1] >= 32700);  // clipped
        // The echo: taps M11 / M12 (pair C49/C50) to EFREG0 / EFREG1 (wet C53); the drive at unity (x 1/2, doubled).
        g.coef(47, 2048), g.coef(54, 0), g.coef(53, 4095), g.coef(49, 2048), g.coef(50, 2048);
        g.madrs(10, 0), g.madrs(11, 300), g.madrs(12, 200);
        e.use(DspKind::stck_menu);
        const auto o = run_all(e, g, {{0, 0x100000}}, {0, 0}, 400);
        CHECK_EQ(first_nonzero(column(o, 0)), 300);
        CHECK_EQ(first_nonzero(column(o, 1)), 200);
        CHECK(o[300][0] >= 4060 && o[300][0] <= 4095);
    }
    {
        // Race: MIXS0 through the first reverb (M0-M9) to EFREG0/1 and MIXS1 through the second (M10-M19; combs C51-C58,
        // taps C47-C50, wet C59, outputs C61/C62) to EFREG2/3, both in one run. The two regions are 4000 words apart, so
        // neither reads the other within the run. The first reverb's comb 1 has a loop (M4 -> M1, C25) and damping
        // (C27); the second's damping (C54) is set too: its own comb state stays 0, so its output is the one impulse
        // (a shared state would bring the first reverb's comb into the second's write, 5 samples earlier).
        DspRegs g;
        for (int i : {0, 9, 36, 24, 20, 32, 34, 25, 51, 47, 59, 61}) g.coef(i, 4095);
        for (int i : {10, 15, 37, 42, 27, 54}) g.coef(i, 2048);
        g.madrs(0, 4000), g.madrs(3, 4010), g.madrs(1, 4100), g.madrs(5, 4130), g.madrs(4, 4105);
        for (int m : {2, 6, 7, 8, 9}) g.madrs(m, 6000);
        g.madrs(10, 0), g.madrs(13, 20), g.madrs(11, 100), g.madrs(15, 150);
        for (int m : {12, 14, 16, 17, 18, 19}) g.madrs(m, 2000);
        Effects e;
        e.use(DspKind::stck_race);
        const auto o = run_all(e, g, {{0, 0x100000}, {1, 0x100000}}, {0, 0}, 1000);
        CHECK_EQ(first_nonzero(column(o, 0)), 40);
        CHECK_EQ(first_nonzero(column(o, 2)), 70);
        CHECK_EQ(first_nonzero(column(o, 0), 41), 45);  // the first reverb's loop: back into comb 1 after M4 - M1
        e.use(DspKind::stck_race);
        const auto only0 = run_all(e, g, {{0, 0x100000}}, {0, 0}, 1000);
        CHECK_EQ(first_nonzero(column(only0, 2)), -1);
    }
}

// The chip's CD-DA inputs (D0003): with no DSP program each goes out once, through EFSDL/EFPAN of slots 16/17 only
// (no double count), times MVOL; EXTS0/1 hold the sample; a level of 0 silences it. The driver's queue feeds one frame
// a sample and reads silence when empty.
void cdda_tests() {
    std::vector<std::uint8_t> ram(spe::snd::kSoundRamSize);
    Scsp c(ram.data());
    c.write8(0x401, 0x0F);           // MVOL 15: x 1
    c.write8(16 * 0x20 + 0x17, 0xFF);  // CD-DA left: level 7, hard left
    c.write8(17 * 0x20 + 0x17, 0xEF);  // CD-DA right: level 7, hard right
    std::int32_t l = 0, r = 0;
    // The output stage by default: x 27/8 (measured against the oracle, D0005 step (f)).
    c.render(l, r, 1000, -2000);
    CHECK_EQ(l, 3375);
    CHECK_EQ(r, -6750);
    c.set_output_gain(8);  // x 1 for the laws below
    c.render(l, r, 1000, -2000);
    CHECK_EQ(l, 1000);
    CHECK_EQ(r, -2000);
    CHECK_EQ(c.read16(0xEE0), 1000);
    CHECK_EQ(c.read16(0xEE2), std::uint16_t(-2000));
    c.set_effects(false);  // the direct path is not an effect
    c.render(l, r, 1000, -2000);
    CHECK(l == 1000 && r == -2000);
    c.write8(0x401, 0x0D);  // MVOL 13: x 1/2
    c.render(l, r, 1000, -2000);
    CHECK(l == 500 && r == -1000);
    c.write8(16 * 0x20 + 0x17, 0x1F);  // level 0: off
    c.render(l, r, 1000, 0);
    CHECK(l == 0 && r == 0);

    // Through the driver: the queued frames, in order, then silence.
    Ram dram;
    build_image(dram);
    Driver d(dram.b.data());
    d.set_output_gain(8);
    d.set_build(Driver::Build::menu);
    d.start();
    d.keep_all_output();
    send(dram, d, {0x88, 0x00, 16, 0xFF});  // the CD-DA inputs at level 7, hard left / right (the mixer command)
    send(dram, d, {0x88, 0x00, 17, 0xEF});
    const std::size_t before = d.available();
    const std::int16_t frames[4] = {300, -300, 600, -600};
    d.cdda_push(frames, 2);
    CHECK_EQ(d.cdda_queued(), std::size_t(2));
    d.advance(3);
    CHECK_EQ(d.cdda_queued(), std::size_t(0));
    std::vector<std::int16_t> out(d.available() * 2);
    d.take(out.data(), d.available());
    CHECK_EQ(out.size(), (before + 3) * 2);
    const std::size_t o = before * 2;
    CHECK(out[o] == 300 && out[o + 1] == -300 && out[o + 2] == 600 && out[o + 3] == -600);
    CHECK(out[o + 4] == 0 && out[o + 5] == 0);
    // The queue keeps at most kCddaMax frames, dropping the oldest.
    std::vector<std::int16_t> many(2 * (Driver::kCddaMax + 10), 7);
    d.cdda_push(many.data(), Driver::kCddaMax + 10);
    CHECK_EQ(d.cdda_queued(), Driver::kCddaMax);
    d.cdda_flush();
    CHECK_EQ(d.cdda_queued(), std::size_t(0));

    // The host's pacing (src/app/audio_record.cpp CddaFeed): each field the drive advances (75 x 1001 / 60000
    // sectors), the chip renders the field (44100 x 1001 / 60000 frames), then the host queues whole sectors up to
    // kCddaAhead past the drive's FAD. At every starting phase of the drive, every render finds its frames queued, and
    // the queue stays under kCddaMax. (Two sectors ahead runs dry at some phases.)
    const auto paced = [](std::uint32_t ahead) {
        bool ok = true;
        for (std::uint32_t start = 0; start < 60000; start += 250) {
            std::uint64_t sector_phase = start, sound_phase = 0, fad = 1000, cursor = 0, queued = 0;
            for (int field = 0; field < 400; ++field) {
                sector_phase += 75 * 1001;
                fad += sector_phase / 60000;
                sector_phase %= 60000;
                sound_phase += 44100ull * 1001;
                const std::uint64_t frames = sound_phase / 60000;
                sound_phase %= 60000;
                if (field > 0) ok = ok && queued >= frames;  // the first field renders before anything is queued
                queued -= std::min(queued, frames);
                if (field == 0) cursor = fad;  // the host's first look at the playing drive
                while (cursor < fad + ahead) ++cursor, queued += 588;
                ok = ok && queued <= Driver::kCddaMax;
            }
        }
        return ok;
    };
    CHECK(paced(Driver::kCddaAhead));
    CHECK(!paced(2));
}

// The driver's DSP side on a synthetic program: command 0x83 (lookup, errors, the 8-step fade, the load), command
// 0x12 presets from the driver's table, 0x0C, and a parameter envelope with its note-on/off triggers.
void dsp_driver_tests() {
    Ram ram;
    build_image(ram);
    // Map 0: the test tone bank, DSP program 0 at 0x40000 (loaded), program 1 (not loaded), DSP work at 0x50000
    // (0x8100 bytes).
    ram.bytes(0xA000, {0x00, 0x02, 0x00, 0x00, 0x80, 0x00, 0x10, 0x00,   // tone bank 0
                       0x20, 0x04, 0x00, 0x00, 0x80, 0x00, 0x06, 0x00,   // program 0
                       0x21, 0x04, 0x10, 0x00, 0x00, 0x00, 0x06, 0x00,   // program 1, not loaded
                       0x30, 0x05, 0x00, 0x00, 0x80, 0x00, 0x81, 0x00,   // work
                       0xFF});
    const std::uint32_t p = 0x40000, work = 0x50000;
    ram.w8(p + 0x20, 1);     // RBL 1
    ram.w8(p + 0x22, 1);     // one parameter record
    ram.w8(p + 0x23, 0x20);  // presets on
    ram.w8(p + 0x24, 0x16);  // at COEF word 11
    ram.w16(p + 0x40 + 2 * 5, 0x7FF8);  // C5
    ram.w16(p + 0x40 + 0x80 + 2 * 1, 0x1234);  // MADRS1
    ram.w8(p + 0x40 + 0x100, 0x55);     // MPRO: not a game program
    // The record: channel 0, envelope; start level 0, no delay; segment 1: rate 0x10 to level 0x10, then hold;
    // release: rate 0x10 to level 0.
    ram.bytes(p + 0x540, {0x00, 0x0C, 0, 0, 0, 0, 0x00, 0x00, 0x10, 0x10, 0x00, 0x10, 0x00, 0x10, 0x10, 0x00,
                          0, 0, 0, 0, 0, 0, 0, 0});
    // The menu driver's preset table (0x4210): preset 2 = 1, 2, 3, 4.
    for (int i = 0; i < 4; ++i) ram.w16(0x4210 + 16 + 2 * std::uint32_t(i), std::uint16_t((i + 1) << 3));
    Driver d(ram.b.data());
    d.set_build(Driver::Build::menu);
    d.start();
    send(ram, d, {0x08, 0x00, 0x00});
    for (int s = 0; s < 16; ++s) {  // effect sends at level 7
        send(ram, d, {0x88, 0x00, std::uint8_t(s), 0xE0});
    }

    send(ram, d, {0x83, 0x00, 0x10});
    CHECK(ram.b[0x421] & 0x40);
    send(ram, d, {0x83, 0x00, 0x01});
    CHECK(ram.b[0x422] & 0x04);  // program 1 not loaded
    send(ram, d, {0x83, 0x00, 0x00});
    CHECK_EQ(int(ram.b[0x422] & 0x3e), 0);
    CHECK_EQ(d.dsp_fade(), 8);
    // Fade: one EFSDL step down every 4 timer-A ticks (712 samples); the mixer is deferred meanwhile.
    d.advance(712);
    CHECK_EQ(d.dsp_fade(), 7);
    CHECK_EQ(int(d.chip().read8(0x17) >> 5), 6);
    send(ram, d, {0x88, 0x00, 0x00, 0xE0});  // the parameter command writes the register directly
    d.advance(712 * 7);
    CHECK_EQ(d.dsp_fade(), 0);
    // Loaded: the image in the chip, flags and offset, RBL and ring address, work filled, mixer restored.
    CHECK_EQ(d.chip().read16(0x700 + 2 * 5), 0x7FF8);
    CHECK_EQ(d.chip().read16(0x782), 0x1234);
    CHECK_EQ(int(d.chip().read8(0x800)), 0x55);
    CHECK_EQ(int(ram.b[0x484]), 0x20);
    CHECK_EQ(int(ram.b[0x485]), 0x16);
    CHECK_EQ(d.chip().read16(0x402), std::uint16_t(1 << 7 | (work >> 13)));
    CHECK(ram.r16(work) == 0x6000 && ram.r16(work + 0x80FE) == 0x6000);
    CHECK(ram.r16(work + 0x8000) == 0 && ram.r16(work + 0x8100) == 0);  // parameter block cleared
    CHECK_EQ(int(d.chip().read8(0x17) >> 5), 7);
    d.advance(1);
    CHECK(d.chip().dsp_kind() == spe::snd::DspKind::unknown);

    // Preset 2 to group 1: COEF bytes 0x16 + 8 -> words 15-18.
    send(ram, d, {0x12, 0x00, 0x01, 0x02});
    for (int i = 0; i < 4; ++i) CHECK_EQ(d.chip().read16(0x700 + 0x16 + 8 + 2 * std::uint32_t(i)), std::uint16_t((i + 1) << 3));
    // CC80 = command 0x12 with group = channel: channel 2, preset 2 -> words 19-22.
    midi(ram, d, 3, 0x02, 80, 2);
    CHECK_EQ(d.chip().read16(0x700 + 0x16 + 16), std::uint16_t(1 << 3));

    // The parameter envelope (block at work + 0x8000): note on starts it at level 0, it rises 0x100 a step
    // (every 4 timer-A ticks) to 0x1000 and holds; note off releases it toward 0 at the same rate.
    const std::uint32_t block = work + 0x8000;
    midi(ram, d, 1, 0x00, 60, 100);
    d.advance(712);  // step 0: level 0
    CHECK_EQ(ram.r16(block), 0x0000);
    d.advance(712);  // the delay ends: segment 1
    d.advance(712 * 4);
    CHECK_EQ(ram.r16(block), 0x0400);
    d.advance(712 * 20);
    CHECK_EQ(ram.r16(block), 0x1000);
    midi(ram, d, 0, 0x00, 60, 0);
    d.advance(712 * 3);
    CHECK_EQ(ram.r16(block), 0x0D00);

    // 0x0C: program memory cleared, no effect.
    send(ram, d, {0x0C, 0x00});
    d.advance(1);
    CHECK(d.chip().dsp_kind() == spe::snd::DspKind::none);
    // 0x13: the 3D work reset.
    send(ram, d, {0x13, 0x00});
    CHECK(ram.b[0x48A] == 0x20 && ram.r16(0x4AC) == 0x2000 && ram.r16(0x4B8) == 0x2000);
    // A map change clears COEF.
    send(ram, d, {0x08, 0x00, 0x00});
    CHECK_EQ(d.chip().read16(0x700 + 2 * 5), 0);
}

}  // namespace

int main() {
    chip_tests();
    mailbox_tests();
    voice_tests();
    song_tests();
    engine_tests();
    effect_tests();
    chip_effect_tests();
    stck_effect_tests();
    cdda_tests();
    dsp_driver_tests();
    if (spe::test::failures == 0) std::printf("test_snd: ok\n");
    return spe::test::result();
}
