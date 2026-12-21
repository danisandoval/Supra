#include "gfx/vdp1_list.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace spe::gfx {

namespace {

std::uint16_t be16(const std::uint8_t* vram, std::uint32_t a) {
    a &= 0x7fffe;
    return std::uint16_t(vram[a] << 8 | vram[a + 1]);
}

// Vertex coordinates are signed 13-bit values.
int coord(std::uint16_t v) { return int(std::int16_t(std::uint16_t(v << 3))) >> 3; }

struct Pt {
    int x, y;
};

// Guard against command lists that would make millions of chunks (the VDP1 would spend seconds on them too).
constexpr std::size_t kMaxChunks = std::size_t(1) << 22;

// Dot j of a line from p walked with its major axis, minor-axis ties rounded toward p.
Pt line_dot(Pt p, Pt q, int j) {
    const int dx = q.x - p.x, dy = q.y - p.y, ax = std::abs(dx), ay = std::abs(dy);
    const int sx = dx >= 0 ? 1 : -1, sy = dy >= 0 ? 1 : -1;
    if (ax >= ay) {
        const int c = ax == 0 ? 0 : (2 * ay * j + ax - 1) / (2 * ax);
        return {p.x + sx * j, p.y + sy * c};
    }
    const int c = (2 * ax * j + ay - 1) / (2 * ay);
    return {p.x + sx * c, p.y + sy * j};
}

// The edge from a to b: its dot for line k of steps + 1. The edge is rasterised with its major axis increasing (from
// b when the major delta is negative), and line k takes edge dot round(k * m / steps), ties down when walked from
// a and up when walked from b (measured on the oracle, tools/oracle/vdp1model.py).
// `edge_j` and `edge_m` (optional) receive the dot's index along the edge from a, and the edge's length.
Pt edge_dot(Pt a, Pt b, int steps, int k, int* edge_j = nullptr, int* edge_m = nullptr) {
    const int dx = b.x - a.x, dy = b.y - a.y;
    const int m = std::max(std::abs(dx), std::abs(dy));
    const bool reverse = (std::abs(dx) >= std::abs(dy) ? dx : dy) < 0;
    const int j = steps == 0 ? 0 : (2 * k * m + steps - (reverse ? 0 : 1)) / (2 * steps);
    if (edge_j) *edge_j = j;
    if (edge_m) *edge_m = m;
    return reverse ? line_dot(b, a, m - j) : line_dot(a, b, j);
}

// `max_x`, `max_y`, `max_chunks`: the framebuffer's last dot and the chunk guard (larger for scaled drawing).
void add_line(Vdp1List& out, const Vdp1Prim& p, Pt l, Pt r, std::uint32_t ty, std::uint32_t g0 = 0,
              std::uint32_t g1 = 0, int max_x = 511, int max_y = 255, std::size_t max_chunks = kMaxChunks) {
    // Lines wholly outside the system clip draw nothing: leave them out.
    if (std::max(l.x, r.x) < std::max(p.sys_clip[0], 0) || std::min(l.x, r.x) > std::min(p.sys_clip[2], max_x) ||
        std::max(l.y, r.y) < std::max(p.sys_clip[1], 0) || std::min(l.y, r.y) > std::min(p.sys_clip[3], max_y))
        return;
    const std::uint32_t steps = std::uint32_t(std::max(std::abs(r.x - l.x), std::abs(r.y - l.y))) + 1;
    if (out.chunks.size() + steps / kVdp1ChunkSteps + 1 > max_chunks) return;
    const std::uint32_t index = std::uint32_t(out.lines.size());
    out.lines.push_back({l.x, l.y, r.x, r.y, std::uint32_t(out.prims.size() - 1), ty, g0, g1});
    for (std::uint32_t s = 0; s < steps; s += kVdp1ChunkSteps) out.chunks.push_back({index, s});
}

}  // namespace

std::uint32_t vdp1_gouraud_step(std::uint32_t g0, std::uint32_t g1, int i, int n) {
    std::uint32_t g = 0;
    const std::uint32_t count = std::uint32_t(std::max(n, 0)) + 1;
    for (int c = 0; c < 15; c += 5) {
        const std::uint32_t a = (g0 >> c) & 31, b = (g1 >> c) & 31;
        const std::uint32_t v = b >= a ? a + vdp1_texel(std::uint32_t(i), count, b - a + 1)
                                       : b + vdp1_texel(count - 1 - std::uint32_t(i), count, a - b + 1);
        g |= v << c;
    }
    return g;
}

namespace {

// A quad A B C D (sprite or polygon): lines from the left edge A->D to the right edge B->C. `gr` holds the gouraud
// table's four RGB555 values (A, B, C, D) when the command shades, else null; each line's ends take the edges'
// values at its line (vdp1_gouraud_step).
void add_quad(Vdp1List& out, const Vdp1Prim& p, Pt a, Pt b, Pt c, Pt d, const std::uint32_t* gr = nullptr) {
    const int steps = std::max({std::abs(d.x - a.x), std::abs(d.y - a.y), std::abs(c.x - b.x), std::abs(c.y - b.y)});
    for (int k = 0; k <= steps; ++k) {
        std::uint32_t ty = 0;
        if (p.kind == 0) ty = vdp1_texel(std::uint32_t((p.flip & 2) ? steps - k : k), std::uint32_t(steps) + 1, p.tex_h);
        int jl = 0, ml = 0, jr = 0, mr = 0;
        const Pt l = edge_dot(a, d, steps, k, &jl, &ml), r = edge_dot(b, c, steps, k, &jr, &mr);
        std::uint32_t g0 = 0, g1 = 0;
        if (gr) {
            g0 = vdp1_gouraud_step(gr[0], gr[3], jl, ml);
            g1 = vdp1_gouraud_step(gr[1], gr[2], jr, mr);
        }
        add_line(out, p, l, r, ty, g0, g1);
    }
}

// The native drawing: commands as the VDP1 draws them.
struct NativeEmit {
    void at(std::uint32_t) const {}  // (the command's address, before its quad or lines: QuadEmit's)
    void quad(Vdp1List& out, const Vdp1Prim& p, Pt a, Pt b, Pt c, Pt d, const std::uint32_t* gr) const {
        out.prims.push_back(p);
        add_quad(out, p, a, b, c, d, gr);
    }
    void lines(Vdp1List& out, const Vdp1Prim& p, const Pt* pts, int count) const {
        out.prims.push_back(p);
        for (int i = 0; i < count; ++i) add_line(out, p, pts[i], pts[(i + 1) % 4], 0);
    }
};

// Floor and ceiling division for any sign of n (d > 0).
long long floor_div(long long n, long long d) { return n >= 0 ? n / d : -((-n + d - 1) / d); }
long long ceil_div(long long n, long long d) { return -floor_div(-n, d); }

// The scaled drawing (D0005 decision 3).
struct ScaledEmit {
    Vdp1Scale s;
    int max_x = 511, max_y = 255;
    std::size_t max_chunks = kMaxChunks;

