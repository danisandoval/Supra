// A driver for the player's car in `play` (supra play --autodrive [TUNING], D0006), after Hornet's app/autodrive.h:
// the oracle autopilot of tools/oracle/trace.lua (D0004) taken to the port, so a window run can drive a race with no
// hands. Armed when the countdown (race phase 0x0600677C = 3) or a round's rolling start (phase 2) is seen in scene
// step 5 (0x06006204), it drives while the phase is 0: it holds B (the accelerator) and steers Left / Right towards
// the course's centre line `look` segments ahead of the car's segment (the course table at 0x0605D000, 0x30 bytes a
// segment: words 8, 9 the centre point, 10, 11 its forward unit vector, 16.16), PD on the bearing error over the
// car's last 4 fields of movement (the player's body *0x060464CC: x +0, z +8, segment +0x58); it lifts off past
// `lift` radians of error and for sharp bends at speed. Elsewhere it leaves the pads alone. It only reads game RAM.
// At game logic 60 it decides once a tick, as at 30 (autodrive.cpp).
#pragma once

#include <cstdint>
#include <deque>
#include <string>

namespace spe::sat {
class Memory;
}

namespace spe::app {

// D0004's tuning (the heat and Round 1 of drive.inp: sign=-1, look=8, kd=3, dead=0.05).
struct AutoDriveTuning {
    double sign = -1;      // which button turns which way (Left raises the error in Touring Car)
    double look = 8;       // segments ahead of the car's to aim at
    double lane = 0;       // units right of the centre line (the road edges are at +-10)
    double dead = 0.05;    // bearing error ignored (radians)
    double kd = 3;         // steering: gain on the error's change over 4 fields
    double lift = 0.7;     // bearing error above which the accelerator is released
    double cl = 5;         // segments over which a bend ahead is measured
    double curv = 0.5;     // bend (radians over cl segments) that is sharp
    double vlift = 2.2;    // speed (units a field) above which a sharp bend lifts off
    double vbrake = 99;    // and above which it brakes (A)
    // Measuring aids (off by default; 30 against 60 physics, Stratos D0007 step 5): open=1 drives open loop from the
    // go (B held, no steering), releases B `coast` seconds after it, holds A from `brake` seconds and Left from `turn`
    // seconds for `tlen` seconds (0: never). trace=1 prints each lap as it ends ("ad lap N at FIELDS time BCD wall
    // FIELDS": fields since the go, the time shown, fields in wall contact); trace=2 also a line a field from the
    // rolling start or countdown on ("ad N" after the go, "adp -1" before): the player's record [0x06006848] speed
    // +0x88, x +0x10, z +0x18, engine speed +0x9C, gear +0xBC, the drive mode, one_field and sub, the steering byte
    // 0x060425D8, yaw +0x2C, segment, the pad given, steering angle +0x74, yaw rate +0x44.
    double open = 0;
    double coast = 0;
    double brake = 0;
    double turn = 0;
    double tlen = 0;
    double trace = 0;
};

class AutoDrive {
public:
    explicit AutoDrive(AutoDriveTuning tuning = {}) : t_(tuning) {}
    // "key=value" pairs separated by commas (look=8,dead=0.1,...), or "on"; false on an unknown key.
    static bool parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error);

    // True while driving, with port 1's pad for the field about to run (sat::Machine::pad bits); else false.
    bool decide(sat::Memory& mem, std::uint16_t& pad);

private:
    // One decision from the car's state (decide() calls it once a field at 30, twice a tick at 60), at the car's
    // position or at (at_x, at_z).
    bool steer(sat::Memory& mem, std::uint16_t& pad, const double* at_x = nullptr, const double* at_z = nullptr);

    AutoDriveTuning t_;
    std::uint16_t held_ = 0;          // at 60: the tick's pad, decided after the tick before's even pass
    double full_x_ = 0, full_z_ = 0;  // at 60: the position at the last tick's end (after an odd pass)
    bool have_full_ = false;
    bool armed_ = false;
    int rows_ = -1;  // the course's segments (counted once a race)
    std::deque<std::pair<double, double>> hist_;
    std::deque<double> errs_;
    double last_err_ = 0;
    bool have_last_ = false;
    long long go_ = 0;  // fields driven since the go
    std::uint32_t lap_ = 0;
    long long walls_ = 0;  // fields in wall contact this lap (trace)
    std::uint16_t last_pad_ = 0;  // the pad last given (trace=2)
};

}  // namespace spe::app
