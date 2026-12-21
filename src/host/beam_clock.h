// The CRT beam simulation's field clock (D0005 "CRT beam, rework", worker AR 2026-12-04): with the beam on, the display's
// refreshes are the only clock. A field lasts `Nf` = T_field / T_refresh refreshes (4.004 at 240 Hz, 2.002 at 120 Hz),
// a fraction: field k starts at refresh S_k = S_0 + k * Nf, so fields come 4, 4, ..., 5 refreshes apart (one 5 about
// every 250 fields at 240 Hz) and run at 59.94 a second on average, locked to the display (no beat between two clocks).
//
// Refresh r (its light window [r, r + 1) in refresh units) belongs to field k when S_k < r + 1 <= S_{k+1}: its phase in the
// field, r - S_k, is in (-1, Nf - 1] (negative for the refresh that straddles the field's start). A refresh after m missed
// ones (the display showed a picture again: found from the flips' spacing) has the span 1 + m: it shows the light of the
// whole gap and the clock stays true. After a stall (restart()) the current field starts again at the next refresh.
//
// The integer lock (D0005 "CRT beam, integer lock", worker AT 2026-12-06; owner rule in CLAUDE.md): lock(N) makes a field
// exactly N whole refreshes (4 at 240 Hz), so every phase is a whole number and the band's edges stand still; the game
// then runs at refresh / N (0.1% fast at 240 Hz). The next field starts at phase 0 at the next refresh. Locked, a field
// never starts at a phase above 0 (a span that ran past the field's end moves the next field's start to the next
// refresh), and misses follow the miss rule: one missed refresh gives the next refresh span 2 with `repeat` set (the
// display already showed the refresh before twice: the shader takes that light off); two or more start the field again
// at phase 0 at the next refresh (no span), except when the refresh shown after the gap was the field's first at phase 0
// (the field already started after the gap: it goes on). Unlocked (the fractional clock) misses join the span as before.
// Pure arithmetic; the presenter waits and presents. `play` and `run --crt-phases` use the same clock.
#pragma once

#include <cstdint>

namespace spe::host {

class BeamClock {
public:
    explicit BeamClock(double refreshes_per_field = 4.0) : nf_(refreshes_per_field) {}

    double refreshes_per_field() const { return nf_; }
    // A new estimate of Nf (the measured refresh period): fields from the next one on are that long. Not when locked.
    void set_refreshes_per_field(double nf) {
        if (!locked_) nf_ = nf;
    }
    // The integer lock: each field exactly `n` refreshes from the next field on, which starts at phase 0 at the next
    // refresh.
    void lock(int n) {
        nf_ = double(n), locked_ = true;
        rebase();
    }
    bool locked() const { return locked_; }

    // The next field's picture is ready: it starts Nf after the last one (the first, and after rebase(), at the next
    // refresh; locked, never later than the next refresh).
    void start_field() {
        if (restart_) start_ = cursor_, restart_ = false;
        else start_ += nf_;
        if (locked_ && start_ < cursor_) start_ = cursor_, ++late_starts_;
        ++fields_;
        field_refreshes_ = 0;
        restarted_ = false;
    }
    // Whether the next refresh still belongs to the current field (else the next field's picture is due).
    bool has_refresh() const { return cursor_ + 1.0 <= start_ + nf_ + 1e-9; }
    // `m` refreshes were missed before the next present. Unlocked: they join its span. Locked: the miss rule (above).
    void miss(int m) {
        if (m <= 0) return;
        missed_ += std::uint64_t(m);
        if (!locked_) {
            pending_ += m;
        } else if (m == 1) {
            pending_ = 1, repeat_ = true;
        } else if (field_refreshes_ != 1 || last_phase_ != 0.0) {
            restart(), ++restarts_;
        } else {
            pending_ = 0, repeat_ = false;  // the gap came before the field's first refresh: it started after it
        }
    }
    // A stall (the display or the game held over 100 ms), or two or more refreshes missed when locked: the current field
    // starts again at the next refresh.
    void restart() {
        start_ = cursor_, pending_ = 0, repeat_ = false;
        field_refreshes_ = 0;  // (its presents counted from the restart, so it is no "5-refresh field")
        restarted_ = true;
    }
    // The next field starts at phase 0 at the next refresh (the settings menu's close, the lock).
    void rebase() { restart_ = true, pending_ = 0, repeat_ = false; }

    struct Refresh {
        double phase = 0;         // the refresh's start in the field's refresh units (S_k = 0)
        double span = 1;          // refreshes of light it shows (1 + missed ones)
        std::uint64_t index = 0;  // the refresh's number among the presents (the dither's seed)
        bool repeat = false;      // locked, one missed refresh: the display showed the refresh before twice
    };
    // The next present's refresh.
    Refresh take() {
        const Refresh r{cursor_ - start_, 1.0 + double(pending_), refreshes_, repeat_};
        cursor_ += r.span;
        pending_ = 0, repeat_ = false;
        last_phase_ = r.phase;
        ++refreshes_;
        if (++field_refreshes_ == int(nf_) + 1) ++long_fields_;
        return r;
    }

    std::uint64_t fields() const { return fields_; }
    std::uint64_t refreshes() const { return refreshes_; }      // presents
    std::uint64_t missed() const { return missed_; }            // refreshes missed (joined to a span, or a restart)
    std::uint64_t long_fields() const { return long_fields_; }  // fields with one refresh more than floor(Nf)
    std::uint64_t late_starts() const { return late_starts_; }  // locked: fields started a refresh late (a span ran on)
    std::uint64_t restarts() const { return restarts_; }        // locked: fields started again after 2+ missed
    int field_refreshes() const { return field_refreshes_; }    // presents of the current field so far (since a restart)
    bool restarted() const { return restarted_; }               // the current field started again (restart())

private:
    double nf_;
    double start_ = 0, cursor_ = 0, last_phase_ = 0;
    bool restart_ = true, locked_ = false, repeat_ = false, restarted_ = false;
    int pending_ = 0, field_refreshes_ = 0;
    std::uint64_t fields_ = 0, refreshes_ = 0, missed_ = 0, long_fields_ = 0, late_starts_ = 0, restarts_ = 0;
};

}  // namespace spe::host
