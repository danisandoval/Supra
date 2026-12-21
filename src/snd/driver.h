// The game's sound driver (SDDRVS / ESDDRVS / P2SDDRVS, 68000 code on the Saturn), reimplemented natively
// (docs/decisions/0003-sound-driver.md). It works on the Saturn's sound RAM image as the 68000 does: the game
// writes command slots at 0x700-0x77F and sets bit 7 of 0x4E0; the driver executes them, clears the slots' first
// two bytes and the bit, and writes the status words the game reads (0x780+2n sequence state, 0x7A0+2n PCM
// stream position, 0x7B0+2n elapsed time). The driver programs the sound chip's slot registers as the 68000 does
// (src/snd/scsp.h renders them natively).
//
// Ported function by function from ESDDRVS (68000 addresses in the comments; spec and listing in local/sound/):
// commands (driver.cpp), the MIDI event queue, channels, voice allocation, pitch/level/PEG/PLFO (music.cpp), the
// sequencer and its note-off timers (sequencer.cpp), the race engine block (engine.cpp), PCM streams (driver.cpp).
// SDDRVS (menus) is the same driver without the engine block; the build is detected from the ID string at 0x1020.
// The DSP side (dsp.cpp): program change 0x83/CC91 with its 8-step effect fade and the load, coefficient presets
// 0x12/CC80, DSP memory clears (0x08, 0x0C, 0x10), the 3D-sound reset 0x13 and target CC81-83 (gated off by every
// game program), the DSP parameter envelopes and LFOs with their note-on/off triggers (no game program has any).
// The programs themselves run as native effects (src/snd/effects.h).
// Not built: 3D-sound panning (0x5B10; no game program enables it), MIDI in/out (development station), hardware
// tests (0x89).
//
// Time: the driver's two timers run on the sample clock, as on the Saturn: timer A every 178 samples
// (247.75 Hz: pitch modulation, mono switch, engine) and timer B every 88 samples (501.14 Hz: sequencer, status
// words). advance() renders samples and runs the timers in between; the event queue is drained after each timer-B
// tick and after service() (the 68000's main loop drains it continuously). service() is one pass of the main
// loop's command check.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "snd/scsp.h"
#include "snd/stckssd.h"

namespace spe::snd {

inline constexpr std::uint32_t kSoundRamSize = 0x80000;
inline constexpr int kRate = 44100;

class Driver {
public:
    // Which of the game's three driver builds is loaded (the ID string at 0x1020 of the image).
    enum class Build : std::uint8_t { menu, race, race2p };

    // `ram`: the sound RAM image (kSoundRamSize bytes, big-endian), owned by the caller.
    explicit Driver(std::uint8_t* ram) : ram_(ram), chip_(ram) {}

    // The sound CPU on (SMPC SNDON): the driver starts from its reset entry. Off (SNDOFF): it stops, silent.
    void start();
    void stop();
    bool running() const { return running_; }
    // Touring Car's own driver (STCKSD, src/snd/stckssd.h) was started instead of SDDRVS.
    bool stckssd() const { return stckssd_; }
    Build build() const { return build_; }
    void set_build(Build b) { build_ = b; }  // for images without the ID string (tests, tools)

    // One pass of the main loop's command check: when bit 7 of 0x4E0 is set, execute every slot with a non-zero
    // first byte (0..7), clear its first two bytes, then clear the bit.
    void service();

    // Run the driver for `frames` samples: render the voices (stereo, appended to the output) and run the
    // timers due in that time.
    void advance(std::uint32_t frames);

    // Rendered stereo samples (interleaved L, R) not yet taken by the host. take() moves up to `frames` of them
    // to `out` and returns how many it moved. The output keeps at most one second; older samples are dropped
    // (a run with no audio device never takes them) unless keep_all_output() was called (offline rendering).
    std::size_t available() const { return out_.size() / 2; }
    std::size_t take(std::int16_t* out, std::size_t frames);
    void keep_all_output() { keep_all_ = true; }

