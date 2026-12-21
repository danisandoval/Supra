// The field clock of the windowed run (D0004): fields stay at the Saturn's NTSC rate, 60000/1001 a second, whatever
// the display does (audio and the CD advance per field). Deadlines are exact multiples of 1001/60 ms from a base, so
// they never drift; after a stall (a deadline more than 100 ms past) the clock restarts from now instead of racing
// to catch up. Pure arithmetic on nanoseconds; the caller sleeps.
#pragma once

#include <cstdint>

namespace spe::host {

class FieldPacer {
public:
    static constexpr std::int64_t kStallNs = 100'000'000;

    explicit FieldPacer(std::int64_t start_ns) : base_(start_ns) {}

    struct Step {
        std::int64_t deadline_ns = 0;  // when the next field is due
        bool resync = false;           // the clock restarted from `now_ns` after a stall
    };
    // The deadline next() would give (no stall), without moving on.
    std::int64_t peek() const { return base_ + std::int64_t((std::uint64_t(n_ + 1) * 50'050'000u) / 3u); }
    // The deadline of the next field, given the time now.
    Step next(std::int64_t now_ns) {
        ++n_;
        Step s{base_ + std::int64_t((std::uint64_t(n_) * 50'050'000u) / 3u), false};  // n x 1001/60 ms
        if (s.deadline_ns < now_ns - kStallNs) {
            base_ = now_ns;
            n_ = 0;
            s = {now_ns, true};
        }
        return s;
    }

private:
    std::int64_t base_;
    std::uint64_t n_ = 0;
};

}  // namespace spe::host
