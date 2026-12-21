// The modern renderer's 3D pass (D0005 decision 8, enhanced mode only): the polygons the game projects, captured in
// camera space (src/game/wide.h), drawn as GPU triangles into the scaled VDP1 framebuffer of 16-bit VDP1 words
// (R16_UINT, the same words the VDP2 composition reads as the sprite layer) with a depth buffer.
// - Projection: the game's own (focal * X / depth from the view's centre, the local coordinates), on the host, with
//   the picture `native_size` dots wide (Hor+: the widescreen margin is in the centre `cx`). Clip space is linear in
//   the camera coordinates, so the GPU clips at the near plane and at the picture's edges: no 2D clipper, no cut
//   polygons, no seam at the old 4:3 edge. Within a model, shared vertices give bit-equal positions; between course
//   blocks and between the far road's thin rows the game leaves gaps under a dot, which the VDP1's inclusive edges
//   cover. Two passes: a backing pass draws every polygon grown by the dot square as the VDP1 covers it (vs_main),
//   then the exact pass draws them ungrown over it, the backing's depth counting as far (ps_main): the backing shows
//   only in the gaps (with the polygon's edge texels, as on the Saturn), and the exact pass keeps the texture's detail
//   and the true outlines elsewhere (the saw teeth the Saturn's fat rows draw into the far verges, which the 8x dot
//   path shows, are gone).
// - Depth: a per-pixel buffer of camera depth, tested and written in the game's draw order (rasterizer-ordered). A
//   polygon is drawn unless it lies behind the surface shown by more than `tolerance`. Within the tolerance the
//   game's order (painter, by depth buckets) decides as on the Saturn: the data relies on it (cars sit below the
//   course's coarse ground, shadows and gravel lie on or under it); beyond it depth decides, so the game's sorting
//   errors (one bucket key per polygon, intersecting models) go. A plain Z-buffer cannot test with one depth and keep
//   another, hence the ordered buffer.
// - Texture: the VDP1 maps the texture's corners to the command's A, B, C, D bilinearly (each row from the A-D edge to
//   the B-C edge). Here the same map is solved in camera space per pixel: the point on the polygon (perspective-
//   correct, interpolated by the GPU) is inverted through the bilinear patch of the four corners (inverse bilinear in
//   the plane the corners face). So textures are perspective-correct, a quad has no crease along its diagonal and a
//   triangle (two corners equal) keeps the VDP1's fan of rows. Texels are read from VDP1 VRAM as the VDP1 reads them
//   (vdp1.hlsl's rules: colour modes 0-5, transparent dot 0, end codes transparent), nearest.
// - Gouraud (colour calculation 4): the four corner values bilinear by the same (u, v), applied as vdp1.hlsl's shade.
// - Mesh: a checkerboard of output pixels (the sprite layer holds VDP1 words that the VDP2 resolves by palette,
//   priority and colour calculation, so it cannot hold a blend); at the output's size it reads as the 50% the VDP1's
//   dot checkerboard shows on a TV.

ByteAddressBuffer vram : register(t0);  // VDP1 VRAM, 512 KiB, big-endian

struct Poly {
    float4 corner[4];      // camera X, Y, depth, unused
    uint kind;             // 0 textured, 1 flat
    uint pmod, colr, srca;
    uint tex_w, tex_h, flip, gouraud_on;
    uint4 gouraud;         // RGB555 at A..D
    float focal, cx, cy, near_plane;
    int4 clip;             // inclusive rectangle, framebuffer pixels
    float bias;
    uint seen, anchor, order;
    int4 native_clip;
    float disc;            // a round cut-out's radius in half the patch (vdp1_list.h), 0 none
    uint shadow;           // the HD shadow's casters it receives (bit k: polys[caster_base + k]; shadow_level)
};
StructuredBuffer<Poly> polys : register(t1);

// Poly::seen bits (vdp1_list.h): drawn, a 2D command (no depth test or write), grown in every pass.
static const uint kPoly2D = 2u, kPolyGrow = 4u;

cbuffer Frame : register(b0) {
    float2 native_size;  // the picture in native (wide) dots
    uint fb_width;       // the framebuffer's width in pixels (the depth buffer's row)
    float tolerance;     // the game's order wins over depth within this (camera depth units)
    uint grow;           // 1: the backing pass (polygons grown as the VDP1's dots); 0: the exact pass over it
    uint frag_capacity;  // VDP1M_LISTS: the fragments `frags` holds
    uint counters;       // VDP1M_LISTS: the byte offset of the counters in `zbuf` (after the heads)
    uint caster_base;    // the HD shadow's casters: Poly records from here on (shadow_level)
};

