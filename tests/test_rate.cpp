#include "check.h"
#include "game/functions.h"
#include "game/rate.h"
#include "sat/devices.h"
#include "sat/snapshot.h"

using namespace spe;
using namespace spe::game;

namespace {
std::uint32_t identity(std::uint32_t a, std::uint32_t, std::uint32_t, std::uint32_t) { return a; }

void clocks() {
    auto& r = rate::state();
    r = {};
    G<int>(0x0600684c) = 0;  // no cars crossing
    G<int>(0x06006664) = G<int>(0x0600666c) = 0;
    f_06025d1e(0);
    CHECK_EQ(int(G<int>(0x06006664)), 0x7ff);
    CHECK(rate::full() && rate::last_field());
    r.tick = 60;
    CHECK(rate::enter_step(1, 5));
    G<unsigned>(0x06006150) = 0x0601cea2;
    CHECK(rate::odd_draws(1, 5));
    rate::end_step();  // first field is the entry wait
    CHECK(rate::full() && !rate::last_field());
    f_06025d1e(0);
    CHECK_EQ(int(G<int>(0x06006664)), 0x7ff + 0x3ff);
    rate::end_step();
    CHECK(!rate::full() && rate::last_field());
    f_06025d1e(0);
    CHECK_EQ(int(G<int>(0x06006664)), 2 * 0x7ff);
    CHECK_EQ(int(G<int>(0x0600666c)), 2 * 0x7ff);
    G<int>(0x06006664) = 0xe0fffbe;
    f_06025d1e(0);
    CHECK_EQ(int(G<int>(0x06006664)), 0xe0fffbf);
    rate::end_step();
}

void music_cue() {
    auto& cd = sat::machine().cd;
    constexpr unsigned request = 0x06008000;
    cd.toc[2] = {1000, 2000};
    G<unsigned>(request) = 2;
    G<byte>(request + 4) = 2;
    G<unsigned>(request + 8) = 2;
    G<byte>(request + 12) = 2;
    G<byte>(request + 16) = 15;
    f_0600bb94(request);
    CHECK_EQ(cd.fad, 1000u);  // Preserve the full track, including any leading silence.
    cd.advance_field();
    CHECK_EQ(cd.fad, 1001u);
    CHECK_EQ(cd.play_start, 1000u);
    CHECK_EQ(cd.play_end, 2000u);
    G<unsigned>(request) = 1;
    G<unsigned>(request + 4) = 1000;
    f_0600bb94(request);
    CHECK_EQ(cd.fad, 1000u);
    cd = {};
}

void round_transition() {
    auto& m = sat::machine();
    m.round_transition.picture.vram = {42};
    m.round_transition.map = true;
    m.round_transition.prepare_at = m.field + 90;
    const auto saved = sat::save_snapshot(m);
    m.round_transition = {};
    sat::load_snapshot(m, saved);
    CHECK(m.round_transition.map);
    CHECK_EQ(m.round_transition.prepare_at, m.field + 90);
    CHECK_EQ(m.round_transition.picture.vram.size(), 1u);

    // The championship exit bypasses the course loader and must release its picture too.
    G<int>(0x060066ac) = 2;
    G<int>(0x060066b0) = 3;
    G<byte>(0x060069cd) = 1;
    f_0601dd3a();
    CHECK_EQ(unsigned(G<unsigned>(0x06006150)), 0x0601dd84u);
    CHECK(m.round_transition.picture.vram.empty());
    CHECK(!m.round_transition.map);
    CHECK_EQ(m.round_transition.prepare_at, 0u);

    // So does leaving the game (the all-buttons reset, the pause menu's quit).
    sat::load_snapshot(m, saved);
    G<unsigned>(0x060d0054) = 0x06007000;
    G<unsigned>(0x06002000) = 0x06009000;
    G<unsigned>(0x06009000 + 0x1a0) = 0x06007000;
    G<unsigned>(0x06009000 + 0x204) = 0x06007000;
    G<int>(0x06006be4) = 0;
    f_0602144a();
    CHECK(m.round_transition.picture.vram.empty());
    CHECK(!m.round_transition.map);
    CHECK_EQ(m.round_transition.prepare_at, 0u);
}

void grid_keys() {
    auto slot = P<int>(0x06006b08);
    slot[0] = 8;
    slot[2] = 0x06063000;
    G<int>(0x06063000) = 0;
    G<int>(0x06063060) = 0x10000;
    G<unsigned>(0x060d00b0) = 0x06007000;
    for (int field = 0; field < 10; ++field) {
        slot[1] = field / 2;
        f_0602403e(0x060460ec, slot);
        CHECK_EQ(int(G<int>(0x060460ec)), field < 8 ? field * 0x2000 : 0x10000);
        rate::end_step();
    }
}

int pit_draws;
std::uint32_t count_draw(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) { return std::uint32_t(++pit_draws); }

// The pit stop: its task runs on both passes of a tick, its tick count goes up once, and the sampled crew poses step
// once. The scene never begins on an odd pass.
void pit_stop() {
    auto& m = sat::machine();
    CHECK(rate::full() && !rate::last_field());
    constexpr unsigned node = 0x06047400;
    m.register_code(0x06007008, &count_draw, "count_draw");
    G<unsigned>(0x060427f4) = node;
    G<unsigned>(node + 8) = 0x06032034;
    G<unsigned>(node + 0xc) = 0;
    G<unsigned>(node + 20) = 0x06042820;
    G<unsigned>(0x0603f0b0 + 4) = 0x06007008;
    G<int>(0x06046168) = 1;
    G<int>(0x06046184) = 0;
    G<int>(0x060460e8) = 1;
    pit_draws = 0;
    for (int field = 0; field < 6; ++field) {
        f_0602fcc0();
        CHECK_EQ(pit_draws, field + 1);
        CHECK_EQ(int(G<int>(0x06046184)), (field + 1) / 2);
        rate::end_step();
    }

    // The task list's odd pass reaches the scene's task, which waits for an even pass to begin.
    rate::end_step();
    CHECK(!rate::full());
    m.register_code(0x06032034, &count_draw, "count_draw");
    pit_draws = 0;
    f_060277d8();
    CHECK_EQ(pit_draws, 1);
    G<int>(0x06046168) = 0;
    G<int>(0x06046184) = 7;
    f_06032034(node);
    CHECK_EQ(int(G<int>(0x06046184)), 7);
    CHECK_EQ(int(G<unsigned>(node + 8)), 0x06032034);
    rate::end_step();
}

int camera_distance;
std::uint32_t read_distance(std::uint32_t, std::uint32_t, std::uint32_t distance, std::uint32_t) {
    camera_distance = int(distance);
    return 0;
}

void rolling_camera() {
    for (unsigned hook : {0x060d00c8u, 0x060d00d0u, 0x060d00e0u, 0x060d01a0u, 0x060d0194u,
                          0x060d0198u, 0x060d00ccu, 0x060d00fcu, 0x060d011cu})
        G<unsigned>(hook) = 0x06007000;
    sat::machine().register_code(0x06007004, &read_distance, "read_distance");
    G<unsigned>(0x060d0158) = 0x06007004;
    auto cursor = P<int>(0x06042670);
    cursor[0] = 0;
    cursor[1] = 2;
    cursor[2] = 0x8000;
    G<int>(0x0603dc8c) = -1;
    for (int field = 0; field < 4; ++field) {
        f_06023944(0, P<undefined4>(0x06006788), cursor);
        CHECK_EQ(camera_distance, 0x50000 + field * 0xc000);
        CHECK_EQ(int(cursor[1]), field == 3 ? 0x78 : 2 - (field + 1) / 2);
        rate::end_step();
    }
    CHECK_EQ(int(G<int>(0x06006788)), 5);
}

void contacts() {
    auto& m = sat::machine();
    // Stub matrix calls and return nonzero depth. A uniform push should integrate exactly
    // once in two fields, with the hit-sound delay counting down just once.
    for (unsigned hook : {0x060d013cu, 0x060d00c8u, 0x060d010cu, 0x060d00ccu, 0x060d01bcu})
        G<unsigned>(hook) = 0x06007000;
    G<unsigned>(0x060471e8) = 0x060464cc;
    G<unsigned>(0x060471dc) = 0x06047000;
    G<int>(0x06047004) = 4;
    G<int>(0x060cdc44) = 0;
    G<int>(0x060cd800 + 13 * 12) = 101;
    f_06022b1a();
    CHECK(m.rate.contacts);
    f_0603410e(0x10000);
    CHECK_EQ(int(G<int>(0x060cdc44)), 50);
    rate::end_step();
    const auto saved = sat::save_snapshot(m);
    m.rate.contacts = false;
    sat::load_snapshot(m, saved);
    CHECK(m.rate.contacts && !rate::full());
    f_0603410e(0x10000);
    CHECK_EQ(int(G<int>(0x060cdc44)), 101);
    CHECK_EQ(int(G<int>(0x06047004)), 3);
    m.rate.contacts = false;
    f_0603410e(0x10000);
    CHECK_EQ(int(G<int>(0x060cdc44)), 101);
    rate::end_step();
    CHECK_EQ(rate::contact_delta(101), 101);
}
}  // namespace

int main() {
    auto& m = sat::machine();
    sat::map_default_devices(m.mem);
    m.register_code(0x06007000, &identity, "identity");
    clocks();
    grid_keys();
    rolling_camera();
    contacts();
    pit_stop();
    music_cue();
    round_transition();
    return test::result();
}
