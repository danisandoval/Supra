// The driver's reset, command decoder, mixer and PCM stream commands, and its timers (ESDDRVS 0x1000-0x2450,
// 0x3E0A-0x3FB0, 0x4C92, 0x5386-0x5650).
#include "snd/driver.h"

#include <algorithm>
#include <cstring>

namespace spe::snd {

namespace {
// Sound RAM words of the driver that the game reads or writes (68000 addresses = sound RAM offsets).
constexpr std::uint32_t kLogIndex = 0x41A;     // command log index (word)
constexpr std::uint32_t kMonoFlag = 0x483;     // bit 7: mono output (the game writes it)
constexpr std::uint32_t kOptions = 0x4E1;      // bit 7: commands wait for the request flag
constexpr std::uint32_t kRequest = 0x4E0;      // bit 7: commands pending (the game sets it, the driver clears it)
constexpr std::uint32_t kAreaMap = 0x500;      // the current area map (32 entries of 8 bytes)
constexpr std::uint32_t kSlots = 0x700;        // 8 command slots of 16 bytes
constexpr std::uint32_t kSeqState = 0x780;     // per control number: state byte, status byte
constexpr std::uint32_t kMeters = 0x790;       // level meters (cmd 0x0A)
constexpr std::uint32_t kPcmPos = 0x7A0;       // per PCM stream: the play position's bits 15-12
constexpr std::uint32_t kLog = 0x800;          // command log: 128 entries of 16 bytes
constexpr std::uint32_t kMaps = 0xA000;        // the area maps as loaded with the driver

constexpr std::uint32_t kTimerA = 178;  // samples per timer-A tick (TIMA 0x4E)
constexpr std::uint32_t kTimerB = 88;   // samples per timer-B tick (TIMB 0xD4, /2)
constexpr std::size_t kMaxOut = 2 * kRate;  // one second of stereo samples
}  // namespace

void Driver::start() {
    stckssd_ = false;
    if (Stckssd::recognise(ram_)) {
        // Touring Car's own driver ("Ver3.4.4|97 6/1 |StV&Sat byHiroF" at 0x400): src/snd/stckssd.h.
        chip_.reset();
        stckssd_drv_.bind(ram_, &chip_);
        stckssd_drv_.reset();
        stckssd_ = true;
        running_ = true;
        return;
    }
    // The build, from the ID string the image carries at 0x1020 (ESDDRVS "Rally 10/18 Nao", P2SDDRVS
    // "Ver1.40-c<RALLY>", SDDRVS "Ver1.31").
    char id[32];
    for (std::uint32_t i = 0; i < sizeof id; ++i) id[i] = char(rd8(0x1020 + i));
    if (std::memcmp(id, "Rally ", 6) == 0) build_ = Build::race;
    else if (std::memcmp(id, "Ver1.40-c<RALLY>", 16) == 0) build_ = Build::race2p;
    else if (std::memcmp(id, "Ver1.", 5) == 0) build_ = Build::menu;
    else if (id[0] != 0) {
        // Another driver's ID (Touring Car's own driver, "Ver3.4.4" at 0x44C, has text here; D0002): this driver
        // does not run, and the image is left as the game loaded it. The game's handshake is answered by its port's
        // stand-in. (An image with no ID, a test's, keeps the build set_build() chose.)
        running_ = false;
        return;
    }
    reset_chip();
    reset_work();
    timer_a_phase_ = timer_b_phase_ = 0;
    ticks_since_command_ = 0;
    // The engine table base and a word the driver writes and never reads (0x7D8, 0x7DC).
    wr32(0x7D8, 0x0007F000);
    wr32(0x7DC, 0x00000800);
    running_ = true;
}

void Driver::stop() {
    running_ = false;
    stckssd_ = false;
    chip_.reset();
}

// 0x3E0A: sound chip init: 512 KB mode, every slot register 0, TL 0xFF, key off (KYONEX), MVOL 15. (DSP memory,
// timers and interrupt levels are not modelled.)
void Driver::reset_chip() {
    chip_.reset();
    chip_.write8(0x400, 0x02);
    for (int s = 0; s < 32; ++s) sw8(s, 0x0D, 0xff);
    for (int s = 0; s < 32; ++s) sw8(s, 0x00, 0x10);
    chip_.write8(0x401, 0x0f);
}

// 0x3F54: clear the work RAM, build the voice ring (slots 0, 8, 16, 24, 1, 9, ...), 32 free voices, the PCM stream
// slot pairs 0-15, no engine bank (0x192C).
void Driver::reset_work() {
    channels_ = {};
    voices_ = {};
    for (int i = 0; i < 32; ++i) ring_[std::size_t((i & 7) * 4 + (i >> 3))] = std::uint16_t(i * 0x40);
    alloc_ = release_ = 0;
    free_ = 32;
    cur_ctrl_ = cur_chan_ = 0;
    layers_ = {};
    layer_count_ = layer_left_ = layer_cursor_ = 0;
    mode_ = 0;
    tick_a_ = 0;
    mono_ = 0;
    mixer_ = {};
    mixer_bank_ = 0;
    mixer_no_ = 0;
    for (int i = 0; i < 16; ++i) pairs_[std::size_t(i)] = std::uint8_t(i);
    q_write_ = q_read_ = 0;
    engine_rpm_ = 0xff;
    engine_load_ = 0;
    engine_bank_ = 0;
    engine_slots_ = {};
    seqs_ = {};
    readers_ = {};
    timers_ = {};
    meters_ = false;
    meter_count_ = pcm_count_ = 0;
    log_index_ = 0;
    dsp_prog_ = dsp_work_ = dsp_size_ = 0;
    param_block_ = records_ = 0;
    param_count_ = fade_ = 0;
    params_ = {};
}

void Driver::service() {
    if (!running_) return;
    if (stckssd_) {
        stckssd_drv_.bind(ram_, &chip_);
        stckssd_drv_.service();
        return;
    }
    const bool handshake = (rd8(kOptions) & 0x80) != 0;
    if (handshake && !(rd8(kRequest) & 0x80)) return;
    for (std::uint32_t n = 0; n < 8; ++n) {
        const std::uint32_t p = kSlots + 16 * n;
        if (rd8(p) == 0) continue;
        log_command(p);
        execute(p);
        wr16(p, 0);
    }
    if (handshake) wr8(kRequest, std::uint8_t(rd8(kRequest) & 0x7f));
    drain();
}

// 0x1CCA: every command is logged first: slot bytes 0-13 and the timer-B ticks since the previous command; the
// next entry is filled with 0xFF; the new index also goes to 0x41A.
void Driver::log_command(std::uint32_t p) {
    const std::uint32_t e = kLog + log_index_;
    for (std::uint32_t i = 0; i < 14; ++i) wr8(e + i, rd8(p + i));
    wr16(e + 14, std::uint16_t(ticks_since_command_));
    ticks_since_command_ = 0;
    log_index_ = std::uint16_t((log_index_ + 0x10) & 0x7F0);
    for (std::uint32_t i = 0; i < 16; ++i) wr8(kLog + log_index_ + i, 0xff);
    wr16(kLogIndex, log_index_);
    ++commands_;
}

// 0x1D20: code < 0x20 by the table at 0x1DD8, 0x80-0x90 by code & 0x0F (0x90 acts as 0x80).
void Driver::execute(std::uint32_t p) {
    const std::uint8_t code = rd8(p);
    const std::uint32_t a = p + 2;  // parameters
    if (code < 0x20) {
        switch (code) {
        case 0x01: {  // 0x1E58 + 0x25CE: sequence start: control, sequence bank id, song, priority, flag
            const int ctrl = rd8(a) & 7;
            const std::uint8_t id = rd8(a + 1);
            std::uint32_t e = kAreaMap;
            int n = 0;
            for (; n < 32 && !(rd8(e) & 0x80); ++n, e += 8)
                if ((rd8(e) & 0x70) == 0x10 && (rd8(e) & 0x0f) == id) break;
            if (n == 32 || (rd8(e) & 0x80)) return error(0x423, 6);
            clear_error(0x423, 6);
            if (!(rd8(e + 4) & 0x80)) return error(0x422, 0);
            clear_error(0x422, 0);
            const std::uint32_t bank = rd32(e) & 0xFFFFF;
            const std::uint16_t song = rd8(a + 2);
            if (song >= rd16(bank)) return error(0x421, 2);
            clear_error(0x421, 2);
            return seq_start(ctrl, bank + rd32(bank + 2 + 4 * song), rd8(a + 3), rd8(a + 4));
        }
        case 0x02:  // 0x1E76: stop; [3] bit 7 also queues CC 0x78 on channel 0 (a no-op controller)
            seq_stop(rd8(a) & 7);
            if (rd8(a + 1) & 0x80) queue(3, std::uint8_t((rd8(a) & 7) << 5), 0x78, 0x40);
            return;
        case 0x03: return seq_pause(rd8(a) & 7);
        case 0x04: return seq_resume(rd8(a) & 7);
        case 0x05: return seq_volume(rd8(a) & 7, rd8(a + 1), rd8(a + 2));
        case 0x06:  // 0x1EDE: stop all sequences, then fast release (RR 31) on every slot
            seq_stop_all();
            for (int s = 0; s < 32; ++s) sw8(s, 0x0B, std::uint8_t(sr8(s, 0x0B) | 0x1f));
            return;
        case 0x07: return seq_tempo(rd8(a) & 7, std::int16_t(rd16(a + 2)));
        case 0x08: return map_change(rd8(a));
        case 0x09:  // 0x1EF4: direct MIDI: the four bytes go to the event queue as they are
            return queue(rd8(a), rd8(a + 1), rd8(a + 2), rd8(a + 3));
        case 0x0A: meters_ = true; return;
        case 0x0B: meters_ = false; return;
        case 0x0D: {  // 0x1F3C: re-init (command log index and tick count kept), sequence states cleared
            const std::uint16_t keep_log = log_index_;
            const std::uint32_t keep_ticks = ticks_since_command_;
            reset_chip();
            reset_work();
            log_index_ = keep_log;
            ticks_since_command_ = keep_ticks;
            for (std::uint32_t i = 0; i < 16; ++i) wr8(kSeqState + i, 0);
            return;
        }
        case 0x0E: return ctrl_pan(a);
        case 0x10:  // 0x23C4: reset group, each flag byte == 1 acts
            if (rd8(a) == 1) {
                seq_stop_all();
                for (int s = 0; s < 32; ++s) sw8(s, 0x0B, std::uint8_t(sr8(s, 0x0B) | 0x1f));
                for (std::uint32_t i = 0; i < 16; ++i) wr8(kSeqState + i, 0);
            }
            if (rd8(a + 1) == 1)
                for (int s = 0; s < 8; ++s) pcm_stop(s);
            if (rd8(a + 2) == 1) {  // CD-DA muted
                sw8(16, 0x17, 0);
                sw8(17, 0x17, 0);
            }
            if (rd8(a + 3) == 1) {  // DSP off: inputs, outputs, MPRO, MADRS, COEF, TEMP cleared
                for (int s = 0; s < 16; ++s) sw8(s, 0x15, 0);
                clear_mixer();
                dsp_clear(0x700, 0xE00);
                mixer_apply();
            }
            if (rd8(a + 4) == 1) clear_mixer();
            return;
        case 0x0C: return dsp_clear(0x800, 0xC00);  // 0x1F2A: DSP program memory cleared (effects off)
        case 0x12: return dsp_preset(rd8(a), rd8(a + 1));
        case 0x13: return dsp_3d_reset();
        default:
            // 0x11 lands in the middle of a 6-byte jump in the 68000's table (as 0x8C-0x8F do). 0x00, 0x0F,
            // 0x14-0x1F: nothing.
            return;
        }
    }
    if (code < 0x80 || code >= 0x91) return;
    switch (code & 0x0f) {
    case 0x0:  // 0x1FF8: CD-DA level: EFSDL of the CD-DA inputs (slots 16, 17), pan kept (cleared in mono)
        for (int side = 0; side < 2; ++side) {
            std::uint8_t v = std::uint8_t((rd8(a + std::uint32_t(side)) & 0xe0) | (mixer_[std::size_t(16 + side)] & 0x1f));
            if (mono_ & 0x80) v &= 0xe0;
            mixer_[std::size_t(16 + side)] = v;
            sw8(16 + side, 0x17, v);
        }
        return;
    case 0x1:  // 0x203C: CD-DA pan
        for (int side = 0; side < 2; ++side) {
            std::uint8_t v = std::uint8_t((rd8(a + std::uint32_t(side)) & 0x1f) | (mixer_[std::size_t(16 + side)] & 0xe0));
            if (mono_ & 0x80) v &= 0xe0;
            mixer_[std::size_t(16 + side)] = v;
            sw8(16 + side, 0x17, v);
        }
        return;
    case 0x2:  // 0x2080: total volume
        chip_.write8(0x401, std::uint8_t(rd8(a) & 0x0f));
        return;
    case 0x5: return pcm_start(a);
    case 0x6: return pcm_stop(rd8(a) & 7);
    case 0x7: {  // 0x1A6E: mixer change: tone bank id, mixer number
        std::uint32_t bank = 0;
        if (!find_bank(rd8(a), bank)) return;
        mixer_no_ = rd8(a + 1) & 0x7f;
        mixer_bank_ = bank;
        return mixer_select(mixer_bank_, mixer_no_);
    }
    case 0x8:  // 0x238A: mixer parameter: one slot's effect send byte (16, 17: the CD-DA inputs)
        if (rd8(a) < 0x12) {
            mixer_[rd8(a)] = rd8(a + 1);
            sw8(rd8(a), 0x17, rd8(a + 1));
        }
        return;
    case 0xA: return pcm_change(a);
    case 0x3: return dsp_program(rd8(a));  // 0x208C
    default:
        // 0x89 hardware tests (debug); 0x84 and 0x8B do nothing; 0x8C-0x8F jump into
        // the middle of the 68000's table (never sent).
        return;
    }
}

// 0x1A8A: the tone bank with id `id` in the current area map. Fails (0x423 bit 2) when it is missing or not
// loaded; the address is still returned for an entry that is present but not loaded (the map change stores it).
bool Driver::find_bank(int id, std::uint32_t& addr) {
    id &= 0x0f;
    addr = 0;
    std::uint32_t e = kAreaMap;
    for (int n = 0; n < 32; ++n, e += 8) {
        const std::uint8_t b = rd8(e);
        if (b & 0x80) break;
        if ((b & 0x70) != 0 || (b & 0x0f) != id) continue;
        addr = std::uint32_t(rd16(e) & 0x0f) << 16 | rd16(e + 2);
        if (rd8(e + 4) & 0x80) return true;
        break;
    }
    error(0x423, 2);
    return false;
}

// 0x1B68 / 0x1B76 / 0x3D9E: area map change.
void Driver::map_change(std::uint8_t map) {
    for (std::uint32_t i = 0; i < 0x100; ++i) wr8(kAreaMap + i, 0);
    for (Channel& c : channels_) c.bank = 0;
    for (Voice& v : voices_) v.flags = v.pcm = 0, v.layer = 0;
    // Skip `map` maps (8-byte entries, each map ended by one byte with bit 7 set: the next starts right after it),
    // copy 0x100 bytes of the next one to 0x500.
    std::uint32_t src = kMaps;
    bool ok = true;
    for (int n = 0; ok && n < map; ++n) {
        while (!(rd8(src) & 0x80)) {
            src += 8;
            if (src > 0xB000) {
                ok = false;
                break;
            }
        }
        src += 1;
    }
    if (!ok) {
        error(0x423, 1);
    } else {
        for (std::uint32_t i = 0; i < 0x100; ++i) wr8(kAreaMap + i, rd8(src + i));
        if (build_ != Build::menu) engine_init();
    }
    dsp_clear(0x700, 0xC00);  // COEF, MADRS, MPRO: effects off until the next program change
    // 0x3D9E: every channel of every control: tone bank 0 (stored even when it is not loaded yet), volume 0x80.
    for (Channel& c : channels_) {
        std::uint32_t bank = 0;
        find_bank(0, bank);
        c.bank = bank;
        c.chvol = c.cc7 = c.cc11 = 0x80;
    }
}

// 0x1AEC: mixer entry `mixer` (18 bytes) of tone bank `bank`: its 16 effect send bytes to slots 0-15.
void Driver::mixer_select(std::uint32_t bank, int mixer) {
    if (bank == 0) return;
    const std::uint32_t end = bank + std::uint32_t(std::int32_t(std::int16_t(rd16(bank + 2))));
    const std::uint32_t entry = bank + std::uint32_t(std::int32_t(std::int16_t(rd16(bank)))) + std::uint32_t(18 * mixer);
    if (entry >= end) {
        error(0x423, 0);
        return clear_mixer();
    }
    for (std::uint32_t i = 0; i < 16; ++i) mixer_[i] = rd8(entry + i);
    mixer_apply();
}

// 0x1B1A: the mixer copy to reg 0x17 of slots 0-15 (pans cleared in mono); deferred while a DSP program change
// fades the sends out (the load applies it).
void Driver::mixer_apply() {
    if (fade_) return;
    for (int s = 0; s < 16; ++s)
        sw8(s, 0x17, (mono_ & 0x80) ? std::uint8_t(mixer_[std::size_t(s)] & 0xe0) : mixer_[std::size_t(s)]);
}

// 0x3EE4: reg 0x17 of slots 0-15 and the mixer copy cleared.
void Driver::clear_mixer() {
    for (int s = 0; s < 16; ++s) sw8(s, 0x17, 0);
    for (int i = 0; i < 16; ++i) mixer_[std::size_t(i)] = 0;
}

// 0x1F78: control pan: control (w & 0x700) >> 8; [1] bit 7 clears the override of its 16 channels, else the pan
// (CC10 mapping) is set on all 16 and rewritten on every slot record of that control.
void Driver::ctrl_pan(std::uint32_t a) {
    const std::uint16_t w = rd16(a);
    const std::uint16_t ctrl = std::uint16_t((w & 0x700) << 1);
    const std::uint8_t v = rd8(a + 1);
    if (v & 0x80) {
        for (int ch = 0; ch < 16; ++ch) channels_[std::size_t((ctrl >> 5) + ch)].pan &= 0x3f;
        return;
    }
    std::uint8_t pan = pan_of(v);
    for (int ch = 0; ch < 16; ++ch) channels_[std::size_t((ctrl >> 5) + ch)].pan = std::uint8_t(pan | 0xc0);
    if (mono_ & 0x80) pan = 0;
    for (int s = 0; s < 32; ++s) {
        if (voices_[std::size_t(s)].ctrl != ctrl) continue;
        const std::uint8_t r = std::uint8_t((sr8(s, 0x16) & 0xe0) | pan);
        sw8(s, 0x16, r);
        voices_[std::size_t(s)].send = r;
    }
}

// 0x2096: PCM stream start. [0] bit 7 stereo, bit 4 8-bit, bits 2-0 stream; [1] DISDL/DIPAN; [2-3] address >> 4;
// [4-5] length in samples; [6-7] pitch; [8]/[9] ISEL/IMXL left/right; [10] TL. Stream n uses its slot pair.
void Driver::pcm_start(std::uint32_t a) {
    const std::uint8_t mode = rd8(a);
    const int n = mode & 7;
    const std::uint32_t pcm_bits = std::uint32_t((mode & 0x10) | 0x20) << 16;  // PCM8B, LPCTL 1 (forward loop)
    const int l = pairs_[std::size_t(2 * n)] & 0x1f, r = pairs_[std::size_t(2 * n + 1)] & 0x1f;
    pairs_[std::size_t(2 * n)] |= 0x80;
    voices_[std::size_t(l)].pcm = std::uint8_t(0x80 | n);
    const std::uint32_t sa = std::uint32_t(rd16(a + 2)) << 4 | pcm_bits;
    const std::uint16_t lea = std::uint16_t(rd16(a + 4) - 1);
    if (mode & 0x80) {
        pairs_[std::size_t(2 * n + 1)] |= 0x80;
        voices_[std::size_t(r)].pcm = std::uint8_t(0x80 | n);
        sw8(l, 0, 0x10);
        sw8(r, 0, 0x10);
        sw16(l, 4, 0);
        sw16(r, 4, 0);
        sw32(l, 0, sa);
        for (int s : {l, r}) {
            sw8(s, 0x0C, 0);
            sw8(s, 0x0D, rd8(a + 10));
            sw16(s, 0x0E, 0);
        }
        sw16(l, 0x12, 0);
        sw16(r, 0x12, 0);
        sw16(l, 6, lea);
        sw16(r, 6, lea);
        // The right buffer follows the left one: length samples later.
        const std::uint32_t len = std::uint32_t(lea) + 1;
        sw32(r, 0, sa + len * ((pcm_bits & 0x100000) ? 1 : 2));
        std::uint8_t send = std::uint8_t((rd8(a + 1) & 0xe0) | 0x0f);
        if (mono_ & 0x80) send &= 0xf0;
        sw8(l, 0x16, send);
        voices_[std::size_t(l)].send = send;
        sw8(r, 0x16, std::uint8_t(send | 0x10));
        voices_[std::size_t(r)].send = std::uint8_t(send | 0x10);
        sw32(l, 8, 0x001f001f);
        sw32(r, 8, 0x001f001f);
        sw8(l, 0x15, rd8(a + 8));
        sw8(r, 0x15, rd8(a + 9));
        sw16(l, 0x10, rd16(a + 6));
        sw16(r, 0x10, rd16(a + 6));
        sw8(l, 0, 0x08);
        sw8(r, 0, 0x18);  // KYONEX: both start together
        return;
    }
    // Mono (0x21C4): the right slot of the pair is keyed off and given back.
    pairs_[std::size_t(2 * n + 1)] &= 0x7f;
    voices_[std::size_t(r)].pcm = 0;
    sw8(l, 0, 0x10);
    sw8(r, 0, 0x10);
    sw16(l, 4, 0);
    sw32(l, 0, sa);
    sw8(l, 0x0C, 0);
    sw8(l, 0x0D, rd8(a + 10));
    sw16(l, 0x0E, 0);
    sw16(l, 0x12, 0);
    sw16(l, 6, lea);
    std::uint8_t send = rd8(a + 1);
    if (mono_ & 0x80) send &= 0xf0;
    sw8(l, 0x16, send);
    sw32(l, 8, 0x001f001f);
    sw8(l, 0x15, rd8(a + 8));
    sw16(l, 0x10, rd16(a + 6));
    sw8(l, 0, 0x18);
    voices_[std::size_t(l)].send = send;
}

// 0x2346: PCM stream stop: key off both slots, release them.
void Driver::pcm_stop(int stream) {
    for (int side = 0; side < 2; ++side) {
        std::uint8_t& p = pairs_[std::size_t(2 * stream + side)];
        if (!(p & 0x80)) continue;
        p &= 0x7f;
        voices_[std::size_t(p & 0x1f)].pcm = 0;
        sw8(p & 0x1f, 0, 0x10);
    }
}

// 0x2288: PCM stream parameters: [0] stream, [1] DISDL/DIPAN, [2-3] pitch, [4]/[5] ISEL/IMXL, [6] TL; only while
// the stream plays.
void Driver::pcm_change(std::uint32_t a) {
    const int n = rd8(a) & 7;
    const std::uint8_t pl = pairs_[std::size_t(2 * n)], pr = pairs_[std::size_t(2 * n + 1)];
    if (!(pl & 0x80)) return;
    const int l = pl & 0x1f, r = pr & 0x1f;
    if (!(pr & 0x80)) {
        std::uint8_t send = rd8(a + 1);
        if (mono_ & 0x80) send &= 0xe0;
        sw8(l, 0x16, send);
        sw8(l, 0x0D, rd8(a + 6));
        voices_[std::size_t(l)].send = send;
        sw16(l, 0x10, rd16(a + 2));
        sw8(l, 0x15, rd8(a + 4));
        return;
    }
    std::uint8_t send = std::uint8_t(rd8(a + 1) & 0xe0);
    if (!(mono_ & 0x80)) send |= 0x0f;
    sw8(l, 0x16, send);
    sw8(l, 0x0D, rd8(a + 6));
    voices_[std::size_t(l)].send = send;
    sw8(r, 0x16, std::uint8_t(send | 0x10));
    sw8(r, 0x0D, rd8(a + 6));
    voices_[std::size_t(r)].send = std::uint8_t(send | 0x10);
    sw16(l, 0x10, rd16(a + 2));
    sw16(r, 0x10, rd16(a + 2));
    sw8(l, 0x15, rd8(a + 4));
    sw8(r, 0x15, rd8(a + 5));
}

// 0x53EC: every 8th timer-B tick, the play position bits 15-12 (CA) of each stream's first slot to 0x7A0 + 2n
// (0 when the stream is off); with 0x480 bit 7 the changed streams are flagged at 0x481/0x482 (the interrupt to
// the SH-2 that goes with it is not modelled).
void Driver::pcm_positions() {
    if (pcm_count_-- != 0) return;
    pcm_count_ = 7;
    std::uint8_t changed = 0;
    for (std::uint32_t n = 0; n < 8; ++n) {
        const std::uint8_t p = pairs_[2 * n];
        if (!(p & 0x80)) {
            wr8(kPcmPos + 2 * n, 0);
            continue;
        }
        const std::uint8_t ca = chip_.ca(p & 0x1f);
        if (rd8(kPcmPos + 2 * n) == ca) continue;
        wr8(kPcmPos + 2 * n, ca);
        changed = std::uint8_t(changed | (1u << n));
    }
    if ((rd8(0x480) & 0x80) && changed) {
        wr8(0x482, changed);
        wr8(0x481, 1);
    }
}

// 0x1286: mono / stereo output (byte 0x483 bit 7, checked every second timer-A tick). Mono clears DIPAN and
// EFPAN of slots 0-17 and DIPAN of 18-31; stereo restores the mixer and every slot's DISDL/DIPAN copy.
void Driver::mono_switch(std::uint8_t value) {
    mono_ = value;
    if (!(value & 0x80)) {
        mixer_apply();
        for (int s = 0; s < 32; ++s) sw8(s, 0x16, voices_[std::size_t(s)].send);
        return;
    }
    for (int s = 0; s < 18; ++s) sw16(s, 0x16, std::uint16_t(sr16(s, 0x16) & 0xe0e0));
    for (int s = 18; s < 32; ++s) sw8(s, 0x16, std::uint8_t(sr8(s, 0x16) & 0xe0));
}

// Main loop, timer A (0x110A): pitch modulation for one group of 8 slots; every second tick the DSP (parameter
// envelopes, program change) and the mono switch; the engine block.
void Driver::timer_a() {
    ++tick_a_;
    pitch_modulation();
    if (!(tick_a_ & 1)) {
        dsp_tick();
        if (rd8(kMonoFlag) != mono_) mono_switch(rd8(kMonoFlag));
    }
    if (build_ != Build::menu) engine_tick();
}

// Level 2 interrupt, timer B (0x163E / 0x4C92): level meters, PCM positions, note-off timers, the 8 players.
void Driver::timer_b() {
    ++ticks_since_command_;
    if (meters_ && meter_count_-- == 0) {
        // 0x5386: running means of |input|; the inputs (CD-DA and DSP outputs) are not modelled: they read 0.
        meter_count_ = 7;
        for (std::uint32_t i = 0; i < 8; ++i) wr16(kMeters + 2 * i, std::uint16_t(rd16(kMeters + 2 * i) >> 1));
    }
    pcm_positions();
    seq_tick();
}

void Driver::advance(std::uint32_t frames) {
    if (!running_) {
        // The sound CPU is off: the chip is reset (no CD-DA level either); the CD-DA queued for this time passes.
        out_.insert(out_.end(), std::size_t(frames) * 2, 0);
        cdda_read_ = std::min(cdda_.size() / 2, cdda_read_ + frames);
    } else if (stckssd_) {
        // Touring Car's own driver: the chip renders every frame (with its CD-DA inputs) and the driver's timers count
        // per sample.
        stckssd_drv_.bind(ram_, &chip_);
        for (std::uint32_t f = 0; f < frames; ++f) {
            std::int32_t l = 0, r = 0;
            std::int16_t cl, cr;
            cdda_next(cl, cr);
            chip_.render(l, r, cl, cr);
            out_.push_back(std::int16_t(l));
            out_.push_back(std::int16_t(r));
            stckssd_drv_.sample();
        }
    } else {
        for (std::uint32_t f = 0; f < frames; ++f) {
            std::int32_t l = 0, r = 0;
            std::int16_t cl, cr;
            cdda_next(cl, cr);
            chip_.render(l, r, cl, cr);
            out_.push_back(std::int16_t(l));
            out_.push_back(std::int16_t(r));
            if (++timer_b_phase_ == kTimerB) {
                timer_b_phase_ = 0;
                timer_b();
                drain();
            }
            if (++timer_a_phase_ == kTimerA) {
                timer_a_phase_ = 0;
                timer_a();
            }
        }
    }
    if (!keep_all_ && out_.size() > kMaxOut)
        out_.erase(out_.begin(), out_.begin() + std::ptrdiff_t(out_.size() - kMaxOut));
    if (cdda_read_) {
        cdda_.erase(cdda_.begin(), cdda_.begin() + std::ptrdiff_t(cdda_read_ * 2));
        cdda_read_ = 0;
    }
}

void Driver::cdda_push(const std::int16_t* frames, std::size_t count) {
    cdda_.insert(cdda_.end(), frames, frames + count * 2);
    const std::size_t queued = cdda_queued();
    if (queued > kCddaMax) cdda_read_ += queued - kCddaMax;
}

std::size_t Driver::take(std::int16_t* out, std::size_t frames) {
    const std::size_t n = std::min(frames, available());
    if (n) std::copy_n(out_.begin(), n * 2, out);
    out_.erase(out_.begin(), out_.begin() + std::ptrdiff_t(n * 2));
    return n;
}

Driver::VoiceView Driver::voice(int slot) const {
    const Voice& v = voices_[std::size_t(slot)];
    return {std::uint8_t(v.ctrl >> 9), v.ch, v.note, (v.state & 2) != 0, (v.flags & 0x80) != 0};
}

}  // namespace spe::snd