    void at(std::uint32_t) const {}
    explicit ScaledEmit(const Vdp1Scale& scale) : s(scale) {
        max_x = s.fb_width() - 1;
        max_y = s.fb_height() - 1;
        const double area = double(s.W) * s.H / (double(s.w) * s.h);
        max_chunks = std::size_t(double(kMaxChunks) * std::max(area, 1.0));
    }
    int lo_x(int x) const { return scaled_edge(x, s.W, s.w); }
    int lo_y(int y) const { return scaled_edge(y, s.H, s.h); }
    int hi_x(int x) const { return lo_x(x + 1) - 1; }
    int hi_y(int y) const { return lo_y(y + 1) - 1; }

    Vdp1Prim scaled_prim(Vdp1Prim p) const {
        for (std::int32_t* c : {p.sys_clip, p.user_clip}) {
            c[0] = lo_x(c[0]), c[1] = lo_y(c[1]);
            c[2] = hi_x(c[2]), c[3] = hi_y(c[3]);
        }
        return p;
    }

    void quad(Vdp1List& out, const Vdp1Prim& native, Pt a, Pt b, Pt c, Pt d, const std::uint32_t* gr) const {
        const Vdp1Prim p = scaled_prim(native);
        out.prims.push_back(p);
        // Each vertex at the near or far end of its dot's block, by the side of the quad's centre it lies on (four
        // times the centre, to stay in integers); on the centre by its role: A/D left, B/C right, A/B top, C/D bottom.
        const int cx4 = a.x + b.x + c.x + d.x, cy4 = a.y + b.y + c.y + d.y;
        auto map = [&](Pt v, bool right, bool bottom) {
            const bool far_x = 4 * v.x > cx4 || (4 * v.x == cx4 && right);
            const bool far_y = 4 * v.y > cy4 || (4 * v.y == cy4 && bottom);
            return Pt{far_x ? hi_x(v.x) : lo_x(v.x), far_y ? hi_y(v.y) : lo_y(v.y)};
        };
        const Pt sa = map(a, false, false), sb = map(b, true, false), sc = map(c, true, true), sd = map(d, false, true);
        if (flat_rect(out, p, sa, sb, sc, sd)) return;
        const int steps =
            std::max({std::abs(sd.x - sa.x), std::abs(sd.y - sa.y), std::abs(sc.x - sb.x), std::abs(sc.y - sb.y)});
        for (int k = 0; k <= steps; ++k) {
            std::uint32_t ty = 0;
            if (p.kind == 0) {  // the row at the centre of this line's share of the texture (nearest)
                const std::uint32_t i = std::uint32_t((p.flip & 2) ? steps - k : k), count = std::uint32_t(steps) + 1;
                ty = std::min(((2 * i + 1) * p.tex_h) / (2 * count), p.tex_h ? p.tex_h - 1 : 0u);
            }
            int jl = 0, ml = 0, jr = 0, mr = 0;
            const Pt l = edge_dot(sa, sd, steps, k, &jl, &ml), r = edge_dot(sb, sc, steps, k, &jr, &mr);
            std::uint32_t g0 = 0, g1 = 0;
            if (gr) {
                g0 = vdp1_gouraud_step(gr[0], gr[3], jl, ml);
                g1 = vdp1_gouraud_step(gr[1], gr[2], jr, mr);
            }
            add_line(out, p, l, r, ty, g0, g1, max_x, max_y, max_chunks);
        }
    }
    // A flat polygon (one word for every dot: no gouraud, no mesh) whose scaled corners make an axis-aligned rectangle
    // is the rectangle's every dot: its lines run from edge A->D to edge B->C, both of one length and direction, so each
    // line is one row (or column) from one side to the other and the lines meet every row (column). Drawn as one
    // rectangle, clipped here as vdp1.hlsl clips each dot (system clip, framebuffer, user clip), in place of a triangle
    // a dot: the same words. (A whole-screen clear, as Daytona's before every 3D scene, is about a million dots at the
    // Deck's size; owner's "performance on steam deck is horrible", 2026-12-13: 3.87 -> 0.09 ms of the Deck's GPU a
    // picture. From Hornet ed4a192.) False when the command is not one.
    bool flat_rect(Vdp1List& out, const Vdp1Prim& p, Pt a, Pt b, Pt c, Pt d) const {
        if (p.kind != 1 || (p.pmod & 7) == 4 || (p.pmod & 0x100)) return false;
        const bool rows = a.x == d.x && b.x == c.x && a.y == b.y && d.y == c.y;
        const bool columns = a.y == d.y && b.y == c.y && a.x == b.x && d.x == c.x;
        if (!rows && !columns) return false;
        int x0 = std::min({a.x, b.x, c.x, d.x}), x1 = std::max({a.x, b.x, c.x, d.x});
        int y0 = std::min({a.y, b.y, c.y, d.y}), y1 = std::max({a.y, b.y, c.y, d.y});
        x0 = std::max({x0, p.sys_clip[0], 0}), y0 = std::max({y0, p.sys_clip[1], 0});
        x1 = std::min({x1, p.sys_clip[2], max_x}), y1 = std::min({y1, p.sys_clip[3], max_y});
        if (p.pmod & 0x400) {  // the user clip: inside (CMOD 0) is one more rectangle; outside is not a rectangle
            if (p.pmod & 0x200) return false;
            x0 = std::max(x0, p.user_clip[0]), y0 = std::max(y0, p.user_clip[1]);
            x1 = std::min(x1, p.user_clip[2]), y1 = std::min(y1, p.user_clip[3]);
        }
        if (x0 > x1 || y0 > y1) return true;  // (nothing of it drawn)
        if (out.chunks.size() + 1 > max_chunks) return true;
        const std::uint32_t index = std::uint32_t(out.lines.size());
        out.lines.push_back({x0, y0, x1, y1, std::uint32_t(out.prims.size() - 1), 0, 0, 0});
        out.chunks.push_back({index, kVdp1RectChunk});
        return true;
    }