    // CD-DA into the sound chip (its CD-DA inputs: the direct path through slots 16/17 and EXTS0/1 of the DSP).
    // The host queues the CD-DA the drive plays (stereo frames, interleaved L, R, 44.1 kHz) ahead of advance(), which
    // takes one frame a sample and reads silence when the queue is empty. The queue keeps at most kCddaMax frames
    // (the oldest are dropped). cdda_flush() empties it (the drive paused or seeked).
    static constexpr std::size_t kCddaMax = 8 * 588;
    // How far ahead of the drive's sector (FAD) the host queues, in sectors. The machine renders a field (735.7
    // frames, 1.25 sectors) before the host queues, and FAD is a whole sector behind the drive's phase, so 2 can run
    // a few frames dry every fourth field; 3 keeps 2 to 4 sectors queued at any phase (test_snd cdda_tests).
    static constexpr std::uint32_t kCddaAhead = 3;
    void cdda_push(const std::int16_t* frames, std::size_t count);
    void cdda_flush() { cdda_.clear(), cdda_read_ = 0; }
    std::size_t cdda_queued() const { return cdda_.size() / 2 - cdda_read_; }

    // CD-DA output levels set by the driver (EFSDL 0-7 of the CD-DA inputs, slots 16 and 17) and pans (EFPAN).
    std::uint8_t cd_level(int side) const { return std::uint8_t(chip_.read8(0x20 * std::uint32_t(16 + side) + 0x17) >> 5); }
    std::uint8_t cd_pan(int side) const { return std::uint8_t(chip_.read8(0x20 * std::uint32_t(16 + side) + 0x17) & 0x1f); }
    std::uint8_t master_volume() const { return std::uint8_t(chip_.read8(0x401) & 0x0f); }

    // Commands executed since start, for tests and traces.
    std::uint64_t commands() const { return commands_; }

    // The sound chip as the driver programmed it (registers and slot state), for tests and tools.
    const Scsp& chip() const { return chip_; }
    // Effects on or off (a dry render for comparison; tools only).
    void set_effects(bool on) { chip_.set_effects(on); }
    void set_output_gain(int eighths) { chip_.set_output_gain(eighths); }  // Scsp::set_output_gain
    // DSP program change pending: the effect sends still fading out before the load (0x8832).
    int dsp_fade() const { return fade_; }
    // Voice allocation state (0x882A free count, 0x88C0 ring of slot offsets), for tests.
    int free_voices() const { return free_; }
    // The slot a music voice record holds: control/channel/note, key-on flag (+5 bit 1).
    struct VoiceView {
        std::uint8_t ctrl, ch, note;
        bool keyed;
        bool reserved;
    };
    VoiceView voice(int slot) const;

private:
    // 0x7000 + ctrl * 0x200 + ch * 0x20: a MIDI channel.
    struct Channel {
        std::uint8_t program = 0;   // +0
        std::uint8_t pan = 0;       // +1: bit 7 CC10 set, bit 6 control pan (cmd 0x0E), bits 4-0 DIPAN
        std::uint8_t flags = 0;     // +3: bit 7 mono note stack in use, bit 6 sustain
        std::uint32_t bank = 0;     // +4: tone bank address
        std::int16_t bend = 0;      // +8: 1/256 semitone
        std::array<std::uint8_t, 3> stack{};  // +0xA-0xC: mono note stack, newest first
        std::uint8_t velocity = 0;  // +0xD
        std::uint8_t bias = 0;      // +0xE: s8 level bias from the voice
        std::uint8_t chvol = 0, cc7 = 0, cc11 = 0;  // +0x10-0x12 (CC7 + 1, CC11 + 1)
    };
    // 0x8000 + slot * 0x40: what the driver keeps per sound-chip slot.
    struct Voice {
        std::uint8_t flags = 0;     // +0: bit 7 reserved (engine), bit 6 PEG, bit 5 PLFO
        std::uint8_t ch = 0, note = 0, vel = 0;  // +1-3
        std::uint8_t send = 0;      // +4: copy of DISDL/DIPAN
        std::uint8_t state = 0;     // +5: bit 0 velocity level, bit 1 keyed, bit 3 held
        std::uint16_t ctrl = 0;     // +6: control number << 9
        std::uint32_t layer = 0;    // +8
        std::int32_t plfo_value = 0, plfo_base = 0, plfo_step = 0;  // +0xC, +0x10, +0x14
        std::uint16_t plfo_delay = 0, plfo_depth = 0, plfo_count = 0, plfo_fade = 0;  // +0x18-0x1E
        std::int32_t peg_level = 0, peg_rate = 0, peg_target = 0;  // +0x20, +0x24, +0x28 (level in the high word)
        std::uint16_t peg_delay = 0;  // +0x2C
        std::uint8_t peg_state = 0;   // +0x2E
        std::uint32_t peg_entry = 0;  // +0x30
        std::uint8_t pcm = 0;         // +0x34: 0x80 | stream when a PCM stream owns the slot
        std::uint8_t level = 0;       // +0x36
        std::int16_t last_pitch = 0;  // +0x38
    };
    // 0x8900: the layers of the note being keyed: layer address, slot offset (slot * 0x40), layer index.
    struct LayerEntry {
        std::uint32_t layer = 0;
        std::uint16_t slot = 0;
        std::uint16_t index = 0;
    };
    // 0x9900 + 0x60 * ctrl: a sequence player.
    struct Sequence {
        std::uint8_t flags = 0;      // +0: bit 7 active, bit 6 paused, bit 4 fading, bit 0 song ended
        std::uint8_t ctrl = 0, state = 0, status = 0;  // +1-3
        std::uint16_t timebase = 0;  // +6
        std::uint32_t tempo = 0, tempo_ticks = 0;  // +8, +0xC
        std::uint32_t song = 0;      // +0x10
        std::uint32_t step = 0;      // +0x14: ticks << 8 per timer-B tick
        std::uint32_t delta = 0;     // +0x18: countdown to the prefetched event (ticks << 8)
        std::uint32_t tempo_count = 0;  // +0x1C
        std::uint8_t pending = 0;    // +0x20: note-off timers running
        std::uint16_t att = 0;       // +0x22: attenuation << 8 (target while fading)
        std::uint16_t fade = 0;      // +0x24: current fade attenuation (8.8)
        std::uint16_t fade_rate = 0; // +0x26
        std::uint32_t gate = 0;      // +0x28 (ticks << 8)
        std::uint8_t ev_hi = 0, ev_status = 0, ev_d1 = 0, ev_d2 = 0;  // +0x2C-0x2F: prefetched event
        std::uint32_t base_step = 0;  // +0x30
        std::uint8_t elapsed_count = 0, fade_count = 0;  // +0x34, +0x35
    };
    // 0x56DA + 32 * ctrl: the song reader.
    struct Reader {
        std::uint32_t cur = 0, loop = 0, ret = 0, base = 0, tempo = 0, tempo_loop = 0;
        std::uint8_t refs = 0;
    };
    // 0x9C00 + 12 * n: a note-off timer.
    struct NoteTimer {
        std::uint8_t flags = 0;  // bit 7 in use, bit 0 channel bit 4
        std::uint8_t status = 0, note = 0, vel = 0;
        std::int32_t count = 0;
        std::uint8_t seq = 0;
    };