// The HD car shadow (D0008 point 12, `[video] shadow = hd`): how dark the point `v` (camera space, as VsOut::view) of a
// course polygon is, 0..63, from the casters its `shadow` mask names; `vdx`, `vdy` the point's change across a pixel
// (taken by ps_main before any branch). A caster (renderer_d3d12.cpp prepare_polygons, game::wide::Caster) is
// kCasterRecords Poly records: the first's corner[0..2] the rows taking a camera-space point into the shadow model's own
// axes (units), corner[3] its footprint x0, x1, z0, z1, `focal` the height of its plane, `cx` its strength, `shadow`
// its quads' count; the next hold the model's quads, two a record (corner[2j] = A.xz, B.xz; corner[2j + 1] = C.xz,
// D.xz; counter-clockwise). The shadow falls along the car's own up axis, so it lies on the road under it, slope and
// kerb alike, and is drawn as the road's own colour darkened (no decal: nothing to clip or to fight the road's depth).
// Kamata's look (owner, 2026-12-21; Kamata's game shadow volume): the game's own shadow shape at one flat darkness,
// its edge crisp (anti-aliased over one pixel, no blur); a car's quads darken once, two cars' shadows compound.
static const float kShadowBelow = 1.0, kShadowAbove = 0.6;  // (game/wide.h)
static const uint kCasterRecords = 4u;                      // (gfx/vdp1_list.h)
static const float kShadowDark = 0.5;  // the share a shadow takes away (Kamata: the game's alpha 0x40 of 0x80)
// The share of a pixel (`pixel` wide, at p) a convex quad covers: the product of its edges' one-pixel ramps, so that on
// an edge two quads share their shares add up to the whole pixel, and to the outer edge's where the two meet it.
// `a`: A.xz, B.xz; `b`: C.xz, D.xz.
float quad_cover(float2 p, float4 a, float4 b, float pixel) {
    float2 c[4] = {a.xy, a.zw, b.xy, b.zw};
    float cover = 1.0;
    [unroll] for (uint k = 0u; k < 4u; ++k) {
        float2 e = c[(k + 1u) & 3u] - c[k];
        float len = length(e);
        // (outward: counter-clockwise)
        if (len > 1.0e-6) cover *= saturate(0.5 - dot(p - c[k], float2(e.y, -e.x)) / (len * pixel));
    }
    return cover;
}
uint shadow_level(uint mask, float3 v, float3 vdx, float3 vdy) {
    float keep = 1.0;
    [loop] while (mask != 0u) {
        uint k = firstbitlow(mask);
        mask &= mask - 1u;
        uint at = caster_base + k * kCasterRecords;
        Poly c = polys[at];
        float4 h = float4(v, 1.0);
        float3 l = float3(dot(c.corner[0], h), dot(c.corner[1], h), dot(c.corner[2], h));
        // A pixel's size in the shadow's axes (the rows are linear: the derivatives go through them unchanged).
        float2 lx = float2(dot(c.corner[0].xyz, vdx), dot(c.corner[2].xyz, vdx));
        float2 ly = float2(dot(c.corner[0].xyz, vdy), dot(c.corner[2].xyz, vdy));
        float pixel = max(sqrt(0.5 * (dot(lx, lx) + dot(ly, ly))), 1.0e-5);
        // Where the eye sees the game's plate: the point on the plate's plane along the ray from the eye (the camera's
        // origin, the rows' offsets) through this one. The plate can lie below the road (the attract's scripted cars:
        // 0.18 to 0.28 under it), and the game draws it over the road, so a low side shot shows it below the sill; laid
        // straight down instead it hid under the body (the owner, 2026-12-21). In a race the road is 0.02 over it.
        float3 eye = float3(c.corner[0].w, c.corner[1].w, c.corner[2].w);
        float down = eye.y - l.y;  // (either sign: the model's y may point down)
        float2 p = float2(l.x, l.z);
        float t = abs(down) > 1.0e-3 ? (eye.y - c.focal) / down : 0.0;
        if (t > 0.0) {
            t = min(t, 4.0);
            p = eye.xz + (p - eye.xz) * t;
            pixel *= t;
        }
        float4 fp = c.corner[3];
        if (p.x < fp.x - pixel || p.x > fp.y + pixel || p.y < fp.z - pixel || p.y > fp.w + pixel) continue;
        float a = 0.0;
        uint n = min(c.shadow, 2u * (kCasterRecords - 1u));
        [loop] for (uint j = 0u; j < n; ++j) {
            Poly r = polys[at + 1u + j / 2u];
            uint s = (j & 1u) * 2u;
            a += quad_cover(p, r.corner[s], r.corner[s + 1u], pixel);  // (summed: no light line between two quads)
        }
        a = saturate(a);
        float dy = l.y - c.focal;
        a *= 1.0 - smoothstep(0.6 * kShadowAbove, kShadowAbove, dy);
        a *= 1.0 - smoothstep(0.6 * kShadowBelow, kShadowBelow, -dy);
        keep *= 1.0 - kShadowDark * a * saturate(c.cx);
    }
    return uint((1.0 - keep) * 63.0 + 0.5);
}

#if defined(VDP1M_LISTS)
// The depth path without rasterizer-ordered views (D0005, `[video] depth = fallback`): the same test, replayed per pixel
// in the draw order the ROV keeps. ps_main appends each fragment that reaches the test to its pixel's list (`zbuf`: the
// heads, one uint per pixel, kEnd when empty; then the counters); ps_resolve sorts the pixel's fragments by draw order
// and runs the ROV path's test and write on them in that order, so it gives the same word (the same floats, compared
// the same way). Counters (uint at `counters`): +0 fragments appended (those past `frag_capacity` are dropped, and
// counted, so the host grows the buffer), +4 the most fragments of one pixel, +8 pixels sorted the slow way.
RWByteAddressBuffer zbuf : register(u0);
// Fragments of 16 bytes: the next of the pixel's list, the draw-order key, the camera depth, the word.
RWByteAddressBuffer frags : register(u1);
static const uint kEnd = 0xffffffffu;
#elif defined(VDP1M_NO_ROV)
// 2D commands only (no depth test): no rasterizer-ordered view, so it runs on any device. The 2D screens' quads and the
// 2D commands before a 3D model (draw_quads), in either depth path.
RWByteAddressBuffer zbuf : register(u0);
#else
// The depth buffer: one float per framebuffer pixel, the camera depth of the surface shown there (cleared far).
// Rasterizer-ordered, so each pixel's test and write run in the order the polygons are drawn (the game's).
RasterizerOrderedByteAddressBuffer zbuf : register(u0);
#endif

uint swap16(uint v) { return ((v & 0xffu) << 8) | ((v >> 8) & 0xffu); }
uint vram16(uint a) { a &= 0x7fffeu; uint w = vram.Load(a & ~3u); return swap16((a & 2u) != 0u ? (w >> 16) : (w & 0xffffu)); }
uint vram8(uint a) { a &= 0x7ffffu; return (vram.Load(a & ~3u) >> ((a & 3u) * 8u)) & 0xffu; }
bool bit(uint v, uint n) { return ((v >> n) & 1u) != 0u; }