    void lines(Vdp1List& out, const Vdp1Prim& native, const Pt* pts, int count) const {
        const Vdp1Prim p = scaled_prim(native);
        out.prims.push_back(p);
        for (int i = 0; i < count; ++i) {
            const Pt u = pts[i], v = pts[(i + 1) % 4];
            add_line(out, p, {lo_x(u.x), lo_y(u.y)}, {lo_x(v.x), lo_y(v.y)}, 0, 0, 0, max_x, max_y, max_chunks);
        }
    }
};

// The modern renderer's 2D drawing (walk_vdp1_list_quads): each command one Vdp1Poly3D in native dots.
struct QuadEmit {
    std::vector<Vdp1Poly3D>* polys;
    const std::vector<Vdp1Poly3D>* models;  // 3D in place of their commands (sorted by anchor), or null
    std::uint32_t* addr;                    // the current command's address (at())

    void at(std::uint32_t a) const { *addr = a; }
    // The 3D model polygon anchored at the current command, placed by the command's corner A: its model's view centre
    // relative to A (cx, cy from app::menu_models: one centre a model, so its polygons meet) plus A's place in the
    // list's coordinates; with none (NaN), the view's centre is where the game's projection puts A (A's dot centre
    // less focal X / depth, plus focal Y / depth).
    bool model(const Vdp1Prim& p, Pt a) const {
        if (!models) return false;
        const auto it = std::lower_bound(models->begin(), models->end(), *addr,
                                         [](const Vdp1Poly3D& m, std::uint32_t v) { return m.anchor < v; });
        if (it == models->end() || it->anchor != *addr) return false;
        // Every polygon anchored here (app::menu_models: a host polygon the game culled shares another's command); a
        // kPolyNone entry only takes the command's place.
        bool any = false;
        for (auto m = it; m != models->end() && m->anchor == *addr; ++m) {
            if (m->kind == kPolyNone) {
                any = true;
                continue;
            }
            Vdp1Poly3D g = *m;
            const float z = g.corner[0][2];
            if (!(z > 0.0f)) continue;
            if (!std::isnan(g.cx) && !std::isnan(g.cy)) {
                g.cx += float(a.x), g.cy += float(a.y);
            } else {
                g.cx = float(a.x) + 0.5f - g.focal * g.corner[0][0] / z;
                g.cy = float(a.y) + 0.5f + g.focal * g.corner[0][1] / z;
            }
            const Vdp1Poly3D clip = base(p, 0);
            for (int i = 0; i < 4; ++i) g.native_clip[i] = clip.native_clip[i];
            g.seen = kPolySeen;  // (its seams: the renderer's backing pass, draw_quads)
            g.order = std::uint32_t(polys->size());
            polys->push_back(g);
            any = true;
        }
        return any;
    }

    static Vdp1Poly3D base(const Vdp1Prim& p, std::uint32_t kind) {
        Vdp1Poly3D g{};
        g.kind = kind;
        g.pmod = p.pmod, g.colr = p.colr, g.srca = p.srca;
        g.tex_w = p.tex_w, g.tex_h = p.tex_h, g.flip = p.flip;
        g.focal = 1.0f;
        g.seen = kPolySeen | kPoly2D;
        for (int i = 0; i < 4; ++i) g.native_clip[i] = p.sys_clip[i];
        if ((p.pmod & 0x400) && !(p.pmod & 0x200)) {  // drawn inside the user clip
            g.native_clip[0] = std::max(g.native_clip[0], p.user_clip[0]);
            g.native_clip[1] = std::max(g.native_clip[1], p.user_clip[1]);
            g.native_clip[2] = std::min(g.native_clip[2], p.user_clip[2]);
            g.native_clip[3] = std::min(g.native_clip[3], p.user_clip[3]);
        }
        return g;
    }
    void push(Vdp1Poly3D g, const float (&x)[4], const float (&y)[4]) const {
        for (int k = 0; k < 4; ++k) {
            g.corner[k][0] = x[k], g.corner[k][1] = -y[k], g.corner[k][2] = 1.0f, g.corner[k][3] = 0.0f;
        }
        g.order = std::uint32_t(polys->size());
        polys->push_back(g);
    }