    std::uint8_t rd8(std::uint32_t a) const { return ram_[a & (kSoundRamSize - 1)]; }
    std::uint16_t rd16(std::uint32_t a) const { return std::uint16_t(rd8(a) << 8 | rd8(a + 1)); }
    std::uint32_t rd32(std::uint32_t a) const { return std::uint32_t(rd16(a)) << 16 | rd16(a + 2); }
    void wr8(std::uint32_t a, std::uint8_t v) { ram_[a & (kSoundRamSize - 1)] = v; }
    void wr16(std::uint32_t a, std::uint16_t v) { wr8(a, std::uint8_t(v >> 8)), wr8(a + 1, std::uint8_t(v)); }
    void wr32(std::uint32_t a, std::uint32_t v) { wr16(a, std::uint16_t(v >> 16)), wr16(a + 2, std::uint16_t(v)); }
    void error(std::uint32_t a, int bit) { wr8(a, std::uint8_t(rd8(a) | (1u << bit))); }
    void clear_error(std::uint32_t a, int bit) { wr8(a, std::uint8_t(rd8(a) & ~(1u << bit))); }
    // Slot register access (68000 address 0x100000 + slot * 0x20 + r).
    std::uint8_t sr8(int slot, int r) const { return chip_.read8(std::uint32_t(slot) * 0x20 + std::uint32_t(r)); }
    std::uint16_t sr16(int slot, int r) const { return chip_.read16(std::uint32_t(slot) * 0x20 + std::uint32_t(r)); }
    void sw8(int slot, int r, std::uint8_t v) { chip_.write8(std::uint32_t(slot) * 0x20 + std::uint32_t(r), v); }
    void sw16(int slot, int r, std::uint16_t v) { chip_.write16(std::uint32_t(slot) * 0x20 + std::uint32_t(r), v); }
    void sw32(int slot, int r, std::uint32_t v) { chip_.write32(std::uint32_t(slot) * 0x20 + std::uint32_t(r), v); }
    void key_off_slot(int slot) { sw8(slot, 0, std::uint8_t((sr8(slot, 0) & 7) | 0x10)); }
    // CC10 / cmd 0x0E pan value to DIPAN (0x31D8): p = v >> 2; p >= 16 ? p - 16 : 31 - p (0 -> 0x1F, 64 -> 0,
    // 127 -> 0x0F).
    static std::uint8_t pan_of(std::uint8_t v) {
        const int p = (v & 0x7f) >> 2;
        return std::uint8_t(p >= 16 ? p - 16 : 31 - p);
    }

