// VDP2 composition on WARP (deterministic) with hand-built VRAM: a 16-colour cell on NBG0, scrolling, the back
// screen behind transparent dots, the sprite layer over NBG0 by priority, and colour offset; VDP1 drawing.
// Direct3D 12 through src/rhi (D0004 item 5). These checks passed on the Direct3D 11 renderer before it, and on Direct3D 12
// with every picture and framebuffer byte-equal to Direct3D 11's (2026-12-02), before Direct3D 11 was removed.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "app/widescreen.h"

static_assert(spe::app::standings_screen(1, 5, 0x0601cea2));
static_assert(spe::app::standings_screen(1, 5, 0x0601d904));
static_assert(spe::app::standings_screen(1, 5, 0x0601da9c));
static_assert(!spe::app::standings_screen(1, 5, 0x0601d26c));
static_assert(!spe::app::standings_screen(1, 5, 0x0601d504));
static_assert(!spe::app::standings_screen(1, 1, 0x0601d904));

#include "game/car_mesh.h"
#include "game/road_contact.h"
#include "gfx/renderer.h"
#include "gfx/rotation.h"
#include "gfx/vdp1_list.h"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    if (!ok) {
        std::printf("FAIL: %s\n", what);
        ++failures;
    }
}

std::unique_ptr<spe::gfx::Renderer> renderer;

bool compose(const spe::gfx::Vdp2View& view, spe::gfx::Image& im, std::string& error) {
    return renderer->compose(view, im, error);
}

bool draw_vdp1(const spe::gfx::Vdp1View& view, std::vector<std::uint16_t>& fb, std::string& error, int* prims) {
    return renderer->draw_vdp1(view, fb, error, prims);
}

struct Saturn {
    std::vector<std::uint8_t> regs = std::vector<std::uint8_t>(0x120);
    std::vector<std::uint8_t> vram = std::vector<std::uint8_t>(0x80000);
    std::vector<std::uint8_t> cram = std::vector<std::uint8_t>(0x1000);
    std::vector<std::uint16_t> sprite = std::vector<std::uint16_t>(512 * 256);
    static void put16(std::vector<std::uint8_t>& m, std::size_t a, std::uint16_t v) {
        m[a] = std::uint8_t(v >> 8);
        m[a + 1] = std::uint8_t(v);
    }
    void reg(std::size_t off, std::uint16_t v) { put16(regs, off, v); }
};

bool pixel_is(const spe::gfx::Image& im, int x, int y, int r, int g, int b) {
    const std::size_t i = (std::size_t(y) * im.width + x) * 3;
    return im.rgb[i] == r && im.rgb[i + 1] == g && im.rgb[i + 2] == b;
}

// The box resample's CPU reference: Kamata's tap rule (docs/behaviour/render-layer2d.md 2.1, hud_scale.cpp
// hudBoxTaps) with box.hlsl's 10 taps, in float with the shader's own steps (in double a tap border could fall on the
// other side of a whole number).
constexpr int kBoxTaps = 10;
struct BoxTaps {
    int first = 0;
    int count = 0;
    float weight[kBoxTaps] = {};
};
BoxTaps box_taps(float start, float length, float size) {
    BoxTaps t;
    const float longest = float(kBoxTaps - 1);
    if (length > longest) {  // shortened about its centre
        start += (length - longest) * 0.5f;
        length = longest;
    }
    const float from = std::max(start, 0.0f), to = std::min(start + length, size);
    if (to <= from) return t;
    t.first = int(std::floor(from));
    t.count = std::min(int(std::ceil(to)) - t.first, kBoxTaps);
    for (int i = 0; i < t.count; ++i) {
        const float p = float(t.first + i);
        t.weight[i] = (std::min(start + length, p + 1.0f) - std::max(start, p)) / length;
    }
    return t;
}

// `pic` box-resampled into `vp` of a w x h output, black around it.
spe::gfx::Image box_reference(const spe::gfx::Image& pic, int w, int h, const spe::gfx::Viewport& vp) {
    spe::gfx::Image out{w, h, std::vector<std::uint8_t>(std::size_t(w) * h * 3)};
    const float sx = float(pic.width) / vp.width, sy = float(pic.height) / vp.height;
    for (int y = int(vp.y); y < int(vp.y + vp.height); ++y) {
        const BoxTaps down = box_taps((float(y) - vp.y) * sy, sy, float(pic.height));
        for (int x = int(vp.x); x < int(vp.x + vp.width); ++x) {
            const BoxTaps across = box_taps((float(x) - vp.x) * sx, sx, float(pic.width));
            float sum[3] = {};
            for (int j = 0; j < down.count; ++j) {
                float row[3] = {};
                for (int i = 0; i < across.count; ++i) {
                    const std::uint8_t* p = &pic.rgb[(std::size_t(down.first + j) * pic.width + across.first + i) * 3];
                    for (int c = 0; c < 3; ++c) row[c] += across.weight[i] * (p[c] / 255.0f);
                }
                for (int c = 0; c < 3; ++c) sum[c] += down.weight[j] * row[c];
            }
            for (int c = 0; c < 3; ++c)
                out.rgb[(std::size_t(y) * w + x) * 3 + c] = std::uint8_t(std::lround(std::clamp(sum[c], 0.0f, 1.0f) * 255));
        }
    }
    return out;
}

// The box test's display (320 x 224 dots, black ground): one-dot stripes, a one-dot checkerboard, single dots, two
// blocks touching across (A left, B right) and down (A above, B below), and two one-dot white lines.
constexpr int kBoxW = 320, kBoxH = 224;
constexpr std::uint8_t kBoxA[3] = {200, 40, 10}, kBoxB[3] = {10, 90, 220};
std::array<std::uint8_t, 3> box_dot(int x, int y) {
    using C = std::array<std::uint8_t, 3>;
    if (y < 112) {
        if (x < 80) return x % 2 ? C{0, 0, 0} : C{255, 255, 255};                                   // stripes
        if (x < 160) return (x + y) % 2 ? C{255, 64, 0} : C{0, 128, 255};                          // checkerboard
        if (x < 240) return x % 8 == 4 && y % 8 == 4 ? C{std::uint8_t(x), 255, std::uint8_t(y * 2)} : C{0, 0, 0};
        if (y >= 8 && y < 104) return x < 280 ? C{kBoxA[0], kBoxA[1], kBoxA[2]} : C{kBoxB[0], kBoxB[1], kBoxB[2]};
        return C{0, 0, 0};
    }
    if (x == 40 && y >= 120 && y < 216) return C{255, 255, 255};                                   // a line down
    if (y == 168 && x >= 80 && x < 180) return C{255, 255, 255};                                   // a line across
    if (x >= 200 && x < 300 && y >= 120 && y < 216)
        return y < 168 ? C{kBoxA[0], kBoxA[1], kBoxA[2]} : C{kBoxB[0], kBoxB[1], kBoxB[2]};
    return C{0, 0, 0};
}

