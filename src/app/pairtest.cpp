// The pair test (pairtest.h).
#include "app/pairtest.h"

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <span>

namespace spe::app {

namespace {

constexpr std::uint32_t kSceneWord = 0x06006200, kStepWord = 0x06006204;
constexpr std::uint32_t kPassCounter = 0x060425d4;  // the main loop's pass counter (one a 30 Hz tick)
constexpr std::uint32_t kRecords = 0x06006848;      // the car records' base; player 0 first
constexpr std::uint32_t kServiceTable = 0x06002000, kWaitEntry = 0x1c4;

PairTest* g_pair = nullptr;
sat::Thunk g_wait = nullptr;

std::uint32_t wait_wrapper(std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7) {
    const std::uint32_t r = g_wait(r4, r5, r6, r7);
    g_pair->after_wait(sat::machine(), reinterpret_cast<std::uintptr_t>(_AddressOfReturnAddress()));
    return r;
}

// The words named so far (from f_06033948's stores: the record takes the work block's values at the step's end; the
// position +0x10 is the car object's +0x00 (0x06032FA6), the velocity +0x1C its +0x0C, |velocity| the speed +0x88).
// Record offsets, then the work block's addresses.
struct Name {
    std::uint32_t word;
    const char* name;
};
constexpr Name kNames[] = {
    {0x10 / 4, "pos_x"},   {0x14 / 4, "pos_y"},   {0x18 / 4, "pos_z"},   {0x1c / 4, "vel_x"},  {0x20 / 4, "vel_y"},
    {0x24 / 4, "vel_z"},   {0x28 / 4, "ang_x"},   {0x2c / 4, "ang_y"},   {0x30 / 4, "ang_z"},  {0x34 / 4, "dvel_x"},
    {0x38 / 4, "dvel_y"},  {0x3c / 4, "dvel_z"},  {0x40 / 4, "rate_x"},  {0x44 / 4, "rate_y"}, {0x48 / 4, "rate_z"},
    {0x64 / 4, "load_0"},  {0x68 / 4, "load_1"},  {0x6c / 4, "load_2"},  {0x70 / 4, "load_3"}, {0x74 / 4, "steer"},
    {0x88 / 4, "speed"},
};
// pairtest.tsv's columns: the named record words.
constexpr std::uint32_t kPos = 0x10 / 4, kVel = 0x1c / 4;

// The work block's words by index from 0x060CDC14 (f_06033948: angles += their rates, position += velocity, velocity
// += the push, rates += the torques; the predictions a tick ahead; at the step's end the velocity words hold its
// change, as +0x34).
constexpr const char* kBlockNames[PairTest::kBlockWords] = {
    "w.ang_x",  "w.ang_y",  "w.ang_z",  "w.angn_x", "w.angn_y", "w.angn_z", "w.pos_x",  "w.pos_y",
    "w.pos_z",  "w.posn_x", "w.posn_y", "w.posn_z", "w.dvel_x", "w.dvel_y", "w.dvel_z", "w.rate_x",
    "w.rate_y", "w.rate_z", "w.torq_x", "w.torq_y", "w.torq_z", "w.push_x", "w.push_y", "w.push_z",
};

// A computer car (--pairtest-car N > 0): its record's words (0x06035580: +0x34 the velocity's change, +0x40 the
// rates, +0x8C the speed, +0x90 its target, +0x94 the lane) and its object's in place of the work block.
constexpr std::uint32_t kObj = PairTest::kRecordWords;
constexpr Name kCpuNames[] = {
    {kObj + 0, "o.pos_x"},  {kObj + 1, "o.pos_y"},  {kObj + 2, "o.pos_z"},  {kObj + 3, "o.vel_x"},
    {kObj + 4, "o.vel_y"},  {kObj + 5, "o.vel_z"},  {kObj + 6, "o.ang_x"},  {kObj + 7, "o.ang_y"},
    {kObj + 8, "o.ang_z"},  {kObj + 10, "o.wheel"}, {kObj + 23, "o.yaw"},   {0x34 / 4, "dvel_x"},
    {0x38 / 4, "dvel_y"},   {0x3c / 4, "dvel_z"},   {0x40 / 4, "rate_x"},   {0x44 / 4, "rate_y"},
    {0x48 / 4, "rate_z"},   {0x8c / 4, "speed"},    {0x90 / 4, "target"},   {0x94 / 4, "lane"},
};

std::span<const Name> names(std::uint32_t car) {
    if (car == 0) return kNames;
    return kCpuNames;
}

const char* name_of(std::uint32_t i, std::uint32_t car) {
    if (i >= PairTest::kMeters) return i == PairTest::kMeters ? "dmg_38" : "dmg_3c";
    if (car == 0 && i >= PairTest::kRecordWords) return kBlockNames[i - PairTest::kRecordWords];
    for (const Name& n : names(car))
        if (n.word == i) return n.name;
    return "";
}

std::string label(std::uint32_t i, std::uint32_t car) {
    char buf[32];
    if (i < PairTest::kRecordWords) std::snprintf(buf, sizeof buf, "+0x%02X", i * 4);
    else if (i >= PairTest::kMeters) std::snprintf(buf, sizeof buf, "[471E8]+%02X", 0x38 + 4 * (i - PairTest::kMeters));
    else if (car != 0) std::snprintf(buf, sizeof buf, "obj+0x%02X", 4 * (i - PairTest::kRecordWords));
    else std::snprintf(buf, sizeof buf, "0x%08X", PairTest::kBlock + 4 * (i - PairTest::kRecordWords));
    return buf;
}

double speed(const std::int32_t* v) {
    return std::sqrt(double(v[0]) * v[0] + double(v[1]) * v[1] + double(v[2]) * v[2]);
}

// Whether the full tick found a body point in contact (0x060344D2 marks its depth slot, +0x7C.. of the car block at
// [0x060471E8], with -0x270F0000).
bool body_contact(sat::Machine& m) {
    const std::uint32_t car = m.mem.r32(0x060471e8);
    for (std::uint32_t i = 0; i < 5; ++i)
        if (m.mem.r32(car + 0x7c + 4 * i) == 0xd8f10000u) return true;
    return false;
}

std::int64_t diff(std::int32_t a, std::int32_t b) {
    return std::int64_t(std::int32_t(std::uint32_t(a) - std::uint32_t(b)));
}

}  // namespace

bool PairTest::open(const std::filesystem::path& dir, std::string& error) {
    tsv_.open(dir / "pairtest.tsv");
    if (!tsv_) {
        error = "cannot write " + (dir / "pairtest.tsv").string();
        return false;
    }
    tsv_ << "field\tpass";
    for (const Name& n : names(car)) tsv_ << '\t' << n.name;
    tsv_ << "\tv_start\tv_full\tv_half\tcontact\tcontact0\tdmg38_full\tdmg38_half\tdmg3c_full\tdmg3c_half\n";
    return true;
}

void PairTest::install(sat::Machine& m) {
    if (installed_) return;
    const std::uint32_t table = m.mem.r32(kServiceTable);
    if ((table >> 24) != 0x06) return;
    const auto it = m.code.find(m.resolve_code(m.mem.r32(table + kWaitEntry)));
    if (it == m.code.end() || !it->second.fn) return;
    g_pair = this;
    g_wait = it->second.fn;
    it->second.fn = &wait_wrapper;
    installed_ = true;
}

void PairTest::read(sat::Machine& m, std::array<std::int32_t, kWords>& w) const {
    for (std::uint32_t i = 0; i < kRecordWords; ++i) w[i] = std::int32_t(m.mem.r32(record_ + 4 * i));
    for (std::uint32_t i = 0; i < kBlockWords; ++i) w[kRecordWords + i] = std::int32_t(m.mem.r32(block_ + 4 * i));
    const std::uint32_t meters = m.mem.r32(0x060471e8);
    for (std::uint32_t i = 0; i < kMeterWords; ++i) w[kMeters + i] = std::int32_t(m.mem.r32(meters + 0x38 + 4 * i));
}

void PairTest::begin(sat::Machine& m) {
    records_ = m.mem.r32(kRecords);
    record_ = records_ + car * 0xf8;
    block_ = car == 0 ? kBlock : m.mem.r32(record_);
    pos_at_ = car == 0 ? kPos : kObj;
    vel_at_ = car == 0 ? kVel : kObj + 3;
    pass0_ = m.mem.r32(kPassCounter);
    contact_start_ = body_contact(m);
    read(m, start_);
    steps_ = 0;
}

void PairTest::restore(sat::Machine& m, int next) {
    sat::load_snapshot(m, *snap_);
    if (load_host) load_host();
    phase_ = next;
    // Phase 2: the one-field loop's half steps (the zero test: a 30 Hz pass; the control: two whole ticks); 1 and 0:
    // the 30 Hz loop.
    m.rate.one_field = next == 2 && !whole;
    m.rate.full_step = next == 2 && !whole && twice;
    m.rate.sub = 0;
    if (set_pads) set_pads(m);
}

void PairTest::after_wait(sat::Machine& m, std::uintptr_t depth) {
    // The main loop's wait: the shallowest call in the race (the stack grows down), the same every pass.
    if (depth < main_depth_) return;
    const bool race = m.mem.r32(kSceneWord) == 1 && m.mem.r32(kStepWord) == 5;
    if (race && depth > main_depth_) {
        main_depth_ = depth;
        seen_ = 0;
    }
    if (depth != main_depth_) return;
    if (race && seen_ < 2) ++seen_;
    switch (phase_) {
    case 0:
        if (!race || seen_ < 2 || m.field < from) return;
        snap_ = std::make_shared<const sat::Snapshot>(sat::save_snapshot(m));
        if (save_host) save_host();
        begin(m);
        phase_ = 1;
        m.rate.one_field = false;  // the full tick: one 30 Hz pass
        m.rate.sub = 0;
        return;
    case 1:
        // One pass made: the full tick's end, unless the race ended or the pass did not count (paused).
        if (!race || m.mem.r32(kPassCounter) != pass0_ + 1 || m.mem.r32(kRecords) != records_) {
            ++aborted_;
            restore(m, 0);
            return;
        }
        read(m, full_);
        contact_ = body_contact(m);
        restore(m, 2);
        return;
    default:
        if (!race) {
            ++aborted_;
            restore(m, 0);
            return;
        }
        if (++steps_ < (whole ? 1 : 2)) return;
        // One counted pass (the odd sub-step counts none), two in the control.
        if (m.mem.r32(kPassCounter) != pass0_ + (twice && !whole ? 2 : 1) || m.mem.r32(kRecords) != records_) ++aborted_;
        else compare(m);
        restore(m, 0);
        return;
    }
}

void PairTest::compare(sat::Machine& m) {
    std::array<std::int32_t, kWords> half{};
    read(m, half);
    ++points_;
    std::int64_t pos = 0;
    for (std::uint32_t i = 0; i < kWords; ++i) {
        const std::int64_t size = std::llabs(diff(half[i], full_[i]));
        max_abs_[i] = std::max(max_abs_[i], size);
        if (i >= pos_at_ && i < pos_at_ + 3) {
            pos = std::max(pos, size);
            words_.push_back(size);
        }
        const std::int64_t change = std::llabs(diff(full_[i], start_[i]));
        if (change >= kMinChange) ratios_[i].push_back(float(double(size) / double(change)));
    }
    pos_.push_back(pos);
    const double v_full = speed(&full_[vel_at_]), v_half = speed(&half[vel_at_]);
    if (v_full > 0x1000) speed_rel_ = std::max(speed_rel_, std::abs(v_half - v_full) / v_full);
    tsv_ << snap_->field << '\t' << pass0_;
    for (const Name& n : names(car)) tsv_ << '\t' << diff(half[n.word], full_[n.word]);
    tsv_ << '\t' << speed(&start_[vel_at_]) << '\t' << v_full << '\t' << v_half << '\t' << (contact_ ? 1 : 0) << '\t'
         << (contact_start_ ? 1 : 0);
    for (std::uint32_t i = kMeters; i < kMeters + kMeterWords; ++i)
        tsv_ << '\t' << diff(full_[i], start_[i]) << '\t' << diff(half[i], start_[i]);
    tsv_ << '\n';
}

void PairTest::summary() const {
    std::printf("pairtest: %llu frame points (%llu cut short: the race's end or a pass not counted)%s\n",
                static_cast<unsigned long long>(points_), static_cast<unsigned long long>(aborted_),
                whole   ? ", whole ticks in both runs (the zero test)"
                : twice ? ", two whole ticks against one (the control)"
                        : "");
    if (points_ == 0) return;
    // The words the full tick changes at a tenth of the points at least, by their median ratio.
    std::vector<std::uint32_t> order;
    std::vector<float> median(kWords), p90(kWords);
    for (std::uint32_t i = 0; i < kWords; ++i) {
        std::vector<float> r = ratios_[i];
        if (r.empty() || r.size() * 10 < points_) continue;
        std::sort(r.begin(), r.end());
        median[i] = r[r.size() / 2];
        p90[i] = r[r.size() * 9 / 10];
        order.push_back(i);
    }
    std::stable_sort(order.begin(), order.end(), [&](std::uint32_t x, std::uint32_t y) { return median[x] > median[y]; });
    if (car == 0)
        std::printf("pairtest: player car (record +0x.., work block 0x060CDC..): word  name  median  90%%  "
                    "|half - full| / |full - start| (points)  largest |half - full|\n");
    else
        std::printf("pairtest: computer car %u (record +0x.., object obj+0x..): word  name  median  90%%  "
                    "|half - full| / |full - start| (points)  largest |half - full|\n",
                    car);
    for (const std::uint32_t i : order)
        std::printf("pairtest: %-10s %-8s %7.4f  %7.4f  (%zu)  %lld\n", label(i, car).c_str(), name_of(i, car),
                    median[i], p90[i], ratios_[i].size(), static_cast<long long>(max_abs_[i]));
    std::vector<std::int64_t> pos = pos_, words = words_;
    std::sort(pos.begin(), pos.end());
    std::sort(words.begin(), words.end());
    const auto at = [](const std::vector<std::int64_t>& v, double p) { return v[std::size_t(p * double(v.size() - 1))]; };
    const std::uint64_t over =
        std::uint64_t(std::count_if(pos.begin(), pos.end(), [](std::int64_t v) { return v > 0x100; }));
    std::printf("pairtest: position |half - full| (largest of X, Y, Z): median %lld, 90%% %lld, 99%% %lld, largest 0x%llX; "
                "over 0x100 at %llu of %zu (%.1f%%)\n",
                static_cast<long long>(at(pos, 0.5)), static_cast<long long>(at(pos, 0.9)),
                static_cast<long long>(at(pos, 0.99)), static_cast<unsigned long long>(pos.back()),
                static_cast<unsigned long long>(over), pos.size(), 100.0 * double(over) / double(pos.size()));
    std::printf("pairtest: position words (X, Y, Z pooled): median %lld, 90%% %lld, 99%% %lld\n",
                static_cast<long long>(at(words, 0.5)), static_cast<long long>(at(words, 0.9)),
                static_cast<long long>(at(words, 0.99)));
    std::printf("pairtest: check 3: positions within 1/256 unit (0x100): %s (largest 0x%llX); speed within 0.1%%: %s "
                "(largest %.4f%%)\n",
                pos.back() <= 0x100 ? "yes" : "NO", static_cast<unsigned long long>(pos.back()),
                speed_rel_ <= 0.001 ? "yes" : "NO", speed_rel_ * 100.0);
}

}  // namespace spe::app
