// VDP1 drawing into the 512 x 256 framebuffer of 16-bit VDP1 words (R16_UINT), dot by dot as the VDP1 draws
// them (D0002; rules measured on the oracle, tools/oracle/vdp1model.py). The CPU walks the command list and each
// command's edges into lines (src/gfx/vdp1_list.cpp); here every instance is a chunk of kChunkSteps steps of one
// line, and every step draws two dots, each one triangle covering exactly one pixel centre: first the extra dot
// that keeps the line free of holes (when the minor axis moves), then the step's own dot. Direct3D keeps the
// order of primitives per pixel, so later lines and commands overwrite earlier ones as on the VDP1.
// The vertex shader decides everything (position, clipping, mesh, texel, transparency); a dot that is not drawn
// becomes a degenerate triangle. Integer arithmetic only, so WARP and hardware adapters agree.
// Colour calculation: replace and gouraud (mode 4, on RGB dots; the menus' 3D previews use it). Half-luminance,
// half-transparency, shadow and end codes are not modelled (end codes are transparent).

ByteAddressBuffer vram : register(t0);  // VDP1 VRAM, 512 KiB, big-endian

struct Prim {
    uint kind;             // 0 sprite (textured), 1 polygon (flat), 2 line command (flat, no extra dots)
    uint pmod;             // CMDPMOD
    uint colr;             // CMDCOLR
    uint srca;             // texture address (bytes)
    uint tex_w, tex_h;     // texture size in dots
    uint flip;             // bit 0 horizontal, bit 1 vertical
    uint pad0;
    int4 sys_clip;         // inclusive rectangle
    int4 user_clip;        // inclusive rectangle
};
StructuredBuffer<Prim> prims : register(t1);

struct Line {
    int x0, y0, x1, y1;
    uint prim;
    uint ty;               // texture row (flip applied)
    uint g0, g1;           // gouraud values (RGB555) at the line's start and end
};
StructuredBuffer<Line> lines : register(t2);

struct Chunk {
    uint line_index, first_step;  // ("line" is an HLSL keyword)
};
StructuredBuffer<Chunk> chunks : register(t3);

#ifdef VDP1_SCALED
// Scaled drawing (D0005; baked as separate entries, the native shader is unchanged): the framebuffer is fb_size dots
// (src/gfx/vdp1_list.h Vdp1Scale), the list already in scaled dots, texels sampled at the centre of each dot's share.
cbuffer Scaled : register(b0) {
    int2 fb_size;
    uint2 scaled_pad;
};
#endif

static const uint kChunkSteps = 8;  // vdp1_list.h kVdp1ChunkSteps; 2 dots per step, 3 vertices per dot
static const uint kEos = 0;         // FBCR.EOS: high-speed shrink takes the even texels

uint swap16(uint v) { return ((v & 0xffu) << 8) | ((v >> 8) & 0xffu); }
uint vram16(uint a) { a &= 0x7fffeu; uint w = vram.Load(a & ~3u); return swap16((a & 2u) != 0u ? (w >> 16) : (w & 0xffffu)); }
uint vram8(uint a) { a &= 0x7ffffu; return (vram.Load(a & ~3u) >> ((a & 3u) * 8u)) & 0xffu; }
bool bit(uint v, uint n) { return ((v >> n) & 1u) != 0u; }

// vdp1_list.cpp vdp1_texel: dot i of count over size texels.
uint texel_of(uint i, uint count, uint size) {
    if (count >= size) {
        uint n = count - 1u;
        return n == 0u ? 0u : (2u * i * (size - 1u) + n - 1u) / (2u * n);
    }
    return ((2u * i + 1u) * size) / (2u * count);
}

