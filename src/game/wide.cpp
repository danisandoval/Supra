#include "game/wide.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "game/car_mesh.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/road_contact.h"

namespace spe::game::wide {

namespace {

constexpr std::uint32_t kVerts = 0x060dd000;  // the vertex records: x, y, z (16.16), packed screen x:y
constexpr std::size_t kKeep = 4;              // builds kept (the VDP1 shows a list a field or two after its build)

struct Pending {
    Polygon poly;
    std::vector<std::uint32_t> commands;  // the command indexes it made
    int bucket = 0;                       // its sort bucket (depth >> 14, 0..0x3FF)
};

// What a polygon record is drawn with besides its vertices: the projection, the mirror, the colour and mode state
// (0x060D33AE / 0x060D3398 set them per model), the textured mode words and the clip half sizes.
struct View {
    std::int32_t sx = 0x10000, sy = 0x10000, near_z = 0;
    bool mirror = false, model_colour = false;
    std::uint16_t base = 0, colour = 0, mode = 0, tex_mode0 = 0, tex_mode1 = 0;
    std::uint32_t clip = 0;
};

View live_view(bool model_colour, bool unit) {
    View v;
    v.sx = unit ? 0x10000 : std::int32_t(G<uint>(0x060d920c));
    v.sy = unit ? 0x10000 : std::int32_t(G<uint>(0x060d9210));
    v.near_z = std::int32_t(G<uint>(0x060d91bc));
    v.mirror = G<short>(0x060d919e) != 0;
    v.model_colour = model_colour;
    v.base = G<ushort>(0x060d91a6);
    v.colour = G<ushort>(0x060d91a2);
    v.mode = G<ushort>(0x060d91a4);
    v.tex_mode0 = G<ushort>(0x060d6078);
    v.tex_mode1 = G<ushort>(0x060d607a);
    v.clip = G<uint>(0x060d91a8);
    return v;
}

// The course's block models (the draw distance): the four model tables 0x06026B4E draws from (near, near for its
// argument 0, the fourth entry, the far ones), 60 blocks each: places (3 words) then model pointers.
constexpr int kBlocks = 60;
constexpr std::uint32_t kLodPlace[4] = {0x0024d000, 0x0024d3c0, 0x0604a000, 0x0027d000};
constexpr int kFarLod = 3;
std::uint32_t lod_model(int lod, int block) { return G<uint>(kLodPlace[lod] + 0x2d0 + std::uint32_t(block) * 4); }
std::int32_t lod_place(int lod, int block, int axis) {
    return G<int>(kLodPlace[lod] + std::uint32_t(block) * 12 + std::uint32_t(axis) * 4);
}

// A model's vertex count, its vertices and its polygon records (0x060D3B44's layout); false when the pointer or the
// counts are not a model's.
struct ModelSpan {
    std::uint32_t vertices = 0, n = 0, records = 0, count = 0, end = 0;
};
bool model_span(std::uint32_t model, ModelSpan& s) {
    const bool high = model >= 0x06000000 && model < 0x06100000, low = model >= 0x00200000 && model < 0x00300000;
    if (!high && !low) return false;
    s.n = G<uint>(model);
    if (s.n == 0 || s.n > 2048) return false;
    s.vertices = model + 4;
    const std::uint32_t polys = s.vertices + s.n * 6 + (s.n & 1) * 2;
    s.count = G<uint>(polys);
    if (s.count > 4096) return false;
    s.records = polys + 4;
    s.end = s.records + s.count * 12;
    return true;
}

struct CourseModel {
    std::uint32_t lo = 0, hi = 0;
    int lod = 0, block = 0;
};

// The listed block the far ones are moved from: its table, block, matrix (0x060D91DC's 12 words) and view.
struct Ref {
    bool ok = false;
    int lod = 0, block = 0;
    std::int32_t m[12] = {};
    View view;
};

// A car's body models (0x06037570: the piece table 0x0603FAB0 by the byte at +0x53; +0x04 / +0x84 at full detail, +0x10
// near, +0x7C far), by the records' address range.
struct CarModel {
    std::uint32_t lo = 0, hi = 0;
};

// M2E's matrix stack layout (rows x, y, z; columns a, b, c, translation).
using Stack = std::int32_t[3][4];

// A car as the game draws it (0x06037570's reads): its object, flags, place, angles, wheels and body bytes.
struct CarSnap {
    std::uint32_t car = 0, flags = 0;
    std::int32_t pos[3] = {}, angle[3] = {};  // +0, +4, +8; X +0x18, Y +0x1C, Z +0x20
    std::int32_t steer = 0, spin = 0;         // +0x24, +0x28
    std::int32_t wheel[4] = {}, height[4] = {};  // +0x2C.., +0x3C..
    std::uint8_t kind = 0, slot_set = 0, state = 0, type = 0;  // +0x4C, +0x4D, +0x4F, +0x53
    std::int16_t segment = 0;                                  // +0x58
};
CarSnap snap_car(std::uint32_t car) {
    CarSnap c;
    c.car = car, c.flags = G<uint>(car + 0x54);
    for (int k = 0; k < 3; ++k) {
        c.pos[k] = G<int>(car + std::uint32_t(k) * 4);
        c.angle[k] = G<int>(car + 0x18 + std::uint32_t(k) * 4);
    }
    c.steer = G<int>(car + 0x24), c.spin = G<int>(car + 0x28);
    for (int k = 0; k < 4; ++k) {
        c.wheel[k] = G<int>(car + 0x2c + std::uint32_t(k) * 4);
        c.height[k] = G<int>(car + 0x3c + std::uint32_t(k) * 4);
    }
    c.kind = G<byte>(car + 0x4c), c.slot_set = G<byte>(car + 0x4d), c.state = G<byte>(car + 0x4f);
    c.type = G<byte>(car + 0x53);
    c.segment = G<short>(car + 0x58);
    return c;
}

// A tagged entry of M2E's draw list (see wide.h, the best level of detail).
struct Tag {
    enum Kind { kNone, kCourse, kCar, kShadow, kBody, kPart } kind = kNone;
    CarPart part = CarPart::None;
    std::uint32_t part_model = 0;
    // A detailed car's view piece (kBody): the car's piece table, drawn as the whole body.
    std::uint32_t body_piece = 0;
    CarScene scene = CarScene::Race;
    // A car's shadow (the HD shadow): its model.
    std::uint32_t shadow_model = 0;
    // A course block: the near model and its place less the drawn one's.
    std::uint32_t near_model = 0;
    std::int64_t d[3] = {};
    // A car: its state, its matrix before the rotations, its colour pair and the lights' model (kind 8).
    CarSnap car;
    Stack placed = {};
    std::uint16_t body_colour = 0, wheel_colour = 0;
    std::uint32_t light_model = 0;
};
constexpr int kListEntries = 120;

struct State {
    bool on = false;
    bool unit = false;  // set_projection
    int margin = 0;
    int reach = 0;
    bool in_record = false;
    Pending current;
    std::vector<Pending> pending;  // since the last link
    std::deque<Build> builds;
    std::uint64_t serial = 0;
    Stats stats;
    // The draw distance: the course's models by address (rebuilt when the tables change), the model the last record
    // was in, this build's reference block.
    std::vector<CourseModel> course;
    std::uint64_t course_key = 0;
    std::uint32_t last_lo = 0, last_hi = 0;
    const CourseModel* last_model = nullptr;
    Ref ref;
    float shown[kBlocks] = {};  // each block's shown share (the fade at the reach's edge)
    // The cars: this build's body models, the translations the game drew them with (record layout: z, y, x) and the
    // matrices, the view of the first car record.
    std::vector<CarModel> car_models;
    std::uint32_t car_lo = 0, car_hi = 0;
    std::vector<std::array<std::int32_t, 12>> cars_drawn;
    bool car_view_ok = false;
    View car_view;
    // The cars as the game drew them (taken at the build's first course record: the cars move again before the link).
    std::vector<CarSnap> car_snaps;
    // The best detail: the draw list's tags, the car matrix the last car_placed read, the near table of the last course
    // pass (0x0024D000 / 0x0024D3C0), the entry being drawn and whether its records are left out.
    Tag tags[kListEntries];
    std::uint8_t placed_kind = 0;
    Stack placed = {};
    std::uint32_t near_pos = 0x0024d000, near_pic = 0x0024d2d0;
    const Tag* drawing = nullptr;
    std::int32_t drawing_m[12] = {};
    bool suppress = false;  // the current record is a tagged entry's (left out: the host's models replace it)
    bool shadow_hd = false;  // set_shadow
    bool emit_course = false;  // emit_model is making a course block's polygons (Polygon::receives)
} g_state;

Build& build();

// The view a polygon or a shadow is drawn in: the camera car (0x06046CAC's first entry, each 2-player view its own
// player's car; one car otherwise).
std::uint32_t view_key() { return G<uint>(0x06046cac); }

// A car's HD shadow from its shadow model drawn with the matrix `m` (0x060D91DC's layout; `t` its translations z, y, x)
// in view `v` (see Caster). `strength` 1 the full shadow.
void add_caster(std::uint32_t model, const std::int32_t (&m)[12], const std::int64_t (&t)[3], const View& v,
                float strength) {
    Build& b = build();
    if (b.casters.size() >= kMaxCasters || strength <= 0.0f) return;
    ModelSpan s;
    if (!model_span(model, s) || v.sx == 0) return;
    // The footprint and the plane's height in the model's own units (the vertex halfwords / 256, as emit_model's 16.16
    // values / 65536).
    double x0 = 1e30, x1 = -1e30, z0 = 1e30, z1 = -1e30, ysum = 0;
    for (std::uint32_t i = 0; i < s.n; ++i) {
        const double lx = G<short>(s.vertices + i * 6) / 256.0, ly = G<short>(s.vertices + i * 6 + 2) / 256.0;
        const double lz = G<short>(s.vertices + i * 6 + 4) / 256.0;
        x0 = std::min(x0, lx), x1 = std::max(x1, lx), z0 = std::min(z0, lz), z1 = std::max(z1, lz);
        ysum += ly;
    }
    if (!(x1 > x0 && z1 > z0)) return;
    const double y = ysum / double(s.n);
    // Camera space from the model's (rows x, y, z: the matrix's rows 8, 4, 0; columns the local x, y, z), then the
    // polygons' space (make_polygon: X mirrored, Y scaled by the y focal over the x focal and sheared by -Z / focal).
    const int base[3] = {8, 4, 0};
    const int col[3] = {0, 2, 3};
    double r[3][3], o[3];
    for (int row = 0; row < 3; ++row) {
        for (int k = 0; k < 3; ++k) r[row][k] = double(m[base[row] + col[k]]) / 65536.0;
        o[row] = double(t[2 - row]) / 65536.0;
    }
    const double mx = v.mirror ? -1.0 : 1.0, ys = double(v.sy) / double(v.sx), f = double(v.sx) / 65536.0;
    double fm[3][3], fo[3];
    for (int k = 0; k < 3; ++k) {
        fm[0][k] = mx * r[0][k];
        fm[1][k] = ys * r[1][k] - r[2][k] / f;
        fm[2][k] = r[2][k];
    }
    fo[0] = mx * o[0], fo[1] = ys * o[1] - o[2] / f, fo[2] = o[2];
    const double det = fm[0][0] * (fm[1][1] * fm[2][2] - fm[1][2] * fm[2][1]) -
                       fm[0][1] * (fm[1][0] * fm[2][2] - fm[1][2] * fm[2][0]) +
                       fm[0][2] * (fm[1][0] * fm[2][1] - fm[1][1] * fm[2][0]);
    if (std::abs(det) < 1e-12) return;
    double inv[3][3];
    inv[0][0] = (fm[1][1] * fm[2][2] - fm[1][2] * fm[2][1]) / det;
    inv[0][1] = (fm[0][2] * fm[2][1] - fm[0][1] * fm[2][2]) / det;
    inv[0][2] = (fm[0][1] * fm[1][2] - fm[0][2] * fm[1][1]) / det;
    inv[1][0] = (fm[1][2] * fm[2][0] - fm[1][0] * fm[2][2]) / det;
    inv[1][1] = (fm[0][0] * fm[2][2] - fm[0][2] * fm[2][0]) / det;
    inv[1][2] = (fm[0][2] * fm[1][0] - fm[0][0] * fm[1][2]) / det;
    inv[2][0] = (fm[1][0] * fm[2][1] - fm[1][1] * fm[2][0]) / det;
    inv[2][1] = (fm[0][1] * fm[2][0] - fm[0][0] * fm[2][1]) / det;
    inv[2][2] = (fm[0][0] * fm[1][1] - fm[0][1] * fm[1][0]) / det;
    Caster c;
    for (int row = 0; row < 3; ++row) {
        double off = 0;
        for (int k = 0; k < 3; ++k) {
            c.to_local[row][k] = float(inv[row][k]);
            off -= inv[row][k] * fo[k];
        }
        c.to_local[row][3] = float(off);
    }
    c.x0 = float(x0), c.x1 = float(x1), c.z0 = float(z0), c.z1 = float(z1), c.y = float(y);
    c.strength = std::min(strength, 1.0f);
    c.view = view_key();
    // The model's own outline (Kamata's look: the game's shadow shape, not a box): its quads' corners in x and z, each
    // wound counter-clockwise for vdp1m.hlsl's edge test. A model of more quads than the shader takes keeps its
    // footprint as one quad (counted: stats.shadow_boxed).
    const auto put_quad = [&c](const double (&q)[4][2]) {
        double area = 0;
        for (int k = 0; k < 4; ++k) area += q[k][0] * q[(k + 1) & 3][1] - q[(k + 1) & 3][0] * q[k][1];
        if (std::abs(area) < 1e-9) return;
        for (int k = 0; k < 4; ++k) {
            const int from = area > 0 ? k : 3 - k;
            c.quad[c.quads][k][0] = float(q[from][0]), c.quad[c.quads][k][1] = float(q[from][1]);
        }
        ++c.quads;
    };
    if (s.count <= std::uint32_t(kShadowQuads)) {
        for (std::uint32_t k = 0; k < s.count; ++k) {
            const std::uint32_t index = G<uint>(s.records + k * 12 + 4);
            double q[4][2];
            bool ok = true;
            for (int corner = 0; corner < 4 && ok; ++corner) {
                const std::uint32_t i = (index >> (24 - 8 * corner)) & 0xff;
                ok = i < s.n;
                if (ok) q[corner][0] = G<short>(s.vertices + i * 6) / 256.0, q[corner][1] = G<short>(s.vertices + i * 6 + 4) / 256.0;
            }
            if (ok) put_quad(q);
        }
    }
    if (c.quads == 0) {
        const double q[4][2] = {{x0, z0}, {x1, z0}, {x1, z1}, {x0, z1}};
        put_quad(q);
        ++g_state.stats.shadow_boxed;
    }
    // The box the shadow can reach (vdp1m.hlsl shadow_level: the footprint, the heights kShadowBelow..kShadowAbove about
    // the plane), in the polygons' space (and a little past the footprint for the anti-aliased edge).
    const double margin = 0.05 * std::min(x1 - x0, z1 - z0);
    for (int k = 0; k < 3; ++k) c.lo[k] = 3e38f, c.hi[k] = -3e38f;
    for (int corner = 0; corner < 8; ++corner) {
        const double l[3] = {(corner & 1) ? x1 + margin : x0 - margin,
                             y + ((corner & 2) ? kShadowAbove : -kShadowBelow),
                             (corner & 4) ? z1 + margin : z0 - margin};
        for (int row = 0; row < 3; ++row) {
            const double p = fm[row][0] * l[0] + fm[row][1] * l[1] + fm[row][2] * l[2] + fo[row];
            c.lo[row] = std::min(c.lo[row], float(p)), c.hi[row] = std::max(c.hi[row], float(p));
        }
    }
    // The shadow lies where the eye sees the plate (vdp1m.hlsl shadow_level): on a road above the plate it is pulled
    // toward the eye, up to the heights' top, so the box takes those points too.
    const double eye[3] = {c.to_local[0][3], c.to_local[1][3], c.to_local[2][3]};
    const double pull = std::abs(eye[1] - y) > 1e-3 ? (eye[1] - (y + kShadowAbove)) / (eye[1] - y) : 0.0;
    if (pull > 0.0) {  // (the eye past the heights' top on its side, whichever way the model's y points)
        for (int corner = 0; corner < 4; ++corner) {
            const double q[2] = {(corner & 1) ? x1 + margin : x0 - margin, (corner & 2) ? z1 + margin : z0 - margin};
            const double l[3] = {eye[0] + (q[0] - eye[0]) * pull, y + kShadowAbove, eye[2] + (q[1] - eye[2]) * pull};
            for (int row = 0; row < 3; ++row) {
                const double p = fm[row][0] * l[0] + fm[row][1] * l[1] + fm[row][2] * l[2] + fo[row];
                c.lo[row] = std::min(c.lo[row], float(p)), c.hi[row] = std::max(c.hi[row], float(p));
            }
        }
    }
    b.casters.push_back(c);
    ++g_state.stats.casters;
}

bool g_best_detail = true;  // (set_best_detail)

bool best_detail_on() {
    static const bool forced_off = [] {
        const char* e = std::getenv("SUPRA_LOD");
        return e && std::string(e) == "game";
    }();
    return g_best_detail && !forced_off;
}

Build& build() {
    if (g_state.builds.empty()) {
        g_state.builds.emplace_back();
        g_state.builds.back().serial = ++g_state.serial;
    }
    return g_state.builds.back();
}

std::uint32_t rd32(std::uint32_t a) { return G<uint>(a); }

// The game's sort depth of four z's (0x060D3FDC / 0x060D42C4 by the record's bits 14-13): far, mean or near; z's at or
// behind the near plane count as the near plane.
int sort_depth(const std::int32_t (&z)[4], std::uint32_t mode, std::int32_t near_z) {
    std::int32_t lo = 0x7fffffff, hi = -0x7fffffff;
    for (const std::int32_t v0 : z) {
        const std::int32_t v = std::max(v0, near_z);
        lo = std::min(lo, v), hi = std::max(hi, v);
    }
    if (mode == 0x40) return hi;
    if (mode == 0x20 || mode == 0x60) return int(std::uint32_t(lo) + std::uint32_t(hi)) >> 1;
    return lo;
}

// The facing test in float, as 0x060D3A7C decides it on the screen (the cross product of two edges from corner 1, or
// the fallbacks for a repeated corner), on the corners projected in float; with a corner at or behind the near plane,
// in camera space (the same sign for points in front of the eye).
bool faces(const Polygon& p, bool back, bool mirror) {
    float sx[4], sy[4];
    bool projected = true;
    for (int k = 0; k < 4; ++k) {
        const float z = p.corner[k][2];
        if (!(z > p.near_plane)) {
            projected = false;
            break;
        }
        sx[k] = p.focal * p.corner[k][0] / z;
        sy[k] = -p.focal * p.corner[k][1] / z;  // screen y down
    }
    // The game's test ran on the unmirrored points (0x060D5EEC mirrors after it): a mirrored polygon's sense flips.
    const auto result = [&](bool front) { return (back != mirror) ? !front : front; };
    if (projected) {
        const double ax = sx[0] - sx[1], ay = -(sy[0] - sy[1]);
        const double bx = sx[2] - sx[1], by = sy[2] - sy[1];
        if (ax == 0 && ay == 0) return result((double(sx[3]) - sx[2]) * -(double(sy[1]) - sy[2]) +
                                                  (double(sx[1]) - sx[2]) * (double(sy[3]) - sy[2]) >= 0);
        if (bx == 0 && by == 0)
            return result(-(double(sx[3]) - sx[0]) * ay + ax * -(double(sy[3]) - sy[0]) < 0);
        return result(bx * ay + ax * by > 0);
    }
    double c = 0;
    {
        // In camera space: the normal of the first corner whose neighbours differ from it, against the eye ray.
        for (int k = 1; k < 5; ++k) {
            const float* a = p.corner[(k + 3) & 3];
            const float* b = p.corner[k & 3];
            const float* d = p.corner[(k + 1) & 3];
            const float u[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
            const float v[3] = {d[0] - b[0], d[1] - b[1], d[2] - b[2]};
            const double n[3] = {double(u[1]) * v[2] - double(u[2]) * v[1], double(u[2]) * v[0] - double(u[0]) * v[2],
                                 double(u[0]) * v[1] - double(u[1]) * v[0]};
            if (n[0] == 0 && n[1] == 0 && n[2] == 0) continue;
            c = -(n[0] * b[0] + n[1] * b[1] + n[2] * b[2]);  // (the screen cross product's sign, checked numerically)
            break;
        }
    }
    return result(c > 0);
}

// Whether the wide screen shows any of the polygon: its corners' box against the game's clip half sizes widened by
// the margin (the game's 4:3 cull 0x060D3CA8 at the 4:3 sizes); a corner at or behind the near plane: kept (the GPU
// clips it), none in front of it: not.
bool on_wide_screen(const Polygon& p, int half_x, int half_y) {
    float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    int front = 0;
    for (int k = 0; k < 4; ++k) {
        const float z = p.corner[k][2];
        if (!(z > p.near_plane)) continue;
        ++front;
        const float x = p.focal * p.corner[k][0] / z, y = -p.focal * p.corner[k][1] / z;
        minx = std::min(minx, x), maxx = std::max(maxx, x), miny = std::min(miny, y), maxy = std::max(maxy, y);
    }
    if (front == 0) return false;
    if (front < 4) return true;
    const float hx = float(half_x + g_state.margin), hy = float(half_y);
    return !(minx >= hx || miny >= hy || -hx >= maxx || -hy >= maxy);
}

// A polygon record (`record`: attribute word, four vertex indexes, colour +8, mode +10) on its corners (x, y, z in
// camera space, 16.16, unmirrored) as `v` draws it: the corners for the renderer, the command words as 0x060D5EEC makes
// them (corner order A..D = the record's slots 0..3, no flip; drawn inside the user clip, the view's window), its sort
// bucket, and the facing test's inputs stashed in the command's spare bytes 28-30 (read and cleared by keep()).
void make_polygon(std::uint32_t record, const std::int32_t (&x)[4], const std::int32_t (&y)[4],
                  const std::int32_t (&z)[4], const View& v, Pending& r) {
    const std::uint32_t attr = G<uint>(record);
    Polygon& p = r.poly;
    p.view = view_key();
    p.focal = float(v.sx) / 65536.0f;
    p.near_plane = float(v.near_z) / 65536.0f;
    const float yscale = v.sx != 0 ? float(double(v.sy) / double(v.sx)) : 1.0f;
    for (int k = 0; k < 4; ++k) {
        p.corner[k][0] = float(x[k]) / 65536.0f * (v.mirror ? -1.0f : 1.0f);
        p.corner[k][1] = float(y[k]) / 65536.0f * yscale;
        p.corner[k][2] = float(z[k]) / 65536.0f;
        // The game's projection (0x060D38C8, 0x060D3A2C, the near-clip point 0x060D41F8) takes screen y as the
        // negated floor of -y: ceil, on average a dot below the exact projection (x is a plain floor). A shear of
        // camera y by z / focal puts every corner that dot lower (screen y = -focal y / z), linear, so planes, the
        // GPU's near clip and depth are unchanged. Without it the car's shadow, a large shape with a shallow near
        // edge, ends visibly short of the original's.
        if (p.focal != 0.0f) p.corner[k][1] -= p.corner[k][2] / p.focal;
    }
    std::uint16_t colr, mode;
    if (v.model_colour) {
        colr = std::uint16_t(G<short>(record + 8) + std::int16_t(v.base));
        mode = std::uint16_t((G<ushort>(record + 10) & 1) << 8);
    } else {
        colr = v.colour;
        mode = v.mode;
    }
    std::uint16_t ctrl, pmod = std::uint16_t(mode | 0x480);
    std::uint32_t tex = 0;
    if ((attr & 0xff) == 0) {
        ctrl = 0x1004;
        pmod |= 0x40;
    } else {
        ctrl = 0x1002;
        pmod |= ((attr >> 16) & 2) == 0 ? v.tex_mode0 : v.tex_mode1;
        tex = attr & 0xfffc1fff;
    }
    auto& c = p.command;
    c = {};
    c[0] = std::uint8_t(ctrl >> 8), c[1] = std::uint8_t(ctrl);
    c[4] = std::uint8_t(pmod >> 8), c[5] = std::uint8_t(pmod);
    c[6] = std::uint8_t(colr >> 8), c[7] = std::uint8_t(colr);
    for (int i = 0; i < 4; ++i) c[8 + i] = std::uint8_t(tex >> (24 - 8 * i));
    // (0x060D3FDC reads the mode from the word's bits 14-13, 0x060D3C38 from byte +2's bits 7-6)
    const std::uint32_t sort_mode =
        v.model_colour ? (attr >> 9) & 0x60 : (std::uint32_t(G<byte>(record + 2)) >> 1) & 0x60;
    r.bucket = std::clamp(sort_depth(z, sort_mode, v.near_z) >> 14, 0, 0x3ff);
    p.queued = false;
    r.commands.clear();
    // The facing inputs in the command's spare words (not drawn): bit 0 of the first halfword skips the test.
    c[28] = std::uint8_t((attr >> 16) & 1);
    c[29] = std::uint8_t(G<byte>(record + 2) & 0x20);
    c[30] = v.mirror ? 1 : 0;
}

// A polygon with no command of the game's: kept when it faces the eye (the game's test redone in float) and the wide
// screen shows it. Clears the stashed facing inputs.
bool keep(Pending& r, std::uint32_t clip) {
    auto& c = r.poly.command;
    const bool test = c[28] == 0, back = c[29] != 0, mirror = c[30] != 0;
    c[28] = c[29] = c[30] = 0;
    return !((test && !faces(r.poly, back, mirror)) ||
             !on_wide_screen(r.poly, int(short(clip >> 16)), int(short(clip))));
}

// A model drawn on the host with the matrix `m` (0x060D91DC's layout; `t` its translations, z, y, x) as 0x060D38C8
// transforms it (rows z, y, x; the halfwords times 256), each polygon made and kept as a dropped one of the game's, at
// `fade`. Returns the polygons kept.
std::uint64_t emit_model(const ModelSpan& s, const std::int32_t (&m)[12], const std::int64_t (&t)[3], const View& v,
                         float fade, CarPart part = CarPart::None) {
    static std::vector<std::int32_t> vx, vy, vz;
    vx.resize(s.n), vy.resize(s.n), vz.resize(s.n);
    for (std::uint32_t i = 0; i < s.n; ++i) {
        const std::int64_t px = std::int64_t(G<short>(s.vertices + i * 6)) * 256;
        const std::int64_t py = std::int64_t(G<short>(s.vertices + i * 6 + 2)) * 256;
        const std::int64_t pz = std::int64_t(G<short>(s.vertices + i * 6 + 4)) * 256;
        const auto row = [&](int base, std::int64_t tr) {
            return std::int32_t(((m[base] * px + m[base + 2] * py + m[base + 3] * pz) >> 16) + tr);
        };
        vz[i] = row(0, t[0]), vy[i] = row(4, t[1]), vx[i] = row(8, t[2]);
    }
    std::uint64_t kept = 0;
    for (std::uint32_t k = 0; k < s.count; ++k) {
        const std::uint32_t record = s.records + k * 12;
        const std::uint32_t index = G<uint>(record + 4);
        std::int32_t x[4], y[4], z[4];
        bool ok = true;
        for (int c = 0; c < 4; ++c) {
            const std::uint32_t i = (index >> (24 - 8 * c)) & 0xff;
            if (i >= s.n) {
                ok = false;
                break;
            }
            x[c] = vx[i], y[c] = vy[i], z[c] = vz[i];
        }
        if (!ok) continue;
        Pending r;
        make_polygon(record, x, y, z, v, r);
        r.poly.car_part = part;
        // The fixed body model can also contain thin panels and wing surfaces.
        if (part == CarPart::Body) {
            r.poly.command[28] = 1;
            // Keep overlapping panels in model order as the camera rotates.
            r.bucket = std::clamp(m[1] >> 14, 0, 0x3ff);
        }
        r.poly.receives = g_state.emit_course;
        if (r.poly.receives) r.poly.road_contact = road_contact(x, y, z, m[10], m[6], m[2]);
        if (!keep(r, v.clip)) continue;
        r.poly.fade = fade;
        ++kept;
        g_state.pending.push_back(std::move(r));
    }
    return kept;
}

// This build's car body models (see CarModel), from the cars 0x06046CAC lists.
void car_models() {
    g_state.car_models.clear();
    g_state.car_lo = g_state.car_hi = 0;
    g_state.cars_drawn.clear();
    g_state.car_view_ok = false;
    const int cars = std::clamp(int(G<int>(0x06006b5c)), 0, 16);
    for (int i = 0; i < cars; ++i) {
        const std::uint32_t car = G<uint>(0x06046cac + std::uint32_t(i) * 4);
        if (car < 0x06000000 || car >= 0x06100000) continue;
        const std::uint32_t piece = G<uint>(0x0603fab0 + std::uint32_t(G<byte>(car + 0x53)) * 4);
        if (piece < 0x00200000 || piece >= 0x06100000) continue;
        for (const std::uint32_t off : {0x04u, 0x84u, 0x10u, 0x7cu}) {
            ModelSpan s;
            if (model_span(G<uint>(piece + off), s)) g_state.car_models.push_back({s.records, s.end});
        }
    }
}

// A record of a car body model: a new model's matrix is one the game drew a car with (the check of the host's car
// matrices; the view of the first one).
void note_car_record(std::uint32_t record, const View& v) {
    static std::uint32_t last = 0;
    // (the same model again, for another car of its type, starts back at a lower record)
    const bool again = record <= last;
    last = record;
    if (!again && record >= g_state.car_lo && record < g_state.car_hi) return;
    for (const CarModel& c : g_state.car_models) {
        if (record < c.lo || record >= c.hi) continue;
        g_state.car_lo = c.lo, g_state.car_hi = c.hi;
        std::array<std::int32_t, 12> mat;
        const std::uint32_t mp = G<uint>(0x060d91dc);
        for (int i = 0; i < 12; ++i) mat[std::size_t(i)] = G<int>(mp + std::uint32_t(i) * 4);
        g_state.cars_drawn.push_back(mat);
        if (!g_state.car_view_ok) g_state.car_view_ok = true, g_state.car_view = v;
        return;
    }
    g_state.car_lo = g_state.car_hi = 0;
}

// The course's models by address, rebuilt when the tables' pointers change (a new course).
void course_models() {
    std::uint64_t key = 0;
    for (int lod = 0; lod < 4; ++lod)
        for (int b = 0; b < kBlocks; ++b) key = key * 1000003u + lod_model(lod, b);
    if (key == g_state.course_key && !g_state.course.empty()) return;
    g_state.course_key = key;
    g_state.course.clear();
    g_state.last_model = nullptr, g_state.last_lo = g_state.last_hi = 0;
    std::fill(std::begin(g_state.shown), std::end(g_state.shown), 0.0f);
    for (int lod = 0; lod < 4; ++lod)
        for (int b = 0; b < kBlocks; ++b) {
            ModelSpan s;
            const std::uint32_t model = lod_model(lod, b);
            if (model_span(model, s)) g_state.course.push_back({s.records, s.end, lod, b});
        }
    std::sort(g_state.course.begin(), g_state.course.end(),
              [](const CourseModel& a, const CourseModel& b) { return a.lo < b.lo; });
}

// Whether a polygon record lies in one of the course's block models (the HD shadow's receivers).
bool course_record(std::uint32_t record) {
    const auto it = std::upper_bound(g_state.course.begin(), g_state.course.end(), record,
                                     [](std::uint32_t a, const CourseModel& m) { return a < m.lo; });
    return it != g_state.course.begin() && record < (it - 1)->hi;
}

// A record of a listed course block: the first one of the build is the reference; each later block checks the move
// (its matrix's translation predicted from the reference's by the difference of their places).
void note_course_record(std::uint32_t record, const View& v) {
    if ((g_state.reach <= 0 && g_state.margin <= 0) || g_state.unit) return;
    if (!(record >= g_state.last_lo && record < g_state.last_hi)) {
        g_state.last_model = nullptr;
        const auto it = std::upper_bound(g_state.course.begin(), g_state.course.end(), record,
                                         [](std::uint32_t a, const CourseModel& m) { return a < m.lo; });
        if (it == g_state.course.begin()) return;
        const CourseModel& m = *(it - 1);
        if (record >= m.hi) return;
        g_state.last_lo = m.lo, g_state.last_hi = m.hi;
        // A new model of the build: its matrix.
        std::int32_t mat[12];
        const std::uint32_t mp = G<uint>(0x060d91dc);
        for (int i = 0; i < 12; ++i) mat[i] = G<int>(mp + std::uint32_t(i) * 4);
        Ref& ref = g_state.ref;
        if (!ref.ok) {
            ref.ok = true, ref.lod = m.lod, ref.block = m.block, ref.view = v;
            std::copy(mat, mat + 12, ref.m);
            // The cars as this field draws them.
            g_state.car_snaps.clear();
            const int cars = std::clamp(int(G<int>(0x06006b5c)), 0, 16);
            for (int i = 0; i < cars; ++i) {
                const std::uint32_t car = G<uint>(0x06046cac + std::uint32_t(i) * 4);
                g_state.car_snaps.push_back(car >= 0x06000000 && car < 0x06100000 ? snap_car(car) : CarSnap{});
            }
        } else {
            const std::int64_t d[3] = {std::int64_t(lod_place(m.lod, m.block, 0)) - lod_place(ref.lod, ref.block, 0),
                                       std::int64_t(lod_place(m.lod, m.block, 1)) - lod_place(ref.lod, ref.block, 1),
                                       std::int64_t(lod_place(m.lod, m.block, 2)) - lod_place(ref.lod, ref.block, 2)};
            for (int row = 0; row < 12; row += 4) {
                const std::int64_t t = std::int64_t(ref.m[row + 1]) +
                                       ((std::int64_t(ref.m[row]) * d[0] + std::int64_t(ref.m[row + 2]) * d[1] +
                                         std::int64_t(ref.m[row + 3]) * d[2]) >> 16);
                g_state.stats.move_worst = std::max(g_state.stats.move_worst, std::abs(t - mat[row + 1]));
            }
            ++g_state.stats.move_checked;
        }
        g_state.last_model = &m;
    }
}

// The far blocks within the reach of the game's list that it lacks, made from the reference (see wide.h).
void emit_far_blocks() {
    const Ref& ref = g_state.ref;
    if (g_state.reach <= 0 || !ref.ok || G<int>(0x06006948) == 1) return;  // (the 2P views: not yet)
    const int listed_n = std::clamp(int(G<int>(0x06042794)), 0, kBlocks);
    bool listed[kBlocks] = {}, want[kBlocks] = {};
    for (int i = 0; i < listed_n; ++i) {
        const int b = G<sbyte>(0x0604279c + std::uint32_t(i));
        if (b >= 0 && b < kBlocks) listed[b] = true;
    }
    for (int b = 0; b < kBlocks; ++b)
        if (listed[b])
            for (int k = -g_state.reach; k <= g_state.reach; ++k) want[((b + k) % kBlocks + kBlocks) % kBlocks] = true;
    for (int e = 0; e < kBlocks; ++e) {
        // Shown share: listed 1; in the reach rising, out of it falling, a step a build.
        float& shown = g_state.shown[e];
        constexpr float step = 1.0f / float(kFadeBuilds);
        if (listed[e]) shown = 1.0f;
        else if (want[e]) shown = std::min(1.0f, shown + step);
        else shown = std::max(0.0f, shown - step);
        if (listed[e] || shown <= 0.0f) continue;
        const float fade = 1.0f - shown;
        // The block's model: the near table's of this pass (the best detail), or the far table's (SUPRA_LOD=game).
        const bool best = best_detail_on();
        const std::uint32_t pos = best ? g_state.near_pos : kLodPlace[kFarLod];
        const std::uint32_t model = best ? G<uint>(g_state.near_pic + std::uint32_t(e) * 4) : lod_model(kFarLod, e);
        ModelSpan s;
        if (!model_span(model, s)) continue;
        const auto place = [&](int axis) { return G<int>(pos + std::uint32_t(e) * 12 + std::uint32_t(axis) * 4); };
        const std::int64_t d[3] = {std::int64_t(place(0)) - lod_place(ref.lod, ref.block, 0),
                                   std::int64_t(place(1)) - lod_place(ref.lod, ref.block, 1),
                                   std::int64_t(place(2)) - lod_place(ref.lod, ref.block, 2)};
        std::int64_t t[3];
        for (int r = 0; r < 3; ++r) {
            const int row = r * 4;
            t[r] = std::int64_t(ref.m[row + 1]) + ((std::int64_t(ref.m[row]) * d[0] +
                                                     std::int64_t(ref.m[row + 2]) * d[1] +
                                                     std::int64_t(ref.m[row + 3]) * d[2]) >> 16);
        }
        ++g_state.stats.far_blocks;
        g_state.emit_course = true;
        g_state.stats.far_polys += emit_model(s, ref.m, t, ref.view, fade);
        g_state.emit_course = false;
    }
}

// The rotations and the move of M2E's matrix stack (code_060d6.cpp's translate / rotate_*), redone on a host copy in
// the stack's layout (rows x, y, z; columns a, b, c, translation), with the same 64-bit sums and middle words.
std::int32_t mid64(std::int64_t sum) { return std::int32_t(std::uint32_t(std::uint64_t(sum) >> 16)); }
void sin_cos(int angle, std::int32_t& ms, std::int32_t& c) {
    int a = int(short(mid64(std::int64_t(angle) * 0x517c) >> 1)) >> 5;  // 0x060D6C7C's index, from turn_index
    while (a >= 0x800) a -= 0x800;
    while (a < 0) a += 0x800;
    const std::uint32_t e = 0x060d6d70 + std::uint32_t(a) * 4;
    ms = std::int32_t(0u - (std::uint32_t(std::int32_t(G<short>(e))) << 2));
    c = std::int32_t(std::uint32_t(std::int32_t(G<short>(e + 2))) << 2);
}
void stack_rotate(Stack& s, int axis, int angle) {
    std::int32_t ms, c;
    sin_cos(angle, ms, c);
    const std::int32_t sn = std::int32_t(0u - std::uint32_t(ms));
    for (auto& r : s) {
        const std::int64_t x = r[0], y = r[1], z = r[2];
        if (axis == 0) r[1] = mid64(c * y + ms * z), r[2] = mid64(y * sn + c * z);       // 0x060D6AF4
        else if (axis == 1) r[0] = mid64(c * x + z * sn), r[2] = mid64(x * ms + z * c);  // 0x060D6B70
        else r[0] = mid64(x * c + y * ms), r[1] = mid64(x * sn + y * c);                 // 0x060D6BF2
    }
}
// 0x060D6680's move by (x, y, z) in the matrix's own axes.
void stack_translate(Stack& s, std::int32_t x, std::int32_t y, std::int32_t z) {
    for (auto& r : s)
        r[3] = std::int32_t(std::uint32_t(mid64(std::int64_t(r[0]) * x + std::int64_t(r[1]) * y +
                                                std::int64_t(r[2]) * z)) +
                            std::uint32_t(r[3]));
}
// The stack's layout to and from the draw list's (0x060D6434: rows z, y, x, each [a, t, b, c]; 0x060D91DC's).
void stack_from_record(const std::int32_t (&m)[12], Stack& st) {
    for (int r = 0; r < 3; ++r) {
        const int b = (2 - r) * 4;
        st[r][0] = m[b], st[r][1] = m[b + 2], st[r][2] = m[b + 3], st[r][3] = m[b + 1];
    }
}
void record_from_stack(const Stack& st, std::int32_t (&m)[12]) {
    for (int r = 0; r < 3; ++r) {
        const int b = (2 - r) * 4;
        m[b] = st[r][0], m[b + 2] = st[r][1], m[b + 3] = st[r][2], m[b + 1] = st[r][3];
    }
}
// The current matrix of M2E's stack (0x060D939C), read.
void read_current(Stack& st) {
    const std::uint32_t m = G<uint>(0x060d939c);
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 4; ++c) st[r][c] = G<int>(m + std::uint32_t(r * 16 + c * 4));
}

// One model drawn on the host with a stack matrix, the colour base `colour` over the view's.
std::uint64_t emit_stack(std::uint32_t model, const Stack& st, View v, std::uint16_t colour, float fade,
                         CarPart part = CarPart::Body) {
    ModelSpan s;
    if (!model_span(model, s)) return 0;
    std::int32_t m[12];
    record_from_stack(st, m);
    v.base = colour;
    const std::int64_t t[3] = {m[1], m[5], m[9]};
    return emit_model(s, m, t, v, fade, part);
}

// The sides of the eye each full car was drawn with (emit_full_car), this build's and the last one's.
struct CarSides {
    std::int32_t pos[3] = {};
    bool side[2] = {};  // x < 0, y < 0
};
std::vector<CarSides> g_sides_last, g_sides_now;
std::uint64_t g_sides_serial = 0;
constexpr std::int32_t kSideBand = 0x1000;  // of the unit eye (16.16): about 3.6 degrees

// Whether the eye is on the negative side of axis `axis` (0 x, 1 y), unit component `u`: the bare sign beyond the band,
// within it the side the same car (the last build's nearest within 16 units) had.
bool sticky_side(const CarSnap& c, int axis, std::int32_t u)
{
    if (g_sides_serial != g_state.serial) {
        g_sides_serial = g_state.serial;
        g_sides_last.swap(g_sides_now);
        g_sides_now.clear();
    }
    if (axis == 0) g_sides_now.push_back({{c.pos[0], c.pos[1], c.pos[2]}, {}});
    CarSides& now = g_sides_now.back();
    bool side = u < 0;
    if (u > -kSideBand && u < kSideBand) {
        const CarSides* best = nullptr;
        double best_d = 16.0 * 65536.0;
        for (const CarSides& s : g_sides_last) {
            const double d = std::hypot(double(s.pos[0]) - c.pos[0], double(s.pos[1]) - c.pos[1],
                                        double(s.pos[2]) - c.pos[2]);
            if (d < best_d) best_d = d, best = &s;
        }
        if (best != nullptr) side = best->side[axis];
    }
    now.side[axis] = side;
    return side;
}

// The whole car body (owner, 2026-12-18: "render a best LOD in all angles car model"). The detailed body is the
// base (+0x04 / +0x84) and one of 26 view pieces (+0x14..+0x78) picked by the eye's direction (0x060371E0): each
// piece is the whole body as seen from one side with the hidden faces left out (the game has no depth buffer), and
// the pieces share their faces (a type: 1619 polygons over the 26, 105 different faces). The whole body is their
// union, each face once (by its four corners): the variant most pieces give (texture and flag bits differ in 29), in
// the order the faces first come (a decal after the face it lies on, as in each piece). Drawn with the depth buffer
// on both sides, it needs no piece swap as the camera moves.
using WholePoly = car_mesh::Panel;
struct WholeBody {
    std::uint64_t key = 0;  // the pieces' model addresses and counts it was made from
    std::vector<WholePoly> polys;
};

// SRCSCARU loads its own copy of the race model tables at different addresses.
struct CarTables {
    std::uint32_t pieces, wheels, shadow, scale, slots, colours, light_step, lights;
};
constexpr CarTables car_tables(CarScene scene) {
    if (scene == CarScene::Selection)
        return {0x06076204, 0x06076230, 0x060764c8, 0x0606e12c, 0x0606e0a4, 0x0607ab40, 0x0606e0a0, 0x0606e0ec};
    return {0x0603fab0, 0x0603fadc, 0x0603fd74, 0x060417e4, 0x0604175c, 0x06046ecc, 0x06041758, 0x060417a4};
}

const WholeBody* whole_body(std::uint32_t piece, std::uint8_t kind, CarScene scene) {
    static std::vector<std::pair<std::uint32_t, WholeBody>> cache;
    // Player liveries use piece slots 9/10 but retain the original wheel layout.
    const std::uint32_t axle = car_tables(scene).wheels + std::uint32_t(kind) * 48;
    const int front = G<int>(axle + 8), rear = G<int>(axle + 32);
    std::uint64_t key = (std::uint64_t(std::uint32_t(front)) << 32) | std::uint32_t(rear);
    key ^= car_tables(scene).pieces;
    for (std::uint32_t off = 0x14; off <= 0x78; off += 4) {
        const std::uint32_t model = G<uint>(piece + off);
        key = (key ^ model) * 1099511628211ull;
        ModelSpan s;
        if (model_span(model, s)) key = (key ^ s.count) * 1099511628211ull;
    }
    for (auto& [p, body] : cache)
        if (p == piece) {
            if (body.key == key) return body.polys.empty() ? nullptr : &body;
            cache.erase(std::find_if(cache.begin(), cache.end(), [&](const auto& e) { return e.first == piece; }));
            break;
        }
    struct Variant {
        std::uint32_t attr = 0, look = 0, record = 0;
        int count = 0;
        WholePoly poly;
    };
    struct Face {
        std::array<std::int16_t, 12> corners;  // sorted, the face's identity
        std::vector<Variant> variants;
    };
    std::vector<Face> faces;
    for (std::uint32_t off = 0x14; off <= 0x78; off += 4) {
        ModelSpan s;
        if (!model_span(G<uint>(piece + off), s)) continue;
        for (std::uint32_t k = 0; k < s.count; ++k) {
            const std::uint32_t record = s.records + k * 12;
            const std::uint32_t index = G<uint>(record + 4);
            WholePoly wp;
            wp.record = record;
            std::array<std::array<std::int16_t, 3>, 4> c{};
            bool ok = true;
            for (int q = 0; q < 4 && ok; ++q) {
                const std::uint32_t i = (index >> (24 - 8 * q)) & 0xff;
                if (i >= s.n) ok = false;
                else
                    for (int a = 0; a < 3; ++a)
                        wp.v[q][a] = c[q][a] = G<short>(s.vertices + i * 6 + std::uint32_t(a) * 2);
            }
            if (!ok) continue;
            std::sort(c.begin(), c.end());
            std::array<std::int16_t, 12> id;
            for (int q = 0; q < 4; ++q)
                for (int a = 0; a < 3; ++a) id[std::size_t(q * 3 + a)] = c[std::size_t(q)][std::size_t(a)];
            const std::uint32_t attr = G<uint>(record), look = G<uint>(record + 8);
            auto f = std::find_if(faces.begin(), faces.end(), [&](const Face& x) { return x.corners == id; });
            if (f == faces.end()) faces.push_back({id, {}}), f = faces.end() - 1;
            auto vr = std::find_if(f->variants.begin(), f->variants.end(),
                                   [&](const Variant& x) { return x.attr == attr && x.look == look; });
            if (vr == f->variants.end()) f->variants.push_back({attr, look, record, 0, wp}), vr = f->variants.end() - 1;
            ++vr->count;
        }
    }
    WholeBody body;
    body.key = key;
    for (const Face& f : faces) {
        const Variant* best = &f.variants.front();
        for (const Variant& x : f.variants)
            if (x.count > best->count) best = &x;
        body.polys.push_back(best->poly);
    }
    body.polys = car_mesh::rebuild(body.polys, float(front) / 256.0f, float(rear) / 256.0f);
    cache.emplace_back(piece, std::move(body));
    return cache.back().second.polys.empty() ? nullptr : &cache.back().second;
}

// The whole body drawn with the matrix `m` (0x060D91DC's layout, its translations), as emit_model draws a model.
std::uint64_t emit_whole_body(const WholeBody& b, const std::int32_t (&m)[12], const View& v, float fade) {
    const std::int64_t t[3] = {m[1], m[5], m[9]};
    std::uint64_t kept = 0;
    for (const WholePoly& wp : b.polys) {
        std::int32_t x[4], y[4], z[4];
        for (int q = 0; q < 4; ++q) {
            const std::int64_t px = std::int64_t(wp.v[q][0] * 256.0f), py = std::int64_t(wp.v[q][1] * 256.0f),
                               pz = std::int64_t(wp.v[q][2] * 256.0f);
            const auto row = [&](int base, std::int64_t tr) {
                return std::int32_t(((m[base] * px + m[base + 2] * py + m[base + 3] * pz) >> 16) + tr);
            };
            z[q] = row(0, t[0]), y[q] = row(4, t[1]), x[q] = row(8, t[2]);
        }
        Pending r;
        make_polygon(wp.record, x, y, z, v, r);
        r.poly.tile = wp.tile;
        if (wp.flat) {
            auto& cmd = r.poly.command;
            cmd = {};
            cmd[0] = 0x10;
            cmd[1] = 4;
            cmd[4] = 4;
            cmd[5] = 0xc0;
            cmd[6] = std::uint8_t(wp.flat >> 8);
            cmd[7] = std::uint8_t(wp.flat);
        }
        // The union keeps one winding per face. Its source view's culling flag would
        // hide the reverse side of thin parts such as the rear wing.
        r.poly.command[28] = 1;
        r.poly.car_part = CarPart::Body;
        r.bucket = std::clamp(m[1] >> 14, 0, 0x3ff);
        if (!keep(r, v.clip)) continue;
        r.poly.fade = fade;
        ++kept;
        g_state.pending.push_back(std::move(r));
    }
    return kept;
}

// A car at full detail, as 0x06037570's detailed branch draws it (with 0x06006778 set): `placed` its matrix after the
// move to its place (0x060D66CA, y + 0x1999), `rotated` after the Y, X, Z rotations. Returns the polygons kept.

std::uint64_t emit_full_car(const CarSnap& c, const Stack& placed, const Stack& rotated, const View& v,
                            std::uint16_t body, std::uint16_t wheel_colour, std::uint32_t light_model, float fade,
                            CarScene scene = CarScene::Race) {
    const auto tables = car_tables(scene);
    const std::uint32_t piece = G<uint>(tables.pieces + std::uint32_t(c.type) * 4);
    if (piece < 0x00200000 || piece >= 0x06100000) return 0;
    std::uint64_t n = 0;
    // The shadow (0x06037428): tilted by the four wheel heights over the axle and track lengths, raised by their mean.
    {
        const std::int32_t a = c.height[0], b = c.height[1], cc = c.height[2], d = c.height[3];
        const std::int32_t scale[3] = {f_060d6cbe(c.angle[0], 0x29999), G<int>(tables.scale),
                                       f_060d6cbe(c.angle[2], 0x16666)};
        const std::int32_t tilt[3] = {(((a + b) - cc) - d) >> 1, c.angle[1], (((a + cc) - b) - d) >> 1};
        std::int32_t q[3];
        for (int k = 0; k < 3; ++k) q[k] = scale[k] == 0 ? 0 : f_060d61fc(tilt[k], undefined4(scale[k]));
        Stack s;
        std::copy(&placed[0][0], &placed[0][0] + 12, &s[0][0]);
        // Turned and tilted first (0x060d0168), then moved by the table's offset and the wheels' mean (0x060d01e8), so
        // the offset is in the car's own axes. (It was moved first: the plate then sat off the car in the camera's
        // axes, to the screen's left in the attract's side and front shots; the owner's screenshots, 2026-12-21.)
        stack_rotate(s, 1, q[1]);
        stack_rotate(s, 0, q[0]);
        stack_rotate(s, 2, q[2]);
        stack_translate(s, G<int>(tables.shadow), G<int>(tables.shadow + 4) + ((a + b + cc + d) >> 2),
                        G<int>(tables.shadow + 8));
        if (g_state.shadow_hd && scene == CarScene::Race) {  // (the HD shadow in its place)
            std::int32_t m[12];
            record_from_stack(s, m);
            const std::int64_t t[3] = {m[1], m[5], m[9]};
            add_caster(G<uint>(piece), m, t, v, 1.0f - fade);
        } else {
            n += emit_stack(G<uint>(piece), s, v, body, fade, CarPart::None);
        }
    }
    // The body by the view's slot (0x060371E0): the eye in the car's axes (the rigid inverse's translation,
    // normalized), its slot from the table row its signs pick.
    {
        std::int64_t e[3];
        for (int i = 0; i < 3; ++i)
            e[i] = -std::int64_t(mid64(std::int64_t(rotated[0][i]) * rotated[0][3] +
                                       std::int64_t(rotated[1][i]) * rotated[1][3] +
                                       std::int64_t(rotated[2][i]) * rotated[2][3]));
        const double len = std::sqrt(double(e[0]) * double(e[0]) + double(e[1]) * double(e[1]) +
                                     double(e[2]) * double(e[2]));
        std::int32_t x = 0, y = 0, z = 0;
        if (len >= 1.0) {
            const auto unit = [&](std::int64_t v0) { return f_060d61fc(std::int32_t(v0), undefined4(std::int32_t(len))); };
            x = unit(e[0]), y = unit(e[1]), z = unit(e[2]);
        }
        // (The host: the sides the eye is on, kept while it is within kSideBand of a side's plane. The game chose by
        // the bare signs, and an eye level with the car (the attract's low cameras) or straight ahead of it crossed
        // them as the body bobbed: the body's pieces for above and below, or left and right, swapped field by field
        // ("car geometry is not stable", the owner, 2026-12-18). Matched to the car drawn last build nearest to it.)
        const bool left = sticky_side(c, 0, x), below = sticky_side(c, 1, y);
        if (y < 0) y = -y;
        const std::int32_t absx = x < 0 ? -x : x;
        std::uint32_t row = left ? 1u : 0u;
        if (below) row += 2;
        const std::uint32_t slots = G<uint>(tables.slots + row * 4);
        const auto at = [&](int k) { return int(G<sbyte>(slots + std::uint32_t(k))); };
        int slot;
        if (y < 0x578d) {
            if (-0xb505 < z) slot = z < 0xb505 ? at(3) : at(4);
            else if (absx < 0x578e) slot = absx < 0x2c71 ? at(0) : at(1);
            else slot = at(2);
        } else if (-0xb505 < z) {
            slot = z < 0xb505 ? at(6) : at(7);
        } else {
            slot = at(5);
        }
        n += emit_stack(G<uint>(piece + (c.slot_set == 0 ? 0x04u : 0x84u)), rotated, v, body, fade);
        if (const WholeBody* whole = whole_body(piece, c.kind, scene)) {
            std::int32_t m[12];
            record_from_stack(rotated, m);
            View wv = v;
            wv.base = body;
            n += emit_whole_body(*whole, m, wv, fade);
        } else {
            n += emit_stack(G<uint>(piece + std::uint32_t(slot + 5) * 4), rotated, v, body, fade);
        }
    }
    // The wheels (0x06037314): each at its record's place lifted by its travel, the front ones steered, spun.
    {
        std::uint32_t rec = tables.wheels + std::uint32_t(std::int32_t(std::int16_t(std::uint16_t(c.kind) * 0x30)));
        for (int i = 0; i < 4; ++i, rec += 12) {
            const std::int32_t val = c.wheel[i];
            if (!(-0x8001 < val && val < 0x6667)) continue;
            Stack s;
            std::copy(&rotated[0][0], &rotated[0][0] + 12, &s[0][0]);
            stack_translate(s, G<int>(rec), std::int32_t(std::uint32_t(G<int>(rec + 4)) + std::uint32_t(val)),
                            G<int>(rec + 8));
            if (i < 2) stack_rotate(s, 1, c.steer);
            if ((i & 1) == 0) {
                stack_rotate(s, 0, -c.spin);
            } else {
                stack_rotate(s, 1, 0x3243f);
                stack_rotate(s, 0, c.spin);
            }
            n += emit_stack(G<uint>(piece + ((i & 2) ? 0x0cu : 0x08u)), s, v, wheel_colour, fade, CarPart::Wheel);
        }
    }
    if (c.kind == 8 && light_model != 0) n += emit_stack(light_model, rotated, v, body, fade);
    return n;
}

// The lights' model of a kind-8 car as 0x06037570 draws it now (the cycle 0x06041758 over the table 0x060417A4).
std::uint32_t light_model_now(CarScene scene = CarScene::Race) {
    const auto tables = car_tables(scene);
    const std::int32_t k = G<int>(tables.light_step);
    if (k < 0 || k >= 14) return 0;
    return G<uint>(G<uint>(tables.lights + std::uint32_t(k) * 4));
}

// The other cars (0x0601B524's loop over 0x06046CAC[1..0x06006B5C)) whose block the course draw reaches that the game
// did not draw (its 4:3 sphere test 0x060D6A06 in 0x06037150 left them out): made on the host with the matrix
// 0x06037570 builds (the camera, the car's place with y + 0x1999, then Y, X, Z by +0x1C, +0x18, +0x20), from the
// reference block's matrix moved by the difference of the places, and drawn with the near body model (+0x10). A car
// the game drew (a body record with that translation) is checked against it instead.
void emit_wide_cars() {
    const Ref& ref = g_state.ref;
    if (!ref.ok || G<int>(0x06006948) == 1 || G<int>(0x06006b80) != 0) return;
    if (g_state.margin <= 0 && g_state.reach <= 0) return;
    // (no race running, the attract: the list still holds the last race's cars, where that race left them)
    if (G<int>(0x0600684c) == 0) return;
    const int listed_n = std::clamp(int(G<int>(0x06042794)), 0, kBlocks);
    bool listed[kBlocks] = {};
    for (int i = 0; i < listed_n; ++i) {
        const int b = G<sbyte>(0x0604279c + std::uint32_t(i));
        if (b >= 0 && b < kBlocks) listed[b] = true;
    }
    for (std::size_t i = 1; i < g_state.car_snaps.size(); ++i) {
        const CarSnap& c = g_state.car_snaps[i];
        if (c.car == 0 || (c.flags & 0x80808080) == 0x80808080) continue;
        // (0x06037570's blink in mode 2: the game shows or hides the car itself)
        if (G<byte>(0x06004e39) == 2 && c.state == 1 && c.kind != 8) continue;
        const int block = int(c.segment) / 5;
        if (block < 0 || block >= kBlocks) continue;
        const float shown = listed[block] ? 1.0f : g_state.shown[block];
        if (shown <= 0.0f) continue;
        // The car's matrix: the reference's (record layout: rows z, y, x, each [a, t, b, c]) to the stack's layout.
        Stack st;
        stack_from_record(ref.m, st);
        const std::int64_t d[3] = {std::int64_t(c.pos[0]) - lod_place(ref.lod, ref.block, 0),
                                   std::int64_t(c.pos[1]) + 0x1999 - lod_place(ref.lod, ref.block, 1),
                                   std::int64_t(c.pos[2]) - lod_place(ref.lod, ref.block, 2)};
        for (auto& r : st) r[3] = std::int32_t(r[3] + ((std::int64_t(r[0]) * d[0] + std::int64_t(r[1]) * d[1] +
                                                      std::int64_t(r[2]) * d[2]) >> 16));
        Stack placed;
        std::copy(&st[0][0], &st[0][0] + 12, &placed[0][0]);
        stack_rotate(st, 1, c.angle[1]);
        stack_rotate(st, 0, c.angle[0]);
        stack_rotate(st, 2, c.angle[2]);
        std::int32_t m[12];
        record_from_stack(st, m);
        // Drawn by the game: the check.
        bool drawn = false;
        for (const auto& g : g_state.cars_drawn) {
            if (std::abs(std::int64_t(g[1]) - m[1]) > 0x100 || std::abs(std::int64_t(g[5]) - m[5]) > 0x100 ||
                std::abs(std::int64_t(g[9]) - m[9]) > 0x100)
                continue;
            drawn = true;
            for (int k = 0; k < 12; ++k)
                g_state.stats.car_worst = std::max(g_state.stats.car_worst, std::abs(std::int64_t(g[k]) - m[k]));
            ++g_state.stats.car_checked;
            break;
        }
        if (drawn) continue;
        const std::uint32_t kind = c.kind;
        const std::uint32_t pair = (G<byte>(0x06004e39) == 8 && kind >= 11 && c.type == 9)
                                       ? 0x060417a0u
                                       : 0x0604176cu + kind * 4;
        const View v = g_state.car_view_ok ? g_state.car_view : ref.view;
        std::uint64_t n = 0;
        if (best_detail_on()) {
            n = emit_full_car(c, placed, st, v, G<ushort>(pair), G<ushort>(pair + 2), light_model_now(), 1.0f - shown);
        } else {
            const std::uint32_t piece = G<uint>(0x0603fab0 + std::uint32_t(c.type) * 4);
            n = emit_stack(G<uint>(piece + 0x10), st, v, G<ushort>(pair), 1.0f - shown);
        }
        if (n > 0) ++g_state.stats.wide_cars, g_state.stats.wide_car_polys += n;
    }
}

}  // namespace

void set_reach(int slots) { g_state.reach = std::max(0, slots); }

void set_capture(bool on, int margin_dots) {
    g_state.on = on;
    g_state.margin = std::max(0, margin_dots);
}
bool capturing() { return g_state.on; }
void set_projection(bool unit) { g_state.unit = unit; }
int margin() { return g_state.margin; }
const std::deque<Build>& builds() { return g_state.builds; }
const Stats& stats() { return g_state.stats; }
void count_shadowed(std::uint64_t receivers, std::uint64_t shadowed) {
    g_state.stats.receivers += receivers;
    g_state.stats.shadowed += shadowed;
}

bool best_detail() { return best_detail_on(); }
void set_best_detail(bool on) { g_best_detail = on; }

void set_shadow(bool hd) { g_state.shadow_hd = hd; }
bool shadow_hd() { return g_state.shadow_hd; }

void shadow_put(int index, std::uint32_t model) {
    if (!g_state.on || index < 0 || index >= kListEntries) return;
    Tag& t = g_state.tags[index];
    t = Tag{};
    if (!g_state.shadow_hd) return;
    t.kind = Tag::kShadow;
    t.shadow_model = model;
}

void car_part_put(int index, std::uint32_t model, CarPart part) {
    if (!g_state.on || index < 0 || index >= kListEntries) return;
    Tag& t = g_state.tags[index];
    t = Tag{};
    ModelSpan span;
    if (!best_detail_on() || !model_span(model, span)) return;
    t.kind = Tag::kPart;
    t.part = part;
    t.part_model = model;
}

void body_put(int index, std::uint32_t piece, CarScene scene) {
    if (!g_state.on || index < 0 || index >= kListEntries) return;
    Tag& t = g_state.tags[index];
    t = Tag{};
    if (!best_detail_on() || whole_body(piece, g_state.placed_kind, scene) == nullptr) return;
    t.kind = Tag::kBody;
    t.body_piece = piece;
    t.scene = scene;
    t.car.kind = g_state.placed_kind;
}

void course_put(int index, std::uint32_t pos_table, std::uint32_t pic_table, int block, std::uint32_t near_pos,
                std::uint32_t near_pic) {
    if (!g_state.on) return;
    g_state.near_pos = near_pos, g_state.near_pic = near_pic;
    if (index < 0 || index >= kListEntries || block < 0 || block >= kBlocks) return;
    Tag& t = g_state.tags[index];
    t = Tag{};
    if (!best_detail_on() || pic_table == near_pic) return;
    const std::uint32_t model = G<uint>(near_pic + std::uint32_t(block) * 4);
    if (model == G<uint>(pic_table + std::uint32_t(block) * 4)) return;
    ModelSpan s;
    if (!model_span(model, s)) return;
    t.kind = Tag::kCourse;
    t.near_model = model;
    for (int k = 0; k < 3; ++k)
        t.d[k] = std::int64_t(G<int>(near_pos + std::uint32_t(block) * 12 + std::uint32_t(k) * 4)) -
                 G<int>(pos_table + std::uint32_t(block) * 12 + std::uint32_t(k) * 4);
}

void car_placed(std::uint32_t car) {
    if (!g_state.on) return;
    g_state.placed_kind = G<byte>(car + 0x4c);
    read_current(g_state.placed);
}

void car_put(std::uint32_t car, int index, CarScene scene) {
    if (!g_state.on || index < 0 || index >= kListEntries) return;
    Tag& t = g_state.tags[index];
    t = Tag{};
    if (!best_detail_on()) return;
    t.kind = Tag::kCar;
    t.car = snap_car(car);
    std::copy(&g_state.placed[0][0], &g_state.placed[0][0] + 12, &t.placed[0][0]);
    t.scene = scene;
    const auto colours = car_tables(scene).colours;
    t.body_colour = G<ushort>(colours), t.wheel_colour = G<ushort>(colours + 2);
    t.light_model = t.car.kind == 8 ? light_model_now(scene) : 0;
}

void model_list_reset() {
    if (!g_state.on) return;
    for (Tag& t : g_state.tags) t.kind = Tag::kNone;
}

void model_begin(int index, std::uint32_t entry) {
    g_state.drawing = nullptr;
    if (!g_state.on || index < 0 || index >= kListEntries || g_state.tags[index].kind == Tag::kNone) return;
    g_state.drawing = &g_state.tags[index];
    for (int i = 0; i < 12; ++i) g_state.drawing_m[i] = G<int>(entry + 8 + std::uint32_t(i) * 4);
}

void model_end() {
    const Tag* t = std::exchange(g_state.drawing, nullptr);
    if (!g_state.on || t == nullptr) return;
    // The view as the entry's draw set it (0x060D33AE: its colour base; the mirror byte), projected by the model path.
    const View v = live_view(true, false);
    const std::int32_t(&m)[12] = g_state.drawing_m;
    if (t->kind == Tag::kShadow) {
        const std::int64_t tr[3] = {m[1], m[5], m[9]};
        add_caster(t->shadow_model, m, tr, v, 1.0f);
    } else if (t->kind == Tag::kPart) {
        ModelSpan span;
        if (!model_span(t->part_model, span)) return;
        const std::int64_t tr[3] = {m[1], m[5], m[9]};
        g_state.stats.upgraded_polys += emit_model(span, m, tr, v, 0.0f, t->part);
    } else if (t->kind == Tag::kBody) {
        if (const WholeBody* whole = whole_body(t->body_piece, t->car.kind, t->scene)) {
            ++g_state.stats.upgraded_cars;
            g_state.stats.upgraded_polys += emit_whole_body(*whole, m, v, 0.0f);
        }
    } else if (t->kind == Tag::kCourse) {
        ModelSpan s;
        if (!model_span(t->near_model, s)) return;
        std::int64_t tr[3];
        for (int r = 0; r < 3; ++r) {
            const int row = r * 4;
            tr[r] = std::int64_t(m[row + 1]) +
                    ((std::int64_t(m[row]) * t->d[0] + std::int64_t(m[row + 2]) * t->d[1] +
                      std::int64_t(m[row + 3]) * t->d[2]) >> 16);
        }
        ++g_state.stats.upgraded_blocks;
        g_state.emit_course = true;
        g_state.stats.upgraded_block_polys += emit_model(s, m, tr, v, 0.0f);
        g_state.emit_course = false;
    } else {
        Stack rotated;
        stack_from_record(m, rotated);
        ++g_state.stats.upgraded_cars;
        g_state.stats.upgraded_polys +=
            emit_full_car(t->car, t->placed, rotated, v, t->body_colour, t->wheel_colour, t->light_model, 0.0f, t->scene);
    }
}

void record_begin(std::uint32_t record, bool model_colour) {
    if (!g_state.on) return;
    g_state.suppress = g_state.drawing != nullptr;
    Pending& r = g_state.current;
    r = Pending{};
    g_state.in_record = true;
    ++g_state.stats.records;
    const std::uint32_t index = rd32(record + 4);
    const View v = live_view(model_colour, g_state.unit);
    std::int32_t x[4], y[4], z[4];
    for (int k = 0; k < 4; ++k) {
        const std::uint32_t a = kVerts + ((index >> (24 - 8 * k)) & 0xff) * 16;
        x[k] = std::int32_t(rd32(a)), y[k] = std::int32_t(rd32(a + 4)), z[k] = std::int32_t(rd32(a + 8));
        // The check: the host's projection against the game's packed screen point.
        if (z[k] >= v.near_z && z[k] > 0) {
            const std::uint32_t xy = rd32(a + 12);
            const int gx = short(xy >> 16), gy = short(xy);
            if (gx != -0x8000 && gy != -0x8000) {
                const double hx = double(x[k]) * double(v.sx) / 65536.0 / double(z[k]);
                const double hy = -double(y[k]) * double(v.sy) / 65536.0 / double(z[k]);
                const double d = std::max(std::abs(hx - gx), std::abs(hy - gy));
                ++g_state.stats.vertices;
                if (d > 1.0) ++g_state.stats.off_by_more;
                g_state.stats.worst = std::max(g_state.stats.worst, d);
            }
        }
    }
    // Facing (the game's whole-dot test redone in float) and the screen: decided at the record's end for a dropped one.
    make_polygon(record, x, y, z, v, r);
    r.poly.receives = !g_state.unit && course_record(record);
    if (r.poly.receives) {
        const auto matrix = G<uint>(0x060d91dc);
        r.poly.road_contact = road_contact(x, y, z, G<int>(matrix + 40), G<int>(matrix + 24), G<int>(matrix + 8));
    }
    note_course_record(record, v);
    if (!g_state.unit && !g_state.car_models.empty()) note_car_record(record, v);
}

void command_made(std::uint32_t index, std::uint32_t staged) {
    if (!g_state.on) return;
    std::array<std::uint8_t, 32> words{};
    for (std::uint32_t i = 0; i < 32; i += 4) {
        const std::uint32_t w = rd32(staged + i);
        for (int k = 0; k < 4; ++k) words[i + k] = std::uint8_t(w >> (24 - 8 * k));
    }
    words[2] = words[3] = 0;  // the link word is written at the link
    auto& cmds = build().commands;
    const std::uint32_t offset = (index & 0xffff) * 8;
    cmds.emplace_back(offset, words);
    if (g_state.in_record) {
        g_state.current.commands.push_back(index & 0xffff);
        build().scene.push_back(offset);
    }
}

void record_end() {
    if (!g_state.on || !g_state.in_record) return;
    g_state.in_record = false;
    if (std::exchange(g_state.suppress, false)) return;  // a tagged entry's: the host's models replace it
    Pending& r = g_state.current;
    if (!r.commands.empty()) {
        auto& c = r.poly.command;
        c[28] = c[29] = c[30] = 0;
        r.poly.queued = true;
        ++g_state.stats.queued;
        g_state.pending.push_back(std::move(r));
        return;
    }
    ++g_state.stats.dropped;
    if (!keep(r, rd32(0x060d91a8))) return;
    ++g_state.stats.kept;
    g_state.pending.push_back(std::move(r));
}

void list_restart() {
    if (!g_state.on) return;
    g_state.pending.clear();
    g_state.in_record = false;
    g_state.ref = Ref{};
    g_state.car_snaps.clear();
    g_state.last_lo = g_state.last_hi = 0;
    if (g_state.reach > 0 || g_state.margin > 0) course_models(), car_models();
    else course_models();  // Road contact also applies without HD shadows.
    // A build that made no command takes no place among the kept ones: the car select restarts its list every field
    // but fills it every few, and empty builds pushed the shown one out (its fields fell back to the 2D picture).
    if (!g_state.builds.empty() && g_state.builds.back().commands.empty()) g_state.builds.pop_back();
    Build b;
    b.serial = ++g_state.serial;
    b.half = G<ushort>(0x060d91a0);
    g_state.builds.push_back(std::move(b));
    while (g_state.builds.size() > kKeep) g_state.builds.pop_front();
}

void buckets_linked() {
    if (!g_state.on) return;
    emit_far_blocks();
    emit_wide_cars();
    Build& b = build();
    std::sort(b.commands.begin(), b.commands.end(),
              [](const auto& x, const auto& y) { return x.first < y.first; });
    std::sort(b.scene.begin(), b.scene.end());
    // The list's order: buckets from the farthest (0x3FF) to the nearest, each in its entries' order.
    struct Entry {
        std::uint32_t index;
        int bucket;
    };
    std::vector<Entry> seq;
    for (int bucket = 0x3ff; bucket >= 0; --bucket) {
        const int n = G<char>(0x060df000 + std::uint32_t(bucket));
        for (int i = 0; i < n; ++i)
            seq.push_back({G<ushort>(0x060e0000 + std::uint32_t(bucket) * 0x80 + std::uint32_t(i) * 2), bucket});
    }
    // Where each queued record's first command is in the list (a piece the buckets lost: the next one).
    std::vector<std::int32_t> pos_of(0x10000 / 1, -1);
    for (std::size_t i = 0; i < seq.size(); ++i) pos_of[seq[i].index] = std::int32_t(i);
    struct Placed {
        std::int64_t key;  // position * 2 (+1: after the command's own), then capture order
        std::size_t order;
        Pending* rec;
    };
    std::vector<Placed> placed;
    std::vector<Pending*> dropped;
    for (std::size_t n = 0; n < g_state.pending.size(); ++n) {
        Pending& r = g_state.pending[n];
        if (r.poly.queued) {
            std::int32_t at = -1;
            for (const std::uint32_t i : r.commands)
                if (pos_of[i] >= 0) {
                    at = pos_of[i];
                    break;
                }
            if (at < 0) {  // none of its commands made the list (full buckets): placed as a dropped one
                r.poly.queued = false;
                dropped.push_back(&r);
                continue;
            }
            r.poly.anchor = seq[std::size_t(at)].index * 8;
            placed.push_back({std::int64_t(at) * 2, n, &r});
        } else {
            dropped.push_back(&r);
        }
    }
    for (Pending* r : dropped) {
        if (seq.empty()) break;
        // After the last command whose bucket is at or beyond its own; before the first when none is.
        std::size_t lo = 0, hi = seq.size();  // first position with bucket < r->bucket (buckets fall along seq)
        while (lo < hi) {
            const std::size_t mid = (lo + hi) / 2;
            if (seq[mid].bucket >= r->bucket) lo = mid + 1;
            else hi = mid;
        }
        if (lo == 0) {
            r->poly.anchor = seq[0].index * 8;
            placed.push_back({-1, std::size_t(r - g_state.pending.data()), r});
        } else {
            r->poly.anchor = seq[lo - 1].index * 8;
            placed.push_back({std::int64_t(lo - 1) * 2 + 1, std::size_t(r - g_state.pending.data()), r});
        }
    }
    std::stable_sort(placed.begin(), placed.end(), [](const Placed& x, const Placed& y) {
        return x.key != y.key ? x.key < y.key : x.order < y.order;
    });
    for (const Placed& p : placed) b.polygons.push_back(p.rec->poly);
    g_state.pending.clear();
    b.linked = true;
}

}  // namespace spe::game::wide
