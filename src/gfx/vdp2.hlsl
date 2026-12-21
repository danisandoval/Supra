// VDP2 compositor: one pixel shader invocation per output dot. It reads VDP2 VRAM, colour RAM and the register
// file as the Saturn holds them (big-endian bytes) plus the VDP1 framebuffer words, and produces the dot the VDP2
// would output: scroll screens NBG0-NBG3 (cell and bitmap modes), the sprite layer, the back screen, priorities,
// colour calculation and colour offset. Register offsets and bit layouts follow the VDP2 user's manual.
// RBG0 with rotation parameter A (no coefficient tables, no parameter B, RAOVR 1 drawn as a repeat).
// NBG0/NBG1 line scroll; windows W0/W1 per layer. Not yet: RBG1, vertical cell scroll, sprite and line windows,
// the colour calculation and rotation parameter windows, mosaic, line colour screen, shadow, special
// functions per dot (SFCODE), extended colour calculation.
#include "rhi/shaders/rhi_heap.hlsli"

ByteAddressBuffer vram : register(t0);   // 512 KiB
ByteAddressBuffer cram : register(t1);   // 4 KiB
ByteAddressBuffer regs : register(t2);   // 0x120 bytes
ByteAddressBuffer rot_lines : register(t4);  // RBG0 per line: x0, y0, dx, dy (int32, 16.16), 256 lines
#ifdef VDP2_WIDE
// The HUD pieces' anchors (Vdp1Wide::hud_grid): 192 x 120 cells of 4 x 4 native dots, 0 left, 1 centre, 2 right,
// 3 stretch, 255 none.
ByteAddressBuffer hud_grid : register(t5);
uint hud_anchor(uint x, uint y) { return (x >= 768u || y >= 480u) ? 255u : hud_grid.Load(((y / 4u) * 192u + x / 4u) * 4u); }
#endif

// The sprite layer: VDP1 framebuffer words, 512 x 256 (0 = nothing drawn), reached through the descriptor heap at
// `sprite_index` (src/rhi binds only root constants and root buffers by register).
#ifdef VDP2_SCALED
// Scaled composition (D0005; baked as separate entries, the native shader is unchanged): the output is out_size dots,
// each reading the VDP2 at its native dot (RBG0 at its fractional position) and the sprite layer, drawn at scale
// (sprite_size dots), at its own dot.
cbuffer Frame : register(b0) {
    uint has_sprite;
    uint sprite_index;
    uint2 out_size;
    uint2 disp_size;
    uint2 sprite_size;
#ifdef VDP2_WIDE
    // Widescreen (D0005, enhanced mode only): disp_size is the display widened by `margin` native dots on each side
    // (base_w + 2 * margin). Layers read at native x - margin (negative x wraps as the plane does; windows are tested
    // at x clamped to the 4:3 columns); the HUD layers (bit n: NBGn) by hud_mode: 0 race (the left, middle and right
    // thirds of the 4:3 layer kept at their own size: at the left edge, centred, at the right edge), 1 fixed
    // (centred), 2 stretch.
    uint margin;
    uint base_w;
    uint hud_layers;
    uint hud_mode;
#endif
#ifdef VDP2_SPRITE_COLOR
    // The colour layer (bilinear texture filtering, D0005; vdp1m.hlsl): a heap index, read at the sprite's dot.
    uint color_index;
    // 1: the sky plane (RBG0) filtered bilinear by its dots' colours (a 3D picture of the modern renderer; D0005).
    uint plane_filter;
#endif
};
static uint2 g_out_dot;    // the output dot being composed
static float2 g_native_f;  // its centre in native dots (dot centres at whole numbers)
#else
cbuffer Frame : register(b0) {
    uint has_sprite;
    uint sprite_index;
    uint2 frame_pad;
};
#endif
uint sprite_word(uint x, uint y) {
    return gHeapUint[sprite_index].Load(int3(int(x), int(y), 0));
}
#ifdef VDP2_SPRITE_COLOR
uint sprite_color(uint x, uint y) {
    return gHeapUint[color_index].Load(int3(int(x), int(y), 0));
}
#endif

// ---- Saturn memory --------------------------------------------------------------------------------------------

uint swap16(uint v) { return ((v & 0xffu) << 8) | ((v >> 8) & 0xffu); }
uint half_of(uint word, uint a) { return swap16((a & 2u) != 0u ? (word >> 16) : (word & 0xffffu)); }
uint vram16(uint a) { a &= 0x7fffeu; return half_of(vram.Load(a & ~3u), a); }
uint vram8(uint a) { a &= 0x7ffffu; return (vram.Load(a & ~3u) >> ((a & 3u) * 8u)) & 0xffu; }
uint cram16(uint a) { a &= 0xffeu; return half_of(cram.Load(a & ~3u), a); }
uint reg(uint off) { return half_of(regs.Load(off & ~3u), off); }
uint bits(uint v, uint lo, uint n) { return (v >> lo) & ((1u << n) - 1u); }
bool bit(uint v, uint n) { return ((v >> n) & 1u) != 0u; }

uint3 expand555(uint c) {
    // 5 bits to 8 by a plain shift, as the oracle's frames show (palette 0x0421 is (8, 8, 8)).
    return uint3(c & 31u, (c >> 5) & 31u, (c >> 10) & 31u) << 3;
}

