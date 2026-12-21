// The title's attract demo at tick 60, modes 0-2: closed loop (attract_drive.h; D0009).
#include "game/attract_drive.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <numbers>
#include <string>
#include <vector>

#include "game/functions.h"
#include "game/rate.h"
#include "sat/machine.h"

namespace spe::game::attract {

namespace {

constexpr double kUnit = 65536.0;
constexpr double kPi = std::numbers::pi;
constexpr int kCars = 4;  // slots 0-3 are the cars (their key's type byte +0x4C: 0, 2, 5, 6 in mode 0); 4 is not

constexpr std::uint32_t kEntry = 0x060464cc;   // player 0's car object (0xF8 bytes, *0x06006848)
constexpr std::uint32_t kSlot = 0x060461cc;    // its slot record (0x60 bytes), the drawn record
constexpr std::uint32_t kPads = 0x060425d8;    // its pad record (44 bytes: steering, accelerator, brake bytes)
constexpr std::uint32_t kHigh = 0x06000000, kHighSize = 0x100000;
// The course load's work RAM-L that the title overwrites: the road pieces 0x00287000.. and their polygons.
constexpr std::uint32_t kCourseFrom = 0x00280000, kCourseSize = 0x60000;

// The car state a step keeps (player 0's records): put in before a car's step and taken out after it.
constexpr std::uint32_t kContext[][2] = {
    {0x060415b0, 0x460},  // the physics' work words (0x060415B4.., the axle points 0x060417EC.., 0x06041840..)
    {kPads, 44},
    {kSlot, 0x60},
    {kEntry, 0xf8},
    {0x06046c80, 0x180},  // the slot tables 0x06046C8C.., 0x06046D80 / 84
    {0x06046ee0, 0x17c},  // player 0's record
    {0x060471d8, 0x28},   // its field pointers
    {0x060cd800, 0x500},  // the work rows (wheels, pushes) and the work vectors 0x060CDAAC..0x060CDC7C
};

double wrap(double a)
{
    while (a > kPi) a -= 2 * kPi;
    while (a < -kPi) a += 2 * kPi;
    return a;
}

struct Key {
    double p[3] = {}, v[3] = {}, a[3] = {}, steer = 0;
};

struct Car {
    bool live = false;
    double last_t = -1;
    std::vector<std::uint8_t> ctx;
    // The drawn record (pose's) after the last two steps, newest first, the field of the newest and the steps since
    // the last snap (aim).
    std::int32_t drawn[2][24] = {};
    std::uint64_t drawn_field = 0;
    int steps = 0;
};

struct State {
    int mode = -1;                    // 0x06075868 when the course was kept
    std::vector<std::uint8_t> course; // work RAM-L kCourseFrom.. after the course load
    Car cars[kCars];
};

State& st()
{
    static State s;
    return s;
}

// The slot's animation (0x06006B08 + 16 * slot: limit, count, keys) and its key stride (0x06023E7C).
std::uint32_t stride() { const int m = f_06026a42(); return m == 1 || m == 3 || m == 4 || m == 6 ? 92 : 96; }

Key key_n(int slot, int n)
{
    const std::uint32_t s = 0x06006b08 + std::uint32_t(slot) * 16;
    const int keys = (G<int>(s) + 3) / 4;
    n = std::clamp(n, 0, std::max(keys - 1, 0));
    const std::uint32_t k = G<uint>(s + 8) + std::uint32_t(n) * stride();
    Key r;
    for (int i = 0; i < 3; ++i) {
        r.p[i] = G<int>(k + 4 * i) / kUnit;
        r.v[i] = G<int>(k + 12 + 4 * i) / kUnit;
        r.a[i] = G<int>(k + 24 + 4 * i) / kUnit;
    }
    r.steer = G<int>(k + 36) / kUnit;
    return r;
}

// The key blend at time t (ticks): as 0x06023E7C, the key t / 4 and the next by the fraction.
Key blend_at(int slot, double t)
{
    const int n = int(std::floor(t / 4));
    const double f = t / 4 - n;
    const Key a = key_n(slot, n);
    const int last = (G<int>(0x06006b08 + std::uint32_t(slot) * 16) + 3) / 4 - 1;
    if (f == 0 || n + 1 > last || (n + 1) * 4 >= G<int>(0x06006b08 + std::uint32_t(slot) * 16)) return a;
    const Key b = key_n(slot, n + 1);
    Key r;
    for (int i = 0; i < 3; ++i) {
        r.p[i] = a.p[i] + (b.p[i] - a.p[i]) * f;
        r.v[i] = a.v[i] + (b.v[i] - a.v[i]) * f;
        r.a[i] = a.a[i] + wrap(b.a[i] - a.a[i]) * f;
    }
    r.steer = a.steer + (b.steer - a.steer) * f;
    return r;
}

// The blend with its speed (units a tick) from the keys' positions: the demo plays its recording at twice the speed
// the keys' own velocity words (+0x0C..+0x14) give (they hold half of the motion per tick), so the speed the
// physics must drive is the position change, over the 4 ticks around t.
Key key_at(int slot, double t)
{
    Key r = blend_at(slot, t);
    const double a = std::max(t - 2, 0.0), b = t + 2;
    const Key p = blend_at(slot, a), q = blend_at(slot, b);
    for (int i = 0; i < 3; ++i) r.v[i] = (q.p[i] - p.p[i]) / (b - a);
    return r;
}

// The time this pass draws (ticks): the count on the even pass, half a tick back on the odd one (0x06023E7C with
// rate::key_back).
double draw_time(int slot)
{
    const int count = G<int>(0x06006b0c + std::uint32_t(slot) * 16);
    if (rate::full()) return count;
    return std::max(count * 2 - 1, 0) / 2.0;
}

bool active(int slot)
{
    const std::uint32_t s = 0x06006b08 + std::uint32_t(slot) * 16;
    return G<int>(s + 4) < G<int>(s);
}

std::size_t context_size()
{
    std::size_t n = 0;
    for (const auto& r : kContext) n += r[1];
    return n;
}

void put(const Car& c)
{
    std::size_t at = 0;
    for (const auto& r : kContext) {
        std::memcpy(mem().host(r[0], r[1]), c.ctx.data() + at, r[1]);
        at += r[1];
    }
}

void take(Car& c)
{
    c.ctx.resize(context_size());
    std::size_t at = 0;
    for (const auto& r : kContext) {
        std::memcpy(c.ctx.data() + at, mem().host(r[0], r[1]), r[1]);
        at += r[1];
    }
}

// A word of the car's kept state.
std::int32_t ctx_word(const Car& c, std::uint32_t addr)
{
    std::size_t at = 0;
    for (const auto& r : kContext) {
        if (addr >= r[0] && addr + 4 <= r[0] + r[1]) {
            const std::uint8_t* b = c.ctx.data() + at + (addr - r[0]);
            return std::int32_t(std::uint32_t(b[0]) << 24 | std::uint32_t(b[1]) << 16 | std::uint32_t(b[2]) << 8 | b[3]);
        }
        at += r[1];
    }
    return 0;
}

// The physics' sandbox: work RAM-H as the title left it is put back afterwards, and the course's road pieces are in
// work RAM-L meanwhile. The race globals the player's physics reads are set as for a one-car race, sounds off
// (0x06006BA8: 0x060254BA sends nothing).
class Sandbox {
public:
    Sandbox()
    {
        const std::uint8_t* h = mem().host(kHigh, kHighSize);
        high().assign(h, h + kHighSize);
        swap_course();
        G<int>(0x06006ba8) = 1;
        G<uint>(0x06006848) = kEntry;
        G<int>(0x0600684c) = 1;
        G<int>(0x06006b88) = 1;
        G<int>(0x06006b5c) = 1;
        G<int>(0x0600677c) = 0;  // the race phase: racing
        G<int>(0x06006660) = 0;
        G<int>(0x06006948) = 0;
        G<int>(0x06046da0) = 0;
    }
    ~Sandbox()
    {
        swap_course();
        std::memcpy(mem().host(kHigh, kHighSize), high().data(), kHighSize);
    }
    Sandbox(const Sandbox&) = delete;
    Sandbox& operator=(const Sandbox&) = delete;

private:
    static std::vector<std::uint8_t>& high()
    {
        static std::vector<std::uint8_t> h;
        return h;
    }
    static void swap_course()
    {
        std::uint8_t* ram = mem().host(kCourseFrom, kCourseSize);
        std::vector<std::uint8_t>& b = st().course;
        std::swap_ranges(b.begin(), b.end(), ram);
    }
};

// The development aids: SUPRA_ATTRACT_LOG=path (a line a car a step) and SUPRA_ATTRACT_GAINS=key=value,...
std::FILE* log_file()
{
    static std::FILE* f = [] {
        const char* path = std::getenv("SUPRA_ATTRACT_LOG");
        if (path == nullptr || *path == 0) return static_cast<std::FILE*>(nullptr);
        std::FILE* out = std::fopen(path, "w");
        if (out != nullptr)
            std::fprintf(out, "field\tmode\tcar\tt\tsub\tsnap\tdist\talong\tlateral\tdy\tdyaw\tv\tvrec\tsteer\tthrottle\t"
                              "brake\tgear\trpm\twheel\tshown\n");
        return out;
    }();
    return f;
}

struct Gains {
    double lead = 1.0;          // the key's steering and yaw this far ahead (ticks)
    double heading = 1.5;       // wheel angle per radian of yaw error
    double rate = 2.0;          // wheel angle per radian a tick of yaw rate error
    double lateral = 0.3;       // wheel angle per unit of lateral error
    double lateral_rate = 2.0;  // wheel angle per unit a tick of lateral speed error
    double lateral_cap = 0.5;   // the lateral terms' limit (radians)
    double along = 0.2;         // target speed less this times the along-track lead (units a tick per unit)
    double speed_lead = 1.0;    // the target speed is the key's this far ahead (ticks)
    double throttle = 4.0;      // accelerator share per unit a tick below the target
    double brake = 4.0;         // brake share per unit a tick above the target plus brake_margin
    double brake_margin = 0.05; // speed above the target before braking
    double sign = 1.0;          // the wheel angle's sign against the yaw
    double cut = 6.0;           // an error above this (units) is a cut: the car takes the key
};

const Gains& gains()
{
    static const Gains g = [] {
        Gains out;
        const char* text = std::getenv("SUPRA_ATTRACT_GAINS");
        for (const char* p = text; p != nullptr && *p;) {
            const char* eq = std::strchr(p, '=');
            if (eq == nullptr) break;
            const std::string key(p, eq);
            char* end = nullptr;
            const double v = std::strtod(eq + 1, &end);
            if (key == "lead") out.lead = v;
            else if (key == "heading") out.heading = v;
            else if (key == "rate") out.rate = v;
            else if (key == "lateral") out.lateral = v;
            else if (key == "lateral_rate") out.lateral_rate = v;
            else if (key == "lateral_cap") out.lateral_cap = v;
            else if (key == "along") out.along = v;
            else if (key == "speed_lead") out.speed_lead = v;
            else if (key == "throttle") out.throttle = v;
            else if (key == "brake") out.brake = v;
            else if (key == "brake_margin") out.brake_margin = v;
            else if (key == "sign") out.sign = v;
            else if (key == "cut") out.cut = v;
            p = *end == ',' ? end + 1 : end;
        }
        return out;
    }();
    return g;
}

// The car object takes the key's state at time t (the slot record as 0x06032FA6 writes it, read back), with the
// angle rates from the key's next.
void snap(int slot, double t)
{
    const int n = int(std::floor(t / 4));
    const std::uint32_t s = 0x06006b08 + std::uint32_t(slot) * 16;
    const int keys = (G<int>(s) + 3) / 4;
    const std::uint32_t k = G<uint>(s + 8) + std::uint32_t(std::clamp(n, 0, keys - 1)) * stride();
    const Key a = key_at(slot, t), b = key_at(slot, t + 1);
    const std::uint32_t o = kEntry;
    for (int i = 0; i < 3; ++i) {
        // (y: the key's plus the 0x2E14 the keys ride below a race car, so the physics starts at its own rest height;
        // see pose)
        G<int>(o + 0x10 + 4 * i) = int(std::lround(a.p[i] * kUnit)) + (i == 1 ? 0x2e14 : 0);
        G<int>(o + 0x1c + 4 * i) = int(std::lround(a.v[i] * kUnit));
        G<int>(o + 0x28 + 4 * i) = int(std::lround(a.a[i] * kUnit));
        G<int>(o + 0x40 + 4 * i) = int(std::lround(wrap(b.a[i] - a.a[i]) * kUnit));
    }
    G<int>(o + 0x74) = int(std::lround(a.steer * kUnit));
    G<int>(o + 0x80) = G<int>(k + 0x28).get();
    for (int i = 0; i < 4; ++i) G<int>(o + 0x64 + 4 * i) = G<int>(k + 0x2c + 4 * i).get();
    G<uint>(o + 0x90) = G<uint>(k + 0x58).get();
    f_06032fa6(P<undefined4>(o));
}

// Player 0's set-up for car type `type` (0x06033718 without its sound queue waits and the linked types' hooks).
void set_up(int type)
{
    const std::uint32_t o = kEntry;
    std::memset(mem().host(o, 0xf8), 0, 0xf8);
    std::memset(mem().host(kSlot, 0x60), 0, 0x60);
    std::memset(mem().host(kPads, 44), 0, 44);
    G<uchar>(kPads) = 0x80;
    G<uchar>(kPads + 1) = 0x30;
    G<uchar>(kPads + 2) = 0x30;
    G<uint>(o) = kSlot;
    G<uchar>(o + 4) = uchar(type);
    G<uchar>(o + 7) = 0;
    G<uchar>(o + 8) = 0;
    G<uchar>(o + 9) = 0;
    f_06038610(0, int(kPads));
    f_06038666(0);
    f_060334ce(0, type);
    f_06036c4a();
    f_06038b6a(P<byte>(o + 4), G<uint>(0x060471ec), 0);
    f_06034100();
    f_06035c7e(int(o), G<byte>(o + 9));
    G<int>(G<uint>(0x060471d8) + 0x2c) = f_06018ba8(0x10000, G<int>(G<uint>(0x060471ec) + 0x10));
    G<int>(o + 0x54) = f_06018ba8(0x10000, G<int>(G<uint>(0x060471ec) + 0x14));
    G<int>(o + 0x50) = 0x20;
    G<int>(o + 0x58) = 0x41;
    G<int>(o + 0x70) = 0x3333;
    G<int>(o + 0x6c) = 0x3333;
    G<int>(o + 0x68) = 0x3333;
    G<int>(o + 100) = 0x3333;
    G<int>(o + 0x5c) = f_06036c7a();
    const uint table = G<uint>(0x060471d8);
    for (int i = 0; i < 4; ++i) G<int>(table + 4 * i) = 0;
    const uint rec = G<uint>(0x060471e8);
    for (int i = 0; i < 4; ++i) G<int>(rec + 0x7c + 4 * i) = 0;
    for (int i = 0; i < 4; ++i) {
        G<int>(rec + 0x40 + i * 12) = 0;
        G<int>(rec + 0x44 + i * 12) = 0x10000;
        G<int>(rec + 0x48 + i * 12) = 0;
    }
    G<int>(table + 0x10) = 0;
    G<int>(table + 0x28) = 0;
    const int s = G<int>(rec + 0x20);
    for (std::uint32_t row : {std::uint32_t(s * 6 + 0xd), std::uint32_t(s * 6 + 0xe)})
        for (int i = 0; i < 3; ++i) G<int>(0x060cd800 + row * 0xc + 4 * i) = 0;
    G<int>(rec + 0x38) = 0;
    G<int>(rec + 0x3c) = 0;
    G<int>(rec + 0x30) = 0x10000;
    G<int>(rec + 0x34) = 0x10000;
    G<int>(0x06046d84) = 0;
    G<int>(rec + 0x10) = 0x1d;
    // No car sounds: the record's sound bytes off (0x06034BE8, 0x06034D3A, 0x06038C2C).
    G<uchar>(rec + 0x2a) = 0;
    G<uchar>(rec + 0x2b) = 0;
    G<uchar>(rec + 0x28) = 0;
    G<uchar>(0x06046d80) = 0;  // (no race-counter boost 0x060336A4: the demo has no race counter)
}

double speed_of(const double v[3]) { return std::hypot(v[0], v[2]); }

void step_car(int slot, Car& car)
{
    const Gains& k = gains();
    const double t = draw_time(slot);
    const bool even = rate::full();
    bool snapped = false;
    if (car.live) put(car);
    f_06038666(0);
    const std::uint32_t o = kEntry;
    const Key r = key_at(slot, t);
    double x = G<int>(o + 0x10) / kUnit, z = G<int>(o + 0x18) / kUnit;
    double dist = std::hypot(x - r.p[0], z - r.p[2]);
    // A cut (the shot moved the slot's time) or a car too far off: the car takes the key's state, as at 30.
    if (!car.live || std::fabs(t - car.last_t - 0.5) > 1e-6 || dist > k.cut) {
        if (!car.live) set_up(G<uchar>(G<uint>(0x06006b10 + std::uint32_t(slot) * 16) + 0x4c));
        snap(slot, t);
        snapped = true;
    }
    double along = 0, lateral = 0, dyaw = 0, speed = 0, target = 0, wheel = 0;
    int steer = 0x80, throttle = 0x30, brake = 0x30;
    if (!snapped) {
        double tx = r.v[0], tz = r.v[2];
        const double tl = std::hypot(tx, tz);
        const double yaw = G<int>(o + 0x2c) / kUnit;
        if (tl > 0.02) tx /= tl, tz /= tl;
        else tx = -std::sin(r.a[1]), tz = std::cos(r.a[1]);
        const double ux = -tz, uz = tx;
        const double ex = x - r.p[0], ez = z - r.p[2];
        along = ex * tx + ez * tz;
        lateral = ex * ux + ez * uz;
        const Key ahead = key_at(slot, t + k.lead);
        dyaw = wrap(ahead.a[1] - yaw);
        const double vx = G<int>(o + 0x1c) / kUnit, vz = G<int>(o + 0x24) / kUnit;
        speed = vx * tx + vz * tz;
        const double rate_rec = wrap(key_at(slot, t + 0.5).a[1] - key_at(slot, t - 0.5).a[1]);
        const double rate_car = G<int>(o + 0x44) / kUnit;
        const double lateral_speed = (vx - r.v[0]) * ux + (vz - r.v[2]) * uz;
        const double correction =
            std::clamp(k.lateral * lateral + k.lateral_rate * lateral_speed, -k.lateral_cap, k.lateral_cap);
        wheel = ahead.steer + k.sign * (k.heading * dyaw + k.rate * (rate_rec - rate_car) - correction);
        // The steering byte: 0x80 - 0x50 * (wheel angle / full lock) (0x06036BF8, 0x06036C7A: +0x74 = -the eased
        // value).
        const double lock = G<int>(G<uint>(0x060471e0)) / kUnit;
        const double share = lock > 0 ? wheel / lock : 0;
        steer = std::clamp(int(std::lround(0x80 - 0x50 * share)), 0x30, 0xd0);
        Key fwd = key_at(slot, t + k.speed_lead);
        target = speed_of(fwd.v) - k.along * along;
        const double below = target - speed;
        throttle = 0x30 + int(std::lround(std::clamp(below * k.throttle, 0.0, 1.0) * 0x90));
        const double above = speed - target - k.brake_margin;
        brake = 0x30 + int(std::lround(std::clamp(above * k.brake, 0.0, 1.0) * 0x90));
        G<uchar>(kPads) = uchar(steer);
        G<uchar>(kPads + 1) = uchar(throttle);
        G<uchar>(kPads + 2) = uchar(brake);
        f_06027506(G<short>(kSlot + 0x58));  // the road piece's vectors, as the race's car loop 0x0601B920
        f_06033948(P<int>(o));
    }
    take(car);
    car.live = true;
    car.last_t = t;
    std::copy(std::begin(car.drawn[0]), std::end(car.drawn[0]), std::begin(car.drawn[1]));
    for (std::uint32_t w = 0; w < 24; ++w) car.drawn[0][w] = ctx_word(car, kSlot + 4 * w);
    car.drawn[0][1] = int(std::uint32_t(car.drawn[0][1]) - 0x2e14u);
    car.drawn_field = sat::machine().field;
    car.steps = snapped ? 1 : car.steps + 1;
    if (std::FILE* f = log_file()) {
        const double nx = ctx_word(car, kEntry + 0x10) / kUnit, nz = ctx_word(car, kEntry + 0x18) / kUnit;
        const double ny = ctx_word(car, kEntry + 0x14) / kUnit;
        const double nyaw = ctx_word(car, kEntry + 0x2c) / kUnit;
        const int shown = G<int>(0x06075830) != 0 || slot != G<int>(0x06075824);
        std::fprintf(f, "%llu\t%d\t%d\t%.1f\t%d\t%d\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%.4f\t%d\t%d\t%d\t%d\t%x\t%.4f\t%d\n",
                     static_cast<unsigned long long>(sat::machine().field), int(G<int>(0x06075868)), slot, t, even ? 0 : 1,
                     snapped ? 1 : 0, std::hypot(nx - r.p[0], nz - r.p[2]), along, lateral, ny - r.p[1],
                     wrap(nyaw - r.a[1]), speed, speed_of(r.v), steer, throttle, brake,
                     int(G<short>(kEntry + 0xbc)), unsigned(G<uint>(kEntry + 0x9c)), wheel, shown);
    }
}

}  // namespace

void course_loaded()
{
    State& s = st();
    for (Car& c : s.cars) c = Car{};
    s.course.clear();
    s.mode = -1;
    if (rate::state().tick != 60 || rate::state().full_step) return;
    const std::uint8_t* lo = mem().host(kCourseFrom, kCourseSize);
    s.course.assign(lo, lo + kCourseSize);
    s.mode = G<int>(0x06075868);
}

bool driven(int slot)
{
    const State& s = st();
    return rate::halves() && slot < kCars && !s.course.empty() && s.mode == G<int>(0x06075868) && s.mode >= 1 &&
           s.mode <= 3 && s.cars[slot].live && active(slot);
}

void step_cars()
{
    State& s = st();
    if (!rate::halves() || s.course.empty() || s.mode != G<int>(0x06075868) || s.mode < 1 || s.mode > 3) return;
    const Sandbox box;
    for (int i = 0; i < kCars; ++i) {
        if (!active(i)) {
            s.cars[i].live = false;
            continue;
        }
        step_car(i, s.cars[i]);
    }
}

// The development aid SUPRA_ATTRACT_AIM=path: a line a pass for each camera record and each drawn pose of a driven car
// ("aim" or "pose", field, slot, x, y, z; "key" for the blend aim replaced), SUPRA_ATTRACT_AIM_OFF=1 keeps the blend.
std::FILE* aim_log()
{
    static std::FILE* f = [] {
        const char* path = std::getenv("SUPRA_ATTRACT_AIM");
        return path == nullptr || *path == 0 ? static_cast<std::FILE*>(nullptr) : std::fopen(path, "w");
    }();
    return f;
}

void log_aim(const char* what, int slot, uint rec)
{
    if (std::FILE* f = aim_log())
        std::fprintf(f, "%s\t%llu\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", what,
                     static_cast<unsigned long long>(sat::machine().field), slot, int(G<int>(rec)), int(G<int>(rec + 4)),
                     int(G<int>(rec + 8)), int(G<int>(rec + 0x18)), int(G<int>(rec + 0x1c)), int(G<int>(rec + 0x20)),
                     int(G<int>(rec + 0x3c)), int(G<int>(rec + 0x40)), int(G<int>(rec + 0x44)), int(G<int>(rec + 0x48)));
}

void aim(int slot, uint rec)
{
    if (!driven(slot)) return;
    const Car& c = st().cars[slot];
    // The shot's step runs before this pass's step_cars: the pose this pass will draw is the last one carried on by
    // its last step's change (the physics is smooth over a field). Two steps since a snap, on the fields just before,
    // and the slot's time half a tick on (a new shot moves it before step_cars snaps the car: the key then).
    static const bool off = std::getenv("SUPRA_ATTRACT_AIM_OFF") != nullptr;
    if (off || c.steps < 2 || c.drawn_field + 1 != sat::machine().field ||
        std::fabs(draw_time(slot) - c.last_t - 0.5) > 1e-6) {
        log_aim("key", slot, rec);
        return;
    }
    for (int w : {0, 1, 2}) G<int>(rec + 4 * w) = int(2 * std::int64_t(c.drawn[0][w]) - c.drawn[1][w]);
    for (int w : {6, 7, 8}) {
        const int turn = int(CodeRef{G<uint>(0x060d00b0)}(c.drawn[0][w] - c.drawn[1][w]));
        G<int>(rec + 4 * w) = c.drawn[0][w] + turn;
    }
    log_aim("aim", slot, rec);
}

void pose(int slot, uint rec)
{
    const Car& c = st().cars[slot];
    // The step just after a snap has not set the four wheel heights yet (they read as minus the car's height: -59124
    // where a settled car has about -16000), and the shadow takes its height and tilt from them, so on that field it
    // lay well off the road (the owner's attract video, 2026-12-21: the plate behind the car at a cut, the HD shadow
    // gone). The key's own heights, which the script's lowering below expects, are kept for it.
    std::int32_t key_heights[4];
    for (int w = 0; w < 4; ++w) key_heights[w] = G<int>(rec + 0x3c + 4 * w);
    for (std::uint32_t off = 0; off < 0x4c; off += 4) G<int>(rec + off) = ctx_word(c, kSlot + off);
    for (std::uint32_t off : {0x54u, 0x58u, 0x5cu}) G<int>(rec + off) = ctx_word(c, kSlot + off);
    if (c.steps < 2) {
        for (int w = 0; w < 4; ++w) G<int>(rec + 0x3c + 4 * w) = key_heights[w];
        G<int>(rec + 4) = int(std::uint32_t(G<int>(rec + 4)) - 0x2e14u);
        log_aim("pose", slot, rec);
        return;
    }
    // The script raises every pose by 0x2E14 and lowers its four wheel heights as much (0x0606F6C8, after this): the
    // recorded keys ride that far below a race car. A driven car is at a race car's height already (the physics
    // settles 0.19 above the keys: median of one cycle's steps, every course), so it is lowered here first; else it
    // floats 0.18 over the road with its shadow on the ground.
    G<int>(rec + 4) = int(std::uint32_t(G<int>(rec + 4)) - 0x2e14u);
    for (std::uint32_t off = 0x3c; off < 0x4c; off += 4) G<int>(rec + off) = int(std::uint32_t(G<int>(rec + off)) + 0x2e14u);
    log_aim("pose", slot, rec);
}

}  // namespace spe::game::attract
