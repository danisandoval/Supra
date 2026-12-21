// `supra run --pairtest F` (after Stratos's src/app/main.cpp PairTest, its D0007 check 3): from field F of a 30 Hz run,
// at each race frame point, one full 30 Hz tick against two half steps (the one-field loop at tick 60, sub-steps 0 and
// 1) from the same snapshot and pads, the player's car record compared word by word. A word still in 30 Hz units shows
// a ratio |half - full| / |full - start| of about 0.5 to 1; a converted one a small fraction.
//
// The frame point (Supra): the return of the main loop's frame wait (0x06021C70 calls the service at +0x1C4 of the
// table at 0x06002000, 0x0600ABD4) while scene 0x06006200 is 1 and step 0x06006204 is 5 (the race's frame,
// 0x0601B920). Supra's run_game re-enters no scene loop after a snapshot (nothing catches sat::RestoreRun), so the
// test wraps that service in the code registry and saves and restores in place, inside the wrapper, after the wait:
// the native stack there is the main loop's alone (its locals are the scene/step pair, equal at both ends), and the
// wait's own state is memory (the tick counter 0x06014ABC, cleared on its way out). The wrapper tells the main loop's
// call from the scenes' own waits by its stack depth (the main loop's is the shallowest in the race and never moves).
//
// Phases: 0 the 30 Hz run (a snapshot at each point from field F); 1 one 30 Hz pass from it (the full tick, kept);
// 2 from the same snapshot the one-field loop's even and odd passes (rate one_field, sub 0 then 1: what --tick 60
// runs), compared, then the snapshot again and the 30 Hz run goes on. --pairtest-whole 1: phase 2 a 30 Hz pass too
// (the tool's own zero test: every ratio 0). --pairtest-double 1: phase 2 the one-field loop with every helper the
// identity (rate full_step: two whole ticks in its two passes, the unconverted game at twice its speed; a negative
// control, the integrators' ratios about 1). Pads cannot tell the runs apart: a pass reads the pads latched in the
// field before it, which the snapshot holds, and the odd sub-step reads none.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "sat/machine.h"
#include "sat/snapshot.h"

namespace spe::app {

class PairTest {
public:
    std::uint64_t from = 0;  // --pairtest F (0: off)
    bool whole = false;      // --pairtest-whole 1
    bool twice = false;      // --pairtest-double 1
    // --pairtest-car N: the car record N (0, the player, by default). For a computer car (N > 0) the block read after
    // its record is its car object ([record], 0x60 bytes: +0x00 position, +0x0C velocity, +0x18 angles, +0x5C the yaw
    // step) in place of the player's work block, and the position and velocity compared are the object's.
    std::uint32_t car = 0;

    // The run's host state kept with each snapshot (its input script's replay state), and its pads for the field about
    // to run (set again after each restore).
    std::function<void()> save_host, load_host;
    std::function<void(sat::Machine&)> set_pads;

    bool on() const { return from != 0; }
    // The pair's own runs (phases 1 and 2): the run's field hook sets the pads and nothing else.
    bool busy() const { return phase_ != 0; }

    bool open(const std::filesystem::path& dir, std::string& error);
    // Each field: wraps the main loop's wait service once the game's service table holds it.
    void install(sat::Machine& m);
    void summary() const;

    // The wrapper's hook (pairtest.cpp): after a wait returned, `depth` the wrapper's stack address.
    void after_wait(sat::Machine& m, std::uintptr_t depth);

    // The player's car record (0xF8 bytes at [0x06006848]) and the physics work block 0x060CDC14..0x060CDC73, then
    // the damage meters +0x38 / +0x3C of the car block at [0x060471E8].
    static constexpr std::uint32_t kRecordWords = 0xf8 / 4, kBlock = 0x060cdc14, kBlockWords = 0x60 / 4;
    static constexpr std::uint32_t kMeters = kRecordWords + kBlockWords, kMeterWords = 2;
    static constexpr std::uint32_t kWords = kRecordWords + kBlockWords + kMeterWords;

private:
    void begin(sat::Machine& m);
    void read(sat::Machine& m, std::array<std::int32_t, kWords>& w) const;
    void compare(sat::Machine& m);
    void restore(sat::Machine& m, int next);

    bool installed_ = false;
    int phase_ = 0;
    int steps_ = 0;
    std::uintptr_t main_depth_ = 0;
    int seen_ = 0;  // race passes seen at main_depth_
    std::shared_ptr<const sat::Snapshot> snap_;
    std::uint32_t record_ = 0, records_ = 0, block_ = kBlock, pass0_ = 0;
    std::uint32_t pos_at_ = 0, vel_at_ = 0;  // the compared position and velocity words (by car)
    std::array<std::int32_t, kWords> start_{}, full_{};
    bool contact_ = false;        // the full tick found a body contact (pairtest.tsv's contact column)
    bool contact_start_ = false;  // the step before the point did (a contact that goes on: contact0)

    // Per word, |half - full| / |full - start| where the full tick changed it by kMinChange at least.
    static constexpr std::int64_t kMinChange = 64;
    std::vector<std::vector<float>> ratios_ = std::vector<std::vector<float>>(kWords);
    std::array<std::int64_t, kWords> max_abs_{};
    std::vector<std::int64_t> pos_;    // per point, the largest |half - full| of the position words
    std::vector<std::int64_t> words_;  // every position word's |half - full|
    double speed_rel_ = 0;             // the largest |half - full| / full of the speed |velocity| above 0x1000
    std::uint64_t points_ = 0, aborted_ = 0;
    std::ofstream tsv_;
};

}  // namespace spe::app