// Colour RAM entry `index` (RAMCTL.CRMD: 0 = 1024 x RGB555, 1 = 2048 x RGB555, 2 = 1024 x RGB888).
uint3 cram_color(uint index, out bool msb) {
    uint mode = bits(reg(0x0e), 12, 2);
    if (mode >= 2u) {
        uint a = (index & 0x3ffu) * 4u;
        uint hi = cram16(a), lo = cram16(a + 2u);
        msb = bit(hi, 15);
        return uint3(lo & 0xffu, lo >> 8, hi & 0xffu);
    }
    // Mode 0 wraps at 1024 entries, mode 1 at 2048. Written without a select: fxc (O1 and O3), the compiler before DXC,
    // dropped the mode-1 arm of `mode == 0u ? 0x3ffu : 0x7ffu` here and wrapped every index at 1024 (seen on the title
    // logo). Kept as it is: DXC was proved to draw the same bytes from this form (D0004 item 5).
    uint c = cram16((index & (0x3ffu | (mode << 10))) * 2u);
    msb = bit(c, 15);
    return expand555(c);
}

// ---- Windows --------------------------------------------------------------------------------------------------

// Rectangle window w (0 or 1) contains dot (x, y): start and end inclusive; X counted in half dots in the normal
// resolutions (TVMD.HRESO bit 1 clear), as the oracle shows (W0 X 101..201 hides dots 50..100).
bool in_rect_window(uint w, uint x, uint y) {
    uint b = 0xc0u + w * 8u;
    uint shift = bit(reg(0x00), 1) ? 0u : 1u;
    uint sx = bits(reg(b), 0, 10) >> shift, ex = bits(reg(b + 4u), 0, 10) >> shift;
    uint sy = bits(reg(b + 2u), 0, 10), ey = bits(reg(b + 6u), 0, 10);
    return x >= sx && x <= ex && y >= sy && y <= ey;
}

// The layer whose window control byte is `ctl` (WCTLA-WCTLC) is hidden at (x, y): each enabled window (W0E bit 1,
// W1E bit 3) covers its inside (area bit 0 / 2 clear) or its outside (set); the covered areas are joined by OR, or
// by AND when bit 7 is set. Measured on the oracle's menu with injected window registers (D0002). The sprite window
// and line windows are not drawn (the game uses neither).
bool window_hides(uint ctl, uint x, uint y) {
#ifdef VDP2_WIDE
    x = x >= 0x80000000u ? 0u : min(x, base_w - 1u);
#endif
    bool any = false, all = true;
    bool used = false;
    [unroll] for (uint w = 0u; w < 2u; ++w) {
        if (bit(ctl, w * 2u + 1u)) {
            bool covered = in_rect_window(w, x, y) != bit(ctl, w * 2u);
            any = any || covered;
            all = all && covered;
            used = true;
        }
    }
    return used && (bit(ctl, 7) ? all : any);
}

// ---- Layers ---------------------------------------------------------------------------------------------------

struct Dot {
    bool opaque;
    uint3 rgb;
    uint prio;      // 0 = not shown
    bool cc;        // colour calculation applies to this dot
    uint ratio;     // colour calculation ratio (0..31)
    bool offset;    // colour offset enabled
    bool offset_b;  // use colour offset B
#ifdef VDP2_SCALED
    bool half;      // a mesh row's dot (pattern_dot): shown as half its colour over the layer below
#endif
};

Dot no_dot() {
    Dot d;
    d.opaque = false;
    d.rgb = uint3(0u, 0u, 0u);
    d.prio = 0u;
    d.cc = false;
    d.ratio = 0u;
    d.offset = false;
    d.offset_b = false;
#ifdef VDP2_SCALED
    d.half = false;
#endif
    return d;
}

// Colour count codes: 0 = 16 (palette), 1 = 256 (palette), 2 = 2048 (palette), 3 = 32K (RGB), 4 = 16M (RGB).
uint cell_units(uint colors) { return colors == 0u ? 1u : colors == 1u ? 2u : colors <= 3u ? 4u : 8u; }

// One dot of character/bitmap data at `base` (the dot's row-major index `i` within it). Returns false when the
// dot is transparent (code 0) and transparency is on.
bool fetch_dot(uint base, uint i, uint colors, uint palette, uint craof, bool transparent_code, out uint3 rgb,
               out bool msb) {
    // One exit: fxc, the compiler before DXC, warned (X4000) on early returns from functions with out parameters, and
    // its optimiser miscompiled this file once (see cram_color).
    rgb = uint3(0u, 0u, 0u);
    msb = false;
    bool shown = true;
    if (colors <= 2u) {
        uint index;
        if (colors == 0u) {
            uint b = vram8(base + i / 2u);
            uint dot = (i & 1u) != 0u ? (b & 15u) : (b >> 4);
            shown = dot != 0u || !transparent_code;
            index = (palette << 4) | dot;
        } else if (colors == 1u) {
            uint dot = vram8(base + i);
            shown = dot != 0u || !transparent_code;
            index = ((palette & 0x70u) << 4) | dot;
        } else {
            uint dot = vram16(base + i * 2u) & 0x7ffu;
            shown = dot != 0u || !transparent_code;
            index = dot;
        }
        if (shown) rgb = cram_color((craof << 8) + index, msb);
    } else if (colors == 3u) {
        uint c = vram16(base + i * 2u);
        shown = bit(c, 15) || !transparent_code;
        if (shown) {
            msb = bit(c, 15);
            rgb = expand555(c);
        }
    } else {
        uint hi = vram16(base + i * 4u), lo = vram16(base + i * 4u + 2u);
        shown = bit(hi, 15) || !transparent_code;
        if (shown) {
            msb = bit(hi, 15);
            rgb = uint3(lo & 0xffu, lo >> 8, hi & 0xffu);
        }
    }
    return shown;
}

#ifdef VDP2_SCALED
static bool g_mesh_half;  // pattern_dot's last dot was a mesh row's (Dot::half)