// The output pixels [lo, hi] along one axis whose footprint [(p - v) step, (p - v + 1) step) lies wholly in display
// dots [a, b) (k picture pixels a dot; `v` the viewport's start, `step` picture pixels an output pixel).
void box_inside(float v, float step, int k, int a, int b, int& lo, int& hi) {
    lo = int(std::ceil(v + float(a * k) / step));
    hi = int(std::floor(v + float(b * k) / step)) - 1;
}

}  // namespace

int main() {
    {
        using spe::game::wide::road_contact;
        constexpr int u = 65536;
        const std::int32_t across[]{-u, u, u, -u}, along[]{4*u, 4*u, 12*u, 12*u};
        const std::int32_t low[]{-u, -u, -u, -u}, high[]{-4*u, -4*u, -4*u, -4*u};
        const float side = road_contact(across, low, along, 0, u, 0);
        check(side > 0 && side > road_contact(across, high, along, 0, u, 0), "Low camera contact allowance");
        check(side == road_contact(low, across, along, u, 0, 0), "Road contact follows camera roll");
        check(road_contact(low, across, along, 0, u, 0) == 0, "No road clearance on walls");
        check(road_contact(low, low, low, 0, u, 0) == 0, "Ignore degenerate road faces");
    }
    {
        using namespace spe::game::car_mesh;
        const Panel blade{1, {Point{160,210,-550}, {-160,210,-550}, {-160,190,-490}, {160,190,-490}}};
        const auto box = rebuild({blade}, 330, -330);
        check(box.size() == 6, "Wing has two skins and four returns");
        if (box.size() == 6) {
            for (int k = 0; k < 4; ++k) {
                const int next = (k + 1) % 4;
                check(box[0].v[k][1] > box[1].v[k][1] && box[2+k].v ==
                      std::array<Point,4>{box[0].v[k], box[0].v[next], box[1].v[next], box[1].v[k]},
                      "Wing skins are joined along every edge");
            }
        }
        const Panel warped{2, {Point{0,0,0}, {100,0,0}, {100,100,20}, {0,100,0}}};
        const auto patches = rebuild({warped}, 330, -330);
        check(patches.size() == 4, "Warped panel split");
        for (std::size_t k = 0; k < patches.size(); ++k) {
            const auto& p = patches[k];
            check(p.record == warped.record && p.tile == k+1 &&
                  std::find(p.v.begin(), p.v.end(), Point{50,50,5}) != p.v.end(),
                  "Patches share the bilinear centre and preserve their texture quadrants");
        }
        const Panel arch{3, {Point{230,-65,250}, {230,65,290}, {230,65,370}, {230,-65,410}}};
        const auto lined = rebuild({arch}, 330, -330);
        check(lined.size() == 8 && lined[1].v[2][0] < arch.v[0][0],
              "Wheel arch has recessed returns and a closed inner wall");
    }
    // Round 1 at the line. In the 704-dot display the flashing time grows towards both side panels.
    {
        using namespace spe::gfx;
        std::vector<std::uint8_t> vram(0x80000);
        vram[0] = 0x80;
        Vdp1Wide wide;
        wide.width = 352;
        wide.dot_x = 2;
        wide.margin = 59;
        const auto anchor = [&](int x, int y) {
            constexpr int d = Vdp1Wide::kHudGridDot;
            return wide.hud_grid[(y / d) * Vdp1Wide::kHudGridW + x / d];
        };
        for (bool flash : {false, true, false}) {
            wide.hud_boxes = {{16, 8, 191, 71}, {520, 8, 687, 71},
                              {flash ? 208 : 304, 40, flash ? 495 : 399, flash ? 79 : 63}};
            wide.hud_box_layers = {0, 0, 0};
            walk_vdp1_list_wide(vram.data(), {}, wide);
            check(anchor(16, 8) == 0 && anchor(352, 40) == 1 && anchor(520, 8) == 2,
                  "Flashing lap time preserves both race HUD anchors");
        }
        wide.hud_boxes = {{192, 40, 223, 63}, {272, 40, 399, 63}};
        wide.hud_box_layers = {3, 3};
        walk_vdp1_list_wide(vram.data(), {}, wide);
        check(anchor(192, 40) == 1 && anchor(272, 40) == 1, "Qualifying timer stays together across a digit gap");
    }
    // The projected width of a wing crosses one native dot during a camera pan.
    // Extra coverage should taper off, and never apply to wheels or the track.
    {
        using namespace spe::gfx;
        std::vector<std::uint8_t> vram(0x80000);
        vram[0x20] = 0x80;
        Vdp1Wide wide;
        wide.modern = true;
        wide.scene = {0};
        const auto panel = [&](float thickness, float part) {
            Vdp1Poly3D p{};
            p.focal = 1;
            p.near_plane = 0.1f;
            for (auto& v : p.corner) v[2] = 1;
            p.corner[1][0] = p.corner[2][0] = 12;
            p.corner[2][1] = p.corner[3][1] = thickness;
            p.corner[2][3] = part;
            wide.polys.push_back(p);
        };
        panel(0.25f, 1);
        panel(0.75f, 1);
        panel(1.0f, 1);
        panel(0.25f, 0);
        panel(0.25f, 2);
        panel(0.25f, 1);
        wide.polys.back().corner[0][2] = 0;
        walk_vdp1_list_wide(vram.data(), {}, wide);
        const auto& p = wide.polys;
        check((p[0].seen & kPolyGrow) && (p[1].seen & kPolyGrow) && (p[0].seen >> 8) > (p[1].seen >> 8),
              "Thin car panel coverage tapers with projected width");
        for (int i = 2; i < 6; ++i) check(p[i].seen == kPolySeen, "No expansion outside thin car panels");
    }
    // The 2-player split: a polygon that asks for the user clip keeps its view's window when the command it is
    // anchored at lies wholly inside it and has no clip bit (player 1's road was drawn over player 2's view).
    {
        using namespace spe::gfx;
        std::vector<std::uint8_t> vram(0x80000);
        vram[0x01] = 8;                       // user clip: 0,0 - 352,112 (player 1's window)
        vram[0x14] = 0x01, vram[0x15] = 0x60, vram[0x17] = 112;
        vram[0x21] = 2;                       // the 3D command, mode 0x0880: no user clip
        vram[0x24] = 0x08, vram[0x25] = 0x80;
        vram[0x40] = 0x80;
        Vdp1Wide wide;
        wide.width = 352;
        wide.modern = true;
        wide.scene = {0x20};
        for (const std::uint32_t pmod : {0x480u, 0x880u}) {
            Vdp1Poly3D p{};
            p.focal = 1;
            p.near_plane = 0.1f;
            p.anchor = 0x20;
            p.pmod = pmod;
            for (auto& v : p.corner) v[2] = 1;
            wide.polys.push_back(p);
        }
        walk_vdp1_list_wide(vram.data(), {}, wide);
        check(wide.polys[0].seen && wide.polys[0].native_clip[1] == 0 && wide.polys[0].native_clip[3] == 112,
              "A polygon keeps its view's window at an unclipped command");
        check(wide.polys[1].seen && wide.polys[1].native_clip[3] > 112, "No window for a polygon that asks for none");
        // The garage between the heat and the race: its view's window is inverted (176,112 to -176,-176), so none.
        vram[0x0d] = 176, vram[0x0f] = 112;
        vram[0x14] = vram[0x16] = 0xff, vram[0x15] = vram[0x17] = 0x50;
        for (auto& p : wide.polys) p.seen = 0;
        walk_vdp1_list_wide(vram.data(), {}, wide);
        const auto& c = wide.polys[0].native_clip;
        check(wide.polys[0].seen && c[0] == 0 && c[1] == 0 && c[2] >= 351 && c[3] >= 223,
              "An inverted window hides nothing");
    }
    std::string error;
    renderer = spe::gfx::Renderer::create(true, error);
    if (!renderer) {
        std::printf("SKIP: no WARP device: %s\n", error.c_str());
        return 77;
    }

    Saturn s;
    s.reg(0x00, 0x8000);  // TVMD: display on, 320 x 224
    s.reg(0x20, 0x0001);  // BGON: NBG0
    s.reg(0x30, 0x8000);  // PNCN0: 1-word pattern names
    s.reg(0xf8, 0x0006);  // PRINA: NBG0 priority 6
    s.reg(0x78, 0x0001);  // ZMXIN0, ZMYIN0 = 1.0 (no zoom)
    s.reg(0x7c, 0x0001);
    s.reg(0xac, 0x0003);  // BKTA = 0x3FFFF words: back-screen colour at 0x7FFFE
    s.reg(0xae, 0xffff);
    Saturn::put16(s.vram, 0x7fffe, 0x7c00);  // blue
    Saturn::put16(s.vram, 0x0000, 0x1100);   // cell (0,0): palette 1, character 0x100 (at 0x2000)
    s.vram[0x2000] = 0x12;                   // row 0: dots 1, 2, then transparent
    Saturn::put16(s.cram, 17 * 2, 0x001f);   // palette 1 dot 1: red
    Saturn::put16(s.cram, 18 * 2, 0x03e0);   // palette 1 dot 2: green

    spe::gfx::Vdp2View view{s.regs.data(), s.vram.data(), s.cram.data(), nullptr};
    spe::gfx::Image im;
    check(compose(view, im, error), error.c_str());
    check(im.width == 320 && im.height == 224, "320 x 224 from TVMD");
    // 5-bit components expand by a plain shift (31 -> 248), as the oracle's frames show.
    check(pixel_is(im, 0, 0, 248, 0, 0), "NBG0 dot 1 is red");
    check(pixel_is(im, 1, 0, 0, 248, 0), "NBG0 dot 2 is green");
    check(pixel_is(im, 2, 0, 0, 0, 248), "transparent dot shows the back screen");

    s.reg(0x70, 0x0001);  // SCXIN0 = 1
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 248, 0), "scrolled one dot left");
    s.reg(0x70, 0x0000);

    // NBG0 line scroll X (SCRCTL 0x32 as the attract ranking sets it: one table longword per 8 lines at LSTA0,
    // 11.8 in bits 26-8, added to the screen scroll). Row 1 of the character repeats row 0.
    s.vram[0x2004] = 0x12;
    s.reg(0x9a, 0x0032);
    s.reg(0xa0, 0x0003);  // LSTA0 = 0x3FF00 words: table at 0x7FE00
    s.reg(0xa2, 0xff00);
    Saturn::put16(s.vram, 0x7fe00, 0x0001);  // lines 0-7: +1
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 248, 0) && pixel_is(im, 0, 1, 0, 248, 0), "line scroll: lines 0-7 one dot left");
    s.reg(0x9a, 0x0002);  // interval 1: line 1 takes the second longword (0)
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 248, 0) && pixel_is(im, 0, 1, 248, 0, 0), "line scroll: interval of one line");
    s.reg(0x9a, 0x0032);
    Saturn::put16(s.vram, 0x7fe00, 0xfe00);  // -512 (11-bit wrap) with the screen scroll at +512: the ranking's 0
    s.reg(0x70, 0x0200);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 248, 0, 0), "line scroll: negative values wrap at 11 bits");
    s.reg(0x70, 0x0000);
    s.reg(0x9a, 0x0000);
    Saturn::put16(s.vram, 0x7fe00, 0x0000);
    s.vram[0x2004] = 0x00;

    // Windows, as measured on the oracle's menu with injected window registers: X in half dots at 320/352 wide,
    // ends inclusive; area bit clear hides the inside, set the outside; bit 7 joins W0 and W1 by AND, else OR.
    s.reg(0xc0, 2); s.reg(0xc2, 0); s.reg(0xc4, 3); s.reg(0xc6, 0);  // W0: dot 1 of line 0
    s.reg(0xc8, 0); s.reg(0xca, 0); s.reg(0xcc, 1); s.reg(0xce, 0);  // W1: dot 0 of line 0
    s.reg(0xd0, 0x0002);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 248, 0, 0) && pixel_is(im, 1, 0, 0, 0, 248), "window W0 hides its inside");
    s.reg(0xd0, 0x0003);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 0, 248) && pixel_is(im, 1, 0, 0, 248, 0), "window W0 area bit hides the outside");
    s.reg(0xd0, 0x000a);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 0, 248) && pixel_is(im, 1, 0, 0, 0, 248), "windows W0 OR W1");
    s.reg(0xd0, 0x008a);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 248, 0, 0) && pixel_is(im, 1, 0, 0, 248, 0), "windows W0 AND W1");
    s.reg(0xd0, 0x0000);
    for (std::size_t r = 0xc0; r < 0xd0; r += 2) s.reg(r, 0);

    // Sprite type 0 word: priority select 0, colour 17 (red); PRISA gives it priority 7 over NBG0's 6.
    s.sprite[1] = 17;
    s.reg(0xf0, 0x0007);
    view.sprite = s.sprite.data();
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 1, 0, 248, 0, 0), "sprite over NBG0 by priority");
    check(pixel_is(im, 0, 0, 248, 0, 0), "NBG0 where the sprite is empty");

    // Colour offset A on NBG0: red -8.
    s.reg(0x110, 0x0001);
    s.reg(0x114, 0x01f8);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 240, 0, 0), "colour offset A on NBG0");
    s.reg(0x110, 0x0000);

    // Colour RAM mode 1 (2048 entries): palette 0x41 (supplementary bits from PNCN0) dot 1 is entry 0x411, not
    // its 1024-entry wrap 0x011. fxc once compiled the mode's wrap mask to 1024 entries for every mode.
    s.reg(0x0e, 0x1000);
    s.reg(0x30, 0x8000 | (4 << 5));
    Saturn::put16(s.cram, 0x411 * 2, 0x7c00);  // blue
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 0, 248), "colour RAM mode 1 reaches entries 0x400-0x7FF");
    s.reg(0x0e, 0x0000);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 248, 0, 0), "colour RAM mode 0 wraps at 1024 entries");
    s.reg(0x30, 0x8000);

    // Display off: black.
    s.reg(0x00, 0x0000);
    check(compose(view, im, error), error.c_str());
    check(pixel_is(im, 0, 0, 0, 0, 0), "TVMD.DISP off is black");

    // VDP1: a normal 8x1 sprite (4-bit colour bank) at (2,3), then a flat polygon, then the end.
    std::vector<std::uint8_t> v1(0x80000);
    auto cmd = [&](std::size_t at, std::initializer_list<std::uint16_t> words) {
        std::size_t i = 0;
        for (std::uint16_t w : words) Saturn::put16(v1, at + 2 * i++, w);
    };
    cmd(0x00, {0x0000, 0, 0x0000, 0x0100, 0x1000 / 8, 0x0101, 2, 3});              // sprite: colour bank 0x100
    cmd(0x20, {0x0004, 0, 0x00c0, 0x0222, 0, 0, 10, 10, 13, 10, 13, 12, 10, 12});  // polygon (10,10)-(13,12)
    cmd(0x40, {0x8000});
    v1[0x1000] = 0x12;  // dots 1, 2
    v1[0x1001] = 0x30;  // dot 3, then transparent 0
    std::vector<std::uint16_t> fb;
    int prims = 0;
    check(draw_vdp1({v1.data(), 0}, fb, error, &prims), error.c_str());
    check(prims == 2, "two primitives");
    check(fb[3 * 512 + 2] == 0x101 && fb[3 * 512 + 3] == 0x102 && fb[3 * 512 + 4] == 0x103, "sprite dots");
    check(fb[3 * 512 + 5] == 0, "transparent sprite dot leaves the erase value");
    check(fb[10 * 512 + 10] == 0x222 && fb[12 * 512 + 13] == 0x222, "polygon corners are inclusive");
    check(fb[13 * 512 + 13] == 0 && fb[10 * 512 + 14] == 0, "polygon stops at its corners");

    // VDP1 gouraud shading (colour calculation 4, CMDGRDA * 8 = table of four RGB555 values): each component of an
    // RGB dot plus (value - 16), clamped; values step like texels over the levels between the ends (oracle probe
    // g2_gouraud2). One-line polygons: R from 16 (A) to 19 (B) over 5 dots on colour R 8 (16 17 17 18 19), and the
    // same falling (19 to 16: 19 18 17 17 16, stepped from the far end); then R 31 on colour R 30 (clamped at 31).
    {
        std::vector<std::uint8_t> g(0x80000);
        auto gcmd = [&](std::size_t at, std::initializer_list<std::uint16_t> words) {
            std::size_t i = 0;
            for (std::uint16_t w : words) Saturn::put16(g, at + 2 * i++, w);
        };
        gcmd(0x00, {0x0004, 0, 0x00c4, 0x8008, 0, 0, 0, 20, 4, 20, 4, 20, 0, 20, 0x2000 / 8, 0});
        gcmd(0x20, {0x0004, 0, 0x00c4, 0x801e, 0, 0, 0, 22, 1, 22, 1, 22, 0, 22, 0x2008 / 8, 0});
        gcmd(0x40, {0x0004, 0, 0x00c4, 0x8008, 0, 0, 0, 24, 4, 24, 4, 24, 0, 24, 0x2010 / 8, 0});
        // The name entry's letters (oracle c1_ne 29912, drawn 100% equal): untextured RGB polygon, CMDPMOD 0x04C4
        // (user clip on, colour mode bits 0), colour 0xF4C1 (R 1, G 6, B 29), flat table 0x6739 (25 each): + 9,
        // 0xFDEA (72 such words in the oracle's framebuffer vdp1fb_29912).
        gcmd(0x60, {0x0004, 0, 0x04c4, 0xf4c1, 0, 0, 0, 26, 2, 26, 2, 26, 0, 26, 0x2018 / 8, 0});
        gcmd(0x80, {0x8000});
        const std::uint16_t t3[4] = {0x4213, 0x4210, 0x4210, 0x4213};  // R 19 -> 16
        for (int i = 0; i < 4; ++i) Saturn::put16(g, 0x2010 + 2 * i, t3[i]);
        for (int i = 0; i < 4; ++i) Saturn::put16(g, 0x2018 + 2 * i, 0x6739);
        const std::uint16_t t1[4] = {0x4210, 0x4213, 0x4213, 0x4210};  // R 16 -> 19, G and B 16
        const std::uint16_t t2[4] = {0x421f, 0x421f, 0x421f, 0x421f};  // R 31
        for (int i = 0; i < 4; ++i) {
            Saturn::put16(g, 0x2000 + 2 * i, t1[i]);
            Saturn::put16(g, 0x2008 + 2 * i, t2[i]);
        }
        std::vector<std::uint16_t> gfb;
        check(draw_vdp1({g.data(), 0}, gfb, error, nullptr), error.c_str());
        bool ramp = true, fall = true;
        const int expect[5] = {8, 9, 9, 10, 11}, expect_fall[5] = {11, 10, 9, 9, 8};
        for (int x = 0; x < 5; ++x) {
            ramp = ramp && gfb[20 * 512 + x] == (0x8000 | expect[x]);
            fall = fall && gfb[24 * 512 + x] == (0x8000 | expect_fall[x]);
        }
        check(ramp, "gouraud: rising R steps like texels along the line");
        check(fall, "gouraud: falling R steps from the line's far end");
        check(gfb[22 * 512 + 0] == 0x801f && gfb[22 * 512 + 1] == 0x801f, "gouraud: components clamp at 31");
        check(gfb[26 * 512 + 0] == 0xfdea && gfb[26 * 512 + 2] == 0xfdea,
              "gouraud: name entry polygon (0x04C4, 0xF4C1, table 0x6739) gets + 9 per component, B clamped");
    }

    // VDP1 line walking (D0002): the expected values are the oracle's own framebuffer words for the same commands
    // (probe runs local/oracle/probe_vdp1_b and _c, tools/oracle/vdp1probe.py). Textures are 16-bit RGB words that
    // name their texel: 0x8000 | ty << 6 | tx.
    {
        std::vector<std::uint8_t> v(0x80000);
        std::size_t at = 0;
        auto command = [&](std::uint16_t ctrl, std::uint16_t pmod, std::uint32_t tex, int w, int h,
                           std::initializer_list<int> pts) {
            std::vector<std::uint16_t> words = {ctrl, 0, pmod, 0, std::uint16_t(tex / 8), std::uint16_t((w / 8) << 8 | h)};
            for (int p : pts) words.push_back(std::uint16_t(p));
            for (std::size_t i = 0; i < words.size(); ++i) Saturn::put16(v, at + 2 * i, words[i]);
            at += 0x20;
        };
        auto texture = [&](std::uint32_t addr, int w, int h) {
            for (int ty = 0; ty < h; ++ty)
                for (int tx = 0; tx < w; ++tx)
                    Saturn::put16(v, addr + 2 * std::size_t(ty * w + tx), std::uint16_t(0x8000 | ty << 6 | tx));
        };
        const std::uint32_t t8 = 0x10000, t32 = 0x10100, t16 = 0x10900, t64x16 = 0x10b00, t16x64 = 0x11300;
        texture(t8, 8, 8), texture(t32, 32, 32), texture(t16, 16, 16), texture(t64x16, 64, 16), texture(t16x64, 16, 64);
        const std::uint16_t rgb = 0x08e8, hss = 0x1000;  // pre-clipping off, ECD, SPD, 16-bit RGB; high-speed shrink
        command(0x0002, rgb, t8, 8, 8, {130, 110, 149, 110, 149, 122, 130, 122});        // 8 x 8 onto 20 x 13
        command(0x0002, rgb, t32, 32, 32, {160, 110, 172, 110, 172, 118, 160, 118});     // 32 x 32 onto 13 x 9
        command(0x0002, rgb | hss, t32, 32, 32, {180, 110, 192, 110, 192, 118, 180, 118});
        command(0x0012, rgb, t16, 16, 16, {10, 150, 35, 150, 35, 170, 10, 170});         // flipped: 16 onto 26
        command(0x0002, rgb, t64x16, 64, 16, {110, 55, 114, 70, 114, 70, 110, 55});      // one line, 16 dots
        command(0x0002, rgb, t64x16, 64, 16, {110, 92, 98, 103, 98, 103, 110, 92});      // one line, 13 dots
        command(0x0002, rgb, t16x64, 16, 64, {242, 55, 242, 55, 226, 51, 226, 51});      // one edge, 17 lines
        command(0x0004, 0x08c0 | 0x0100, 0, 0, 0, {300, 10, 303, 10, 303, 12, 300, 12}); // mesh polygon
        Saturn::put16(v, at, 0x8000);
        Saturn::put16(v, at - 0x20 + 6, 0x0333);  // the polygon's colour
        check(draw_vdp1({v.data(), 0}, fb, error, &prims), error.c_str());
        auto tx_row = [&](int x, int y, int n) {
            std::vector<int> out;
            for (int i = 0; i < n; ++i) out.push_back(fb[std::size_t(y) * 512 + x + i] & 63);
            return out;
        };
        auto ty_col = [&](int x, int y, int n) {
            std::vector<int> out;
            for (int i = 0; i < n; ++i) out.push_back((fb[std::size_t(y + i) * 512 + x] >> 6) & 63);
            return out;
        };
        check(tx_row(130, 110, 20) == std::vector<int>{0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 6, 6, 6, 7, 7},
              "VDP1 enlarging: texels rounded, ties down");
        check(ty_col(130, 110, 13) == std::vector<int>{0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6, 7}, "VDP1 enlarging: rows");
        check(tx_row(160, 110, 13) == std::vector<int>{1, 3, 6, 8, 11, 13, 16, 18, 20, 23, 25, 28, 30},
              "VDP1 shrinking: the middle of each dot's share");
        check(ty_col(160, 110, 9) == std::vector<int>{1, 5, 8, 12, 16, 19, 23, 26, 30}, "VDP1 shrinking: rows");
        check(tx_row(180, 110, 13) == std::vector<int>{0, 2, 6, 8, 10, 12, 16, 18, 20, 22, 24, 28, 30},
              "VDP1 high-speed shrink: stepping over the even texels");
        check(ty_col(180, 110, 9) == std::vector<int>{1, 5, 8, 12, 16, 19, 23, 26, 30}, "VDP1 high-speed shrink: rows unchanged");
        check(tx_row(10, 150, 26) == std::vector<int>{15, 14, 14, 13, 13, 12, 11, 11, 10, 10, 9, 8, 8,
                                                      7, 7, 6, 5, 5, 4, 4, 3, 2, 2, 1, 1, 0},
              "VDP1 horizontal flip: the stepping runs from the other end");
        // Lines: every dot and its texel, extra dots included (x, y, tx).
        auto line_is = [&](int x0, int y0, int x1, int y1, std::initializer_list<std::array<int, 3>> dots) {
            std::vector<std::uint16_t> want(std::size_t((x1 - x0 + 1) * (y1 - y0 + 1)));
            for (const auto& d : dots) want[std::size_t((d[1] - y0) * (x1 - x0 + 1) + d[0] - x0)] = std::uint16_t(0x8000 | 8 << 6 | d[2]);
            for (int y = y0; y <= y1; ++y)
                for (int x = x0; x <= x1; ++x)
                    if (fb[std::size_t(y) * 512 + x] != want[std::size_t((y - y0) * (x1 - x0 + 1) + x - x0)]) return false;
            return true;
        };
        check(line_is(108, 54, 116, 71, {{110, 55, 2}, {110, 56, 6}, {111, 56, 10}, {111, 57, 10}, {111, 58, 14},
                                         {111, 59, 18}, {111, 60, 22}, {112, 60, 26}, {112, 61, 26}, {112, 62, 30},
                                         {112, 63, 34}, {112, 64, 38}, {113, 64, 42}, {113, 65, 42}, {113, 66, 46},
                                         {113, 67, 50}, {113, 68, 54}, {114, 68, 58}, {114, 69, 58}, {114, 70, 62}}),
              "VDP1 line, x and y the same way: extra dot at (new x, old y) with the next step's texel");
        check(line_is(96, 91, 112, 104, {{110, 92, 2}, {109, 93, 7}, {110, 93, 7}, {108, 94, 12}, {109, 94, 12},
                                         {107, 95, 17}, {108, 95, 17}, {106, 96, 22}, {107, 96, 22}, {104, 97, 32},
                                         {105, 97, 27}, {106, 97, 27}, {103, 98, 36}, {104, 98, 36}, {102, 99, 41},
                                         {103, 99, 41}, {101, 100, 46}, {102, 100, 46}, {100, 101, 51}, {101, 101, 51},
                                         {99, 102, 56}, {100, 102, 56}, {98, 103, 61}, {99, 103, 61}}),
              "VDP1 line, x and y opposite ways: extra dot at (old x, new y)");
        // An edge walked from its far end (major axis negative): ties of the minor axis round toward that end.
        const int edge[][2] = {{226, 51}, {227, 51}, {228, 51}, {229, 52}, {230, 52}, {231, 52}, {232, 52}, {233, 53}, {234, 53},
                               {235, 53}, {236, 53}, {237, 54}, {238, 54}, {239, 54}, {240, 54}, {241, 55}, {242, 55}};
        int edge_dots = 0;
        for (int y = 50; y <= 56; ++y)
            for (int x = 224; x <= 244; ++x) edge_dots += fb[std::size_t(y) * 512 + x] != 0;
        bool edge_ok = edge_dots == 17;
        for (const auto& d : edge) edge_ok = edge_ok && fb[std::size_t(d[1]) * 512 + d[0]] != 0;
        check(edge_ok, "VDP1 edge from its far end: ties toward that end");
        check(fb[10 * 512 + 300] == 0x333 && fb[10 * 512 + 301] == 0 && fb[11 * 512 + 301] == 0x333,
              "VDP1 mesh: dots with odd x + y left out");
    }

    // RBG0 rotation parameters: identity matrix, scale 1, screen start (10, 20), one dot = one field unit in X, one
    // line = 2 units in Y, a move of (100, 0): line v starts at (110, 20 + 2v) and steps (1, 0).
    {
        std::vector<std::uint8_t> regs(0x120), vram(0x80000);
        auto w16 = [](std::uint8_t* p, std::uint32_t v) { p[0] = std::uint8_t(v >> 8), p[1] = std::uint8_t(v); };
        auto w32 = [](std::uint8_t* p, std::uint32_t v) {
            p[0] = std::uint8_t(v >> 24), p[1] = std::uint8_t(v >> 16), p[2] = std::uint8_t(v >> 8), p[3] = std::uint8_t(v);
        };
        w16(&regs[0xBC], 0x0003);
        w16(&regs[0xBE], 0xFF80);  // table at 0x7FF00
        std::uint8_t* t = &vram[0x7FF00];
        w32(t + 0x00, 10u << 16);  // Xst = 10 (S12.10 at bit 6)
        w32(t + 0x04, 20u << 16);  // Yst = 20
        w32(t + 0x10, 2u << 16);   // dYst = 2 per line
        w32(t + 0x14, 1u << 16);   // dX = 1 per dot
        w32(t + 0x1C, 1u << 16);   // A = 1
        w32(t + 0x2C, 1u << 16);   // E = 1
        w32(t + 0x44, 100u << 16); // Mx = 100
        w32(t + 0x4C, 1u << 16);   // kx = 1 (S7.16)
        w32(t + 0x50, 1u << 16);   // ky = 1
        std::array<spe::gfx::RotationLine, spe::gfx::kRotationLines> lines{};
        spe::gfx::rotation_lines(regs.data(), vram.data(), lines);
        check(lines[0].x0 == 110 << 16 && lines[0].y0 == 20 << 16, "rotation line 0 starts at (110, 20)");
        check(lines[5].y0 == 30 << 16 && lines[5].dx == 1 << 16 && lines[5].dy == 0, "rotation line 5 and its step");
    }

    // RBG0 rotation parameter B and the parameter switch (RPMD), as the 2 Player Battle race sets it (RPMD 3,
    // WCTLD 0x0083: W0 with its area outside, so B below the top view): table A at RPTA, B 0x80 bytes after it.
    // A maps dot (x, y) to field (x, y), B to (x + 8, y); field cell 0 is red, cell 1 green.
    {
        Saturn r;
        auto w32 = [&](std::size_t a, std::uint32_t v) {
            Saturn::put16(r.vram, a, std::uint16_t(v >> 16));
            Saturn::put16(r.vram, a + 2, std::uint16_t(v));
        };
        r.reg(0x00, 0x8000);  // TVMD: display on, 320 x 224
        r.reg(0x20, 0x0010);  // BGON: RBG0
        r.reg(0x38, 0x8000);  // PNCR: 1-word pattern names, 16 colours (CHCTLB 0)
        r.reg(0xfc, 0x0006);  // PRIR: RBG0 priority 6
        r.reg(0xac, 0x0003);  // back screen at 0x7FFFE: blue
        r.reg(0xae, 0xffff);
        Saturn::put16(r.vram, 0x7fffe, 0x7c00);
        r.reg(0xbc, 0x0003);  // RPTA: table A at 0x7FF00, B at 0x7FF80
        r.reg(0xbe, 0xff80);
        for (std::size_t t : {std::size_t(0x7ff00), std::size_t(0x7ff80)}) {
            w32(t + 0x10, 1u << 16);  // dYst = 1 per line
            w32(t + 0x14, 1u << 16);  // dX = 1 per dot
            w32(t + 0x1c, 1u << 16);  // A = 1
            w32(t + 0x2c, 1u << 16);  // E = 1
            w32(t + 0x4c, 1u << 16);  // kx = 1
            w32(t + 0x50, 1u << 16);  // ky = 1
        }
        w32(0x7ff80 + 0x44, 8u << 16);  // B: Mx = 8
        Saturn::put16(r.vram, 0x0000, 0x1100);  // cell 0: palette 1, character 0x100
        Saturn::put16(r.vram, 0x0002, 0x1101);  // cell 1: character 0x101
        r.vram[0x2000] = r.vram[0x2004] = 0x11;  // rows 0-1: dot 1 (red)
        r.vram[0x2020] = r.vram[0x2024] = 0x22;  // rows 0-1: dot 2 (green)
        Saturn::put16(r.cram, 17 * 2, 0x001f);
        Saturn::put16(r.cram, 18 * 2, 0x03e0);
        r.reg(0xc4, 0x02c0);  // W0: lines 0-0, the full width
        r.reg(0xd6, 0x0083);  // WCTLD: rotation parameter window W0, area outside
        spe::gfx::Vdp2View rv{r.regs.data(), r.vram.data(), r.cram.data(), nullptr};
        check(compose(rv, im, error), error.c_str());
        check(pixel_is(im, 0, 0, 248, 0, 0) && pixel_is(im, 0, 1, 248, 0, 0), "RPMD 0: parameter A everywhere");
        r.reg(0xb0, 0x0001);
        check(compose(rv, im, error), error.c_str());
        check(pixel_is(im, 0, 0, 0, 248, 0) && pixel_is(im, 0, 1, 0, 248, 0), "RPMD 1: parameter B everywhere");
        r.reg(0xb0, 0x0003);
        check(compose(rv, im, error), error.c_str());
        check(pixel_is(im, 0, 0, 248, 0, 0) && pixel_is(im, 0, 1, 0, 248, 0),
              "RPMD 3: parameter B in the rotation parameter window's area, A elsewhere");
    }

    // Scaled drawing (D0005): block edges round up for any sign; a normal sprite and an axis-aligned polygon over
    // NBG0 and the back screen, drawn at 2x and 3x, are the native picture with each dot repeated N x N times.
    {
        check(spe::gfx::scaled_edge(-3, 3, 2) == -4 && spe::gfx::scaled_edge(3, 3, 2) == 5 &&
                  spe::gfx::scaled_edge(-2, 3, 2) == -3,
              "scaled_edge is ceil(d * big / small)");
        Saturn q;
        q.reg(0x00, 0x8000);  // TVMD: display on, 320 x 224
        q.reg(0x20, 0x0001);  // BGON: NBG0
        q.reg(0x30, 0x8000);
        q.reg(0xf8, 0x0006);  // NBG0 priority 6
        q.reg(0xf0, 0x0007);  // sprite register 0: priority 7
        q.reg(0x78, 0x0001);
        q.reg(0x7c, 0x0001);
        q.reg(0xac, 0x0003);
        q.reg(0xae, 0xffff);
        Saturn::put16(q.vram, 0x7fffe, 0x7c00);
        Saturn::put16(q.vram, 0x0000, 0x1100);
        q.vram[0x2000] = 0x12;
        Saturn::put16(q.cram, 17 * 2, 0x001f);
        Saturn::put16(q.cram, 18 * 2, 0x03e0);
        Saturn::put16(q.cram, 0x101 * 2, 0x7fff);
        Saturn::put16(q.cram, 0x102 * 2, 0x0010);
        Saturn::put16(q.cram, 0x103 * 2, 0x4210);
        Saturn::put16(q.cram, 0x222 * 2, 0x03ff);
        std::vector<std::uint16_t> qfb;
        check(draw_vdp1({v1.data(), 0}, qfb, error, nullptr), error.c_str());
        spe::gfx::Image native, scaled;
        check(compose({q.regs.data(), q.vram.data(), q.cram.data(), qfb.data()}, native, error), error.c_str());
        const spe::gfx::Vdp1View qv1{v1.data(), 0};
        for (int n = 2; n <= 3; ++n) {
            const spe::gfx::Vdp2View qv{q.regs.data(), q.vram.data(), q.cram.data(), nullptr};
            check(renderer->compose_scaled(qv, &qv1, 1, 320 * n, 224 * n, scaled, error), error.c_str());
            bool same = scaled.width == 320 * n && scaled.height == 224 * n;
            for (int y = 0; same && y < scaled.height; ++y)
                for (int x = 0; same && x < scaled.width; ++x)
                    same = std::memcmp(&scaled.rgb[(std::size_t(y) * scaled.width + x) * 3],
                                       &native.rgb[(std::size_t(y / n) * native.width + x / n) * 3], 3) == 0;
            check(same, n == 2 ? "scaled 2x: each native dot as 2 x 2 dots" : "scaled 3x: each native dot as 3 x 3 dots");
        }
        check(pixel_is(native, 3, 3, 128, 0, 0) && pixel_is(native, 11, 11, 248, 248, 0), "the sprite and polygon show");
    }

    // The box resample (box.hlsl, D0005 `window`): a 320 x 224 display drawn at a whole multiple k, box-resampled into
    // a 4:3 viewport at a ratio that is not a whole number, read back. Every pixel is Kamata's tap rule (CPU reference
    // above) to 1 level, black around the viewport; and no seams: across a border between two blocks each row (column)
    // has at most one mixed pixel, on the blend line, in the same place on every row (column); a one-dot line covers
    // the ratio (output pixels a dot) to within 0.05 on every row (column), as Kamata's seamsAt.
    {
        struct Case {
            int w, h, k;  // the output, k = 0: present_scaled's (the nearest multiple to the viewport)
        };
        // 1920 x 1080: k 5, 1.11 picture pixels a window pixel; 2560 x 1440: k 6, 1.0 across and 0.93 down; 1280 x
        // 960: k 4, 1.0 and 0.93; 1000 x 750: k 3, 0.96 and 0.90; 700 x 525 at k 8: 3.66; 200 x 150 at k 8: 12.8,
        // past the 9 a footprint keeps (shortened about its centre: the reference only); 1280 x 1024: 1280 x 960 again,
        // 32 lines down (the viewport's y).
        const Case cases[] = {{1920, 1080, 0}, {2560, 1440, 0}, {1280, 960, 0}, {1000, 750, 0},
                              {700, 525, 8},   {200, 150, 8},   {1280, 1024, 0}};
        char what[200];
        for (const Case& c : cases) {
            const spe::gfx::Viewport fit = spe::gfx::fit_viewport({c.w, c.h, 4.0 / 3.0});
            const spe::gfx::Viewport vp{std::floor(fit.x + 0.5f), std::floor(fit.y + 0.5f),
                                            std::floor(fit.width + 0.5f), std::floor(fit.height + 0.5f)};
            const int k = c.k ? c.k : std::clamp(int(std::lround(vp.height / float(kBoxH))), 1, 8);
            spe::gfx::Image pic{kBoxW * k, kBoxH * k, std::vector<std::uint8_t>(std::size_t(kBoxW) * kBoxH * k * k * 3)};
            for (int y = 0; y < pic.height; ++y)
                for (int x = 0; x < pic.width; ++x) {
                    const auto d = box_dot(x / k, y / k);
                    std::memcpy(&pic.rgb[(std::size_t(y) * pic.width + x) * 3], d.data(), 3);
                }
            spe::gfx::Image got;
            if (!renderer->box_resample(pic, c.w, c.h, vp, got, error)) {
                check(false, error.c_str());
                continue;
            }
            const spe::gfx::Image ref = box_reference(pic, c.w, c.h, vp);
            int worst = 0, wx = 0, wy = 0;
            for (int y = 0; y < c.h; ++y)
                for (int x = 0; x < c.w; ++x)
                    for (int ch = 0; ch < 3; ++ch) {
                        const std::size_t i = (std::size_t(y) * c.w + x) * 3 + ch;
                        const int d = std::abs(int(got.rgb[i]) - int(ref.rgb[i]));
                        if (d > worst) worst = d, wx = x, wy = y;
                    }
            std::snprintf(what, sizeof what, "box %dx%d k %d (viewport %gx%g at %g,%g): the tap rule to 1 level (worst %d at %d,%d)",
                          c.w, c.h, k, vp.width, vp.height, vp.x, vp.y, worst, wx, wy);
            check(got.width == c.w && got.height == c.h && worst <= 1, what);

            const float sx = float(pic.width) / vp.width, sy = float(pic.height) / vp.height;
            if (sx > 9 || sy > 9) continue;  // (shortened footprints: no coverage rule)
            auto at = [&](int x, int y, int ch) { return int(got.rgb[(std::size_t(y) * c.w + x) * 3 + ch]); };
            auto close_to = [&](int x, int y, const std::uint8_t* col) {
                for (int ch = 0; ch < 3; ++ch)
                    if (std::abs(at(x, y, ch) - int(col[ch])) > 1) return false;
                return true;
            };
            auto on_blend = [&](int x, int y) {  // each channel at the same place between A and B
                const float t = float(at(x, y, 2) - kBoxA[2]) / float(kBoxB[2] - kBoxA[2]);
                for (int ch = 0; ch < 3; ++ch)
                    if (std::abs(float(at(x, y, ch)) - (kBoxA[ch] + t * (kBoxB[ch] - kBoxA[ch]))) > 2.0f) return false;
                return t >= -0.01f && t <= 1.01f;
            };
            // Two blocks touching across: rows inside display rows [8, 104), columns inside [240, 320).
            {
                int r0, r1, c0, c1;
                box_inside(vp.y, sy, k, 8, 104, r0, r1);
                box_inside(vp.x, sx, k, 240, 320, c0, c1);
                bool ok = r0 <= r1 && c0 < c1;
                int first = -2;
                for (int y = r0; ok && y <= r1; ++y) {
                    int mixed = 0, where = -1;
                    for (int x = c0; x <= c1; ++x)
                        if (!close_to(x, y, kBoxA) && !close_to(x, y, kBoxB)) {
                            ++mixed, where = x;
                            ok = ok && on_blend(x, y);
                        }
                    if (first == -2) first = where;
                    ok = ok && mixed <= 1 && where == first;
                    for (int x = c0; ok && x <= c1; ++x)
                        for (int ch = 0; ch < 3; ++ch) ok = ok && std::abs(at(x, y, ch) - at(x, r0, ch)) <= 1;
                }
                std::snprintf(what, sizeof what, "box %dx%d k %d: a border across, one mixed pixel on the blend line, every row alike",
                              c.w, c.h, k);
                check(ok, what);
            }
            // Two blocks touching down: columns inside display columns [200, 300), rows inside [120, 216).
            {
                int r0, r1, c0, c1;
                box_inside(vp.y, sy, k, 120, 216, r0, r1);
                box_inside(vp.x, sx, k, 200, 300, c0, c1);
                bool ok = r0 < r1 && c0 <= c1;
                int first = -2;
                for (int x = c0; ok && x <= c1; ++x) {
                    int mixed = 0, where = -1;
                    for (int y = r0; y <= r1; ++y)
                        if (!close_to(x, y, kBoxA) && !close_to(x, y, kBoxB)) {
                            ++mixed, where = y;
                            ok = ok && on_blend(x, y);
                        }
                    if (first == -2) first = where;
                    ok = ok && mixed <= 1 && where == first;
                    for (int y = r0; ok && y <= r1; ++y)
                        for (int ch = 0; ch < 3; ++ch) ok = ok && std::abs(at(x, y, ch) - at(c0, y, ch)) <= 1;
                }
                std::snprintf(what, sizeof what, "box %dx%d k %d: a border down, one mixed pixel on the blend line, every column alike",
                              c.w, c.h, k);
                check(ok, what);
            }
            // A one-dot line down (display column 40, rows [120, 216); columns [0, 80) hold nothing else): on every row
            // its coverage is the ratio, vp.width / 320 output pixels.
            {
                int r0, r1, c0, c1;
                box_inside(vp.y, sy, k, 120, 216, r0, r1);
                box_inside(vp.x, sx, k, 0, 80, c0, c1);
                const float ratio = vp.width / float(kBoxW);
                float worst_cover = 0;
                bool alike = r0 < r1;
                for (int y = r0; y <= r1; ++y) {
                    float cover = 0;
                    for (int x = c0; x <= c1; ++x) {
                        cover += at(x, y, 0) / 255.0f;
                        alike = alike && std::abs(at(x, y, 0) - at(x, r0, 0)) <= 1;
                    }
                    worst_cover = std::max(worst_cover, std::abs(cover - ratio));
                }
                std::snprintf(what, sizeof what, "box %dx%d k %d: a one-dot line down covers %.3f on every row (worst off %.4f)",
                              c.w, c.h, k, ratio, worst_cover);
                check(alike && worst_cover <= 0.05f, what);
            }
            // A one-dot line across (display row 168, columns [80, 180); rows [120, 216) there hold nothing else).
            {
                int r0, r1, c0, c1;
                box_inside(vp.y, sy, k, 120, 216, r0, r1);
                box_inside(vp.x, sx, k, 80, 180, c0, c1);
                const float ratio = vp.height / float(kBoxH);
                float worst_cover = 0;
                bool alike = c0 < c1;
                for (int x = c0; x <= c1; ++x) {
                    float cover = 0;
                    for (int y = r0; y <= r1; ++y) {
                        cover += at(x, y, 0) / 255.0f;
                        alike = alike && std::abs(at(x, y, 0) - at(c0, y, 0)) <= 1;
                    }
                    worst_cover = std::max(worst_cover, std::abs(cover - ratio));
                }
                std::snprintf(what, sizeof what, "box %dx%d k %d: a one-dot line across covers %.3f on every column (worst off %.4f)",
                              c.w, c.h, k, ratio, worst_cover);
                check(alike && worst_cover <= 0.05f, what);
            }
        }
    }

    if (failures == 0) std::printf("ok\n");
    return failures == 0 ? 0 : 1;
}
