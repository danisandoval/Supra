#include "app/autodrive.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "sat/machine.h"
#include "sat/memory.h"

namespace spe::app {

namespace {

constexpr std::uint16_t kRight = 1u << 15, kLeft = 1u << 14, kA = 1u << 10, kB = 1u << 8;  // sat::Machine::pad bits
constexpr std::uint32_t kCourse = 0x0605D000, kStep = 0x06006204, kPhase = 0x0600677C, kPlayer = 0x060464CC;

double fixed(std::uint32_t v) { return double(std::int32_t(v)) / 65536.0; }

}  // namespace

bool AutoDrive::parse_tuning(const std::string& text, AutoDriveTuning& out, std::string& error) {
    if (text.empty() || text == "on") return true;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t comma = text.find(',', at);
        const std::string item = text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        at = comma == std::string::npos ? text.size() : comma + 1;
        const std::size_t eq = item.find('=');
        if (eq == std::string::npos) return error = "autodrive: not key=value: " + item, false;
        const std::string key = item.substr(0, eq);
        const double v = std::atof(item.c_str() + eq + 1);
        double* field = key == "sign" ? &out.sign : key == "look" ? &out.look : key == "lane" ? &out.lane
                      : key == "dead" ? &out.dead : key == "kd" ? &out.kd : key == "lift" ? &out.lift
                      : key == "cl" ? &out.cl : key == "curv" ? &out.curv : key == "vlift" ? &out.vlift
                      : key == "vbrake" ? &out.vbrake : key == "open" ? &out.open : key == "coast" ? &out.coast
                      : key == "brake" ? &out.brake : key == "trace" ? &out.trace : key == "turn" ? &out.turn
                      : key == "tlen" ? &out.tlen : nullptr;
        if (!field) return error = "autodrive: unknown key " + key, false;
        *field = v;
    }
    return true;
}

bool AutoDrive::decide(sat::Memory& mem, std::uint16_t& pad) {
    const std::uint32_t step = mem.r32(kStep), phase = mem.r32(kPhase);
    if (step != 5) armed_ = false, rows_ = -1;
    if (step == 5 && (phase == 3 || phase == 2)) armed_ = true;
    if (armed_ && t_.trace >= 2) {
        const std::uint32_t rec = mem.r32(0x06006848);
        const sat::Machine::Rate& r = sat::machine().rate;
        std::printf("ad%s %lld %.5f %.4f %.4f %.0f %u %u %d%d %u %.5f %u %04x %.5f %.5f\n", phase == 0 ? "" : "p",
                    phase == 0 ? go_ : -1LL, fixed(mem.r32(rec + 0x88)), fixed(mem.r32(rec + 0x10)),
                    fixed(mem.r32(rec + 0x18)), fixed(mem.r32(rec + 0x9c)), mem.r32(rec + 0xbc),
                    mem.r32(mem.r32(mem.r32(0x060471e8) + 0x24)), int(r.one_field), int(r.sub), mem.r8(0x060425d8),
                    fixed(mem.r32(rec + 0x2c)), mem.r16(mem.r32(kPlayer) + 0x58), last_pad_,
                    fixed(mem.r32(rec + 0x74)), fixed(mem.r32(rec + 0x44)));
    }
    if (!armed_ || phase != 0) {
        hist_.clear(), errs_.clear(), have_last_ = false, go_ = 0, have_full_ = false;
        return false;
    }
    const long long n_go = go_++;
    if (t_.trace != 0) {  // 1: each lap as it ends (the lap counter 0x060066A0, its time shown 0x06006438); 2: and fields
        const std::uint32_t lap = mem.r32(0x060066a0);
        bool wall = false;  // a body point in contact (its depth slot marked by 0x060344D2)
        for (std::uint32_t i = 0; i < 5; ++i) wall = wall || mem.r32(mem.r32(0x060471e8) + 0x7c + i * 4) == 0xd8f10000u;
        walls_ += wall ? 1 : 0;
        if (lap != lap_) {
            if (lap > lap_ && lap > 0)
                std::printf("ad lap %u at %lld time %08x wall %lld\n", lap, n_go, mem.r32(0x06006438 + (lap - 1) * 4),
                            walls_);
            lap_ = lap;
            walls_ = 0;
        }
    }
    if (t_.open != 0) {
        const double secs = double(n_go) / 60.0;
        std::uint16_t p = kB;
        if (t_.coast > 0 && secs >= t_.coast) p = 0;
        if (t_.brake > 0 && secs >= t_.brake) p = kA;
        if (t_.turn > 0 && secs >= t_.turn && secs < t_.turn + t_.tlen) p |= kLeft;
        pad = p;
        return true;
    }
    // Game logic at 60 (the race's one-field loop in half steps): the driver decides once a tick, as at 30, so its
    // inputs are the 30 Hz driver's. At 30 it is asked every field; the pad given after a field is read by the pass two
    // fields on, so each tick reads the decision taken right after the tick before it (the first of two on the same
    // state; the second, after the idle field, is not read). At 60 the pad given after field k is read by pass k + 2
    // too, so a tick's two passes (even, odd) read the pads given after the two passes of the tick before; the driver
    // decides after its even pass and holds that pad for both. The state it decides on is the end of that tick as at
    // 30, the half-tick position carried on by the half step just taken (the course segment is read as it is). The
    // two calls keep its history (4 fields: 2 ticks) as at 30. A 30 Hz run's pads replayed per tick this way at 60
    // keep the 30 Hz car's line within about 1% of speed and a few units of position for some 1000 fields.
    const sat::Machine::Rate& r = sat::machine().rate;
    if (r.one_field && !r.full_step) {
        const std::uint32_t obj = mem.r32(kPlayer);
        const double x = fixed(mem.r32(obj)), z = fixed(mem.r32(obj + 8));
        if (r.sub == 1 || n_go == 0) {  // (after the even pass; and at the go)
            const double px = have_full_ ? 2 * x - full_x_ : x, pz = have_full_ ? 2 * z - full_z_ : z;
            std::uint16_t second = 0;
            if (!steer(mem, held_, &px, &pz)) return false;
            steer(mem, second, &px, &pz);
        }
        if (r.sub == 0) full_x_ = x, full_z_ = z, have_full_ = true;
        last_pad_ = pad = held_;
        return true;
    }
    const bool driving = steer(mem, pad);
    last_pad_ = pad;
    return driving;
}