// Row r (0..7) of the 8 x 8 palette character at `base` (16 colours: 4 bytes a row; 256: 8): bit k set where dot k
// is not code 0.
uint row_mask(uint base, uint r, uint colors) {
    uint m = 0u;
    if (colors == 0u) {
        uint w = vram.Load((base + r * 4u) & 0x7fffcu);  // (byte k holds dots 2k, high nibble, and 2k + 1)
        [unroll] for (uint k = 0u; k < 4u; ++k) {
            uint b = (w >> (k * 8u)) & 0xffu;
            m |= ((b >> 4) != 0u ? 1u : 0u) << (2u * k);
            m |= ((b & 15u) != 0u ? 1u : 0u) << (2u * k + 1u);
        }
    } else {
        uint2 w = vram.Load2((base + r * 8u) & 0x7fff8u);
        [unroll] for (uint k = 0u; k < 8u; ++k)
            m |= ((((k < 4u ? w.x : w.y) >> ((k & 3u) * 8u)) & 0xffu) != 0u ? 1u : 0u) << k;
    }
    return m;
}
#endif

// The dot at (lx, ly) of a cell screen whose pattern name is at `pn`: the pattern name (1 or 2 words by PNCR
// `pncn`), then the character's dot.
bool pattern_dot(uint pn, uint pncn, uint colors, uint char_size, uint lx, uint ly, uint craof, bool transparent_code,
                 out uint3 rgb, out bool msb, out bool special_prio, out bool special_cc) {
    bool one_word = bit(pncn, 15);
    uint cell_px = char_size != 0u ? 16u : 8u;
    uint w0 = vram16(pn);
    uint palette, charnum;
    bool hf, vf;
    if (!one_word) {
        uint w1 = vram16(pn + 2u);
        vf = bit(w0, 15); hf = bit(w0, 14);
        special_prio = bit(w0, 13); special_cc = bit(w0, 12);
        palette = w0 & 0x7fu;
        charnum = w1 & 0x7fffu;
    } else {
        uint scn = bits(pncn, 0, 5);
        special_prio = bit(pncn, 9); special_cc = bit(pncn, 8);
        palette = colors == 0u ? (bits(w0, 12, 4) | (bits(pncn, 5, 3) << 4)) : (bits(w0, 12, 3) << 4);
        if (!bit(pncn, 14)) {
            vf = bit(w0, 11); hf = bit(w0, 10);
            uint cn = w0 & 0x3ffu;
            charnum = char_size == 0u ? ((scn << 10) | cn) : (((scn >> 2) << 12) | (cn << 2) | (scn & 3u));
        } else {
            vf = false; hf = false;
            uint cn = w0 & 0xfffu;
            charnum = char_size == 0u ? (((scn >> 2) << 12) | cn) : (((scn >> 4) << 14) | (cn << 2) | (scn & 3u));
        }
    }
    uint ix = lx % cell_px, iy = ly % cell_px;
    if (hf) ix = cell_px - 1u - ix;
    if (vf) iy = cell_px - 1u - iy;
    uint cell = (iy / 8u) * 2u + (ix / 8u);
    uint base = ((charnum + cell * cell_units(colors)) * 0x20u) & 0x7ffffu;
    uint i = (iy % 8u) * 8u + (ix % 8u);
#ifdef VDP2_SCALED
    // A mesh row (the enhanced picture only; owner's playtest 2026-12-18): a palette character row whose dots alternate
    // opaque and transparent along all eight is the game's half-transparency for the TV (the starting grid's dark
    // panel, NBG2 at 704 dots: black every other dot). Scaled by a fraction its one-dot columns beat into stripes and
    // bands of two or three pixels; a TV shows half the colour over what lies below, which is drawn here (Dot::half,
    // ps_main). The row is one or two loads (16 or 256 colours), so the test costs no extra fetch of the map.
    // A dotted glyph can alternate along one row ("..COM.." on the grid's list), so every row of the 8 x 8 cell must
    // alternate alike or be solid (the white rules across the panel), at least two alternating; that is read only when
    // the dot's own row alternates. Only on the double-density screens (TVMD.LSMD 3, the grid's 704 x 448 menus):
    // the race's rev counter (704 x 224) is drawn in one-dot bars that light up cell by cell, and a rule by cells
    // there half-blended some of its cells and not others.
    g_mesh_half = false;
    if (transparent_code && colors <= 1u && bits(reg(0x00), 6, 2) == 3u) {
        uint m = row_mask(base, i / 8u, colors);
        if (m == 0x55u || m == 0xaau) {
            bool all = true;
            uint alike = 0u;
            for (uint r = 0u; r < 8u && all; ++r) {
                uint mr = row_mask(base, r, colors);
                all = mr == m || mr == 0xffu;
                alike += mr == m ? 1u : 0u;
            }
            if (all && alike >= 2u) {
                g_mesh_half = true;
                if (((m >> (i & 7u)) & 1u) == 0u) i ^= 1u;  // a transparent dot takes its row neighbour's colour
            }
        }
    }
#endif
    return fetch_dot(base, i, colors, palette, craof, transparent_code, rgb, msb);
}

