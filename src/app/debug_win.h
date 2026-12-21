// --debug-win (run and play; owner, 2026-12-16; decision D0007): a debug shortcut, off by default and never on in
// normal play, that wins each race at the player's first crossing of the finish line, so a whole Championship (its
// results, the unlock code 0x0601DD3A / 0x0601DA9C / 0x0601D66E, the ending and the save) runs for real in about one
// lap a race. tools/oracle/trace.lua makes the same write at the same event (run_trace.ps1 -DebugWin), so the two sides
// stay comparable.
//
// The event: in a race (scene step 0x06006204 = 5, phase 0x0600677C = 0 racing) of more than one lap (0x060066A8), the
// player's lap counter 0x060066A0 goes from 0 to 1 (the end of lap 1; f_06025D1E counts it). The write: the player's
// course distance (300 a lap) moved on by the laps left, 300 * (laps - 1), backwards on a mirrored course
// (0x06006B84), in both its copies: the drive object's halfword 0x060464CC + 0x92 (f_06032FA6 copies it each field)
// and the car record's +0x5A (*0x060464CC), the pair code_06025.cpp:543 moves when it takes a lap off. On the next pass
// the game's own finish path runs: f_06025D1E records the player's finish (0x06006A60) with the lap-1 time,
// f_0601F9F0 sees the distance past its threshold and sets phase 1, the running order (f_06036E54, by that distance)
// puts the player first (0x060066BC = 0), and the other cars, still running, get extrapolated times (f_06026196), so
// the player leads the table. A one-lap race (the qualifying heat) needs nothing: it ends at that crossing.
#pragma once

#include <cstdint>

namespace spe::app {

struct DebugWin {
    std::uint32_t last_lap = 0;

    // Called once a field, after the game's field ran. Returns true on the field it wrote.
    template <class Memory>
    bool field(Memory& mem)
    {
        const std::uint32_t step = mem.r32(0x06006204), phase = mem.r32(0x0600677c);
        const std::uint32_t lap = mem.r32(0x060066a0), laps = mem.r32(0x060066a8);
        const bool fire = step == 5 && phase == 0 && laps > 1 && last_lap == 0 && lap == 1;
        last_lap = step == 5 ? lap : 0;
        if (!fire) return false;
        const std::uint32_t car = mem.r32(0x060464cc);
        if (car < 0x06000000 || car >= 0x06100000) return false;
        const std::uint16_t move = std::uint16_t(mem.r32(0x06006b84) == 0 ? 300 * (laps - 1) : 0u - 300 * (laps - 1));
        mem.w16(0x060464cc + 0x92, std::uint16_t(mem.r16(0x060464cc + 0x92) + move));
        mem.w16(car + 0x5a, std::uint16_t(mem.r16(car + 0x5a) + move));
        return true;
    }
};

}  // namespace spe::app