#if defined(VDP1M_BILINEAR)
// Bilinear texture filtering (D0005, `[video] texture_filter = bilinear`, enhanced mode only). The word stays the
// nearest texel's (the VDP2 takes the attributes from it, and the shape). Beside it this pass resolves the sprite
// colour of each shown texel around the point as the VDP2 does (vdp2.hlsl sprite_dot and cram_color, with the VDP2
// registers and colour RAM read here), filters those colours, and writes the colour to a second target:
// 0x80000000 | MSB << 24 | RGB888 (bit 31 set: the VDP2 takes the colour from here). Zero where the word is not
// shown, which leaves the VDP2 to resolve the word as the nearest path does.
ByteAddressBuffer cram : register(t2);  // VDP2 colour RAM (big-endian halves, as the VDP2 reads it)
ByteAddressBuffer regs : register(t3);  // VDP2 registers
// The filter (renderer_d3d12.cpp FilterConstants): the most bilinear taps a pixel takes along its footprint (1:
// bilinear; `[video] anisotropy` with texture_filter = anisotropic), and flags: bit 0 the particles (dust, puffs:
// is_particle) filtered too (clear by default, owner 2026-12-04: dust stays nearest; SPE_DUST_FILTER=1); bit 1
// the cut-out edges dithered over a pixel (ps_main, the filtered shape; off unless SPE_EDGE_DITHER=1); bit 2 nearest
// textures (the pass drawn for the HD shadow alone: no colour, no filtered shape; shadow_level).
cbuffer Filter : register(b1) {
    uint max_taps;
    uint filter_flags;
};
uint bits(uint v, uint lo, uint n) { return (v >> lo) & ((1u << n) - 1u); }
uint vhalf(uint word, uint a) {  // the big-endian half-word at byte address a (vdp2.hlsl half_of)
    uint h = (a & 2u) != 0u ? (word >> 16) : (word & 0xffffu);
    return ((h & 0xffu) << 8) | ((h >> 8) & 0xffu);
}
uint vcram16(uint a) { a &= 0xffeu; return vhalf(cram.Load(a & ~3u), a); }
uint vreg(uint off) { return vhalf(regs.Load(off & ~3u), off); }
uint3 vexpand555(uint c) { return uint3(c & 31u, (c >> 5) & 31u, (c >> 10) & 31u) << 3; }
// The VDP2 registers a sprite dot's colour depends on, read once a pixel (not once a texel): SPCTL, RAMCTL's colour
// RAM mode, CRAOFB's sprite colour RAM offset, the sprite priorities PRISA..PRISD.
struct VState {
    uint spctl, cram_mode, craofb;
    uint4 pris;
    uint shift, priority_mask, colour_mask;
};
VState load_vstate() {
    VState s;
    s.spctl = vreg(0xe0u);
    uint type = s.spctl & 15u;
    s.shift = (type == 0u || type == 2u) ? 14u : (type <= 4u ? 13u : 12u);
    s.priority_mask = type == 2u ? 1u : ((type == 0u || type == 3u || type == 4u) ? 3u : 7u);
    s.colour_mask = type >= 7u ? 511u : ((type == 4u || type == 6u) ? 1023u : 2047u);
    s.cram_mode = bits(vreg(0x0e), 12, 2);
    s.craofb = bits(vreg(0xe6), 4, 3);
    s.pris = uint4(vreg(0xf0), vreg(0xf2), vreg(0xf4), vreg(0xf6));
    return s;
}
// vdp2.hlsl cram_color(): colour RAM entry `index` (RAMCTL.CRMD: 0 = 1024 x RGB555, 1 = 2048, 2 = 1024 x RGB888).
uint3 vcram_color(uint mode, uint index, out bool msb) {
    if (mode >= 2u) {
        uint a = (index & 0x3ffu) * 4u;
        uint hi = vcram16(a), lo = vcram16(a + 2u);
        msb = bit(hi, 15);
        return uint3(lo & 0xffu, lo >> 8, hi & 0xffu);
    }
    uint c = vcram16((index & (0x3ffu | (mode << 10))) * 2u);
    msb = bit(c, 15);
    return vexpand555(c);
}
// vdp2.hlsl sprite_dot(): the sprite dot of VDP1 word `w` (its colour and MSB as the VDP2 computes them). False when
// the VDP2 shows nothing for it: no word, colour code 0 (palette types), or priority 0. The window and the colour
// calculation are the composition's, not the colour's.
bool vdp_dot(VState s, uint w, out uint3 rgb, out bool msb) {
    rgb = uint3(0u, 0u, 0u);
    msb = false;
    if (w == 0u) return false;
    uint spctl = s.spctl;
    uint pr = 0u, dc = 0u;
    if (bit(spctl, 5) && bit(w, 15)) {
        rgb = vexpand555(w);
        msb = true;
    } else {
        // Decode the sprite layout once per state instead of branching per palette tap.
        pr = (w >> s.shift) & s.priority_mask;
        dc = w & s.colour_mask;
        if (dc == 0u) return false;
        rgb = vcram_color(s.cram_mode, (s.craofb << 8) + dc, msb);
    }
    uint prio = bits(s.pris[pr / 2u], (pr & 1u) * 8u, 3);
    return prio != 0u;
}
#endif

// vdp1.hlsl texel(): the texel's framebuffer word; false when transparent or an end code.
bool texel(Poly p, uint tx, uint ty, out uint word) {
    word = 0u;
    uint mode = (p.pmod >> 3) & 7u;
    bool spd = bit(p.pmod, 6), ecd = bit(p.pmod, 7);
    uint i = ty * p.tex_w + tx;
    bool ok = true;
    if (mode <= 1u) {
        uint b = vram8(p.srca + i / 2u);
        uint dot = (i & 1u) != 0u ? (b & 15u) : (b >> 4);
        if (dot == 15u && !ecd) ok = false;
        if (dot == 0u && !spd) ok = false;
        word = mode == 0u ? ((p.colr & 0xfff0u) | dot) : vram16(p.colr * 8u + dot * 2u);
    } else if (mode <= 4u) {
        uint dot = vram8(p.srca + i);
        if (dot == 255u && !ecd) ok = false;
        if (dot == 0u && !spd) ok = false;
        uint mask = mode == 2u ? 0x3fu : mode == 3u ? 0x7fu : 0xffu;
        word = (p.colr & ~mask & 0xffffu) | (dot & mask);
    } else {
        uint c = vram16(p.srca + i * 2u);
        if (c == 0x7fffu && !ecd) ok = false;
        if ((c & 0x8000u) == 0u && !spd) ok = false;
        word = c;
    }
    return ok;
}

// vdp1.hlsl shade(): each component plus (gouraud value - 16), clamped to 0..31.
uint shade(uint word, uint g) {
    uint r = word & 0x8000u;
    [unroll] for (uint c = 0u; c < 15u; c += 5u) {
        int v = int((word >> c) & 31u) + int((g >> c) & 31u) - 16;
        r |= uint(clamp(v, 0, 31)) << c;
    }
    return r;
}

struct VsOut {
    float4 pos : SV_Position;
    float3 view : VIEW;                 // camera space (interpolated perspective-correctly)
    nointerpolation uint poly : POLY;
};

// Each polygon is drawn as a 12-gon (vs_main): three points a corner (grow_offset), as a fan of 10 triangles from the
// first (30 vertices). Ungrown, a corner's points are the corner itself (the fan is then the quad).
static const uint kPointsPerCorner = 3u;
static const uint kPolyVertices = (4u * kPointsPerCorner - 2u) * 3u;

float cross2(float2 a, float2 b) { return a.x * b.y - a.y * b.x; }
static const float kGrowDots = 0.5;  // half the dot square the VDP1 covers around each point of a polygon

// The screen point of corner k (native dots from the view's centre, Y down).
float2 screen(Poly p, uint k) { float3 c = p.corner[k].xyz; return float2(p.focal * c.x / c.z, -p.focal * c.y / c.z); }

// The square's corner farthest along n (ties to +).
float2 support(float2 n) { return kGrowDots * float2(n.x >= 0.0 ? 1.0 : -1.0, n.y >= 0.0 ? 1.0 : -1.0); }