// Normal scroll screen n (0..3) at output dot (x, y).
// The dot of NBG n at plane point (px, py) (11 bits each): its colour, MSB and special bits; false where transparent.
// `bitmap`: the screen is a bitmap.
bool nbg_lookup(uint n, uint px, uint py, out uint3 rgb, out bool msb, out bool special_prio, out bool special_cc,
                out bool bitmap) {
    bool transparent_code = !bit(reg(0x20), 8u + n);
    uint chctla = reg(0x28), chctlb = reg(0x2a);
    uint colors, char_size;
    bitmap = false;
    uint bitmap_size = 0u;
    if (n == 0u) {
        colors = bits(chctla, 4, 3); char_size = bits(chctla, 0, 1); bitmap = bit(chctla, 1); bitmap_size = bits(chctla, 2, 2);
    } else if (n == 1u) {
        colors = bits(chctla, 12, 2); char_size = bits(chctla, 8, 1); bitmap = bit(chctla, 9); bitmap_size = bits(chctla, 10, 2);
    } else if (n == 2u) {
        colors = bits(chctlb, 1, 1); char_size = bits(chctlb, 0, 1);
    } else {
        colors = bits(chctlb, 5, 1); char_size = bits(chctlb, 4, 1);
    }
    uint shift8 = (n & 1u) * 8u;
    uint craof = bits(reg(0xe4), n * 4u, 3);
    special_prio = false;
    special_cc = false;
    if (bitmap) {
        uint w = (bitmap_size & 2u) != 0u ? 1024u : 512u;
        uint h = (bitmap_size & 1u) != 0u ? 512u : 256u;
        uint base = bits(reg(0x3c), n * 4u, 3) * 0x20000u;
        uint bmpn = bits(reg(0x2c), shift8, 6);
        uint palette = bits(bmpn, 0, 3) << 4;
        special_cc = bit(bmpn, 4);
        special_prio = bit(bmpn, 5);
        return fetch_dot(base, (py % h) * w + (px % w), colors, palette, craof, transparent_code, rgb, msb);
    }
    uint pncn = reg(0x30 + n * 2u);
    bool one_word = bit(pncn, 15);
    uint plsz = bits(reg(0x3a), n * 2u, 2);
    uint cells_per_row = char_size != 0u ? 32u : 64u;
    uint page_bytes = cells_per_row * cells_per_row * (one_word ? 2u : 4u);
    uint plane_w = (plsz & 1u) != 0u ? 1024u : 512u;
    uint plane_h = plsz >= 2u ? 1024u : 512u;
    uint mx = px % (plane_w * 2u), my = py % (plane_h * 2u);
    uint plane = (my / plane_h) * 2u + (mx / plane_w);
    uint mp_reg = reg(0x40 + n * 4u + (plane >= 2u ? 2u : 0u));
    uint map = (bits(reg(0x3c), n * 4u, 3) << 6) | bits(mp_reg, (plane & 1u) * 8u, 6);
    if ((plsz & 1u) != 0u) map &= ~1u;
    if (plsz >= 2u) map &= ~2u;
    uint lx = mx % plane_w, ly = my % plane_h;
    uint page = (ly / 512u) * (plane_w / 512u) + (lx / 512u);
    uint cell_px = char_size != 0u ? 16u : 8u;
    uint cx = (lx % 512u) / cell_px, cy = (ly % 512u) / cell_px;
    uint pn = map * page_bytes + page * page_bytes + (cy * cells_per_row + cx) * (one_word ? 2u : 4u);
    return pattern_dot(pn, pncn, colors, char_size, lx, ly, craof, transparent_code, rgb, msb, special_prio,
                       special_cc);
}

#ifdef VDP2_SPRITE_COLOR
// NBG0 / NBG1's plane point at the output dot's centre (fractional, plane dots; nbg()), when it has no line scroll.
static float2 g_nbg_f[2];
static bool g_nbg_smooth[2];
#endif

Dot nbg(uint n, uint x, uint y) {
    Dot d = no_dot();
#ifdef VDP2_SPRITE_COLOR
    if (n < 2u) g_nbg_smooth[n] = false;
#endif
    uint bgon = reg(0x20);
    if (!bit(bgon, n)) return d;
    uint shift8 = (n & 1u) * 8u;
    uint prio = bits(reg(n < 2u ? 0xf8 : 0xfa), shift8, 3);
    if (prio == 0u) return d;
    if (window_hides(bits(reg(n < 2u ? 0xd0 : 0xd2), shift8, 8), x, y)) return d;

    // Screen to plane coordinates: NBG0/1 have 11.8 fixed scroll and 3.8 zoom; NBG2/3 integer scroll.
    uint px, py;
    if (n < 2u) {
        uint b = 0x70u + n * 0x10u;
        uint sx = (bits(reg(b), 0, 11) << 8) | bits(reg(b + 2u), 8, 8);
        uint sy = (bits(reg(b + 4u), 0, 11) << 8) | bits(reg(b + 6u), 8, 8);
        uint zx = (bits(reg(b + 8u), 0, 3) << 8) | bits(reg(b + 10u), 8, 8);
        uint zy = (bits(reg(b + 12u), 0, 3) << 8) | bits(reg(b + 14u), 8, 8);
        // Line scroll (SCRCTL, NBG0 low byte, NBG1 high byte): a table at LSTAn holds per interval of 1, 2, 4 or 8
        // lines (LSS) the enabled values in the order X, Y, zoom X, one longword each. X and Y (11.8 in bits 26-8)
        // are added to the screen scroll. Only X with an interval of 8 lines (the attract ranking's wipe, SCRCTL
        // 0x32) is measured on the oracle.
        uint scrctl = bits(reg(0x9a), n * 8u, 6);
        if ((scrctl & 0xeu) != 0u) {
            uint lsta = ((bits(reg(0xa0u + n * 4u), 0, 3) << 16) | (reg(0xa2u + n * 4u) & 0xfffeu)) * 2u;
            uint stride = (bit(scrctl, 1) ? 4u : 0u) + (bit(scrctl, 2) ? 4u : 0u) + (bit(scrctl, 3) ? 4u : 0u);
            uint a = lsta + (y >> bits(scrctl, 4, 2)) * stride;
            if (bit(scrctl, 1)) {
                sx += (vram16(a) << 16 | vram16(a + 2u)) >> 8;
                a += 4u;
            }
            if (bit(scrctl, 2)) {
                sy += (vram16(a) << 16 | vram16(a + 2u)) >> 8;
                a += 4u;
            }
            if (bit(scrctl, 3)) zx = ((vram16(a) & 7u) << 8) | (vram16(a + 2u) >> 8);
        }
        px = ((sx + x * zx) >> 8) & 0x7ffu;
        py = ((sy + y * zy) >> 8) & 0x7ffu;
#ifdef VDP2_SPRITE_COLOR
        // The output dot's offset from the native dot's centre, carried into the plane (nbg_filtered).
        float2 off = g_native_f - round(g_native_f);
        g_nbg_f[n] = float2((float(sx + x * zx) + off.x * float(zx)) / 256.0,
                            (float(sy + y * zy) + off.y * float(zy)) / 256.0);
        g_nbg_smooth[n] = (scrctl & 0xeu) == 0u;
#endif
    } else {
        uint b = 0x90u + (n - 2u) * 4u;
        px = bits(reg(b), 0, 11) + x;
        py = bits(reg(b + 2u), 0, 11) + y;
    }

    uint sfprmd = bits(reg(0xea), n * 2u, 2);
    uint sfccmd = bits(reg(0xee), n * 2u, 2);
    bool special_prio, special_cc, msb, bitmap;
    uint3 rgb;
    if (!nbg_lookup(n, px, py, rgb, msb, special_prio, special_cc, bitmap)) return d;

    if (sfprmd == 1u) prio = (prio & ~1u) | (special_prio ? 1u : 0u);
    bool cc = bit(reg(0xec), n);
    if (sfccmd == 1u) cc = cc && special_cc;
    else if (sfccmd == 3u) cc = cc && msb;

    d.opaque = true;
    d.rgb = rgb;
    d.prio = prio;
    d.cc = cc;
    d.ratio = bits(reg(n < 2u ? 0x108 : 0x10a), shift8, 5);
    d.offset = bit(reg(0x110), n);
    d.offset_b = bit(reg(0x112), n);
#ifdef VDP2_SCALED
    d.half = !bitmap && g_mesh_half;
#endif
    return d;
}