    // driver.cpp: reset, commands, PCM streams, timers.
    void reset_chip();
    void reset_work();
    void execute(std::uint32_t slot);
    void log_command(std::uint32_t slot);
    bool find_bank(int id, std::uint32_t& addr);
    void map_change(std::uint8_t map);
    void mixer_select(std::uint32_t bank, int mixer);
    void mixer_apply();
    void clear_mixer();
    void ctrl_pan(std::uint32_t a);
    void pcm_start(std::uint32_t a);
    void pcm_stop(int stream);
    void pcm_change(std::uint32_t a);
    void pcm_positions();
    void timer_a();
    void timer_b();
    void mono_switch(std::uint8_t value);

    // music.cpp: the event queue and the voice engine.
    void queue(std::uint8_t status, std::uint8_t chan, std::uint8_t d1, std::uint8_t d2);
    void drain();
    void process(const std::uint8_t* e);
    Channel& channel() { return channels_[cur_chan_ >> 5]; }
    void note_on(int ch, std::uint8_t note, std::uint8_t vel);
    void note_off(int ch, std::uint8_t note, std::uint8_t vel);
    void key_layer(int ch, std::uint8_t note, std::uint8_t vel, std::uint16_t slot_off, std::uint32_t bank);
    void key_on_layers();
    std::uint16_t fm_source(std::uint8_t src, std::uint16_t slot_off) const;
    void controller(int ch, std::uint8_t cc, std::uint8_t value);
    void program_change(int ch, std::uint8_t program);
    void pitch_bend(int ch, std::uint8_t lsb, std::uint8_t msb);
    void set_pitch(int slot, std::int16_t mod);
    void plfo_init(Voice& v, std::uint32_t bank, std::uint32_t layer);
    std::int16_t plfo_run(Voice& v);
    void peg_init(Voice& v, std::uint32_t bank, std::uint32_t layer, std::int16_t& mod);
    std::int16_t peg_run(Voice& v);
    void peg_release(Voice& v);
    void pitch_modulation();
    void channel_volume(int ch, std::uint8_t which, std::uint8_t value);
    void ring_release(int pos);

    // sequencer.cpp
    void seq_start(int ctrl, std::uint32_t song, std::uint8_t prio, std::uint8_t flag);
    void seq_stop(int ctrl);
    void seq_pause(int ctrl);
    void seq_resume(int ctrl);
    void seq_volume(int ctrl, std::uint8_t volume, std::uint8_t time);
    void seq_tempo(int ctrl, std::int16_t t);
    void seq_stop_all();
    void seq_tick();
    void seq_play(int n);
    void seq_timer(NoteTimer& t);
    // Returns the second data byte as queued (a note-on's velocity less the sequence attenuation).
    std::uint8_t seq_emit(const Sequence& s, std::uint8_t status, std::uint8_t d1, std::uint8_t d2, std::uint8_t hi);
    void timer_start(int n, std::uint8_t status, std::uint8_t note, std::uint8_t vel, std::uint8_t hi, std::uint32_t count);
    void seq_notes_off(int n, bool free);
    void seq_write_status(const Sequence& s);
    struct Read {
        std::uint8_t code;  // 0 event, 1 end / no more tempo, else error
        std::uint32_t delta, gate;
        std::uint8_t status, chan, d1, d2;
    };
    Read seq_read(int mode, int ctrl);
    bool step_from_tempo(Sequence& s, std::uint32_t us_per_beat);

    // dsp.cpp
    void dsp_program(std::uint8_t n);
    void dsp_preset(std::uint8_t group, std::uint8_t preset);
    void dsp_3d_target(std::uint8_t x, std::uint8_t y, std::uint8_t z);
    void dsp_3d_reset();
    void dsp_tick();
    void dsp_load();
    void dsp_clear(std::uint32_t from, std::uint32_t to);
    void param_run();
    void param_note_on(int ch);
    void param_note_off(int ch);

    // engine.cpp
    void engine_init();
    void engine_tick();
    void engine_entry(std::uint32_t e, std::uint8_t r);

