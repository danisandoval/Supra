// The widescreen picture's host side (Hornet D0005 step 3, after Stratos's app/widescreen.h): the wide list for the
// renderer (gfx::Vdp1Wide) from the frame the game's capture sealed (game/wide.h) and the VDP2 state shown.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "gfx/renderer.h"
#include "gfx/vdp1_list.h"

namespace spe::app {

// The grid and round standings use a fixed TV layout. The outgoing race list may
// still be displayed while the new screen is loading.
constexpr bool standings_screen(std::uint32_t scene, std::uint32_t step, std::uint32_t handler) {
    if (scene != 1 || step != 5) return false;
    return handler == 0x0601cea2 || handler == 0x0601d0e2 || handler == 0x0601d904 ||
           handler == 0x0601da9c || handler == 0x0601dd3a;
}

// The extra native dots each side for a display `w` dots wide at `aspect` (Stratos D0005 decision 7, Hor+): even, so
// the VDP1 mesh keeps its phase; 0 at 4:3 or narrower. 58 at 352 dots and 16:9.
int wide_margin(int w, double aspect);

// The same for a picture of `rows` shown lines (the TV's dot shape: 240 lines fill a 4:3 screen), so that the wide
// picture fills `aspect` at the window's height: 352 dots, 224 lines, 16:9: 44; 200 lines (the letterbox cut): 20.
int wide_margin(int w, int rows, double aspect);

// The rows of the game's letterbox bands (Hornet D0005): the front VDP2 layers' characters covering whole dot rows
// from the top and from the bottom (the race's 0-7 and 208-223); 0 when either is over a quarter of the screen.
void letterbox_rows(const gfx::Vdp2View& vdp2, int w, int h, int& top, int& bottom);
// The dot rows (0..h-1) the boxes cover from edge to edge.
std::vector<bool> full_rows(const std::vector<std::array<int, 4>>& boxes, int w, int h);

// One scan of the HUD layers for a w x h display: their characters' boxes (wide_hud_cells) and the rows they cover
// from edge to edge (full_rows). The presenter makes it once a field for letterbox_rows and build_wide (Stratos's
// "one HUD scan", 2026-12-13).
struct HudScan {
    int w = 0, h = 0;
    std::vector<std::array<int, 4>> boxes;
    std::vector<std::uint8_t> layers;  // (each box's layer: NBGn)
    std::vector<bool> full;
};
void hud_scan(const gfx::Vdp2View& vdp2, int w, int h, HudScan& out);
void letterbox_rows(const HudScan& scan, int& top, int& bottom);

// The VDP2 layers drawn above every sprite priority (bit n: NBGn, when on): the HUD's layers.
std::uint32_t vdp2_hud_layers(const std::uint8_t* regs);
// The screen boxes of the non-empty characters of those layers (cell mode).
void wide_hud_cells(const std::uint8_t* regs, const std::uint8_t* vram, std::uint32_t layers, int w, int h,
                    std::vector<std::array<int, 4>>& out, std::vector<std::uint8_t>* layer_of = nullptr);

// The wide list of the shown VDP1 list (Supra: game/wide.h's builds): false when no build's commands are the shown
// list's (a 2D screen: the 2D path, shown 4:3). `vram`: the shown list's VDP1 VRAM; `width` x `height` the display
// (VDP2 dots), `dot_x` display dots a VDP1 dot (2 in the high resolutions), `margin` in VDP1 dots. `modern`: the
// build's polygons are drawn as float triangles with depth (Vdp1Wide::modern, polys). `scan`, when given, is the HUD
// scan of the same view and size, already made by the caller (not made again).
bool build_wide(const std::uint8_t* vram, const gfx::Vdp2View& vdp2, int width, int height, int margin, int hud,
                bool modern, gfx::Vdp1Wide& out, const HudScan* scan = nullptr, int dot_x = 1);

}  // namespace spe::app