// Rotation scroll screen RBG0 at output dot (x, y), with rotation parameter A or B (the start and step per line come
// from the CPU, src/gfx/rotation.cpp: 256 lines of A, then 256 of B). The plane field is 4 x 4 planes (A..P).
// RPMD (0xB0) picks the parameter: 0 = A, 1 = B, 3 = by the rotation parameter window (WCTLD low byte, same bits as
// the layer windows): B in the window area, A elsewhere (measured on the 2 Player Battle race, D0002). 2 (by the
// coefficient data) needs coefficient tables, which are not drawn (the game does not enable them): drawn as A.
// Parameter B has its own plane size and over mode (PLSZ bits 12-15), map offset (MPOFR bits 4-6) and map
// registers (0x60-0x6E).
// One dot of RBG0 at plane field point (fx, fy) with rotation parameter `param`: false where nothing is shown (outside
// the field by RAOVR, or a transparent dot). Its colour, MSB and the special priority and colour calculation bits.
bool rbg0_texel(int fx, int fy, uint param, out uint3 rgb, out bool msb, out bool special_prio, out bool special_cc) {
    rgb = uint3(0u, 0u, 0u);
    msb = false;
    special_prio = false;
    special_cc = false;
    bool transparent_code = !bit(reg(0x20), 12);
    uint chctlb = reg(0x2a);
    uint colors = bits(chctlb, 12, 3), char_size = bits(chctlb, 8, 1);
    bool bitmap = bit(chctlb, 9);
    uint craof = bits(reg(0xe6), 0, 3);
    uint plsz = reg(0x3a);
    uint raplsz = bits(plsz, 8u + param * 4u, 2), raovr = bits(plsz, 10u + param * 4u, 2);
    uint plane_w = (raplsz & 1u) != 0u ? 1024u : 512u;
    uint plane_h = raplsz >= 2u ? 1024u : 512u;
    uint field_w = plane_w * 4u, field_h = plane_h * 4u;
    bool outside = fx < 0 || fy < 0 || uint(fx) >= field_w || uint(fy) >= field_h;
    if (raovr == 3u) outside = fx < 0 || fy < 0 || fx >= 512 || fy >= 512;
    if (outside && raovr >= 2u) return false;
    uint px = uint(fx) % field_w, py = uint(fy) % field_h;  // (two's complement wrap: fields are powers of two)

    bool shown;
    if (bitmap) {
        uint w = 512u, h = bit(chctlb, 10) ? 512u : 256u;
        uint base = bits(reg(0x3e), param * 4u, 3) * 0x20000u;
        uint bmpn = bits(reg(0x2e), 0, 6);
        special_cc = bit(bmpn, 4);
        special_prio = bit(bmpn, 5);
        shown = fetch_dot(base, (py % h) * w + (px % w), colors, bits(bmpn, 0, 3) << 4, craof, transparent_code, rgb,
                          msb);
    } else {
        uint pncn = reg(0x38);
        bool one_word = bit(pncn, 15);
        uint cells_per_row = char_size != 0u ? 32u : 64u;
        uint page_bytes = cells_per_row * cells_per_row * (one_word ? 2u : 4u);
        uint plane = (py / plane_h) * 4u + (px / plane_w);
        uint mp_reg = reg(0x50u + param * 0x10u + (plane / 2u) * 2u);
        uint map = (bits(reg(0x3e), param * 4u, 3) << 6) | bits(mp_reg, (plane & 1u) * 8u, 6);
        if ((raplsz & 1u) != 0u) map &= ~1u;
        if (raplsz >= 2u) map &= ~2u;
        uint lx = px % plane_w, ly = py % plane_h;
        uint page = (ly / 512u) * (plane_w / 512u) + (lx / 512u);
        uint cell_px = char_size != 0u ? 16u : 8u;
        uint cx = (lx % 512u) / cell_px, cy = (ly % 512u) / cell_px;
        uint pn = map * page_bytes + page * page_bytes + (cy * cells_per_row + cx) * (one_word ? 2u : 4u);
        // (RAOVR 1, the screen-over pattern name OVPNRA outside the field, is drawn as a repeat: not used so far.)
        shown = pattern_dot(pn, pncn, colors, char_size, lx, ly, craof, transparent_code, rgb, msb, special_prio,
                            special_cc);
    }
    return shown;
}