bool AutoDrive::steer(sat::Memory& mem, std::uint16_t& pad, const double* at_x, const double* at_z) {
    if (rows_ < 0) {  // the rows end where the centre's forward vector stops being a unit vector
        rows_ = 0;
        while (rows_ < 4000) {
            const std::uint32_t r = kCourse + std::uint32_t(rows_) * 0x30;
            const double fx = fixed(mem.r32(r + 40)), fz = fixed(mem.r32(r + 44));
            if (std::abs(std::sqrt(fx * fx + fz * fz) - 1) > 0.02) break;
            ++rows_;
        }
    }
    const int n = rows_;
    if (n < 3) return false;
    const auto row = [&](long long s, int w) {
        return fixed(mem.r32(kCourse + std::uint32_t(((s % n) + n) % n) * 0x30 + std::uint32_t(w) * 4));
    };
    const std::uint32_t obj = mem.r32(kPlayer);
    const double x = at_x ? *at_x : fixed(mem.r32(obj)), z = at_z ? *at_z : fixed(mem.r32(obj + 8));
    const long long seg = mem.r16(obj + 0x58);
    const long long s = seg + std::llround(t_.look);
    const double fx = row(s, 10), fz = row(s, 11);
    const double tx = row(s, 8) - fz * t_.lane, tz = row(s, 9) + fx * t_.lane;
    hist_.push_back({x, z});
    if (hist_.size() > 5) hist_.pop_front();
    const double vx = x - hist_.front().first, vz = z - hist_.front().second;
    const double speed = std::sqrt(vx * vx + vz * vz) / std::max<double>(1, double(hist_.size()) - 1);
    std::uint16_t p = kB;
    if (speed > 0.02) {
        const double dx = tx - x, dz = tz - z;
        const double err = std::atan2(vx * dz - vz * dx, vx * dx + vz * dz);
        const double e = err + t_.kd * (err - (have_last_ ? last_err_ : err));
        errs_.push_back(err);
        if (errs_.size() > 4) {
            last_err_ = errs_.front();
            errs_.pop_front();
            have_last_ = true;
        }
        if (e * t_.sign > t_.dead) p |= kRight;
        else if (e * t_.sign < -t_.dead) p |= kLeft;
        const long long c = std::llround(t_.cl);
        const double ax = row(seg + 1, 10), az = row(seg + 1, 11), bx = row(seg + 1 + c, 10), bz = row(seg + 1 + c, 11);
        const double bend = std::abs(std::atan2(ax * bz - az * bx, ax * bx + az * bz));
        if (bend > t_.curv && speed > t_.vlift) p &= std::uint16_t(~kB);
        if (bend > t_.curv && speed > t_.vbrake) p |= kA;
        if (std::abs(err) > t_.lift) p &= std::uint16_t(~kB);
    }
    pad = p;
    return true;
}

}  // namespace spe::app
