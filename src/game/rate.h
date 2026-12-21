// The game's logic rate (CLAUDE.md "Game logic at 60"; after Stratos D0007 and Hornet D0007): `[game] tick = 30 | 60`.
// The main loop (0x06021C70) waits 0x06006840 fields a pass: 2 in the race's scenes (30 Hz), 1 in the menus. At 60
// a converted 30 Hz scene's own step runs every field and its state keeps its 30 Hz units, so each step is half a
// tick:
//   - an integrator adds half of its per-tick increment (half(x): half_a on the even sub-step, half_b on the odd one,
//     the two adding up to x exactly);
//   - a per-tick factor k becomes its square root (scale(k, v); ease(k, d) for an easing share);
//   - a per-tick difference used as a rate is doubled (twice(x));
//   - race clocks advance in half ticks. Discrete events run once, on full() or after the last_field() sample.
// The switch is host side (sat::Machine::rate), never in game RAM. A scene runs its one-field loop only once it is
// converted (converted_step, rate.cpp): until then, at tick 30, in the original mode, the headless `run` without
// --tick 60 and every oracle gate, every helper is the identity and full() is true: the 30 Hz path is unchanged.
#pragma once

#include <cstdint>

#include "sat/machine.h"

namespace spe::game::rate {

inline sat::Machine::Rate& state() { return sat::machine().rate; }

// The SH-2's 16.16 product (dmuls.l, the middle 32 bits by xtrct).
inline std::int32_t fixmul(std::int32_t a, std::int32_t b) {
    return std::int32_t(std::uint32_t(std::uint64_t(std::int64_t(a) * std::int64_t(b)) >> 16));
}

// The scene's one-field loop runs (tick 60 in a converted scene, or the debug full step).
inline bool one_field() { return state().one_field; }
// Steps are half ticks: the one-field loop at tick 60 (not the full step), outside a WholeTicks scope.
inline bool halves() {
    const sat::Machine::Rate& r = state();
    return r.one_field && !r.full_step && !r.whole;
}

// While alive, work run on the even sub-step only (the objects not converted yet) takes whole 30 Hz ticks: every
// helper is the identity, as at 30.
class WholeTicks {
public:
    WholeTicks() : was_(state().whole) { state().whole = true; }
    ~WholeTicks() { state().whole = was_; }
    WholeTicks(const WholeTicks&) = delete;
    WholeTicks& operator=(const WholeTicks&) = delete;

private:
    bool was_;
};
// The sub-step: 0 on the even (full) step, 1 on the odd one; always 0 unless steps are half ticks.
inline int sub() { return halves() ? state().sub : 0; }
// The even sub-step, and every step unless steps are half ticks: where the 30 Hz bookkeeping runs.
inline bool full() { return sub() == 0; }
// Commit a sample cursor after its final field. Both fields sample the same tick before it advances.
inline bool last_field() { return !halves() || sub() == 1; }
// An enabled phase generates fresh contact rows twice per tick. Other phases retain the original
// once-per-tick consumption of any outstanding impulse.
inline bool contact_sample() { return full() || state().contacts; }

// The two halves of a per-tick increment: half_a(x) + half_b(x) == x exactly (x itself unless steps are halves).
inline std::int32_t half_a(std::int32_t x) { return halves() ? (x >> 1) : x; }
inline std::int32_t half_b(std::int32_t x) {
    return halves() ? std::int32_t(std::uint32_t(x) - std::uint32_t(x >> 1)) : x;
}
// This sub-step's half of the per-tick increment x.
inline std::int32_t half(std::int32_t x) { return sub() == 0 ? half_a(x) : half_b(x); }
inline std::int32_t contact_delta(std::int32_t x) { return state().contacts ? half(x) : x; }
// A per-step difference as the per-tick rate the game uses it as.
inline std::int32_t twice(std::int32_t x) { return halves() ? std::int32_t(std::uint32_t(x) << 1) : x; }

// The game's own 16.16 product (0x06018B08): fixmul, a result of exactly -1 given as 0. The helpers below take it at
// 30, so a converted site that called 0x06018B08 stays bit-exact there.
inline std::int32_t gmul(std::int32_t a, std::int32_t b) {
    const std::int32_t r = fixmul(a, b);
    return r == -1 ? 0 : r;
}

// The square root of the 16.16 factor k (0 < k < 4.0) with 32 fraction bits, computed from the game's own constant
// at its first use and cached (rate.cpp).
std::uint64_t root_q32(std::int32_t k);
// 1 - sqrt(1 - k) with 32 fraction bits (0 <= k <= 1.0): the per-step share of a per-tick easing share k.
std::uint64_t ease_q32(std::int32_t k);
// root_q32 for a factor the game computes every step (a grip, a contact's damping): not cached.
std::uint64_t root_now(std::int32_t k);

// v times a factor with 32 fraction bits (floored, as the SH-2's products are).
inline std::int32_t mul_q32(std::int32_t v, std::uint64_t q) {
    const std::int64_t whole = std::int64_t(v) * std::int64_t(q >> 32);
    const std::int64_t part = (std::int64_t(v) * std::int64_t(q & 0xffffffffu)) >> 32;
    return std::int32_t(std::uint32_t(std::uint64_t(whole + part)));
}

// v damped by the per-tick factor k (16.16): gmul(k, v) per tick, v times sqrt(k) per half step.
inline std::int32_t scale(std::int32_t k, std::int32_t v) { return halves() ? mul_q32(v, root_q32(k)) : gmul(k, v); }
// As scale, for a factor computed every step (root_now).
inline std::int32_t scale_now(std::int32_t k, std::int32_t v) {
    return halves() ? mul_q32(v, root_now(k)) : gmul(k, v);
}
// The share of the difference d an easing filter (x += d * k per tick) takes this step: gmul(d, k) per tick.
inline std::int32_t ease(std::int32_t k, std::int32_t d) { return halves() ? mul_q32(d, ease_q32(k)) : gmul(d, k); }
// ease_q32 for a share the game computes every step: not cached.
std::uint64_t ease_now(std::int32_t k);

// As scale and ease, for a site whose 30 Hz product is the plain 16.16 product (dmuls.l / mac.l then xtrct: fixmul,
// -1 kept) rather than 0x06018B08's, so it stays bit-exact at 30.
inline std::int32_t scale_mac(std::int32_t k, std::int32_t v) {
    return halves() ? mul_q32(v, root_q32(k)) : fixmul(k, v);
}
inline std::int32_t ease_mac(std::int32_t k, std::int32_t d) {
    return halves() ? mul_q32(d, ease_q32(k)) : fixmul(d, k);
}
// ease_mac for a share computed every step (ease_now).
inline std::int32_t ease_mac_now(std::int32_t k, std::int32_t d) {
    return halves() ? mul_q32(d, ease_now(k)) : fixmul(d, k);
}

// Whether step `step` (0x06006204) of scene `scene` (0x06006200, the main loop's table 0x06040A2C) has been converted
// to half steps: only those run the one-field loop at 60 (rate.cpp; none until their conversion lands). By step, not
// scene: scene 1 holds the car select, the loader and the race as its steps.
bool converted_step(int scene, int step);

// The main loop's scene or step change: the step takes the host's tick when it starts (the tick itself is chosen at
// a race's start: the host's `tick`, set before the run, never changes within one).
// Entering the one-field loop starts on an idle odd sub-step (the wait's first field), so the even pass runs on the
// field the 30 Hz loop runs the tick on (its wait of two fields counts from the previous pass); leaving it, the 30 Hz
// wait counts from the last even pass, as at 30. A step change inside it keeps the sub-step, so the new step's first
// tick falls on the field the 30 Hz loop runs it on. Returns whether the loop was entered.
inline bool enter_step(int scene, int step) {
    sat::Machine::Rate& r = state();
    const bool one = converted_step(scene, step) && (r.tick == 60 || r.full_step);
    const bool entered = one && !r.one_field;
    if (one != r.one_field) r.sub = entered && !r.full_step ? 1 : 0;
    r.one_field = one;
    return entered;
}
// The odd sub-step: the main loop reads no pads, sends no sound and counts no pass there; it runs the scene only in a
// step with an odd pass (odd_draws), else it only waits its field.
inline bool odd_idle() { return sub() == 1; }
// Whether step `step` of scene `scene` runs on the odd pass (rate.cpp; the race frame): on the odd sub-step the main
// loop runs M2E's hooks 0x060D00C4 and 0x060D0020 around the scene, whose converted work takes its second half step
// and whose 30 Hz work (under full(), false there) is only drawn again. Other steps keep the idle odd pass, and their
// even pass takes whole ticks (the main loop's WholeTicks). A keyed step (screen_key) answers for the screen it shows
// now: the front end (scene 0 step 1) runs one handler a pass whichever of its screens is up.
bool odd_draws(int scene, int step);
// The screen a keyed step shows, read from game RAM (rate.cpp): in scene 0 step 1 (TITLEUSA, every pass) the front
// end's state 0x06075804 and, while that state runs the screen table 0x06063008, the screen word 0x060630BC. The main
// loop takes it at the start of the even pass and runs the odd pass only if it is still the same (a screen changed by
// the even pass starts on the next tick, as at 30). 0 for a step that is not keyed.
std::uint32_t screen_key(int scene, int step);
// The odd pass of the one-field loop comes next (the even pass ran the scene).
inline bool odd_next() { return state().one_field && state().sub == 1; }
// The odd pass is running: converted work in its second half step, DRAW work, no 30 Hz state advanced.
inline bool redraw() { return sub() == 1; }
// A VDP1 list every field (the one-field loop of a step with an odd-pass redraw; set by the main loop, host side):
// M2E's vblank-in hook 0x060D60A8 then ends its frame-change handshake at once (code_060d6.cpp), which it otherwise
// ends at vblank-out, after the pass that would start the next draw (one start in two fields, as at 30).
inline bool field_frames = false;
// The pads read every step (Stratos D0007 point 4; set by the main loop, host side): the race frame's one-field loop,
// whose odd pass reads the players' pads too (code_06021.cpp). Their controls then ramp a whole step a tick, owed per
// tick and paid on the first pass that sees the input (code_06020.cpp pay_ramp), and their presses count once a tick,
// on the even pass.
inline bool pads_split = false;
// The attract's key animations sampled half a tick back (set host side by the title's step 0x0606F6C8 on its odd
// pass, code_0606f.cpp): 0x06023E7C then reads its time (counted per tick on the even pass) in half ticks, as
// 2 * time - key_back, so the odd pass poses the cars half a tick past the even one on the game's own key blend.
inline int key_back = 0;

// A per-tick step counter that a camera reads as a 16.16 fraction of its limit and then counts up to that limit (the
// attract's shot blends, code_0606d.cpp / code_0606e.cpp): the even pass reads it as at 30 and its value is kept
// host side; the odd pass reads that value half a tick on, never past the limit. (Not in machine snapshots: an odd
// pass that finds a count the even pass did not leave reads the count itself.)
struct HalfCount {
    int even = 0;
    // The 16.16 time this pass reads from the counter's value `value` (before this pass counts it) and its limit.
    int time(int value, int limit) {
        if (full()) {
            even = value;
            return int(std::uint32_t(value) << 16);
        }
        if (even != value && even + 1 != value) return int(std::uint32_t(value) << 16);
        const std::int64_t t = (std::int64_t(even) << 16) + 0x8000;
        const std::int64_t end = std::int64_t(limit) << 16;
        return int(t < end ? t : end);
    }
};
// The fields the main loop waits this pass: the scene's own count (0x06006840), 1 instead of 2 in the one-field loop.
inline int wait_fields(int fields) { return one_field() && fields == 2 ? 1 : fields; }
// A pass ended after the scene's step: the next sub-step.
inline void end_step() {
    if (halves()) state().sub ^= 1;
}

}  // namespace spe::game::rate