#ifdef VDP2_SPRITE_COLOR
// The plane field point of the dot rbg0() drew last (before its floor) and its rotation parameter, for the filter.
static float2 g_rbg0_f;
static uint g_rbg0_param;
#endif

Dot rbg0(uint x, uint y) {
    Dot d = no_dot();
    uint bgon = reg(0x20);
    if (!bit(bgon, 4)) return d;
    uint prio = bits(reg(0xfc), 0, 3);
    if (prio == 0u) return d;
    if (window_hides(bits(reg(0xd4), 0, 8), x, y)) return d;

    uint rpmd = bits(reg(0xb0), 0, 2);
    uint param = (rpmd == 1u || (rpmd == 3u && window_hides(bits(reg(0xd6), 0, 8), x, y))) ? 1u : 0u;
#ifdef VDP2_SCALED
    // Between the starts and steps of the lines around the dot's fractional line, at its fractional dot.
    float yf = max(g_native_f.y, 0.0);
    uint y0 = min(uint(yf), 255u), y1 = min(y0 + 1u, 255u);
    float t = yf - float(y0);
    float4 r0 = float4(asint(rot_lines.Load4((param * 256u + y0) * 16u)));
    float4 r1 = float4(asint(rot_lines.Load4((param * 256u + y1) * 16u)));
    float4 rl = lerp(r0, r1, t);
    float2 ff = float2((rl.x + g_native_f.x * rl.z) / 65536.0, (rl.y + g_native_f.x * rl.w) / 65536.0);
    int fx = int(floor(ff.x)), fy = int(floor(ff.y));
#ifdef VDP2_SPRITE_COLOR
    g_rbg0_f = ff;
    g_rbg0_param = param;
#endif
#else
    int4 rl = asint(rot_lines.Load4((param * 256u + min(y, 255u)) * 16u));  // ("line" is an HLSL keyword)
    int fx = (rl.x + int(x) * rl.z) >> 16, fy = (rl.y + int(x) * rl.w) >> 16;
#endif
    bool special_prio, special_cc;
    uint3 rgb;
    bool msb;
    if (!rbg0_texel(fx, fy, param, rgb, msb, special_prio, special_cc)) return d;

    uint sfprmd = bits(reg(0xea), 8, 2), sfccmd = bits(reg(0xee), 8, 2);
    if (sfprmd == 1u) prio = (prio & ~1u) | (special_prio ? 1u : 0u);
    bool cc = bit(reg(0xec), 4);
    if (sfccmd == 1u) cc = cc && special_cc;
    else if (sfccmd == 3u) cc = cc && msb;
    d.opaque = true;
    d.rgb = rgb;
    d.prio = prio;
    d.cc = cc;
    d.ratio = bits(reg(0x10c), 0, 5);
    d.offset = bit(reg(0x110), 4);
    d.offset_b = bit(reg(0x112), 4);
    return d;
}

#ifdef VDP2_SPRITE_COLOR
// The sky plane filtered (D0005, worker AK; `[video] texture_filter` bilinear or anisotropic, 3D pictures only): the
// colour of the RBG0 dot rbg0() drew last, as the bilinear mix of the shown dots of the 2 x 2 around its plane field
// point (dot centres at n + 0.5; each through rbg0_texel, so the field's wrap and RAOVR apply per dot). A transparent
// dot adds nothing (no dark fringe at the mountains' edge). The priority, the colour calculation and the shape stay
// the nearest dot's (rbg0()): only the colour changes. Run only where RBG0 is seen (the composition's top or the
// second of a colour calculation), so the 4 lookups are paid on the visible sky alone.
uint3 rbg0_filtered(uint3 nearest) {
    float2 f = g_rbg0_f - 0.5;
    float2 f0 = floor(f);
    float2 a = f - f0;
    int2 i0 = int2(f0);
    float3 acc = float3(0.0, 0.0, 0.0);
    float ws = 0.0;
    [unroll] for (uint k = 0u; k < 4u; ++k) {
        uint dx = k & 1u, dy = k >> 1;
        float w = (dx == 0u ? 1.0 - a.x : a.x) * (dy == 0u ? 1.0 - a.y : a.y);
        uint3 rgb;
        bool msb, sp, sc;
        if (w > 0.0 && rbg0_texel(i0.x + int(dx), i0.y + int(dy), g_rbg0_param, rgb, msb, sp, sc)) {
            acc += w * float3(rgb);
            ws += w;
        }
    }
    if (ws <= 0.0) return nearest;
    return uint3(clamp(acc / ws + 0.5, float3(0.0, 0.0, 0.0), float3(255.0, 255.0, 255.0)));
}

// The sky behind the 3D scene when it is a normal scroll screen (the race's clouds, NBG1; the owner's playtest
// 2026-12-18: the sky was not filtered), as rbg0_filtered: the bilinear mix of the shown dots of the 2 x 2 around the
// output dot's plane point (dot centres at whole plane dots, as the nearest dot's centre), only the colour changed.
// Only NBG0 / NBG1 without line scroll, and only below every sprite priority (behind the 3D: never the HUD).
bool nbg_sky(uint n) {
    if (n >= 2u || !g_nbg_smooth[n]) return false;
    uint prio = bits(reg(0xf8), n * 8u, 3);
    [unroll] for (uint k = 0u; k < 8u; ++k) {
        uint sp = bits(reg(0xf0 + (k / 2u) * 2u), (k & 1u) * 8u, 3);
        if (sp != 0u && prio >= sp) return false;
    }
    return true;
}
uint3 nbg_filtered(uint n, uint3 nearest) {
    bool mesh = g_mesh_half;  // (pattern_dot's, for the dot already composed)
    float2 f0 = floor(g_nbg_f[n]);
    float2 a = g_nbg_f[n] - f0;
    uint2 i0 = uint2(int2(f0));
    float3 acc = float3(0.0, 0.0, 0.0);
    float ws = 0.0;
    [unroll] for (uint k = 0u; k < 4u; ++k) {
        uint dx = k & 1u, dy = k >> 1;
        float w = (dx == 0u ? 1.0 - a.x : a.x) * (dy == 0u ? 1.0 - a.y : a.y);
        uint3 rgb;
        bool msb, sp, sc, bm;
        if (w > 0.0 && nbg_lookup(n, (i0.x + dx) & 0x7ffu, (i0.y + dy) & 0x7ffu, rgb, msb, sp, sc, bm)) {
            acc += w * float3(rgb);
            ws += w;
        }
    }
    g_mesh_half = mesh;
    if (ws <= 0.0) return nearest;
    return uint3(clamp(acc / ws + 0.5, float3(0.0, 0.0, 0.0), float3(255.0, 255.0, 255.0)));
}
#endif