    void quad(Vdp1List& out, const Vdp1Prim& p, Pt a, Pt b, Pt c, Pt d, const std::uint32_t* gr) const {
        out.prims.push_back(p);  // (counted only)
        if (model(p, a)) return;
        // A sprite with no texels draws nothing (a cleared VRAM reads as 20000 of them: 11 ms of GPU as quads).
        if (p.kind == 0 && (p.tex_w == 0 || p.tex_h == 0)) return;
        Vdp1Poly3D g = base(p, p.kind == 0 ? 0u : 1u);
        if (gr) {
            g.gouraud_on = 1;
            for (int i = 0; i < 4; ++i) g.gouraud[i] = gr[i];
        }
        float x[4], y[4];
        if (a.y == b.y && d.y == c.y && a.x == d.x && b.x == c.x) {
            // Axis-aligned: the corners at their dots' outer edges (a side at the larger coordinate one dot on).
            const bool lr = a.x <= b.x, tb = a.y <= d.y;
            x[0] = float(a.x + (lr ? 0 : 1)), x[1] = float(b.x + (lr ? 1 : 0));
            x[2] = float(c.x + (lr ? 1 : 0)), x[3] = float(d.x + (lr ? 0 : 1));
            y[0] = float(a.y + (tb ? 0 : 1)), y[1] = float(b.y + (tb ? 0 : 1));
            y[2] = float(c.y + (tb ? 1 : 0)), y[3] = float(d.y + (tb ? 1 : 0));
        } else {  // the dots' centres, grown by the dot square (vdp1m.hlsl)
            const Pt v[4] = {a, b, c, d};
            for (int k = 0; k < 4; ++k) x[k] = float(v[k].x) + 0.5f, y[k] = float(v[k].y) + 0.5f;
            g.seen |= kPolyGrow;
        }
        push(g, x, y);
    }
    void lines(Vdp1List& out, const Vdp1Prim& p, const Pt* pts, int count) const {
        out.prims.push_back(p);
        for (int i = 0; i < count; ++i) {
            const Pt u = pts[i], v = pts[(i + 1) % 4];
            // A bar one dot wide along the major axis, from the first dot's outer edge to the last one's.
            const float ux = float(u.x) + 0.5f, uy = float(u.y) + 0.5f, vx = float(v.x) + 0.5f, vy = float(v.y) + 0.5f;
            float x[4], y[4];
            if (std::abs(v.x - u.x) >= std::abs(v.y - u.y)) {
                const float s = v.x >= u.x ? 0.5f : -0.5f;
                x[0] = ux - s, y[0] = uy - 0.5f, x[1] = vx + s, y[1] = vy - 0.5f;
                x[2] = vx + s, y[2] = vy + 0.5f, x[3] = ux - s, y[3] = uy + 0.5f;
            } else {
                const float s = v.y >= u.y ? 0.5f : -0.5f;
                x[0] = ux - 0.5f, y[0] = uy - s, x[1] = ux + 0.5f, y[1] = uy - s;
                x[2] = vx + 0.5f, y[2] = vy + s, x[3] = vx - 0.5f, y[3] = vy + s;
            }
            push(base(p, 1u), x, y);
        }
    }
};

template <class Emit>
Vdp1List walk(const std::uint8_t* vram, int max_commands, const Emit& emit);

}  // namespace

Vdp1List walk_vdp1_list_quads(const std::uint8_t* vram, std::vector<Vdp1Poly3D>& out,
                               const std::vector<Vdp1Poly3D>* models, int max_commands) {
    out.clear();
    std::uint32_t addr = 0;
    return walk(vram, max_commands, QuadEmit{&out, models, &addr});
}

int scaled_edge(int d, int big, int small) { return int(ceil_div(static_cast<long long>(d) * big, small)); }
int Vdp1Scale::fb_width() const { return scaled_edge(fb_w, W, w); }  // (the native framebuffer: 512 x 256)
int Vdp1Scale::fb_height() const { return scaled_edge(256, H, h); }

std::uint32_t vdp1_texel(std::uint32_t i, std::uint32_t count, std::uint32_t size) {
    if (count >= size) {
        const std::uint32_t n = count - 1;
        return n == 0 ? 0 : (2 * i * (size - 1) + n - 1) / (2 * n);
    }
    return ((2 * i + 1) * size) / (2 * count);
}

Vdp1List walk_vdp1_list(const std::uint8_t* vram, int max_commands) { return walk(vram, max_commands, NativeEmit{}); }

Vdp1List walk_vdp1_list_scaled(const std::uint8_t* vram, const Vdp1Scale& scale, int max_commands) {
    return walk(vram, max_commands, ScaledEmit(scale));
}

