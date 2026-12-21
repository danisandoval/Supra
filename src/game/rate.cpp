// The logic rate's square-root factors and its converted scenes (rate.h): the factors computed at run time from the
// game's constants as they are first used, never tabled in the repository (as Stratos's).
#include "game/rate.h"

#include <cmath>
#include <unordered_map>

#include "game/port.h"

namespace spe::game::rate {

namespace {
// round(x * 2^32) for 0 <= x < 4 (IEEE square roots are exact to the last bit, so every machine gets the same value).
std::uint64_t q32(double x) { return std::uint64_t(std::llround(x * 4294967296.0)); }
}  // namespace

std::uint64_t root_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const std::uint64_t r = k <= 0 ? 0 : q32(std::sqrt(double(k) / 65536.0));
    cache.emplace(k, r);
    return r;
}

std::uint64_t root_now(std::int32_t k) { return k <= 0 ? 0 : q32(std::sqrt(double(k) / 65536.0)); }

std::uint64_t ease_q32(std::int32_t k) {
    static std::unordered_map<std::int32_t, std::uint64_t> cache;
    const auto it = cache.find(k);
    if (it != cache.end()) return it->second;
    const double keep = k >= 0x10000 ? 0.0 : 1.0 - double(k) / 65536.0;
    const std::uint64_t r = k <= 0 ? 0 : q32(1.0 - std::sqrt(keep));
    cache.emplace(k, r);
    return r;
}

std::uint64_t ease_now(std::int32_t k) {
    if (k <= 0) return 0;
    return q32(1.0 - std::sqrt(k >= 0x10000 ? 0.0 : 1.0 - double(k) / 65536.0));
}

bool converted_step(int scene, int step) {
    // Scene 1 (the game): step 4 starts a race (0x0601C460), step 5 is its frame (0x0601B920). Scene 0 step 1 is the
    // front end (TITLEUSA's entry every pass) and scene 1 step 1 the car select (0x0601ACC0, SRCSCARU): their converted
    // screens and the attract run on the odd pass (odd_draws), the others keep the idle odd pass and whole
    // ticks. The loader (8, 9: already one field a pass) and scene 0 step 0 stay on their own loops.
    return (scene == 1 && (step == 1 || step == 4 || step == 5)) || (scene == 0 && step == 1);
}

namespace {

// TITLEUSA's state 0x06075804 runs the screen table (0x06064694 by the screen word 0x060630BC): the first-run screens
// and the menus' state 0x0606D04A, or the empty state 0x0606D502 while the mode word 0x060757E4 is 2 (the entry
// 0x0606CDCE then runs the table itself: the menus after START in the title's attract).
bool front_end_screens() {
    const std::uint32_t front = G<std::uint32_t>(0x06075804);
    return front == 0x0606d04au || (front == 0x0606d502u && G<std::uint32_t>(0x060757e4) == 2);
}

// The front end's screens (0x060630BC) whose handlers take half steps and count per tick (full()).
bool front_end_converted(std::uint32_t screen) {
    // 2 and 6: the title pictures' fades (0x06064CE2, 0x06065084); 4: the title screen (0x06064DE0: its fades, the
    // blend 0x06064F50 and the page slide 0x06068D8E).
    return screen == 2 || screen == 4 || screen == 6;
}

// The title's attract (the front end's states 0x0606D218 and its body 0x0606D2B4): modes 0-2 (0x060757F8) play the key
// animations of 0x0606F6C8, mode 3 the eight-car parade of 0x0606F224; both take half steps and count per tick
// (full()). Its set-up (0x0606D06C, 0x0606D1CE) and the fade to the next mode (0x0606D488) keep whole ticks.
bool attract() {
    const std::uint32_t front = G<std::uint32_t>(0x06075804);
    return front == 0x0606d218u || front == 0x0606d2b4u;
}

// The car select runs SRCSCARU's step 0x0606ED7C (the word at 0x0606E000) for one player (0x06006948 clear) outside
// mode 2 (0x06004E39, which calls 0x0606E008): its routine is the index 0x06006210 into the table 0x06075DA4.
bool car_select() {
    return G<std::int32_t>(0x06006948) == 0 && G<std::uint8_t>(0x06004e39) != 2 &&
           G<std::uint32_t>(0x0606e000) == 0x0606ed7cu;
}

// The car select's routines (0x06006210) that take half steps and count per tick: 1 and 4 the picture wipe
// (0x0606F062, 0x0606F29C: the wipe, the panel width, the drops and the scroll), 5 the choice (0x0606FA60: the
// carousel, the lift and spin, the timer), 7-9 the set-up / AT-MT choices and 0xA-0xC the confirmation (the model's
// spin; 0x060703CE: the scroll, the panel width, the drops).
bool car_select_converted(std::uint32_t routine) {
    return routine == 1 || routine == 4 || routine == 5 || (routine >= 7 && routine <= 0xc);
}

}  // namespace

bool odd_draws(int scene, int step) {
    // Every race frame, including the grid, builds its own list. The race dispatch separates
    // continuous motion, contact and timing from the once-per-tick scripts (code_0601b.cpp).
    if (scene == 0 && step == 1) {
        return (front_end_screens() && front_end_converted(G<std::uint32_t>(0x060630bc))) || attract();
    }
    if (scene == 1 && step == 1) return car_select() && car_select_converted(G<std::uint32_t>(0x06006210));
    return scene == 1 && step == 5;
}

std::uint32_t screen_key(int scene, int step) {
    if (scene == 0 && step == 1) {
        const std::uint32_t front = G<std::uint32_t>(0x06075804);
        if (attract()) return (front & 0x00ffffffu) | ((G<std::uint32_t>(0x060757f8) & 0xffu) << 24);  // (and its mode)
        return front_end_screens() ? (front & 0x00ffffffu) | (G<std::uint32_t>(0x060630bc) << 24) : front;
    }
    if (scene == 1 && step == 1) {  // (never 0: a keyed step)
        return car_select() ? 0x80000000u | (G<std::uint32_t>(0x06006210) & 0xffffu) : 0x40000000u;
    }
    return 0;
}

}  // namespace spe::game::rate