// The sprite layer: the VDP1 framebuffer word at (x, y), decoded by SPCTL's sprite type. In the high resolutions
// (TVMD.HRESO bit 1: 640 / 704 dots) a 16-bit framebuffer word spans two dots, as the oracle shows (the attract race:
// a 352-dot drawing fills the 704-dot display). The 8-bit 1024-dot framebuffer (TVMR bit 0) is not used by the game.
Dot sprite_dot(uint x, uint y) {
    Dot d = no_dot();
    uint fx = bit(reg(0x00), 1) ? x >> 1 : x;
    // Double-density interlace (TVMD.LSMD 3) with the VDP1 drawing whole frames (FBCR.DIE clear, as Supra's title and
    // menus): both fields show the same framebuffer line, so the 448-line picture shows each line twice.
    uint wy = y;
    if (bits(reg(0x00), 6, 2) == 3u) y >>= 1;
#ifdef VDP2_WIDE
    if (has_sprite == 0u || y >= 256u) return d;
#else
    if (has_sprite == 0u || fx >= 512u || y >= 256u) return d;
#endif
    if (window_hides(bits(reg(0xd4), 8, 8), x, wy)) return d;
#ifdef VDP2_SCALED
    if (any(g_out_dot >= sprite_size)) return d;
    uint w = sprite_word(g_out_dot.x, g_out_dot.y);
#else
    uint w = sprite_word(fx, y);
#endif
    if (w == 0u) return d;
    uint spctl = reg(0xe0);
    uint type = bits(spctl, 0, 4);
    bool msb = false;
    uint pr = 0u, ccn = 0u;
    if (bit(spctl, 5) && bit(w, 15)) {
        d.rgb = expand555(w);
        msb = true;
    } else {
        uint dc;
        switch (type) {
            case 0u: pr = bits(w, 14, 2); ccn = bits(w, 11, 3); dc = bits(w, 0, 11); break;
            case 1u: pr = bits(w, 13, 3); ccn = bits(w, 11, 2); dc = bits(w, 0, 11); break;
            case 2u: pr = bits(w, 14, 1); ccn = bits(w, 11, 3); dc = bits(w, 0, 11); break;
            case 3u: pr = bits(w, 13, 2); ccn = bits(w, 11, 2); dc = bits(w, 0, 11); break;
            case 4u: pr = bits(w, 13, 2); ccn = bits(w, 10, 3); dc = bits(w, 0, 10); break;
            case 5u: pr = bits(w, 12, 3); ccn = bits(w, 11, 1); dc = bits(w, 0, 11); break;
            case 6u: pr = bits(w, 12, 3); ccn = bits(w, 10, 2); dc = bits(w, 0, 10); break;
            default: pr = bits(w, 12, 3); ccn = bits(w, 9, 3); dc = bits(w, 0, 9); break;
        }
        if (dc == 0u) return d;
        d.rgb = cram_color((bits(reg(0xe6), 4, 3) << 8) + dc, msb);
    }
#ifdef VDP2_SPRITE_COLOR
    // The colour the 3D pass resolved and filtered where it drew the word (vdp1m.hlsl, bilinear): valid when bit 31 is
    // set, and then its MSB stands for the CRAM entry's (the word's own is only the RGB mode's).
    uint sc = sprite_color(g_out_dot.x, g_out_dot.y);
    if (bit(sc, 31)) {
        d.rgb = uint3(bits(sc, 16, 8), bits(sc, 8, 8), bits(sc, 0, 8));
        msb = bit(sc, 24);
    }
    // The HD shadow (D0008 point 12; vdp1m.hlsl shadow_level): its share in bits 25-30, 63 = black, with or without a
    // filtered colour (nearest textures leave bit 31 clear).
    uint sh = bits(sc, 25, 6);
    if (sh != 0u) d.rgb = (d.rgb * (63u - sh) + 31u) / 63u;
#endif
    uint prio = bits(reg(0xf0 + (pr / 2u) * 2u), (pr & 1u) * 8u, 3);
    if (prio == 0u) return d;
    uint ccond = bits(spctl, 12, 2), spccn = bits(spctl, 8, 3);
    bool cc = bit(reg(0xec), 6);
    if (ccond == 0u) cc = cc && prio <= spccn;
    else if (ccond == 1u) cc = cc && prio == spccn;
    else if (ccond == 2u) cc = cc && prio >= spccn;
    else cc = cc && msb;
    d.opaque = true;
    d.prio = prio;
    d.cc = cc;
    d.ratio = bits(reg(0x100 + (ccn / 2u) * 2u), (ccn & 1u) * 8u, 5);
    d.offset = bit(reg(0x110), 6);
    d.offset_b = bit(reg(0x112), 6);
    return d;
}