namespace {

template <class Emit>
Vdp1List walk(const std::uint8_t* vram, int max_commands, const Emit& emit) {
    Vdp1List out;
    std::int32_t sys_clip[4] = {0, 0, 511, 255};
    std::int32_t user_clip[4] = {0, 0, 511, 255};
    int local_x = 0, local_y = 0;
    std::uint32_t addr = 0, return_addr = 0;
    bool have_return = false;
    while (out.commands < max_commands) {
        ++out.commands;
        auto w = [&](std::uint32_t off) { return be16(vram, addr + off); };
        const std::uint16_t ctrl = w(0);
        if (ctrl & 0x8000) {
            out.ended = true;
            break;
        }
        const std::uint16_t link = w(2);
        const bool skip = (ctrl & 0x4000) != 0;
        emit.at(addr);
        if (!skip) {
            const int cmd = ctrl & 0xf;
            const std::uint16_t pmod = w(4), colr = w(6), srca = w(8), size = w(10);
            const int xa = coord(w(12)), ya = coord(w(14)), xb = coord(w(16)), yb = coord(w(18));
            const int xc = coord(w(20)), yc = coord(w(22)), xd = coord(w(24)), yd = coord(w(26));
            Vdp1Prim p{};
            p.pmod = pmod;
            p.colr = colr;
            p.srca = std::uint32_t(srca) * 8;
            p.tex_w = std::uint32_t((size >> 8) & 0x3f) * 8;
            p.tex_h = size & 0xff;
            p.flip = (ctrl >> 4) & 3;
            for (int i = 0; i < 4; ++i) {
                p.sys_clip[i] = sys_clip[i];
                p.user_clip[i] = user_clip[i];
            }
            const Pt a{xa + local_x, ya + local_y}, b{xb + local_x, yb + local_y};
            const Pt c{xc + local_x, yc + local_y}, d{xd + local_x, yd + local_y};
            // Gouraud shading (colour calculation 4): the table at CMDGRDA * 8 holds an RGB555 value per vertex.
            std::uint32_t gr_table[4] = {};
            const std::uint32_t* gr = nullptr;
            if ((pmod & 7) == 4) {
                for (std::uint32_t i = 0; i < 4; ++i) gr_table[i] = be16(vram, std::uint32_t(w(0x1c)) * 8 + i * 2) & 0x7fffu;
                gr = gr_table;
            }
            switch (cmd) {
                case 0: {  // normal sprite: the texture's own size
                    const int r = a.x + int(p.tex_w) - 1, btm = a.y + int(p.tex_h) - 1;
                    emit.quad(out, p, a, {r, a.y}, {r, btm}, {a.x, btm}, gr);
                    break;
                }
                case 1: {  // scaled sprite
                    int x0 = xa, y0 = ya, x1 = xc, y1 = yc;
                    const int zp = (ctrl >> 8) & 0xf;
                    if (zp != 0) {
                        const int hz = zp & 3, vz = (zp >> 2) & 3;
                        x0 = xa - (hz == 2 ? xb / 2 : hz == 3 ? xb : 0);
                        y0 = ya - (vz == 2 ? yb / 2 : vz == 3 ? yb : 0);
                        x1 = x0 + xb;
                        y1 = y0 + yb;
                    }
                    x0 += local_x, x1 += local_x, y0 += local_y, y1 += local_y;
                    emit.quad(out, p, {x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}, gr);
                    break;
                }
                case 2:  // distorted sprite
                case 4:  // polygon
                    p.kind = cmd == 4 ? 1 : 0;
                    emit.quad(out, p, a, b, c, d, gr);
                    break;
                case 5:    // polyline: four lines
                case 6: {  // line
                    p.kind = 2;
                    const Pt pts[4] = {a, b, c, d};
                    emit.lines(out, p, pts, cmd == 5 ? 4 : 1);
                    break;
                }
                case 8:  // user clipping
                    user_clip[0] = xa, user_clip[1] = ya, user_clip[2] = xc, user_clip[3] = yc;
                    break;
                case 9:  // system clipping
                    sys_clip[2] = xc, sys_clip[3] = yc;
                    break;
                case 10:  // local coordinates
                    local_x = xa, local_y = ya;
                    break;
                default:
                    break;
            }
        }
        switch ((ctrl >> 12) & 3) {
            case 0: addr += 0x20; break;
            case 1: addr = std::uint32_t(link) * 8; break;
            case 2:
                return_addr = addr + 0x20;
                have_return = true;
                addr = std::uint32_t(link) * 8;
                break;
            case 3:
                addr = have_return ? return_addr : addr + 0x20;
                have_return = false;
                break;
        }
        addr &= 0x7ffe0;
    }
    return out;
}

// ---- The widescreen walk (D0005, enhanced mode only; the walks above are unchanged) ----------------------------

struct NullEmit {
    void quad(Vdp1List&, const Vdp1Prim&, Pt, Pt, Pt, Pt, const std::uint32_t*) const {}
    void lines(Vdp1List&, const Vdp1Prim&, const Pt*, int) const {}
};

struct Box {
    std::uint32_t addr;
    int x0, y0, x1, y1;
    int layer = -1;  // a VDP2 piece's layer (NBGn); -1: a VDP1 command or one layer for all
};

enum class Kind { Scene, Side, TwoD };

template <class Emit>
struct WideWalk {
    const std::uint8_t* vram;
    const Vdp1Wide& wd;
    const Emit& emit;
    std::vector<Box>* collect = nullptr;                          // pass 1: the 2D commands' boxes
    const std::vector<std::pair<std::uint32_t, int>>* anchors = nullptr;  // pass 2: anchor by address
    int width = 320, m = 0, W = 320;
    std::int32_t sys_clip[4] = {0, 0, 511, 255};
    std::int32_t user_clip[4] = {0, 0, 511, 255};
    int local_x = 0, local_y = 0;

    WideWalk(const std::uint8_t* v, const Vdp1Wide& w, const Emit& e) : vram(v), wd(w), emit(e) {
        width = w.width, m = w.margin, W = w.width + 2 * w.margin;
        sys_clip[2] = std::max(511, W - 1);
    }

    void widen_user(std::int32_t (&c)[4]) const {
        c[0] = user_clip[0] <= 0 ? 0 : user_clip[0] + m;
        c[2] = user_clip[2] >= width - 1 ? W - 1 : user_clip[2] + m;
        c[1] = user_clip[1], c[3] = user_clip[3];
    }

    int anchor_of(std::uint32_t addr) const {
        if (wd.hud == 1) return 1;
        if (wd.hud == 2) return 3;
        if (!anchors) return 1;
        const auto it = std::lower_bound(anchors->begin(), anchors->end(), std::make_pair(addr, -1));
        return it != anchors->end() && it->first == addr ? it->second : 1;
    }