// How far point `role` of corner k moves (native dots, Y down) so that the 12-gon covers what the VDP1's dots do: the
// polygon grown by the dot square (Minkowski sum with [-kGrowDots, kGrowDots]^2). Each edge moves out to the square's
// corner farthest along its outward normal; corner k's point 0 ends the edge into it, point 2 starts the edge out of
// it, point 1 between them takes the square's corner along the bisector of the two normals (so a corner turning
// through two quadrants keeps the square's corner between). Edges of no length (a triangle's repeated corner) are
// skipped. No miter: a sharp corner reaches no farther than the square does (no spikes).
float2 grow_offset(Poly p, uint k, uint role) {
    float2 s[4];
    [unroll] for (uint i = 0u; i < 4u; ++i) s[i] = screen(p, i);
    float area = 0.0;
    [unroll] for (uint j = 0u; j < 4u; ++j) area += cross2(s[j], s[(j + 1u) & 3u]);
    if (abs(area) < 1e-6) return 0;
    float wind = area > 0.0 ? 1.0 : -1.0;
    // The edges into k (from the nearest distinct corner before it) and out of it (to the nearest distinct after it).
    float2 ein = 0, eout = 0;
    [unroll] for (uint b = 1u; b < 4u; ++b) {
        float2 ci = s[k] - s[(k + 4u - b) & 3u], co = s[(k + b) & 3u] - s[k];
        if (dot(ein, ein) == 0.0 && dot(ci, ci) > 1e-12) ein = ci;
        if (dot(eout, eout) == 0.0 && dot(co, co) > 1e-12) eout = co;
    }
    if (dot(ein, ein) == 0.0 || dot(eout, eout) == 0.0) return 0;
    float2 n1 = wind * normalize(float2(ein.y, -ein.x)), n2 = wind * normalize(float2(eout.y, -eout.x));
    float2 n = role == 0u ? n1 : role == 2u ? n2 : n1 + n2;
    if (role == 1u && dot(n, n) < 1e-12) n = n1;  // (a reversal: either side)
    return support(n);
}

VsOut vs_main(uint vid : SV_VertexID) {
    uint pi = vid / kPolyVertices;
    Poly p = polys[pi];
    uint t = (vid % kPolyVertices) / 3u, j = vid % 3u;
    uint f = j == 0u ? 0u : t + j;  // the 12-gon's point (fan from point 0)
    uint k = f / kPointsPerCorner;
    float3 v = p.corner[k].xyz;
    // The VDP1 draws a polygon's edges inclusive (every dot its lines touch), and the course relies on it: neighbouring
    // course blocks, transformed apart, and the far road's thin rows leave gaps under a dot that the Saturn covers.
    // Grow the polygon the same (grow_offset: each edge out by the dot square's reach), each point moved in camera
    // space at its own depth (so the interpolated point stays on the corner's ray and the texture's patch is clamped
    // at the edge, as the VDP1 repeats its edge texels). Not for polygons that cross the near plane (their screen
    // points are not defined; they lie at the camera, where a dot is many pixels anyway).
    // (Before 2026-12-03 each corner moved by the sign of its offset from the centroid on each axis: a thin strip that
    // slants across the screen, as the far road's rows do, had corners on its top edge moved down and was twisted,
    // leaving the sky and grass slivers of Practice 4800.)
    float zmin = min(min(p.corner[0].z, p.corner[1].z), min(p.corner[2].z, p.corner[3].z));
    if ((grow != 0u || (p.seen & kPolyGrow) != 0u) && zmin > p.near_plane) {
        float2 off = grow_offset(p, k, f % kPointsPerCorner);
        // Bits 8..15 hold the continuous coverage weight of edge-on panels.
        if (grow == 0u && (p.seen & kPoly2D) == 0u) off *= float((p.seen >> 8u) & 255u) / 255.0;
        v.x += off.x * v.z / p.focal;
        v.y -= off.y * v.z / p.focal;
    }
    VsOut o;
    // NDC x = 2 (cx + focal X / Z) / width - 1, y = 1 - 2 (cy - focal Y / Z) / height; times w = Z.
    float4 pos;
    pos.x = (2.0 / native_size.x) * (p.cx * v.z + p.focal * v.x) - v.z;
    pos.y = v.z - (2.0 / native_size.y) * (p.cy * v.z - p.focal * v.y);
    pos.z = p.near_plane * 0.5;  // clipped where Z < half the game's near plane (depth is the buffer's, below)
    pos.w = v.z;
    if (p.seen == 0u) pos = float4(0.0, 0.0, -1.0, 1.0);  // (its anchor is not in the shown list: clipped away)
    if (grow != 0u && (p.seen & kPoly2D) != 0u) pos = float4(0.0, 0.0, -1.0, 1.0);  // (2D commands: no backing)
    o.pos = pos;
    o.view = v;
    o.poly = pi;
    return o;
}

// (u, v) of point q on the bilinear patch a, b, c, d: q = a + (b - a) u + (d - a) v + (a - b + c - d) u v.
// (`precise` here and in patch_uv: the shader variants of the two depth paths must pick the same texel; without it a
// hardware driver may contract the arithmetic differently in each, and texel boundaries move between them; D0005,
// worker AM.)
float2 inv_bilinear(float2 q, float2 a, float2 b, float2 c, float2 d) {
    precise float2 e = b - a, f = d - a, g = a - b + c - d, h = q - a;
    precise float k2 = cross2(g, f);
    precise float k1 = cross2(e, f) + cross2(h, g);
    precise float k0 = cross2(h, e);
    precise float v;
    float scale = max(abs(k1), 1e-20);
    if (abs(k2) < 1e-6 * scale) {
        v = -k0 / k1;
    } else {
        // The roots in the stable form (no difference of near-equal terms): q = -(k1 + sign(k1) w) / 2, roots q / k2
        // and k0 / q. With the patch near a parallelogram (k2 small against k1) the textbook (-k1 +- w) / 2 k2 lost
        // most of the float's precision in the root that matters, and v came in steps of several texels' share: the
        // bilinear colour showed plateaus, on and off from picture to picture as k2 crossed the threshold above (the
        // owner's "wobbling" trees, 2026-12-13).
        precise float w = sqrt(max(k1 * k1 - 4.0 * k0 * k2, 0.0));
        precise float q = -0.5 * (k1 + (k1 >= 0.0 ? w : -w));
        precise float v1 = q / k2;
        precise float v2 = abs(q) > 1e-30 ? k0 / q : v1;
        // The root inside the patch, or nearest it for the grown edge (the other one lies far outside, or both are
        // equal).
        v = abs(v1 - 0.5) <= abs(v2 - 0.5) ? v1 : v2;
    }
    precise float2 den = e + g * v;
    precise float u = abs(den.x) >= abs(den.y) ? (h.x - f.x * v) / den.x : (h.y - f.y * v) / den.y;
    return saturate(float2(u, v));
}

float2 local_uv(Poly p, float3 q) {
    float3 a = p.corner[0].xyz, b = p.corner[1].xyz, c = p.corner[2].xyz, d = p.corner[3].xyz;
    // The plane the corners face: drop the axis of the normal's largest component.
    precise float3 n = abs(cross(c - a, d - b));
    if (n.x >= n.y && n.x >= n.z) return inv_bilinear(q.yz - a.yz, 0, b.yz - a.yz, c.yz - a.yz, d.yz - a.yz);
    if (n.y >= n.z) return inv_bilinear(q.xz - a.xz, 0, b.xz - a.xz, c.xz - a.xz, d.xz - a.xz);
    return inv_bilinear(q.xy - a.xy, 0, b.xy - a.xy, c.xy - a.xy, d.xy - a.xy);
}