Dot back_dot(uint y) {
    Dot d = no_dot();
    uint bktau = reg(0xac);
    uint a = ((bits(bktau, 0, 3) << 16) | reg(0xae)) * 2u;
    if (bit(bktau, 15)) a += y * 2u;
    d.opaque = true;
    d.rgb = expand555(vram16(a));
    d.prio = 0u;
    d.cc = false;  // the back screen is only ever the second screen of a colour calculation here
    d.ratio = bits(reg(0x10e), 8, 5);
    d.offset = bit(reg(0x110), 5);
    d.offset_b = bit(reg(0x112), 5);
    return d;
}

int color_offset(uint r) { return bit(r, 8) ? int(r & 0x1ffu) - 512 : int(r & 0xffu); }

// ---- Composition ----------------------------------------------------------------------------------------------

struct VsOut {
    float4 pos : SV_Position;
};

VsOut vs_main(uint id : SV_VertexID) {
    VsOut o;
    float2 uv = float2((id << 1) & 2u, id & 2u);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    return o;
}

float4 ps_main(VsOut i) : SV_Target {
#ifdef VDP2_SCALED
    g_out_dot = uint2(i.pos.xy);
    uint x = g_out_dot.x * disp_size.x / out_size.x, y = g_out_dot.y * disp_size.y / out_size.y;
    g_native_f = (float2(g_out_dot) + 0.5) * float2(disp_size) / float2(out_size) - 0.5;
#else
    uint x = uint(i.pos.x), y = uint(i.pos.y);
#endif
    if (!bit(reg(0x00), 15)) return float4(0.0, 0.0, 0.0, 1.0);  // TVMD.DISP off

    // Candidates in tie order (equal priority: sprite, RBG0, then NBG0..NBG3), the back screen last.
    Dot layers[6];
#ifdef VDP2_WIDE
    uint xw = x;
    x = xw - margin;  // (wraps below the 4:3 columns: the planes repeat as they do)
    g_native_f.x -= float(margin);
    // The HUD layers' column: by hud_mode; gap = nothing of the layer here.
    uint wide_w = disp_size.x, third = base_w / 3u;
    uint hx = x;
    bool gap = false;
    if (hud_mode == 2u) {
        hx = xw * base_w / wide_w;
    } else if (hud_mode == 0u) {
        // The element whose anchor brings it here: each anchor's native column checked against the pieces' grid.
        gap = true;
        [unroll] for (uint a = 0u; a < 3u; ++a) {
            int nx = int(xw) - int(a * margin);
            if (gap && nx >= 0 && nx < int(base_w) && hud_anchor(uint(nx), y) == a) {
                hx = uint(nx);
                gap = false;
            }
        }
        uint sx = xw * base_w / wide_w;
        if (gap && hud_anchor(sx, y) == 3u) {
            hx = sx;
            gap = false;
        }
    }
    layers[0] = sprite_dot(x, y);
    layers[1] = rbg0(x, y);
    [unroll] for (uint n = 0u; n < 4u; ++n) {
        bool hud = bit(hud_layers, n);
        if (hud && gap) layers[2u + n] = no_dot();
        else layers[2u + n] = nbg(n, hud ? hx : x, y);
    }
#else
    layers[0] = sprite_dot(x, y);
    layers[1] = rbg0(x, y);
    layers[2] = nbg(0u, x, y);
    layers[3] = nbg(1u, x, y);
    layers[4] = nbg(2u, x, y);
    layers[5] = nbg(3u, x, y);
#endif
    Dot top = back_dot(y), second = back_dot(y);
    int top_i = -1, second_i = -1;
    [unroll] for (int k = 0; k < 6; ++k) {
        if (!layers[k].opaque || layers[k].prio == 0u) continue;
        if (top_i < 0 || layers[k].prio > top.prio) {
            second = top; second_i = top_i;
            top = layers[k]; top_i = k;
        } else if (second_i < 0 || layers[k].prio > second.prio) {
            second = layers[k]; second_i = k;
        }
    }
#ifdef VDP2_SPRITE_COLOR
    // The sky plane's filtered colour where it is seen (rbg0_filtered).
    if (plane_filter != 0u) {
        if (top_i == 1) top.rgb = rbg0_filtered(top.rgb);
        else if (second_i == 1 && top.cc) second.rgb = rbg0_filtered(second.rgb);
        // (and a normal scroll screen's sky: nbg_filtered; layers 2, 3 are NBG0, NBG1)
        if ((top_i == 2 || top_i == 3) && !top.half && nbg_sky(uint(top_i - 2)))
            top.rgb = nbg_filtered(uint(top_i - 2), top.rgb);
        else if ((second_i == 2 || second_i == 3) && top.cc && !second.half && nbg_sky(uint(second_i - 2)))
            second.rgb = nbg_filtered(uint(second_i - 2), second.rgb);
    }
#endif

    uint3 rgb = top.rgb;
    if (top_i >= 0 && top.cc) {
        uint ccctl = reg(0xec);
        if (bit(ccctl, 8)) {
            rgb = min(top.rgb + second.rgb, uint3(255u, 255u, 255u));
        } else {
            uint r = bit(ccctl, 9) ? second.ratio : top.ratio;
            rgb = (top.rgb * (31u - r) + second.rgb * (r + 1u)) >> 5;
        }
    }
#ifdef VDP2_SCALED
    // A mesh row's dot (pattern_dot): half its colour over the layer below, as the TV shows the alternating dots.
    if (top_i >= 0 && top.half) rgb = (top.rgb + second.rgb + 1u) >> 1;
#endif
    if (top.offset) {
        uint b = top.offset_b ? 0x11au : 0x114u;
        int3 o = int3(color_offset(reg(b)), color_offset(reg(b + 2u)), color_offset(reg(b + 4u)));
        rgb = uint3(clamp(int3(rgb) + o, int3(0, 0, 0), int3(255, 255, 255)));
    }
    return float4(float3(rgb) / 255.0, 1.0);
}