    // One drawn command from the word reader `w` (VRAM or a host command).
    template <class Read>
    // `replaced`: a suppressed command (`suppress`, not drawn) or a replacing one; its box goes to replaced_boxes.
    void draw(Vdp1List& out, const Read& w, std::uint16_t ctrl, Kind kind, std::uint32_t addr,
              const std::uint16_t* gouraud = nullptr, bool replaced = false, bool suppress = false) {
        const int cmd = ctrl & 0xf;
        const std::uint16_t pmod = w(4), colr = w(6), srca = w(8), size = w(10);
        const int xa = coord(w(12)), ya = coord(w(14)), xb = coord(w(16)), yb = coord(w(18));
        const int xc = coord(w(20)), yc = coord(w(22)), xd = coord(w(24)), yd = coord(w(26));
        switch (cmd) {
            case 8: user_clip[0] = xa, user_clip[1] = ya, user_clip[2] = xc, user_clip[3] = yc; return;
            case 9: sys_clip[2] = xc + 2 * m, sys_clip[3] = yc; return;
            case 10: local_x = xa, local_y = ya; return;
            default: break;
        }
        if (cmd > 6 || cmd == 3) return;
        Vdp1Prim p{};
        p.pmod = pmod;
        p.colr = colr;
        p.srca = std::uint32_t(srca) * 8;
        p.tex_w = std::uint32_t((size >> 8) & 0x3f) * 8;
        p.tex_h = size & 0xff;
        p.flip = (ctrl >> 4) & 3;
        for (int i = 0; i < 4; ++i) p.sys_clip[i] = sys_clip[i];
        widen_user(p.user_clip);
        Pt pts[4] = {{xa + local_x, ya + local_y}, {xb + local_x, yb + local_y}, {xc + local_x, yc + local_y},
                     {xd + local_x, yd + local_y}};
        if (cmd == 0) {
            const int r = pts[0].x + int(p.tex_w) - 1, btm = pts[0].y + int(p.tex_h) - 1;
            pts[1] = {r, pts[0].y}, pts[2] = {r, btm}, pts[3] = {pts[0].x, btm};
        } else if (cmd == 1) {
            int x0 = xa, y0 = ya, x1 = xc, y1 = yc;
            const int zp = (ctrl >> 8) & 0xf;
            if (zp != 0) {
                const int hz = zp & 3, vz = (zp >> 2) & 3;
                x0 = xa - (hz == 2 ? xb / 2 : hz == 3 ? xb : 0);
                y0 = ya - (vz == 2 ? yb / 2 : vz == 3 ? yb : 0);
                x1 = x0 + xb;
                y1 = y0 + yb;
            }
            x0 += local_x, x1 += local_x, y0 += local_y, y1 += local_y;
            pts[0] = {x0, y0}, pts[1] = {x1, y0}, pts[2] = {x1, y1}, pts[3] = {x0, y1};
        }
        if ((kind == Kind::TwoD && collect) || replaced) {
            Box b{addr, pts[0].x, pts[0].y, pts[0].x, pts[0].y};
            for (const Pt& q : pts) b.x0 = std::min(b.x0, q.x), b.x1 = std::max(b.x1, q.x), b.y0 = std::min(b.y0, q.y), b.y1 = std::max(b.y1, q.y);
            if (replaced) {
                if (!collect) wd.replaced_boxes.push_back({b.x0, b.y0, b.x1, b.y1});
                if (suppress) return;
            } else {
                collect->push_back(b);
                return;
            }
        }
        int anchor = 1;
        if (kind == Kind::TwoD) anchor = anchor_of(addr);
        for (Pt& q : pts) {
            if (anchor == 3) q.x = int(floor_div(2LL * q.x * W + width, 2LL * width));
            else q.x += anchor * m;
        }
        std::uint32_t gr_table[4] = {};
        const std::uint32_t* gr = nullptr;
        if ((pmod & 7) == 4) {
            for (std::uint32_t i = 0; i < 4; ++i)
                gr_table[i] = (gouraud ? gouraud[i] : be16(vram, std::uint32_t(w(0x1c)) * 8 + i * 2)) & 0x7fffu;
            gr = gr_table;
        }
        const auto emit_one = [&](Vdp1Prim q) {
            if (cmd == 5 || cmd == 6) {
                q.kind = 2;
                emit.lines(out, q, pts, cmd == 5 ? 4 : 1);
            } else {
                q.kind = cmd == 4 ? 1 : 0;
                emit.quad(out, q, pts[0], pts[1], pts[2], pts[3], gr);
            }
        };
        if (kind != Kind::Side) {
            emit_one(p);
            return;
        }
        // Side commands: only in the strips left and right of the 4:3 columns, within the user clip.
        const int strips[2][2] = {{0, m - 1}, {m + width, W - 1}};
        for (const auto& s : strips) {
            Vdp1Prim q = p;
            q.user_clip[0] = std::max(q.user_clip[0], s[0]);
            q.user_clip[2] = std::min(q.user_clip[2], s[1]);
            if (q.user_clip[0] > q.user_clip[2]) continue;
            q.pmod = (q.pmod | 0x400u) & ~0x200u;
            emit_one(q);
        }
    }

    // A 3D command of the shown list (modern renderer): the polygons anchored at it take its view (the local
    // coordinates, its window); the first one splits the 2D commands into under and over. Whether a polygon is cut to
    // the window is its own mode's choice, not the command's: the game sets the user clip only on a quad that crosses
    // the window's edge (0x060D5EEC), so a host polygon anchored at a command wholly inside it lost its window, and in
    // the 2-player split player 1's road was drawn over player 2's view.
    int pending_2d = 0, scene_local_x = 0, scene_local_y = 0;
    bool had_scene = false;
    std::uint32_t scene_order = 0;
    void scene_at(Vdp1List& out, std::uint32_t addr) {
        if (out.split_chunk == ~std::size_t(0)) out.split_chunk = out.chunks.size();
        if (had_scene && scene_local_x == local_x && scene_local_y == local_y) wd.inside_2d += pending_2d;
        pending_2d = 0;
        had_scene = true, scene_local_x = local_x, scene_local_y = local_y;
        const std::int32_t sys[4] = {std::max(sys_clip[0], 0), std::max(sys_clip[1], 0), sys_clip[2], sys_clip[3]};
        std::int32_t window[4];
        widen_user(window);
        // The garage scenes' second view sets an inverted window (176,112 to -176,-176), which would hide its car and
        // crew whole: no window at all.
        if (user_clip[0] > user_clip[2] || user_clip[1] > user_clip[3]) std::copy_n(sys, 4, window);
        for (int i = 0; i < 2; ++i) {
            window[i] = std::max(window[i], sys[i]);
            window[i + 2] = std::min(window[i + 2], sys[i + 2]);
        }
        auto it = std::lower_bound(wd.polys.begin(), wd.polys.end(), addr,
                                   [](const Vdp1Poly3D& p, std::uint32_t a) { return p.anchor < a; });
        for (; it != wd.polys.end() && it->anchor == addr; ++it) {
            if (it->seen) continue;
            it->seen = kPolySeen;
            // A thin panel seen edge-on (especially the Supra wing) can fall between
            // pixel centres. The backing pass alone loses to the glass behind it.
            // Give long, sub-dot body faces VDP1 coverage in the depth pass too.
            if (it->corner[2][3] == 1.0f) {
                float x[4], y[4];
                bool visible = true;
                for (int k = 0; k < 4; ++k) {
                    const auto& v = it->corner[k];
                    if (v[2] <= it->near_plane) {
                        visible = false;
                        break;
                    }
                    x[k] = it->focal * v[0] / v[2];
                    y[k] = it->focal * v[1] / v[2];
                }
                if (visible) {
                    float area2 = 0, longest2 = 0;
                    for (int k = 0; k < 4; ++k) {
                        const int j = (k + 1) & 3;
                        const float dx = x[j] - x[k], dy = y[j] - y[k];
                        longest2 = std::max(longest2, dx * dx + dy * dy);
                        area2 += x[k] * y[j] - y[k] * x[j];
                    }
                    // Fade the extra coverage out continuously. A binary threshold
                    // makes a panel jump by a full native dot as its slope changes.
                    if (longest2 > 4.0f) {
                        const float length = std::sqrt(longest2);
                        const float thickness = std::abs(area2) / (2.0f * length);
                        const float weight = std::min(1.0f, (length - 2.0f) * 0.5f) * std::max(0.0f, 1.0f - thickness);
                        const auto amount = std::uint32_t(weight * 255.0f + 0.5f);
                        if (amount) it->seen |= kPolyGrow | (amount << 8);
                    }
                }
            }
            it->order = scene_order++;
            it->cx = float(local_x + m);
            it->cy = float(local_y);
            std::copy_n((it->pmod & 0x600) == 0x400 ? window : sys, 4, it->native_clip);
            // The view's rows (the game clips its own polygons to them in software; the host's are not).
            if (const int half = int(it->corner[0][3]); half > 0) {
                it->native_clip[1] = std::max(it->native_clip[1], local_y - half);
                it->native_clip[3] = std::min(it->native_clip[3], local_y + half - 1);  // (2P: the black row stays)
            }
        }
    }

