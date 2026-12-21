// The sequencer: 8 song players on timer B, their note-off timers, the song reader, and the sequence commands
// (ESDDRVS 0x4A52-0x5A68). Each player writes its state and status to 0x780 + 2 * control and counts its
// elapsed time at 0x7B0 + 2 * control (one per 50 timer-B ticks, about 0.1 s).
//
// A song: word timebase (ticks per beat, 0x18-0x3C0), word 0, word offset of the event data, word offset of the
// tempo loop point (0: none), then the tempo map from +8 up to the event data ({long ticks, long microseconds
// per beat} pairs). Events: delta and gate times in ticks, MIDI-like status bytes with the channel in bits 4-0
// (bit 4 selects channels 16-31 of the control number's 32), references (0x81), loops (0x82), end (0x83).
#include <cstdint>

#include "snd/driver.h"

namespace spe::snd {

namespace {
constexpr std::uint32_t kSeqState = 0x780;  // per control number: state, status
constexpr std::uint32_t kElapsed = 0x7B0;   // per control number: elapsed time (word)
constexpr std::uint32_t kStepNumerator = 0x7D000;  // ticks << 8 per timer-B tick = 0x7D000 / (us per tick)
constexpr std::uint32_t kMinTempo = 200000, kMaxTempo = 1500000;  // microseconds per beat
}  // namespace

// 0x5514
void Driver::seq_write_status(const Sequence& s) {
    wr8(kSeqState + 2u * s.ctrl, s.state);
    wr8(kSeqState + 2u * s.ctrl + 1, s.status);
}

// 0x5588: a player's event into the queue, tagged with its control number. Note-ons lose the player's
// attenuation (the fade level while fading) from their velocity.
std::uint8_t Driver::seq_emit(const Sequence& s, std::uint8_t status, std::uint8_t d1, std::uint8_t d2, std::uint8_t hi) {
    if ((status & 0xf0) == 0x90) {
        const std::uint8_t att = std::uint8_t(((s.flags & 0x10) ? s.fade : s.att) >> 8);
        d2 = d2 >= att ? std::uint8_t(d2 - att) : 0;
    }
    queue(std::uint8_t((status >> 4) & 7), std::uint8_t((status & 0x0f) | (hi << 4) | (s.ctrl << 5)), d1, d2);
    return d2;
}

// 0x553E: a free note-off timer for a played note (none free: the note is never released by the player).
void Driver::timer_start(int n, std::uint8_t status, std::uint8_t note, std::uint8_t vel, std::uint8_t hi,
                         std::uint32_t count) {
    for (NoteTimer& t : timers_) {
        if (t.flags & 0x80) continue;
        t.status = status;
        t.note = note;
        t.vel = vel;
        t.flags = std::uint8_t(0x80 | (hi & 1));
        t.count = std::int32_t(count);
        t.seq = std::uint8_t(n);
        return;
    }
}

// 0x547A: note off for every timer of player `n` (and free them).
void Driver::seq_notes_off(int n, bool free) {
    for (NoteTimer& t : timers_) {
        if (!(t.flags & 0x80) || t.seq != n) continue;
        if (free) t.flags &= 0x7f;
        seq_emit(seqs_[std::size_t(n)], std::uint8_t(0x80 | (t.status & 0x0f)), t.note, t.vel, t.flags & 1);
    }
}

// 0x5678: the song reader. Mode 0: the next event (or end / error); 1: start at the event data and read the
// first event; 2: start the tempo map and read its first entry; 3: the next tempo entry (end: from the tempo loop
// point, code 1 without one).
Driver::Read Driver::seq_read(int mode, int ctrl) {
    Reader& r = readers_[std::size_t(ctrl)];
    const Sequence& s = seqs_[std::size_t(ctrl)];
    Read out{};
    if (mode == 2 || mode == 3) {
        std::uint32_t a;
        if (mode == 2) {
            const std::uint32_t song = s.song;
            r.base = song + std::uint32_t(std::int32_t(std::int16_t(rd16(song + 4))));
            r.tempo_loop = rd16(song + 6) ? song + rd16(song + 6) : 0;
            a = song + 8;
        } else {
            a = r.tempo;
            if (a == r.base) {
                if (r.tempo_loop == 0) {
                    out.code = 1;
                    return out;
                }
                a = r.tempo = r.tempo_loop;
            }
        }
        out.delta = rd32(a);  // ticks
        out.gate = rd32(a + 4);  // microseconds per beat
        r.tempo = a + 8;
        return out;
    }
    std::uint32_t a;
    if (mode == 1) {
        a = s.song + std::uint32_t(std::int32_t(std::int16_t(rd16(s.song + 4))));
        r.cur = r.base = a;
        r.loop = 0;
        r.refs = 0;
    } else {
        a = r.cur;
    }
    std::uint32_t delta = 0, gate = 0;
    for (;;) {
        const std::uint8_t b = rd8(a++);
        std::uint8_t chan, d1 = 0, d2 = 0, status;
        if (b < 0x80) {  // note: note, velocity, gate (+ bit 6 << 8), delta (+ bit 5 << 8)
            d1 = rd8(a);
            d2 = rd8(a + 1);
            gate += std::uint32_t(rd8(a + 2)) | ((b & 0x40) ? 0x100u : 0u);
            delta += std::uint32_t(rd8(a + 3)) | ((b & 0x20) ? 0x100u : 0u);
            a += 4;
            chan = b & 0x1f;
            status = 0x90;
        } else if (b == 0x81) {  // reference: word offset from the event data, event count
            const std::uint16_t off = rd16(a);
            r.refs = rd8(a + 2);
            r.ret = a + 3;
            a = r.base + off;
            continue;
        } else if (b == 0x82) {  // loop: delta; the first one marks the point, the next ones jump to it
            delta += rd8(a++);
            if (r.loop) a = r.loop;
            else r.loop = a;
            continue;
        } else if (b == 0x83) {  // end
            out.code = 1;
            return out;
        } else if (b >= 0x88 && b <= 0x8b) {
            static constexpr std::uint16_t kGate[4] = {0x200, 0x800, 0x1000, 0x2000};
            gate += kGate[b - 0x88];
            continue;
        } else if (b >= 0x8c && b <= 0x8f) {
            static constexpr std::uint16_t kDelta[4] = {0x100, 0x200, 0x800, 0x1000};
            delta += kDelta[b - 0x8c];
            continue;
        } else if (b >= 0xa0 && b <= 0xef) {
            // A0-BF: two data bytes; C0-DF: one; E0-EF: bend MSB (LSB 0). Bit 7 of the first data byte read
            // selects channels 16-31.
            bool hi;
            if (b < 0xc0) {
                d1 = rd8(a++);
                d2 = rd8(a++);
                hi = (d1 & 0x80) != 0;
                d1 &= 0x7f;
            } else if (b < 0xe0) {
                d1 = rd8(a++);
                hi = (d1 & 0x80) != 0;
                d1 &= 0x7f;
            } else {
                d2 = rd8(a++);
                hi = (d2 & 0x80) != 0;
                d2 &= 0x7f;
            }
            chan = std::uint8_t((b & 0x0f) | (hi ? 0x10 : 0));
            status = b & 0xf0;
            delta += rd8(a++);
        } else {  // 0x80, 0x84-0x87, 0x90-0x9F, 0xF0-0xFF
            out.code = 0xff;
            return out;
        }
        // An event: inside a reference, the last one of its count returns after the reference.
        if (r.refs == 0) r.cur = a;
        else if (--r.refs == 0) r.cur = r.ret;
        else r.cur = a;
        out.code = 0;
        out.delta = delta;
        out.gate = gate;
        out.status = status;
        out.chan = chan;
        out.d1 = d1;
        out.d2 = d2;
        return out;
    }
}

// Tempo to step (0x4E78 / 0x5138): step = 0x7D000 / (us per beat / timebase), 16-bit divides. False when the
// tempo is out of range.
bool Driver::step_from_tempo(Sequence& s, std::uint32_t us_per_beat) {
    if (us_per_beat < kMinTempo || us_per_beat > kMaxTempo) return false;
    s.tempo = us_per_beat;
    const std::uint16_t per_tick = std::uint16_t(us_per_beat / s.timebase);
    s.step = s.base_step = (kStepNumerator / per_tick) & 0xffff;
    return true;
}

// 0x4DC8 (state 0) / 0x4DAE (states 1-4: stop first): start a song.
void Driver::seq_start(int ctrl, std::uint32_t song, std::uint8_t prio, std::uint8_t flag) {
    (void)prio;
    (void)flag;  // kept by the 68000 (+4, +5), never read
    Sequence& s = seqs_[std::size_t(ctrl)];
    if (s.state != 0) {
        s.flags = 0;
        seq_notes_off(ctrl, true);
        s.pending = 0;
    }
    s.ctrl = std::uint8_t(ctrl);
    s.song = song;
    s.state = (s.flags & 0x10) ? 2 : 1;
    s.status = 0;
    seq_write_status(s);
    wr16(kElapsed + 2u * std::uint32_t(ctrl), 0);
    const std::uint16_t tb = rd16(song);
    const auto fail = [&](std::uint8_t status) {
        // The state stays 1 (or 2) with the player inactive.
        s.status = status;
        seq_write_status(s);
    };
    if (tb < 0x18 || tb > 0x3c0) return fail(0x80);
    s.timebase = tb;
    s.pending = 0;
    const Read t = seq_read(2, ctrl);
    if (t.code != 0) return fail(t.code);
    if (t.gate < kMinTempo || t.gate > kMaxTempo) return fail(0x83);
    s.tempo_ticks = t.delta;
    s.tempo_count = t.delta << 8;
    step_from_tempo(s, t.gate);
    const Read e = seq_read(1, ctrl);
    if (e.code == 1) return fail(0x82);
    if (e.code != 0) return fail(e.code);
    s.ev_status = std::uint8_t(e.status | (e.chan & 0x0f));
    s.ev_d1 = e.d1;
    s.ev_d2 = e.d2;
    s.ev_hi = (e.chan >> 4) & 1;
    s.delta = e.delta << 8;
    s.gate = e.gate << 8;
    s.flags = std::uint8_t((s.flags & 0x10) | 0x80);
}

// 0x4F6E
void Driver::seq_stop(int ctrl) {
    Sequence& s = seqs_[std::size_t(ctrl)];
    if (s.state == 0) return;
    s.flags = 0;
    seq_notes_off(ctrl, true);
    s.state = 0;
    s.status = 0;
    seq_write_status(s);
}

// 0x4F46 / 0x4F4E: pause (state 1 -> 3, 2 -> 4): note off, the timers kept.
void Driver::seq_pause(int ctrl) {
    Sequence& s = seqs_[std::size_t(ctrl)];
    if (s.state != 1 && s.state != 2) return;
    s.state = std::uint8_t(s.state + 2);
    s.flags |= 0x40;
    seq_notes_off(ctrl, false);
    s.status = 0;
    seq_write_status(s);
}

// 0x4F8E / 0x4F96: resume (3 -> 1, 4 -> 2).
void Driver::seq_resume(int ctrl) {
    Sequence& s = seqs_[std::size_t(ctrl)];
    if (s.state != 3 && s.state != 4) return;
    s.state = std::uint8_t(s.state - 2);
    s.flags &= std::uint8_t(~0x40);
    s.status = 0;
    seq_write_status(s);
}

// 0x4FAE-0x50D2: volume, at once (time 0) or as a fade over `time` steps of 50 timer-B ticks (state 2 while it
// fades; a fade to silence from state 0 is a fade in from silence; reaching 0x7F00 while fading out stops the
// song).
void Driver::seq_volume(int ctrl, std::uint8_t volume, std::uint8_t time) {
    Sequence& s = seqs_[std::size_t(ctrl)];
    const std::uint8_t target = std::uint8_t(0x7f - (volume & 0x7f));
    const auto immediate = [&] {
        s.flags &= std::uint8_t(~0x10);
        s.att = std::uint16_t(target << 8);
    };
    const auto fade_to = [&](std::uint8_t from) {
        s.att = std::uint16_t(target << 8);
        const std::uint8_t diff = target >= from ? std::uint8_t(target - from) : std::uint8_t(from - target);
        s.fade_rate = std::uint16_t(((std::uint32_t(diff) << 8) & 0x7fff) / time);  // 0x5650
        s.flags |= 0x10;
    };
    const std::uint8_t cur = std::uint8_t(s.att >> 8);
    switch (s.state) {
    case 0:
        if (time == 0) return immediate();
        if (target == cur) return;
        s.fade = 0x7f00;
        return fade_to(cur);
    case 1:
        if (time == 0) return immediate();
        s.state = 2;
        s.status = 0;
        seq_write_status(s);
        if (target == cur) return;
        s.fade = std::uint16_t(cur << 8);
        return fade_to(cur);
    case 2:
        if (time == 0) {
            immediate();
            s.state = 1;
            s.status = 0;
            return seq_write_status(s);
        }
        if (target == cur) return;
        return fade_to(cur);
    case 3:
        if (time == 0) immediate();
        return;
    case 4:
        if (time == 0) {
            immediate();
            s.state = 3;
            s.status = 0;
            seq_write_status(s);
        }
        return;
    default: return;
    }
}

// 0x4D32: tempo scale: t < 0 slower (step * 0x1000 / (0x1000 - t)), t >= 0 faster (step * (0x1000 + t) / 0x1000),
// from the song's own tempo.
void Driver::seq_tempo(int ctrl, std::int16_t t) {
    Sequence& s = seqs_[std::size_t(ctrl)];
    const std::uint32_t base = s.base_step & 0xffff;
    if (t < 0) s.step = (base * 0x1000u / std::uint16_t(0x1000 - t)) & 0xffff;
    else s.step = (base * std::uint16_t(0x1000 + t)) >> 12;
}

// 0x4D7E
void Driver::seq_stop_all() {
    for (int n = 0; n < 8; ++n) {
        Sequence& s = seqs_[std::size_t(n)];
        s.flags = 0;
        seq_notes_off(n, true);
        s.state = 0;
        s.status = 0;
        seq_write_status(s);
    }
}

// 0x4C92 (after the meters and PCM positions): the note-off timers, then the 8 players.
void Driver::seq_tick() {
    for (NoteTimer& t : timers_) seq_timer(t);
    for (int n = 0; n < 8; ++n) seq_play(n);
}

// 0x5318
void Driver::seq_timer(NoteTimer& t) {
    if (!(t.flags & 0x80)) return;
    Sequence& s = seqs_[t.seq];
    if (s.flags & 0x40) return;
    t.count = std::int32_t(std::uint32_t(t.count) - s.step);
    if (t.count > 0) return;
    seq_emit(s, std::uint8_t(0x80 | (t.status & 0x0f)), t.note, t.vel, t.flags & 1);
    t.flags &= 0x7f;
    if (--s.pending != 0 || !(s.flags & 1)) return;
    s.flags = 0;
    s.state = 0;
    s.status = 0;
    seq_write_status(s);
}

// 0x50D4: one timer-B tick of a player: tempo map, fade, elapsed time, then every event that is due.
void Driver::seq_play(int n) {
    Sequence& s = seqs_[std::size_t(n)];
    if (!(s.flags & 0x80) || (s.flags & 0x40)) return;
    const auto finish = [&](std::uint8_t status) {  // 0x52E6 / 0x52FC
        if (status) seq_notes_off(n, true);
        s.status = status;
        s.state = 0;
        s.flags = 0;
        seq_write_status(s);
    };
    if (s.tempo_count < s.step) {
        s.tempo_count -= s.step;
        const Read t = seq_read(3, n);
        if (t.code == 0 || t.code == 2) {
            if (t.gate < kMinTempo || t.gate > kMaxTempo) return finish(0x83);
            s.tempo_ticks = t.delta;
            s.tempo_count += t.delta << 8;
            step_from_tempo(s, t.gate);
        } else if (t.code != 1) {
            return finish(t.code);
        }
    } else {
        s.tempo_count -= s.step;
    }
    if ((s.flags & 0x10) && s.fade_count-- == 0) {
        s.fade_count = 0x31;
        const std::uint16_t target = s.att;
        bool done;
        bool stop = false;
        if (s.fade >= target) {  // getting louder
            done = s.fade < s.fade_rate;
            s.fade = std::uint16_t(s.fade - s.fade_rate);
            done = done || target >= s.fade;
        } else {  // getting quieter
            done = std::uint32_t(s.fade) + s.fade_rate > 0xffff;
            s.fade = std::uint16_t(s.fade + s.fade_rate);
            done = done || target <= s.fade;
            stop = done && target == 0x7f00;
        }
        if (stop) {
            s.flags = 0;
            seq_notes_off(n, true);
            s.pending = 0;
            return finish(0);
        }
        if (done) {
            s.flags &= std::uint8_t(~0x10);
            s.state = 1;
            s.status = 0;
            seq_write_status(s);
        }
    }
    if (s.elapsed_count-- == 0) {
        s.elapsed_count = 0x31;
        const std::uint32_t a = kElapsed + 2u * s.ctrl;
        wr16(a, std::uint16_t(rd16(a) + 1));
    }
    if (s.flags & 1) return;
    const bool due = s.delta <= s.step;
    s.delta -= s.step;
    if (!due) return;
    for (;;) {
        const std::uint8_t vel = seq_emit(s, s.ev_status, s.ev_d1, s.ev_d2, s.ev_hi);
        if ((s.ev_status & 0xf0) == 0x90) {
            timer_start(n, s.ev_status, s.ev_d1, vel, s.ev_hi, s.gate + s.delta);
            ++s.pending;
        }
        const Read e = seq_read(0, n);
        if (e.code == 1) {
            s.flags |= 1;
            if (s.pending == 0) finish(0);
            return;
        }
        if (e.code != 0) return finish(e.code);
        s.ev_status = std::uint8_t(e.status | (e.chan & 0x0f));
        s.ev_d1 = e.d1;
        s.ev_d2 = e.d2;
        s.ev_hi = (e.chan >> 4) & 1;
        s.gate = e.gate << 8;
        s.delta += e.delta << 8;
        if (std::int32_t(s.delta) > 0) return;
    }
}

}  // namespace spe::snd