float2 patch_uv(Poly p, float3 q) {
    float2 uv = local_uv(p, q);
    uint tile = p.flip >> 2u;
    if (tile == 0u) return uv;
    uint quadrant = tile - 1u;
    return (uv + float2(quadrant & 1u, quadrant >> 1u)) * 0.5;
}

// Dust against the cars (D0005 "dust in the car", worker AM). Particles are the dust and puff cards (Poly::corner[1].w
// = 1; spectators and the other sprite cards are not); solid car parts are a race car's body, extra and wheels
// (corner[2].w = 1; not its shadow). Between a particle and a solid car part the test is plain depth both ways, with
// the particle as the far half of the ball it shows: radius `bias` (the card's half size) about the card's centre, at
// the card's normalised radius r (an ellipse on a card that is not square) the depth z + bias * sqrt(1 - r^2), the
// plane at the rim. So a car surface anywhere inside the ball hides the dust behind it (the specks over the windows
// and the black interior go, which the game's draw order and the 2-unit window let through), the dust truly in front
// of the car shows over the body and the windows alike, and the ball's rim fades into the body instead of a straight
// cut. Everything else is tested as before (a sprite card at its near side z - bias, the order window): against the
// ground and the course a near-half ball would cut clouds in arcs. The sphere factor sqrt(1 - r^2) is quantised to 16
// bits (`sphere_q`) so the fallback can carry it in its fragment's word (high half) and both paths compute the same.
// The depth buffer tags its depth in the float's two lowest bits (1 particle, 2 solid car part, 3 ground); every
// depth is stored and compared with them clear (`quantise`), so equal depths stay equal.
// Body panels are submitted in fixed model order. Allow only a small, bounded
// coplanar tolerance. Dark paint and tyres must not bypass depth against other cars.
static const float kCarWindow = 1.0 / 4096.0;
bool is_particle(Poly p) { return p.corner[1].w > 0.0; }
bool is_solid(Poly p) { return p.corner[2].w != 0.0; }
// Store a bounded depth ratio for ground only. A fixed z offset cannot
// protect a distant tyre at grazing incidence. Both orders compare the
// same quantised road depth and encoded ratio; panels retain full precision.
uint ground_step(float fraction) { return uint(clamp(fraction * 64.0 / (1.0 + fraction) + 0.5, 0.0, 63.0)); }
float ground_limit(float z, uint step) {
    return z + clamp(z * (float(step) / (64.0 - float(step))), 0.75, 48.0);
}
float quantise(float z) { return asfloat(asuint(z) & ~3u); }
uint sphere_q(float2 uv) {
    float2 d = uv * 2.0 - 1.0;
    return uint(sqrt(saturate(1.0 - dot(d, d))) * 65535.0 + 0.5);
}

// One fragment's depth test and write, the same in both depth paths: `z` its depth (quantised), `bias` its Poly's,
// `q` a particle's sphere factor (sphere_q), `stored` the pixel's (3e38 far, negative from the backing pass, the tags
// in bits 0-1). False when hidden; else `stored` takes the fragment's depth and tags.
bool depth_pass(float z, float bias, bool part, bool solid, float contact, uint q, bool backing, inout uint stored) {
    bool ground = contact > 0.0;
    uint step = ground ? ground_step(contact) : 0u;
    float s = asfloat(stored & ((stored & 3u) == 3u ? ~255u : ~3u));
    uint tags = stored & 3u;  // 0 none, 1 a particle, 2 a solid car part, 3 ground
    // The backing pass stores its depth negated: the exact pass draws over it as over nothing (far), the backing pass
    // tests against its magnitude.
    if (backing) s = abs(s);
    else if (s < 0.0) s = 3.0e38;
    if (s >= 1.0e38) tags = 0u;
    float zfar = z + bias * (float(q) * (1.0 / 65535.0));  // (a particle's far half)
    bool hidden;
    if (part && tags == 2u) hidden = zfar > s;        // dust against a car part: plain, the ball's far half
    else if (solid && tags == 1u) hidden = z > s;     // a car part against dust (stored at its far half): plain
    else if (solid && tags == 2u) hidden = z > s + min(min(tolerance, 0.003), s * kCarWindow);
    // Coarse road triangles can cut across the suspension contact plane.
    // Allow a short overlap in either draw order, keeping true depth in
    // the buffer so neither other cars nor walls inherit the allowance.
    else if (solid && tags == 3u) hidden = z > ground_limit(s, (stored >> 2u) & 63u);
    else if (ground && tags == 2u) hidden = ground_limit(asfloat(asuint(z) & ~255u), step) >= s;
    else if (solid || tags == 2u) hidden = z - bias > s;
    else hidden = z - bias > s + tolerance;           // as before: the near side, the game's order within tolerance
    if (hidden) return false;
    uint u = part ? (asuint(quantise(zfar)) | 1u) : asuint(z) | (solid ? 2u : 0u);
    if (ground) u = (asuint(z) & ~255u) | (step << 2u) | 3u;
    stored = backing ? (u | 0x80000000u) : u;
    return true;
}

uint gouraud_at(Poly p, float2 uv) {
    uint g = 0u;
    [unroll] for (uint c = 0u; c < 15u; c += 5u) {
        float ga = float((p.gouraud.x >> c) & 31u), gb = float((p.gouraud.y >> c) & 31u);
        float gc = float((p.gouraud.z >> c) & 31u), gd = float((p.gouraud.w >> c) & 31u);
        float v = lerp(lerp(ga, gd, uv.y), lerp(gb, gc, uv.y), uv.x);
        g |= uint(clamp(v + 0.5, 0.0, 31.0)) << c;
    }
    return g;
}

#if defined(VDP1M_BILINEAR)
// The bilinear colour of the point (D0005): the shown texels of the 2 x 2 around it, filtered by the point's fraction
// as RGB888 (each texel's colour as vdp_dot gives it, shaded as its word is). Only texels whose sprite dot the VDP2
// would show count, so a transparent texel adds no dark edge. `word` is the nearest texel's (shaded): where that one
// is not shown the colour is 0 (the composition shows nothing there, as the nearest path does).
// The pixel's footprint in texels (anisotropic filter): the texel point's screen derivatives. ps_main takes them first,
// before its discards (a discarded lane leaves its quad's derivatives undefined). At a polygon's edge the helper lanes'
// points are clamped to the patch, which can shorten the footprint (then fewer taps: bilinear at worst).
// Bilinear (max_taps 1, a uniform branch) skips it.
void texel_footprint(Poly p, float2 uv, out float2 tdx, out float2 tdy) {
    tdx = float2(0.0, 0.0);
    tdy = float2(0.0, 0.0);
    if (max_taps > 1u && grow == 0u) {
        float2 t = uv * float2(float(p.tex_w), float(p.tex_h));
        tdx = ddx_fine(t);
        tdy = ddy_fine(t);
    }
}