    void inserted(Vdp1List& out, const std::vector<std::pair<std::uint32_t, Vdp1Command>>& list, std::uint32_t addr,
                  Kind kind = Kind::Side) {
        auto it = std::lower_bound(list.begin(), list.end(), addr,
                                   [](const std::pair<std::uint32_t, Vdp1Command>& e, std::uint32_t a) { return e.first < a; });
        for (; it != list.end() && it->first == addr; ++it) {
            const std::uint8_t* b = it->second.b;
            const auto w = [b](std::uint32_t off) { return std::uint16_t(b[off] << 8 | b[off + 1]); };
            const std::uint16_t ctrl = w(0);
            if (ctrl & 0xc000) continue;
            draw(out, w, ctrl, kind, addr, it->second.has_gouraud ? it->second.gouraud : nullptr, kind == Kind::Scene);
        }
    }

    Vdp1List run(int max_commands) {
        Vdp1List out;
        std::uint32_t addr = 0, return_addr = 0;
        bool have_return = false;
        while (out.commands < max_commands) {
            ++out.commands;
            const auto w = [&](std::uint32_t off) { return be16(vram, addr + off); };
            const std::uint16_t ctrl = w(0);
            if (ctrl & 0x8000) {
                out.ended = true;
                break;
            }
            const std::uint16_t link = w(2);
            if (!collect) inserted(out, wd.before, addr);
            if (wd.modern && !(ctrl & 0x4000)) {
                // The modern renderer: 3D commands are drawn from the capture (Vdp1Wide::polys); here only their view.
                if (std::binary_search(wd.scene.begin(), wd.scene.end(), addr)) {
                    if (!collect) scene_at(out, addr);
                } else {
                    draw(out, w, ctrl, Kind::TwoD, addr);
                    const int cmd = ctrl & 0xf;
                    if (!collect && cmd <= 6 && cmd != 3 && out.split_chunk != ~std::size_t(0)) ++pending_2d;
                }
            } else if (!(ctrl & 0x4000)) {
                const bool scene = std::binary_search(wd.scene.begin(), wd.scene.end(), addr);
                const bool suppress = scene && std::binary_search(wd.suppressed.begin(), wd.suppressed.end(), addr);
                draw(out, w, ctrl, scene ? Kind::Scene : Kind::TwoD, addr, nullptr, suppress, suppress);
            }
            if (!collect) inserted(out, wd.replace, addr, Kind::Scene);
            if (!collect) inserted(out, wd.after, addr);
            switch ((ctrl >> 12) & 3) {
                case 0: addr += 0x20; break;
                case 1: addr = std::uint32_t(link) * 8; break;
                case 2:
                    return_addr = addr + 0x20;
                    have_return = true;
                    addr = std::uint32_t(link) * 8;
                    break;
                case 3:
                    addr = have_return ? return_addr : addr + 0x20;
                    have_return = false;
                    break;
            }
            addr &= 0x7ffe0;
        }
        return out;
    }
};

// The 2D elements: clusters of touching boxes, each anchored by its centre (Kamata's rule, hud.md 9.12).
std::vector<std::pair<std::uint32_t, int>> anchor_elements(const std::vector<Box>& boxes, int width, int (&counts)[4],
                                                           const std::vector<std::array<int, 5>>& regions) {
    const std::size_t n = boxes.size();
    std::vector<std::size_t> parent(n);
    for (std::size_t i = 0; i < n; ++i) parent[i] = i;
    const auto find = [&](std::size_t i) {
        while (parent[i] != i) i = parent[i] = parent[parent[i]];
        return i;
    };
    // Touching: within a character (8 dots) of each other, so the gaps of a line of text join it. A sweep in x order
    // (a screen of VDP2 text has hundreds of character boxes; every pair cost the starting grid 5 ms a field).
    constexpr int t = 8;
    std::vector<std::size_t> by_x(n);
    for (std::size_t i = 0; i < n; ++i) by_x[i] = i;
    std::sort(by_x.begin(), by_x.end(), [&](std::size_t a, std::size_t b) { return boxes[a].x0 < boxes[b].x0; });
    for (std::size_t p = 0; p < n; ++p) {
        const Box& a = boxes[by_x[p]];
        for (std::size_t q = p + 1; q < n && boxes[by_x[q]].x0 <= a.x1 + t; ++q) {
            const Box& b = boxes[by_x[q]];
            if (a.layer >= 0 && b.layer >= 0 && a.layer != b.layer) continue;
            if (a.y0 <= b.y1 + t && b.y0 <= a.y1 + t) parent[find(by_x[p])] = find(by_x[q]);
        }
    }
    std::vector<Box> bound(n, Box{0, 1 << 30, 1 << 30, -(1 << 30), -(1 << 30)});
    const auto bounds = [&] {
        std::fill(bound.begin(), bound.end(), Box{0, 1 << 30, 1 << 30, -(1 << 30), -(1 << 30)});
        for (std::size_t i = 0; i < n; ++i) {
            Box& c = bound[find(i)];
            c.x0 = std::min(c.x0, boxes[i].x0), c.x1 = std::max(c.x1, boxes[i].x1);
            c.y0 = std::min(c.y0, boxes[i].y0), c.y1 = std::max(c.y1, boxes[i].y1);
            c.layer = boxes[i].layer;
        }
    };
    bounds();
    // Only NBG3 has the qualifying timer. On NBG0 this would merge the left and right race panels whenever
    // the lap time flashes at the line, moving both to the centre. Keep the normal touching rule there.
    // A line of large glyphs (Supra's qualifying timer: 24-line digits of VDP2 characters, a narrow "1" leaving wide
    // gaps between its clusters, digits of different heights): clusters at least 20 lines tall that share three
    // quarters of the shorter one's rows and lie within two of its heights of each other are one element. Joined
    // until nothing changes, so a chain of clusters becomes one.
    for (bool joined = true; joined;) {
        joined = false;
        std::vector<std::size_t> roots;
        for (std::size_t i = 0; i < n; ++i)
            if (find(i) == i && bound[i].layer == 3 && bound[i].y1 - bound[i].y0 + 1 >= 20) roots.push_back(i);
        for (std::size_t p = 0; p < roots.size() && !joined; ++p)
            for (std::size_t q = p + 1; q < roots.size() && !joined; ++q) {
                const Box &a = bound[roots[p]], &b = bound[roots[q]];
                const int h = std::min(a.y1 - a.y0, b.y1 - b.y0) + 1;
                const int shared = std::min(a.y1, b.y1) - std::max(a.y0, b.y0) + 1;
                if (a.layer == b.layer && 4 * shared >= 3 * h && a.x0 <= b.x1 + 2 * h && b.x0 <= a.x1 + 2 * h) {
                    parent[find(roots[q])] = find(roots[p]);
                    joined = true;
                }
            }
        if (joined) bounds();
    }
    std::vector<int> mode(n, -1);
    for (int& c : counts) c = 0;
    std::vector<std::pair<std::uint32_t, int>> out;
    for (std::size_t i = 0; i < n; ++i) {
        const std::size_t r = find(i);
        if (mode[r] < 0) {
            const Box& c = bound[r];
            const int twice_centre = c.x0 + c.x1;
            const int cx = twice_centre / 2, cy = (c.y0 + c.y1) / 2;
            const auto named = std::find_if(regions.begin(), regions.end(), [&](const std::array<int, 5>& g) {
                return cx >= g[0] && cx <= g[2] && cy >= g[1] && cy <= g[3];
            });
            if (named != regions.end()) mode[r] = (*named)[4];
            else if (c.x0 <= 0 && c.x1 >= width - 1) mode[r] = 3;
            else if (3 * std::abs(twice_centre - width) < width) mode[r] = 1;
            else mode[r] = twice_centre < width ? 0 : 2;
            ++counts[mode[r]];
        }
        out.emplace_back(boxes[i].addr, mode[r]);
    }
    std::sort(out.begin(), out.end());
    return out;
}

}  // namespace