    std::uint8_t* ram_;
    Scsp chip_;
    Build build_ = Build::menu;
    bool running_ = false;
    bool keep_all_ = false;
    Stckssd stckssd_drv_;    // Touring Car's own driver (D0005), when its image is the one started (bound before each call)
    bool stckssd_ = false;

    // Command log and timers.
    std::uint32_t timer_a_phase_ = 0, timer_b_phase_ = 0;
    std::uint32_t ticks_since_command_ = 0;
    std::uint16_t log_index_ = 0;
    std::uint64_t commands_ = 0;

    // Voice engine (0x8800-0x88FF globals).
    std::array<Channel, 128> channels_{};
    std::array<Voice, 32> voices_{};
    std::array<std::uint16_t, 32> ring_{};  // 0x88C0: slot offsets (slot * 0x40)
    std::uint16_t alloc_ = 0, release_ = 0, free_ = 32;  // 0x8820, 0x8822 (byte offsets in the ring), 0x882A
    std::uint16_t cur_ctrl_ = 0, cur_chan_ = 0;  // 0x1800 (ctrl << 9), 0x180A (ctrl << 9 | ch << 5)
    std::array<LayerEntry, 33> layers_{};
    int layer_count_ = 0, layer_left_ = 0, layer_cursor_ = 0;  // 0x1828, 0x1824, D7 high word
    std::uint8_t mode_ = 0;      // 0x1815: voice play mode of the note being keyed
    std::uint16_t d0_high_ = 0;  // the 68000's D0 high word through a note-on (PEG start level quirk, 0x3B70)
    std::uint8_t tick_a_ = 0;    // 0x1827
    std::uint16_t group_ = 0x300;  // 0x13FE: the pitch-modulation group (patched immediate)
    std::uint8_t mono_ = 0;      // 0x1831
    std::array<std::uint8_t, 18> mixer_{};  // 0x187E: EFSDL/EFPAN of slots 0-17
    std::uint32_t mixer_bank_ = 0;
    std::uint16_t mixer_no_ = 0;
    std::array<std::uint8_t, 16> pairs_{};  // 0x1890: PCM stream slots, bit 7 in use
    std::array<std::array<std::uint8_t, 4>, 256> queue_{};  // 0x8A00
    std::uint8_t q_write_ = 0, q_read_ = 0;  // 0x8840, 0x8842

    // DSP (0x8804-0x8858) and the parameter records' state (0x8E00, 16 bytes each).
    struct Param {
        std::uint8_t mode = 0;    // +0: bits 3-2: 8 LFO, 0xC envelope
        std::uint8_t depth = 0;   // +1: LFO depth shift
        std::uint16_t cur = 0;    // +2
        std::uint16_t rate = 0;   // +4
        std::uint8_t step = 0;    // +6
        std::uint32_t rec = 0;    // +8: the record (0x18 bytes) in the program
        std::uint16_t delay = 0;  // +0xC
        std::uint16_t target = 0; // +0xE
    };
    std::uint32_t dsp_prog_ = 0, dsp_work_ = 0, dsp_size_ = 0;  // 0x8858, 0x8850, 0x8854
    std::uint32_t param_block_ = 0, records_ = 0;              // 0x8804, 0x882C
    std::uint8_t param_count_ = 0, fade_ = 0;                  // 0x8830, 0x8832
    std::array<Param, 32> params_{};
    std::array<std::uint8_t, 3> xyz_{};  // 0x34F6: the last CC81-83 values

    // Engine (0x8860-0x8867) and its slot table (0x1710).
    std::uint8_t engine_rpm_ = 0xff, engine_load_ = 0;
    std::uint32_t engine_bank_ = 0;
    std::array<std::uint16_t, 8> engine_slots_{};

    // Sequencer (0x9800-0x9FFF).
    std::array<Sequence, 8> seqs_{};
    std::array<Reader, 8> readers_{};
    std::array<NoteTimer, 32> timers_{};
    bool meters_ = false;
    std::uint8_t meter_count_ = 0, pcm_count_ = 0;

    std::vector<std::int16_t> out_;
    std::vector<std::int16_t> cdda_;  // queued CD-DA frames (L, R); cdda_read_ frames of them taken
    std::size_t cdda_read_ = 0;
    // The next queued CD-DA frame (silence when none).
    void cdda_next(std::int16_t& l, std::int16_t& r) {
        if (cdda_read_ * 2 >= cdda_.size()) {
            l = r = 0;
            return;
        }
        l = cdda_[cdda_read_ * 2];
        r = cdda_[cdda_read_ * 2 + 1];
        ++cdda_read_;
    }
};

}  // namespace spe::snd
