#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace spe::game::car_mesh {

// Model space: X across the axle, Y up, Z forward. The original points are
// multiples of 1/256; half edges and patch centres are exact in float.
using Point = std::array<float, 3>;
struct Panel {
    std::uint32_t record = 0;
    std::array<Point, 4> v{};
    std::uint16_t flat = 0;
    std::uint8_t tile = 0; // 1..4 = quadrants of the original texture
};

inline Point midpoint(Point a, Point b) {
    for (int i = 0; i < 3; ++i) a[i] = (a[i] + b[i]) * 0.5f;
    return a;
}

// Split only twisted panels. A planar panel already maps the original
// texture exactly. The centre of a twisted one belongs on its bilinear
// surface, not on the rasterizer's A-C diagonal.
inline bool twisted(const Panel& p) {
    Point b{}, c{}, d{};
    for (int i = 0; i < 3; ++i) {
        b[i] = p.v[1][i] - p.v[0][i];
        c[i] = p.v[2][i] - p.v[0][i];
        d[i] = p.v[3][i] - p.v[0][i];
    }
    const Point n{b[1] * d[2] - b[2] * d[1], b[2] * d[0] - b[0] * d[2], b[0] * d[1] - b[1] * d[0]};
    const float h = n[0] * c[0] + n[1] * c[1] + n[2] * c[2];
    return h * h > 4.0f * (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
}

inline void refine(const Panel& p, std::vector<Panel>& out) {
    const auto& [a, b, c, d] = p.v;
    const Point ab = midpoint(a, b), bc = midpoint(b, c), cd = midpoint(c, d), da = midpoint(d, a);
    const Point m = midpoint(ab, cd);
    out.push_back({p.record, {a, ab, m, da}, 0, 1});
    out.push_back({p.record, {ab, b, bc, m}, 0, 2});
    out.push_back({p.record, {da, m, cd, d}, 0, 3});
    out.push_back({p.record, {m, bc, c, cd}, 0, 4});
}

// Find each transverse blade separately (including the double-deck wing).
// Preserve the painted top and lower the underside by about 2 cm. The
// four return faces share the exact edges of both skins.
inline bool add_wing(const Panel& top, std::vector<Panel>& out) {
    Point lo = top.v[0], hi = lo;
    for (const Point& v : top.v)
        for (int i = 0; i < 3; ++i) {
            lo[i] = std::min(lo[i], v[i]);
            hi[i] = std::max(hi[i], v[i]);
        }
    const bool blade = lo[0] < -120 && hi[0] > 120 && lo[1] >= 135 && hi[2] < -450 &&
                       hi[2] - lo[2] >= 20 && hi[2] - lo[2] <= 90 && hi[1] - lo[1] < 32;
    const bool upright = lo[1] > 115 && hi[1] >= 165 && hi[2] < -430 && hi[0] - lo[0] < 32 &&
                         hi[1] - lo[1] >= 30 && hi[2] - lo[2] >= 10;
    if (!blade && !upright) return false;
    Panel bottom = top;
    for (auto& v : bottom.v) {
        if (blade) v[1] -= 5;
        else v[0] += lo[0] < 0 ? 3.0f : -3.0f;  // Inset the endplates and supports.
    }
    out.push_back(top);
    out.push_back(bottom);
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        out.push_back({top.record, {top.v[i], top.v[j], bottom.v[j], bottom.v[i]}, 0x94a5});
    }
    return true;
}

// Trace the outer lip in the axle's YZ plane. Each car has its own outline
// and track width. Recess the liner behind the tyre, leaving the bottom open
// to the road. It belongs to the body, so it never spins or steers.
inline void wheel_well(const std::vector<Panel>& src, float side, float axle, std::vector<Panel>& out) {
    std::vector<Point> rim;
    float outer = 0;
    for (const auto& p : src)
        for (const auto& v : p.v)
            if (v[1] < 90 && std::abs(v[2] - axle) < 116) outer = std::max(outer, v[0] * side);
    if (outer < 180) return;
    for (const auto& p : src)
        for (const auto& v : p.v)
            if (v[0] * side >= outer - 12 && v[1] < 90 && std::abs(v[2] - axle) < 116 &&
                std::find(rim.begin(), rim.end(), v) == rim.end())
                rim.push_back(v);
    if (rim.size() < 4) return;
    // On the pace car the sill turns inward below the lip.
    for (float end : {-1.0f, 1.0f}) {
        const auto foot = [=](Point v) { return v[1] < -30 && (v[2] - axle) * end > 45; };
        if (std::any_of(rim.begin(), rim.end(), foot)) continue;
        Point best{};
        for (const auto& p : src)
            for (const auto& v : p.v)
                if (foot(v) && std::abs(v[2] - axle) < 116 && v[0] * side > best[0] * side) best = v;
        if (best[0] * side >= outer - 32) rim.push_back(best);
    }
    const auto angle = [axle](Point v) { return std::atan2(v[2] - axle, v[1] + 24.0f); };
    std::stable_sort(rim.begin(), rim.end(), [&](Point a, Point b) { return angle(a) < angle(b); });
    if (rim.front()[1] > -30 || rim.back()[1] > -30 || rim.front()[2] >= axle || rim.back()[2] <= axle) return;
    // Discard recessed points on the door or bumper inside the arch.
    std::vector<Point> lip;
    for (Point v : rim) {
        while (lip.size() >= 2) {
            const auto& a = lip[lip.size() - 2];
            const auto& b = lip.back();
            if ((b[2] - a[2]) * (v[1] - a[1]) < (b[1] - a[1]) * (v[2] - a[2])) break;
            lip.pop_back();
        }
        lip.push_back(v);
    }
    if (lip.size() < 4) return;
    rim.swap(lip);
    const float inner = side * (outer - 112);
    const Point centre{inner, -24, axle};
    for (std::size_t i = 0; i < rim.size(); ++i) {
        Point a = rim[i], b = rim[(i + 1) % rim.size()];
        Point ia = a, ib = b;
        ia[0] = ib[0] = inner;
        if (i + 1 < rim.size()) out.push_back({src.front().record, {a, b, ib, ia}, 0x8842});
        out.push_back({src.front().record, {ia, ib, centre, centre}, 0x8421});
    }
}

inline std::vector<Panel> rebuild(const std::vector<Panel>& src, float front, float rear) {
    std::vector<Panel> out;
    out.reserve(src.size() * 3);
    for (const Panel& p : src) {
        if (add_wing(p, out)) continue;
        if (twisted(p))
            refine(p, out);
        else
            out.push_back(p);
        // The Calibra's front splitter is a triangular cutout. Close its
        // inner side just behind the paint so the road cannot show through.
        if (p.v[1] == p.v[2] && std::all_of(p.v.begin(), p.v.end(),
                                            [](Point v) { return std::abs(v[0]) > 195 && v[2] > 420 && v[1] < 30; })) {
            Panel insert = p;
            insert.flat = 0x9084;
            for (auto& v : insert.v) v[0] *= 0.97f;
            out.push_back(insert);
        }
    }
    for (float side : {-1.0f, 1.0f})
        for (float axle : {front, rear}) wheel_well(src, side, axle, out);
    return out;
}

} // namespace spe::game::car_mesh