Vdp1List walk_vdp1_list_wide(const std::uint8_t* vram, const Vdp1Scale& scale, const Vdp1Wide& wide, int max_commands) {
    std::vector<std::pair<std::uint32_t, int>> anchors;
    wide.hud_grid.assign(std::size_t(Vdp1Wide::kHudGridW) * Vdp1Wide::kHudGridH, 255u);
    wide.replaced_boxes.clear();
    wide.inside_2d = 0;
    if (wide.hud == 0) {
        std::vector<Box> boxes;
        const NullEmit none;
        WideWalk<NullEmit> pass(vram, wide, none);
        pass.collect = &boxes;
        pass.run(max_commands);
        const int dx = std::max(wide.dot_x, 1);  // (the VDP2's boxes in the walk's VDP1 dots)
        for (std::size_t i = 0; i < wide.hud_boxes.size(); ++i) {
            const auto& b = wide.hud_boxes[i];
            const int layer = i < wide.hud_box_layers.size() ? wide.hud_box_layers[i] : -1;
            boxes.push_back({0x80000000u + std::uint32_t(i), b[0] / dx, b[1], b[2] / dx, b[3], layer});
        }
        anchors = anchor_elements(boxes, wide.width, wide.elements, wide.anchor_regions);
        // The VDP2 pieces' anchors into the grid the composition reads.
        constexpr int d = Vdp1Wide::kHudGridDot;
        for (const auto& [addr, mode] : anchors) {
            if (addr < 0x80000000u) continue;
            const auto& b = wide.hud_boxes[addr - 0x80000000u];
            for (int y = std::max(b[1], 0) / d; y <= std::min(b[3] / d, Vdp1Wide::kHudGridH - 1); ++y)
                for (int x = std::max(b[0], 0) / d; x <= std::min(b[2] / d, Vdp1Wide::kHudGridW - 1); ++x)
                    wide.hud_grid[std::size_t(y) * Vdp1Wide::kHudGridW + x] = std::uint32_t(mode);
        }
    }
    const ScaledEmit emit(scale);
    WideWalk<ScaledEmit> pass(vram, wide, emit);
    pass.anchors = &anchors;
    return pass.run(max_commands);
}

}  // namespace spe::gfx
