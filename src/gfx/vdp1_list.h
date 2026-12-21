// The VDP1 command list, walked natively (the traversal is control flow; the GPU draws the dots): jumps, calls,
// skips, local coordinates and clipping are resolved here, and every drawn command's edges are walked into the
// lines the VDP1 draws, in draw order (D0002). The rules were measured on the oracle (tools/oracle/vdp1model.py).
#pragma once

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

namespace spe::gfx {

// One drawn command; matches `Prim` in vdp1.hlsl (16-byte rows).
struct Vdp1Prim {
    std::uint32_t kind;  // 0 sprite (textured), 1 polygon (flat), 2 line command (flat, no extra dots)
    std::uint32_t pmod, colr, srca, tex_w, tex_h, flip, pad0;
    std::int32_t sys_clip[4];   // inclusive rectangle
    std::int32_t user_clip[4];  // inclusive rectangle
};
static_assert(sizeof(Vdp1Prim) == 64, "Vdp1Prim must match the shader's Prim");

// One line of dots from (x0, y0) to (x1, y1); matches `Line` in vdp1.hlsl.
struct Vdp1Line {
    std::int32_t x0, y0, x1, y1;
    std::uint32_t prim;  // index into Vdp1List::prims
    std::uint32_t ty;    // texture row (flip applied)
    std::uint32_t g0, g1;  // gouraud: the RGB555 shading values at the line's start and end (0 when not gouraud)
};
static_assert(sizeof(Vdp1Line) == 32, "Vdp1Line must match the shader's Line");

// The GPU draws a line's steps in chunks of kVdp1ChunkSteps (each step: the extra dot, then the step's dot).
constexpr std::uint32_t kVdp1ChunkSteps = 8;
struct Vdp1Chunk {
    std::uint32_t line, first_step;
};
// A chunk with this first_step draws its line's (x0, y0)-(x1, y1) as a filled rectangle of dots, already clipped (the
// scaled drawing's flat rectangles: ScaledEmit::quad in vdp1_list.cpp; vdp1.hlsl).
constexpr std::uint32_t kVdp1RectChunk = 0xffffffffu;

struct Vdp1List {
    std::vector<Vdp1Prim> prims;    // drawn commands (polylines: one per side)
    std::vector<Vdp1Line> lines;    // in draw order
    std::vector<Vdp1Chunk> chunks;  // in draw order
    int commands = 0;     // commands read (drawn, skipped or control)
    bool ended = false;   // reached an end command (else stopped by the guard)
    // The modern wide walk (Vdp1Wide::modern): chunks before this index come before the first 3D command (drawn under
    // the 3D pass), the rest after it (over it).
    std::size_t split_chunk = ~std::size_t(0);
};

// Walks the list from VRAM address 0 (big-endian VRAM image, 512 KiB).
Vdp1List walk_vdp1_list(const std::uint8_t* vram, int max_commands = 20000);

// Scaled drawing (D0005): the display's w x h dots drawn as W x H dots. Native dot d covers the scaled dots
// [scaled_edge(d), scaled_edge(d + 1) - 1] on each axis.
struct Vdp1Scale {
    int w = 320, h = 224;  // the display's size (TVMD)
    int W = 320, H = 224;  // the scaled size
    int fb_width() const;   // the scaled framebuffer: kVdp1FbWidth x kVdp1FbHeight native dots
    int fb_height() const;
    int fb_w = 512;         // the native framebuffer's width (wider for a widescreen picture past 512 dots)
};
// ceil(d * big / small) for any sign of d (small > 0).
int scaled_edge(int d, int big, int small);

// The same command list walk with every command's vertices and clip rectangles in scaled dots (D0005 decision 3): each
// quad vertex at the near or the far end of its dot's block, whichever side of the quad's centre it lies on (ties by
// its role), texture rows sampled at the centre of each line's share. The native walk above is unchanged.
Vdp1List walk_vdp1_list_scaled(const std::uint8_t* vram, const Vdp1Scale& scale, int max_commands = 20000);

// The widescreen walk (D0005, the enhanced mode only): the display's `width` dots shown `margin` dots wider on each
// side (Hor+). Every drawn command moves right by `margin`, then:
// - 3D commands (`scene`: the VRAM addresses of the commands the capture saw queued, src/game/wide.h) stay there;
// - side commands (`before` / `after` the command at an address: polygons the game cut or dropped at its 4:3 edges,
//   clipped again by the host against the wider extents) are drawn only in the two side strips, inside the current
//   user clip;
// - 2D commands (the rest: HUD, sprites, menus) by `hud`: 0 race (each element, a cluster of touching commands,
//   pinned by its centre: within a sixth of the width of the middle it stays centred, else it keeps its distance to
//   the nearer edge; one spanning the whole width stretches), 1 fixed (all centred), 2 stretch (all stretched).
// The system clip and a user clip spanning the whole width widen with the picture. The caller's Vdp1Scale has
// w = width + 2 * margin.
struct Vdp1Command {
    std::uint8_t b[32];
    // A gouraud command's four colours as captured (the VRAM table at CMDGRDA may hold another polygon's).
    bool has_gouraud = false;
    std::uint16_t gouraud[4] = {};
};
// One 3D polygon of the modern renderer (D0005 decision 8): its command corners A..D in camera space and the
// command's drawing words, drawn as GPU triangles with depth; matches `Poly` in vdp1m.hlsl (16-byte rows).
// The modern depth test's tolerance (camera depth units, about a metre): a polygon within it of the surface a pixel
// shows is drawn in the game's order (D0005 "Depth"). Scenery objects are tested with bias -tolerance (D0005 step 3):
// the plain depth test.
inline constexpr float kModernDepthTolerance = 2.0f;

struct Vdp1Poly3D {
    // Camera X, Y, depth (in units: 16.16 / 65536), and [0][3]: the view's half height in dots (its projection block's
    // +26; 0 none), the walk clips the rows to centre - it .. centre + it - 1 (a 2P view's polygons stay in their half);
    // [1][3]: negative contact fraction for ground, 1 for a particle, [2][3]: 1 for body or extras, 2 for wheels: a particle
    // behind such a part's surface by its sphere's far side is hidden, by plain depth both ways (vdp1m.hlsl
    // depth_pass, D0005 "dust in the car"); else 0; [3][3]: the share of its pixels left out by a 4 x 4 ordered dither
    // at the output pixel (a far course piece fading into the painted backdrop, game/far.cpp), 0 none.
    float corner[4][4];
    std::uint32_t kind;          // 0 textured (distorted sprite), 1 flat (polygon)
    std::uint32_t pmod, colr, srca;
    std::uint32_t tex_w, tex_h, flip;  // bits 0..1 flip, bits 2..4 texture quadrant (0 = whole)
    std::uint32_t gouraud_on;    // 1: gouraud (colour calculation 4) with `gouraud`
    std::uint32_t gouraud[4];    // RGB555 at A..D
    float focal, cx, cy, near_plane;  // projection: focal (dots), centre (native wide dots, filled by the walk), near
    std::int32_t clip[4];        // inclusive rectangle, scaled pixels (filled by the renderer from `native_clip`)
    float bias;                  // depth tested this much nearer (a sprite model's card: its half size), else 0
    std::uint32_t seen;          // the walk reached its anchor (else not drawn)
    std::uint32_t anchor;        // the shown list's command it is drawn with (its view's local coordinates and clip)
    std::uint32_t order;         // the game's draw order (the walk's, by anchor; then the frame's key): drawn in it
    std::int32_t native_clip[4];  // inclusive rectangle, native wide dots (filled by the walk)
    // A round cut-out (a car wheel's side square, game/far.cpp round_wheel): its pixels farther than this from the
    // patch's centre, in half its size (texture space), are not drawn; 0 none.
    float disc;
    // The HD shadow (D0008 point 12): bit k set when the polygon receives Vdp1Wide::casters[k] (a course polygon whose
    // corners' box meets the shadow's); 0 none.
    std::uint32_t shadow;
};
static_assert(sizeof(Vdp1Poly3D) == 184, "Vdp1Poly3D must match the shader's Poly");

// One car's HD shadow for the 3D pass (game::wide::Caster, D0008 point 12): a point of the polygons' camera space in the
// shadow's own axes is to_local . (x, y, z, 1); its footprint x0..x1, z0..z1 at height y, `strength` 0..1. The renderer
// hands them to vdp1m.hlsl as Poly records after the drawn polygons (vdp1m.hlsl shadow_level).
// `quad`: the shadow model's outline, its quads' corners (x, z) wound counter-clockwise, `quads` of them.
constexpr int kShadowQuads = 6;
// Poly records a caster takes (vdp1m.hlsl kCasterRecords): its axes and footprint, then two quads a record.
constexpr int kCasterRecords = 1 + (kShadowQuads + 1) / 2;
struct Vdp1Caster {
    float to_local[3][4];
    float x0, x1, z0, z1, y, strength;
    int quads;
    float quad[kShadowQuads][4][2];
};

// Vdp1Poly3D::seen bits beyond "drawn" (1): a 2D command of the quad walk (no depth test or write), and a polygon
// grown by the dot square in every pass (vdp1m.hlsl).
constexpr std::uint32_t kPolySeen = 1, kPoly2D = 2, kPolyGrow = 4;
// Vdp1Poly3D::kind of a model entry of walk_vdp1_list_quads that only takes its command's place: the command draws
// nothing (app::menu_models: the host's polygons of the model are drawn at their own anchors).
constexpr std::uint32_t kPolyNone = 0xffffffffu;

// The modern renderer's 2D drawing (D0005 decision 8, task of 2026-12-03): the same command list walk, each drawn
// command as one Vdp1Poly3D in native dots (camera X = dot X, Y = -dot Y, depth 1, focal 1, centre 0) for vdp1m.hlsl
// to draw as a quad at the output's size: sprites (normal, scaled) and axis-aligned quads by their dots' outer edges
// (the texture maps exactly onto the dots), other quads by their dots' centres grown by the dot square (the VDP1's
// inclusive edges), lines as one-dot-wide bars. `native_clip` holds the system clip, with the user clip when the
// command draws inside it (drawing outside the user clip is not modelled: drawn unclipped). `models` (sorted by
// anchor): 3D polygons drawn in place of the commands at their anchors (depth-tested, kPoly2D clear), placed by the
// command's corner A (app::menu_models: car select's turning cars).
Vdp1List walk_vdp1_list_quads(const std::uint8_t* vram, std::vector<Vdp1Poly3D>& out,
                              const std::vector<Vdp1Poly3D>* models = nullptr, int max_commands = 20000);

struct Vdp1Wide {
    // In VDP1 dots (the walk's): the 4:3 width and the margin each side. `dot_x` display dots a VDP1 dot (2 in the high
    // resolutions: Supra's 704-dot race over its 352-dot list; the renderer sets it from TVMD), so the VDP2's margin is
    // margin * dot_x; hud_boxes stay in display dots (the grid's), divided for the clustering.
    int width = 320;
    int margin = 0;
    int dot_x = 1;
    int hud = 0;
    // The modern renderer (D0005 decision 8): the 3D commands (scene, side, replace) are not walked; `polys` are drawn
    // as triangles with depth instead, sorted by anchor. The walk fills their view (cx, cy, native_clip, seen) and
    // reports where the 2D commands after the first 3D one start (Vdp1List::split_chunk).
    bool modern = false;
    mutable std::vector<Vdp1Poly3D> polys;
    std::vector<Vdp1Caster> casters;  // the HD shadow's (Vdp1Poly3D::shadow's bits), at most 32
    mutable int inside_2d = 0;  // (census) 2D commands between 3D commands of one view: drawn over the 3D
    std::uint64_t serial = 0;  // numbered by its builder, each build its own (the scaled sprite layer's cache key)
    std::vector<std::uint32_t> scene;  // sorted
    std::vector<std::pair<std::uint32_t, Vdp1Command>> before, after;  // sorted by address, in draw order
    // Polygons the game cut at its 4:3 edges (or at a guard band inside the wide screen), redrawn whole: the game's
    // commands at `suppressed` (sorted) are not drawn, and `replace`'s commands (sorted by address, in draw order) are
    // drawn as 3D at the address of the polygon's first command, over the whole width. The cut moved the polygon's
    // texture; the host's clip against the wide extents keeps it as the polygon maps it (no seam at the old edge).
    std::vector<std::uint32_t> suppressed;
    std::vector<std::pair<std::uint32_t, Vdp1Command>> replace;
    // Filled by the walk: the native boxes (x0 y0 x1 y1, 4:3 display dots) of the suppressed and replacing commands,
    // where the widened centre may differ from the 4:3 picture.
    mutable std::vector<std::array<int, 4>> replaced_boxes;
    // The VDP2 layers that are HUD (bit n: NBGn): drawn at their 4:3 places by `hud` (vdp2.hlsl VDP2_WIDE) instead of
    // being extended into the sides.
    std::uint32_t vdp2_hud_layers = 0;
    // With hud = race: the VDP2 HUD's pieces (native screen boxes x0 y0 x1 y1), clustered with the 2D commands; the
    // walk writes each one's anchor into `hud_grid` (kHudGridW x kHudGridH cells of kHudGridDot dots, 255 = empty),
    // which the composition reads.
    std::vector<std::array<int, 4>> hud_boxes;
    // Each box's layer (NBGn; empty: all one layer). Two VDP2 pieces join one element only on the same layer (Supra's
    // qualifying timer on NBG3 right under the course record on NBG0).
    std::vector<std::uint8_t> hud_box_layers;
    // Elements decided by name, as Kamata decides each one (x0 y0 x1 y1 anchor, native dots): an element whose centre
    // is in a region takes its anchor; the rest follow the centre rule.
    std::vector<std::array<int, 5>> anchor_regions;
    // 768 x 480 native dots: the double-density screens' lower half too (the grid screen's music overlays, rows
    // 335-430 of 448, were cut at 256).
    static constexpr int kHudGridW = 192, kHudGridH = 120, kHudGridDot = 4;
    mutable std::vector<std::uint32_t> hud_grid;
    // Filled by the walk (for reports): 2D elements by anchor (left, centre, right, stretch).
    mutable int elements[4] = {};
};
Vdp1List walk_vdp1_list_wide(const std::uint8_t* vram, const Vdp1Scale& scale, const Vdp1Wide& wide,
                             int max_commands = 20000);

// Texel index of dot i of `count` dots spread over `size` texels (also rows over lines): enlarging (count >= size)
// rounds i * (size - 1) / (count - 1) with ties down; shrinking samples the middle of each dot's share.
std::uint32_t vdp1_texel(std::uint32_t i, std::uint32_t count, std::uint32_t size);

// Gouraud value (RGB555, 5 bits a component) at dot i of n + 1 from g0 to g1, per component. The values step like
// texels (vdp1_texel over |g1 - g0| + 1 levels), counted from the lower value's end: a rising component from g0, a
// falling one from g1 (measured on the oracle: tools/oracle/vdp1probe.py set "gouraud", run g2_gouraud2). Edges step
// by their own dots (edge index and length), lines by their dots.
std::uint32_t vdp1_gouraud_step(std::uint32_t g0, std::uint32_t g1, int i, int n);

}  // namespace spe::gfx