// The texel's framebuffer word; false when transparent or an end code.
bool texel(Prim p, uint tx, uint ty, out uint word) {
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

struct VsOut {
    float4 pos : SV_Position;
    nointerpolation uint word : WORD;
};

// vdp1_list.cpp vdp1_gouraud_step: the gouraud value at step i of n, per 5-bit component.
uint gouraud_step(uint g0, uint g1, int i, int n) {
    uint g = 0u;
    uint count = uint(max(n, 0)) + 1u;
    [unroll] for (uint c = 0u; c < 15u; c += 5u) {
        uint a = (g0 >> c) & 31u, b = (g1 >> c) & 31u;
        uint v = b >= a ? a + texel_of(uint(i), count, b - a + 1u) : b + texel_of(count - 1u - uint(i), count, a - b + 1u);
        g |= v << c;
    }
    return g;
}

// Gouraud shading of an RGB word: each component plus (gouraud value - 16), clamped to 0..31.
uint shade(uint word, uint g) {
    uint r = word & 0x8000u;
    [unroll] for (uint c = 0u; c < 15u; c += 5u) {
        int v = int((word >> c) & 31u) + int((g >> c) & 31u) - 16;
        r |= uint(clamp(v, 0, 31)) << c;
    }
    return r;
}

// Minor-axis offset after s steps of a line a major by b minor dots, ties toward the start.
int minor_of(int s, int a, int b) { return a == 0 ? 0 : (2 * b * s + a - 1) / (2 * a); }

static const uint kRectChunk = 0xffffffffu;  // vdp1_list.h kVdp1RectChunk

VsOut vs_main(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    Chunk ch = chunks[iid];
    Line l = lines[ch.line_index];
    Prim p = prims[l.prim];
    uint dot = vid / 3u, corner = vid % 3u;
    if (ch.first_step == kRectChunk) {
        // A flat rectangle, clipped on the CPU (vdp1_list.cpp ScaledEmit::flat_rect): two triangles over the pixel
        // centres of (x0, y0)-(x1, y1); the chunk's other vertices draw nothing.
        float2 lo = float2(l.x0, l.y0), hi = float2(l.x1 + 1, l.y1 + 1);
        static const uint2 kCorner[6] = {uint2(0, 0), uint2(1, 0), uint2(0, 1), uint2(1, 0), uint2(1, 1), uint2(0, 1)};
        float2 v = vid < 6u ? lerp(lo, hi, float2(kCorner[min(vid, 5u)])) : lo;
        VsOut r;
#ifdef VDP1_SCALED
        float2 half_fb = float2(fb_size) * 0.5;
        r.pos = float4(v.x / half_fb.x - 1.0, 1.0 - v.y / half_fb.y, 0.0, 1.0);
#else
        r.pos = float4(v.x / 256.0 - 1.0, 1.0 - v.y / 128.0, 0.0, 1.0);
#endif
        r.word = p.colr;
        return r;
    }
    uint step = ch.first_step + dot / 2u;
    bool extra = (dot & 1u) == 0u;  // each step: the extra dot first, then the step's own dot

    int dx = l.x1 - l.x0, dy = l.y1 - l.y0;
    int ax = abs(dx), ay = abs(dy);
    int sx = dx >= 0 ? 1 : -1, sy = dy >= 0 ? 1 : -1;
    bool major_x = ax >= ay;
    int n = major_x ? ax : ay;
    int a = major_x ? ax : ay, b = major_x ? ay : ax;
    int s = int(step);

    bool draw = s <= n;
    int x = 0, y = 0;
    if (draw) {
        int c1 = minor_of(s, a, b);
        int xn = major_x ? l.x0 + sx * s : l.x0 + sx * c1;
        int yn = major_x ? l.y0 + sy * c1 : l.y0 + sy * s;
        x = xn;
        y = yn;
        if (extra) {
            // The extra dot: when the minor axis moves at this step, at (new x, old y) if x and y move the same
            // way, else (old x, new y). Line commands draw none.
            int c0 = s > 0 ? minor_of(s - 1, a, b) : c1;
            draw = s > 0 && c0 != c1 && p.kind != 2u;
            int xo = major_x ? l.x0 + sx * (s - 1) : l.x0 + sx * c0;
            int yo = major_x ? l.y0 + sy * c0 : l.y0 + sy * (s - 1);
            x = sx == sy ? xn : xo;
            y = sx == sy ? yo : yn;
        }
    }
    int2 xy = int2(x, y);
#ifdef VDP1_SCALED
    if (any(xy < max(p.sys_clip.xy, int2(0, 0))) || any(xy > min(p.sys_clip.zw, fb_size - 1))) draw = false;
#else
    if (any(xy < max(p.sys_clip.xy, int2(0, 0))) || any(xy > min(p.sys_clip.zw, int2(511, 255)))) draw = false;
#endif
    if (bit(p.pmod, 10)) {
        bool inside = all(xy >= p.user_clip.xy) && all(xy <= p.user_clip.zw);
        if (bit(p.pmod, 9) == inside) draw = false;  // CMOD 0: draw inside, 1: draw outside
    }
    if (bit(p.pmod, 8) && ((x ^ y) & 1) != 0) draw = false;  // mesh

    uint word = p.colr;
    if (draw && p.kind == 0u) {
        // Texel along the line: high-speed shrink steps over the even texels when the line has fewer dots
        // than the texture is wide; a horizontal flip runs the stepping from the other end.
        uint count = uint(n) + 1u;
        bool half = bit(p.pmod, 12) && count < p.tex_w;
        uint i = bit(p.flip, 0) ? uint(n - s) : uint(s);
#ifdef VDP1_SCALED
        uint tx = min(((2u * i + 1u) * p.tex_w) / (2u * count), max(p.tex_w, 1u) - 1u);
#else
        uint tx = half ? 2u * texel_of(i, count, p.tex_w / 2u) + kEos : texel_of(i, count, p.tex_w);
#endif
        draw = texel(p, tx, l.ty, word);
    }
    if ((p.pmod & 7u) == 4u && bit(word, 15)) word = shade(word, gouraud_step(l.g0, l.g1, s, n));

    // One triangle (x, y) (x + 2, y) (x, y + 2) covers the centre of pixel (x, y) only (the others lie on its
    // excluded right/bottom edge).
    float2 v = float2(x, y) + float2(corner == 1u ? 2.0 : 0.0, corner == 2u ? 2.0 : 0.0);
    VsOut o;
#ifdef VDP1_SCALED
    float2 half_fb = float2(fb_size) * 0.5;
    o.pos = draw ? float4(v.x / half_fb.x - 1.0, 1.0 - v.y / half_fb.y, 0.0, 1.0) : float4(-2.0, -2.0, 0.0, 1.0);
#else
    o.pos = draw ? float4(v.x / 256.0 - 1.0, 1.0 - v.y / 128.0, 0.0, 1.0) : float4(-2.0, -2.0, 0.0, 1.0);
#endif
    o.word = word;
    return o;
}

#if defined(VDP1_COLOR)
// The bilinear pass's second target (vdp1m.hlsl, D0005): a 2D command writes no colour, so the VDP2 resolves its word.
struct PsOut {
    uint word : SV_Target0;
    uint col : SV_Target1;
};
PsOut ps_main(VsOut i) {
    PsOut o;
    o.word = i.word;
    o.col = 0u;
    return o;
}
#else
uint ps_main(VsOut i) : SV_Target {
    return i.word;
}
#endif