// The filtered shape's tap (D0005 "props that wiggle", worker AM): at texel point t, the 2 x 2 texels around it with
// their bilinear weights. `cov` sums the weights of the opaque texels (texel(): the VDP1's transparency rule, as the
// nearest shape uses), `best` is the word (unshaded) of the opaque texel of most weight; acc and ws as bi_tap (the
// texels the VDP2 shows, shaded).
struct Tap {
    float3 acc;
    float ws, cov;
    uint best;
};
Tap shape_tap(Poly p, VState s, float2 t, bool gour, uint g) {
    Tap r;
    r.acc = float3(0.0, 0.0, 0.0);
    r.ws = 0.0;
    r.cov = 0.0;
    r.best = 0u;
    float bestw = -1.0;
    float fx = t.x - 0.5, fy = t.y - 0.5;
    float x0 = floor(fx), y0 = floor(fy);
    float ax = fx - x0, ay = fy - y0;
    [unroll] for (uint dy = 0u; dy < 2u; ++dy) {
        [unroll] for (uint dx = 0u; dx < 2u; ++dx) {
            float wgt = (dx == 0u ? 1.0 - ax : ax) * (dy == 0u ? 1.0 - ay : ay);
            int sx = clamp(int(x0) + int(dx), 0, int(max(p.tex_w, 1u)) - 1);
            int sy = clamp(int(y0) + int(dy), 0, int(max(p.tex_h, 1u)) - 1);
            uint tx = uint(sx), ty = uint(sy);
            if (bit(p.flip, 0)) tx = p.tex_w - 1u - tx;
            if (bit(p.flip, 1)) ty = p.tex_h - 1u - ty;
            uint nw;
            if (!texel(p, tx, ty, nw)) continue;
            r.cov += wgt;
            if (wgt > bestw) {
                bestw = wgt;
                r.best = nw;
            }
            if (gour && bit(nw, 15)) nw = shade(nw, g);
            uint3 c;
            bool m;
            if (!vdp_dot(s, nw, c, m)) continue;
            r.acc += wgt * float3(c);
            r.ws += wgt;
        }
    }
    return r;
}

// One bilinear tap at texel point t (texel centres at n + 0.5): the shown texels of the 2 x 2 around it, weighted by the
// point's fraction, added to acc and ws.
void bi_tap(Poly p, VState s, float2 t, bool gour, uint g, inout float3 acc, inout float ws) {
    float fx = t.x - 0.5, fy = t.y - 0.5;
    float x0 = floor(fx), y0 = floor(fy);
    float ax = fx - x0, ay = fy - y0;
    [unroll] for (uint dy = 0u; dy < 2u; ++dy) {
        [unroll] for (uint dx = 0u; dx < 2u; ++dx) {
            float wgt = (dx == 0u ? 1.0 - ax : ax) * (dy == 0u ? 1.0 - ay : ay);
            int sx = clamp(int(x0) + int(dx), 0, int(max(p.tex_w, 1u)) - 1);
            int sy = clamp(int(y0) + int(dy), 0, int(max(p.tex_h, 1u)) - 1);
            uint tx = uint(sx), ty = uint(sy);
            if (bit(p.flip, 0)) tx = p.tex_w - 1u - tx;
            if (bit(p.flip, 1)) ty = p.tex_h - 1u - ty;
            uint nw;
            if (!texel(p, tx, ty, nw)) continue;
            if (gour && bit(nw, 15)) nw = shade(nw, g);
            uint3 c;
            bool m;
            if (!vdp_dot(s, nw, c, m)) continue;
            acc += wgt * float3(c);
            ws += wgt;
        }
    }
}

// The filtered colour of the point (D0005): one bilinear tap at the point (bilinear), or with the anisotropic filter
// (max_taps > 1) N taps spread evenly along the footprint's major axis where the footprint is longer than a texel and
// longer than wide: N = ceil(major / max(minor, 1)), at most max_taps, so the taps lie about a texel or a minor width
// apart. No mip maps exist for VDP1 textures (VRAM words, palettes resolved per pixel), so the minor axis keeps one
// tap: where a pixel's footprint is more than a texel wide both ways the texture still aliases (at 4K and at the Deck's
// size only in the last native rows before the horizon). Where the footprint is under a texel (N = 1) the result is
// the bilinear one, bit for bit. The backing pass (grow) takes one tap: its colour shows only in sub-dot gaps.
// Particles (is_particle: dust, puffs) are filtered unless filter_flags bit 0 is clear (then 0: the VDP2 resolves the
// nearest word, as the nearest filter does). Other sprite cards (spectators) are filtered (D0005, worker AM).
// `centre`: the filtered shape's tap at the point when ps_main took it (`tapped`), reused as the bilinear tap.
uint bi_colour(Poly p, float2 uv, uint word, float2 tdx, float2 tdy, Tap centre, bool tapped) {
    if ((filter_flags & 4u) != 0u || (is_particle(p) && (filter_flags & 1u) == 0u)) return 0u;
    VState s = load_vstate();
    uint3 nrgb;
    bool nmsb;
    if (!vdp_dot(s, word, nrgb, nmsb)) return 0u;
    bool gour = (p.pmod & 7u) == 4u && p.gouraud_on != 0u;
    uint g = gour ? gouraud_at(p, uv) : 0u;
    float2 t = float2(uv.x * float(p.tex_w), uv.y * float(p.tex_h));
    float3 acc = float3(0.0, 0.0, 0.0);
    float ws = 0.0;
    float lx = length(tdx), ly = length(tdy);
    float lmax = max(lx, ly), lmin = min(lx, ly);
    uint n = 1u;
    if (max_taps > 1u && grow == 0u && lmax > 1.0) n = min(max_taps, uint(ceil(lmax / max(lmin, 1.0))));
    if (n <= 1u) {
        if (tapped) {
            acc = centre.acc;
            ws = centre.ws;
        } else {
            bi_tap(p, s, t, gour, g, acc, ws);
        }
    } else {
        float2 axis = lx >= ly ? tdx : tdy;
        for (uint k = 0u; k < n; ++k) bi_tap(p, s, t + axis * ((float(k) + 0.5) / float(n) - 0.5), gour, g, acc, ws);
    }
    if (ws <= 0.0) return 0u;
    uint3 o = uint3(clamp(acc / ws + 0.5, float3(0.0, 0.0, 0.0), float3(255.0, 255.0, 255.0)));
    return 0x80000000u | (nmsb ? 0x01000000u : 0u) | (o.r << 16) | (o.g << 8) | o.b;
}

// The two targets of the bilinear pass: the word (R16_UINT) and the colour (R32_UINT, bi_colour).
struct PsOut {
    uint word : SV_Target0;
    uint col : SV_Target1;
};
PsOut make_out(uint word, uint col) {
    PsOut o;
    o.word = word;
    o.col = col;
    return o;
}
#define PS_RESULT PsOut
#define PS_SEMANTIC
#define PS_OUT(w, c) make_out((w), (c))
#else
#define PS_RESULT uint
#define PS_SEMANTIC : SV_Target
#define PS_OUT(w, c) (w)
#endif

#if defined(VDP1M_LISTS)
PS_RESULT ps_main(VsOut i, uint prim : SV_PrimitiveID) PS_SEMANTIC {
#else
#if defined(VDP1M_GAPS)
// The gap pass (renderer_d3d12.cpp): its depth test against the exact coverage runs first, so a covered pixel is never
// shaded here.
[earlydepthstencil]
#endif
PS_RESULT ps_main(VsOut i) PS_SEMANTIC {
#endif
    Poly p = polys[i.poly];
#if defined(VDP1M_BILINEAR)
    float2 uv = patch_uv(p, i.view);
    float2 tdx, tdy;
    texel_footprint(p, uv, tdx, tdy);  // (before the discards: bi_colour's footprint)
    // The filtered shape's tap (below), and its coverage's change across a pixel, also taken before the discards.
    // (filter_flags bit 2: nearest textures, the pass drawn for the HD shadow alone: neither tap nor filtered shape)
    bool tapped = p.kind == 0u && (p.seen & kPoly2D) == 0u && !is_particle(p) && (filter_flags & 4u) == 0u;
    Tap centre = (Tap)0;
    if (tapped) {
        bool gour = (p.pmod & 7u) == 4u && p.gouraud_on != 0u;
        centre = shape_tap(p, load_vstate(), uv * float2(float(p.tex_w), float(p.tex_h)), gour,
                           gour ? gouraud_at(p, uv) : 0u);
    }
    float cov_fw = abs(ddx_fine(centre.cov)) + abs(ddy_fine(centre.cov));
    // (the point's change across a pixel for the HD shadow's edge, shadow_level: before the discards too)
    float3 view_dx = ddx_fine(i.view), view_dy = ddy_fine(i.view);
#endif
    int2 px = int2(i.pos.xy);
    if (any(px < p.clip.xy) || any(px > p.clip.zw)) discard;
    if (bit(p.pmod, 8) && ((px.x ^ px.y) & 1) != 0) discard;  // mesh
    // A far course piece fading into the painted backdrop (corner[3].w: the share left out; game/far.cpp): a 4 x 4
    // ordered dither at the output pixel, before any depth work, so both depth paths drop the same pixels.
    if (p.corner[3].w > 0.0) {
        static const uint kBayer[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        if ((float(kBayer[(uint(px.y) & 3u) * 4u + (uint(px.x) & 3u)]) + 0.5) / 16.0 < p.corner[3].w) discard;
    }
#if !defined(VDP1M_BILINEAR)
    float2 uv = patch_uv(p, i.view);
#endif
    // A round cut-out (a car wheel's side square, owner 2026-12-13: "truly round"): an exact circle in texture space,
    // in place of the tyre texture's texel edge; every texel inside it is opaque (game/far.cpp round_wheel).
    if (p.disc > 0.0 && dot(uv * 2.0 - 1.0, uv * 2.0 - 1.0) > p.disc * p.disc) discard;
    uint word = p.colr;
    if (p.kind == 0u) {
        uint tx = min(uint(uv.x * float(p.tex_w)), max(p.tex_w, 1u) - 1u);
        uint ty = min(uint(uv.y * float(p.tex_h)), max(p.tex_h, 1u) - 1u);
        if (bit(p.flip, 0)) tx = p.tex_w - 1u - tx;
        if (bit(p.flip, 1)) ty = p.tex_h - 1u - ty;
        bool opaque = texel(p, tx, ty, word);
#if defined(VDP1M_BILINEAR)
        // The filtered shape (D0005 "props that wiggle", worker AM): a textured 3D polygon's outline is where the
        // bilinear coverage of its opaque texels reaches one half, not where the nearest texel is opaque, so a
        // cut-out's edge moves smoothly with the polygon instead of snapping from texel to texel. Where the nearest
        // texel is transparent and the coverage passes, the word (attributes, priority) is the opaque texel's of most
        // weight. Both passes (the backing pass's grown edges too) and both depth paths take this shape. Not for 2D
        // commands, nor for particles (dust keeps the nearest shape, owner 2026-12-04).
        // With the edge dither (filter_flags bit 1) the half-coverage line is softened over one output pixel: the
        // pixel's share of the edge (the coverage's distance from one half over its change across a pixel) is drawn
        // as a 4 x 4 ordered dither, which at the output's size reads as an anti-aliased edge and lets the outline
        // move by fractions of a pixel. The word layer cannot hold a blend (D0005, mesh), hence a dither.
        if (tapped) {
            bool shown = centre.cov >= 0.5;
            if ((filter_flags & 2u) != 0u) {
                static const float kBayer[16] = {0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0,
                                                 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0};
                float a = saturate((centre.cov - 0.5) / max(cov_fw, 1.0e-4) + 0.5);
                shown = a > (kBayer[(uint(px.y) & 3u) * 4u + (uint(px.x) & 3u)] + 0.5) / 16.0;
            }
            if (!shown) discard;
            if (!opaque) word = centre.best;
            opaque = true;
        }
#endif
        if (!opaque) discard;
    }
    if ((p.pmod & 7u) == 4u && p.gouraud_on != 0u && bit(word, 15)) word = shade(word, gouraud_at(p, uv));
#if defined(VDP1M_BILINEAR)
    // The colour before any depth access (the ordered section stays short). 2D commands and flat polygons: none.
    uint col = (p.kind == 0u && (p.seen & kPoly2D) == 0u) ? bi_colour(p, uv, word, tdx, tdy, centre, tapped) : 0u;
    // The HD shadow's share (shadow_level) in bits 25-30 (vdp2.hlsl sprite_dot darkens the dot by it).
    if (p.shadow != 0u && (p.seen & kPoly2D) == 0u)
        col |= min(shadow_level(p.shadow, i.view, view_dx, view_dy), 63u) << 25;
#else
    uint col = 0u;
#endif
#if defined(VDP1M_LISTS)
    // The fragment joins its pixel's list; ps_resolve tests it. Its key is its place in the draw order the ROV keeps:
    // the exact pass after the backing pass (bit 31), then the polygon, then the triangle of its fan (each draw starts
    // at a polygon, so SV_PrimitiveID % 10 is it): unique in a pixel, as two triangles of one fan may overlap.
    uint key = (grow != 0u ? 0u : 0x80000000u) | (i.poly * (kPolyVertices / 3u) + prim % (kPolyVertices / 3u));
    // Its depth quantised, and a particle's sphere factor in the word's high half (depth_pass).
    uint q = is_particle(p) ? sphere_q(uv) : 0u;
    uint idx;
    zbuf.InterlockedAdd(counters, 1u, idx);
    if (idx < frag_capacity) {
        uint prev;
        zbuf.InterlockedExchange((uint(px.y) * fb_width + uint(px.x)) * 4u, idx, prev);
        frags.Store4(idx * 16u, uint4(prev, key, asuint(quantise(i.view.z)), word | (q << 16)));
#if defined(VDP1M_BILINEAR)
        frags.Store(frag_capacity * 16u + idx * 4u, col);  // (the colour: after the fragments, 4 bytes each)
#endif
    }
    return PS_OUT(word, col);  // (the pipeline writes no colour: ps_resolve does)
#else
    if ((p.seen & kPoly2D) != 0u) return PS_OUT(word, 0u);  // a 2D command (walk_vdp1_list_quads): in list order, no depth
    // Depth: drawn unless it lies behind what the pixel shows by more than the tolerance; then it is what it shows.
    uint at = (uint(px.y) * fb_width + uint(px.x)) * 4u;
    // A sprite model's card (bias: its half size) is tested at its near side, as the ball of dust it shows; dust
    // against a car by the ball's far half (depth_pass).
    bool part = is_particle(p);
    uint q = part ? sphere_q(uv) : 0u;
    uint stored = zbuf.Load(at);
    if (!depth_pass(quantise(i.view.z), p.bias, part, is_solid(p), -p.corner[1].w, q, grow != 0u, stored))
        discard;
    zbuf.Store(at, stored);
    return PS_OUT(word, col);
#endif
}

// The depth buffer's clear: a triangle over the framebuffer, every pixel far (its colour is not written).
float4 vs_clear(uint vid : SV_VertexID) : SV_Position {
    float2 uv = float2((vid << 1) & 2u, vid & 2u);
    return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}
uint ps_clear(float4 pos : SV_Position) : SV_Target {
#if defined(VDP1M_LISTS)
    // Every list empty; the first pixel clears the counters.
    zbuf.Store((uint(pos.y) * fb_width + uint(pos.x)) * 4u, kEnd);
    if (uint(pos.x) == 0u && uint(pos.y) == 0u) zbuf.Store4(counters, uint4(0u, 0u, 0u, 0u));
#else
    zbuf.Store((uint(pos.y) * fb_width + uint(pos.x)) * 4u, asuint(3.0e38));
#endif
    return 0u;
}

#if defined(VDP1M_LISTS)
// The pixel's fragments are sorted in a local array up to this many (else the slow path: the list walked once a
// fragment, each time for the next key).
static const uint kSortLocal = 16u;

// The ROV path's test and write (ps_main above) on one fragment, in draw order: `shown` is the pixel's stored depth
// (as the ROV path's buffer holds it: 3e38 far, negative from the backing pass, a particle's tag), `word` the colour
// it shows.
void replay(uint4 f, uint fcol, inout uint shown, inout uint word, inout uint ocol, inout bool drawn) {
    uint pi = (f.y & 0x7fffffffu) / (kPolyVertices / 3u);
    uint seen = polys[pi].seen;
    if ((seen & kPoly2D) != 0u) {  // a 2D command: no depth
        word = f.w;
        ocol = fcol;
        drawn = true;
        return;
    }
    bool backing = (f.y & 0x80000000u) == 0u;
    // The fragment's quantised depth, and a particle's sphere factor in the word's high half (ps_main).
    Poly p = polys[pi];
    if (!depth_pass(asfloat(f.z), p.bias, is_particle(p), is_solid(p), -p.corner[1].w, f.w >> 16,
                    backing, shown))
        return;
    word = f.w & 0xffffu;
    ocol = fcol;
    drawn = true;
}

// The bilinear colour of fragment `id` (ps_main stored it after the fragments).
uint frag_col(uint id) {
#if defined(VDP1M_BILINEAR)
    return frags.Load(frag_capacity * 16u + id * 4u);
#else
    return 0u;
#endif
}

PS_RESULT ps_resolve(float4 pos : SV_Position) PS_SEMANTIC {
    // Only pixels of the framebuffer have a list. The triangle is shaded in 2 x 2 quads, so with an odd framebuffer
    // height (or width) the last quads carry helper lanes one row (or column) past it; they run loads too, and a head
    // read there lies past the heads (the counters, then past the buffer's end: no bounds check on a root view). Such a
    // read faulted on the GPU (the device hung) or made WARP drop the whole list (a black picture, no fragments counted),
    // at 1080 lines (a 1235-line framebuffer; D0005 "the fallback's empty pictures"). Those lanes load nothing.
    uint at = (uint(pos.y) * fb_width + uint(pos.x)) * 4u;
    uint head = kEnd;
    if (uint(pos.x) < fb_width && at < counters) head = zbuf.Load(at);
    if (head == kEnd) discard;
    // Gather: the list runs newest first, so the keys are kept in descending order (mostly an append at the end).
    uint keys[kSortLocal], ids[kSortLocal];
    uint n = 0u;
    for (uint f = head; f != kEnd;) {
        uint2 nk = frags.Load2(f * 16u);
        if (n < kSortLocal) {
            uint j = n;
            while (j > 0u && keys[j - 1u] < nk.y) {
                keys[j] = keys[j - 1u];
                ids[j] = ids[j - 1u];
                --j;
            }
            keys[j] = nk.y;
            ids[j] = f;
        }
        ++n;
        f = nk.x;
    }
    zbuf.InterlockedMax(counters + 4u, n);
    uint shown = asuint(3.0e38);
    uint word = 0u, ocol = 0u;
    bool drawn = false;
    if (n <= kSortLocal) {
        for (uint k = n; k > 0u; --k) {
            uint id = ids[k - 1u];
            replay(frags.Load4(id * 16u), frag_col(id), shown, word, ocol, drawn);
        }
    } else {
        // More than the array holds: each next fragment found by a walk of the list (keys are unique in a pixel).
        zbuf.InterlockedAdd(counters + 8u, 1u);
        uint last = 0u;
        for (uint step = 0u; step < n; ++step) {
            uint best = kEnd, best_key = 0xffffffffu;
            for (uint g = head; g != kEnd;) {
                uint2 nk = frags.Load2(g * 16u);
                if ((step == 0u || nk.y > last) && nk.y <= best_key) {
                    best_key = nk.y;
                    best = g;
                }
                g = nk.x;
            }
            last = best_key;
            replay(frags.Load4(best * 16u), frag_col(best), shown, word, ocol, drawn);
        }
    }
    if (!drawn) discard;
    return PS_OUT(word, ocol);
}
#endif
