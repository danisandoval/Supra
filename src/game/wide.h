// The enhanced mode's capture (after Stratos's and Hornet's game/wide.h): read-only hooks in M2E_STCF's polygon
// drawers (m2e_clip.cpp 0x060D3E50, code_060d3.cpp 0x060D3EC4) that keep, for the modern renderer, every polygon
// record the game draws: its four corners in camera space (the vertex records at 0x060DD000 the transform wrote, before
// any near-plane or screen cut: the whole polygon), the projection it was drawn with, the VDP1 command words it would
// make, and the commands it did make (0x060D5EEC). When the game links its sort buckets into the command list
// (0x060D3230 / 0x060D319E) the records are put in the list's draw order, each anchored at its own first command, and
// one the game dropped (its 4:3 screen cull 0x060D3CA8, its whole-dot facing test, a near-plane case it leaves out, a
// full list) at the command its sort depth places it after.
//
// Hooks read game memory through G<> and write only the host-side buffers here: no game RAM, no SatStack. Capture off
// (the original picture, `run`, every oracle gate): every hook returns at once.
#pragma once

#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace spe::game::wide {

// The capture on (the enhanced picture) or off (default). `margin`: the wide screen's extra native dots each side
// (the host keeps polygons the game's 4:3 screen cull dropped that the wider screen shows; 0 at 4:3).
void set_capture(bool on, int margin = 0);
bool capturing();
int margin();

// Hooks (M2E). Around one polygon record of 0x060D3E50 (`model_colour`: the record's own colour +8 over the base
// 0x060D91A6, its mode bit +10) or 0x060D3EC4 (the command colour 0x060D91A2 and mode 0x060D91A4).
void record_begin(std::uint32_t record, bool model_colour);
void record_end();
// Which projection wrote the vertex records: the model transform 0x060D38C8 (the focal words 0x060D920C / 0x060D9210)
// or 0x060D3A2C (`unit`: points already in dots times depth, focal 1).
void set_projection(bool unit);
// 0x060D5EEC made a command (its VDP1 index, its staging address): the current record's.
void command_made(std::uint32_t index, std::uint32_t staged);
// 0x060D32D4 / 0x060D3144: a list restarts at its half's first command index.
void list_restart();
// 0x060D3230 / 0x060D319E, before the link: the sort buckets as they are (counts 0x060DF000.., entries 0x060E0000..).
void buckets_linked();

// The best level of detail (CLAUDE.md "PC feature set": cars and the course at their best detail at every distance,
// host-side; owner 2026-12-18). The game puts models in M2E's draw list (0x060D8DE2 / 0x060D8DAC / 0x060D8DC8, at most
// 120, reset by 0x060D8D98) and draws it later (0x060D3DAC). Hooks tag a list entry when it is put:
// - course_put (0x06026B4E): a course block drawn from the middle (0x0604A000) or far (0x0027D000) table is drawn
//   instead with the model of this pass's near table (`near_pos` / `near_pic`: 0x0024D000 or 0x0024D3C0, the game's
//   own choice), its matrix moved by the difference of the two places;
// - car_placed / car_put (0x06037570): a car the game draws with its bare body (+0x10, or +0x7C far: every car past the
//   two nearest, 0x06006778 cleared, and any far one) is drawn instead at full detail as the game's detailed branch
//   draws it: the shadow (0x06037428), the body by view slot (0x060371E0), the four wheels (0x06037314) and the lights
//   of kind 8.
// At the tagged entry's draw (model_begin / model_end) the game's records are left out of the capture and the host's
// models are made in their place. The game's own choice, its list and game RAM are unchanged.
void course_put(int index, std::uint32_t pos_table, std::uint32_t pic_table, int block, std::uint32_t near_pos,
                std::uint32_t near_pic);
enum class CarPart : std::uint8_t { None = 0, Body = 1, Wheel = 2 };
void car_placed(std::uint32_t car);
enum class CarScene { Race, Selection };
void car_put(std::uint32_t car, int index, CarScene scene = CarScene::Race);
// body_put (0x060371E0): a detailed car's body view piece (one of 26 by the eye's direction) is drawn instead as the
// whole body, the union of the 26 pieces (D0008 point 16), so no piece swaps as the view turns.
void body_put(int index, std::uint32_t piece, CarScene scene = CarScene::Race);
// Fixed panels and wheels of a native detailed car use the same path as upgraded cars.
void car_part_put(int index, std::uint32_t model, CarPart part);
void model_list_reset();
void model_begin(int index, std::uint32_t entry);
void model_end();
// Whether the cars and blocks are drawn at their best detail (the default), or at the game's own, with the far table for
// the added blocks: `[video] detail = game` (D0010, live), or SUPRA_LOD=game (a developer's switch, for comparisons).
bool best_detail();
void set_best_detail(bool on);

// A polygon for the modern renderer.
struct Polygon {
    CarPart car_part = CarPart::None;
    std::uint8_t tile = 0;  // car_mesh::Panel texture quadrant
    // Command corners A..D in camera space, in units (16.16 / 65536): X right (mirrored models already flipped), Y up
    // (scaled by the y focal over the x focal, so one focal projects both), depth forward.
    float corner[4][3] = {};
    std::array<std::uint8_t, 32> command{};  // the command words (big-endian, as in VRAM; link word 0)
    float focal = 0;       // dots: the x focal (0x060D920C / 65536)
    float near_plane = 0;  // units
    std::uint32_t anchor = 0;  // the VDP1 VRAM offset of the command it is drawn with
    bool queued = false;       // the game made a command for it (else drawn after `anchor` by its sort depth)
    float fade = 0;            // the share of its pixels left out (a far block fading in or out at the reach's edge)
    std::uint32_t view = 0;    // the view pass it was drawn in (a 2-player view each; Caster::view)
    bool receives = false;     // a course block's (the road, verges, kerbs, scenery): it takes the HD shadow
    float road_contact = 0;    // contact clearance as a fraction of depth, zero on walls and scenery
};

// The HD shadow (D0008 point 12; `[video] shadow = hd`): one car's shadow, laid by the 3D pass on whatever it draws
// under the car (vdp1m.hlsl shadow_level). Made from the game's own shadow model and the matrix it is drawn with
// (0x06037428's: the car's place, raised by the four wheel heights' mean and tilted by their differences, so its plane
// is the road's under the wheels), in the polygons' camera space (Polygon::corner: mirrored X, scaled and sheared Y).
constexpr std::size_t kMaxCasters = 32;  // (a polygon's receiver mask: gfx::Vdp1Poly3D::shadow)
// How far below and above its plane a surface still takes the shadow (units; vdp1m.hlsl kShadowBelow / kShadowAbove).
constexpr float kShadowBelow = 1.0f, kShadowAbove = 0.6f;
// The most quads of a shadow model the shader tests (gfx::kShadowQuads, vdp1m.hlsl shadow_level).
constexpr int kShadowQuads = 6;
struct Caster {
    // A point's place in the shadow's own axes: local = to_local[r] . (x, y, z) + to_local[r][3], rows x, y, z (units).
    float to_local[3][4] = {};
    // The model's footprint in its own axes (x and z, units) and the height of its plane (y).
    float x0 = 0, x1 = 0, z0 = 0, z1 = 0, y = 0;
    float strength = 1;  // 1 the full shadow; less while a far block fades in (Polygon::fade)
    // The shadow model's own outline (owner 2026-12-21: Kamata's look): its quads' corners (x, z) in its own axes,
    // each wound counter-clockwise, at most kShadowQuads; a model with more keeps its footprint as one quad.
    int quads = 0;
    float quad[kShadowQuads][4][2] = {};
    // Its box in camera space (the footprint grown by the edge and the heights the shadow reaches): the polygons whose
    // corners' box meets it receive it.
    float lo[3] = {}, hi[3] = {};
    std::uint32_t view = 0;
};
// The HD shadow on or off (`[video] shadow`; the game's shadow polygons are left out of the capture while on).
void set_shadow(bool hd);
bool shadow_hd();
// 0x06037428 puts the car's shadow model in M2E's draw list (entry `index`, model `model`): with the HD shadow the
// entry's records are left out and a Caster made at its draw.
void shadow_put(int index, std::uint32_t model);

// One list build (a half of the double-buffered command area): its commands as the game staged them (by VRAM offset,
// the words without the link) and its polygons in draw order.
struct Build {
    std::uint64_t serial = 0;
    std::uint32_t half = 0;  // the first command index of its half (0x14 or 0x1808)
    std::vector<std::pair<std::uint32_t, std::array<std::uint8_t, 32>>> commands;  // sorted by offset
    std::vector<std::uint32_t> scene;  // the offsets of the commands the captured records made (sorted at the link)
    std::vector<Polygon> polygons;  // in draw order
    std::vector<Caster> casters;    // the HD shadow's (at most kMaxCasters)
    bool linked = false;
};
// The last builds, newest last.
const std::deque<Build>& builds();

// The draw distance (CLAUDE.md "PC feature set"; after Stratos D0005 "Extended draw distance"): course blocks within
// `slots` of a block in the game's list (0x0604279C, count 0x06042794; slots in course order, 60 a course, wrapped as
// 0x06026A10 does) that the list lacks are made on the host, read-only: the near model of this pass's table (see course_put; with
// SUPRA_LOD=game the far model 0x0027D2D0 + 4 * block, its
// place 0x0027D000 + 12 * block) transformed by the matrix the game drew a listed block with (0x060D91DC), moved by the
// difference of the two places, with that block's colour, mode, mirror and projection. They join the build as polygons
// the game dropped (anchored by their sort depth). A block entering or leaving the reach fades in or out over
// kFadeBuilds list builds (an ordered dither), so its edge never pops. 0: the game's list only. The game's selection is
// never widened.
constexpr int kFadeBuilds = 16;
constexpr int kExtendedReach = 8;
constexpr int kFullReach = 30;  // both ways round a 60-block course: every block
void set_reach(int slots);
// The reach a draw_distance setting takes (0 game, 1 full, 2 extended).
inline int reach_of(int draw_distance) {
    return draw_distance == 2 ? kExtendedReach : draw_distance == 1 ? kFullReach : 0;
}

// Counts for checks (`run --capture-check`): records seen, polygons queued, dropped and kept, the worst difference
// between the host's projection of a captured vertex and the game's screen point (dots). The draw distance: blocks and
// polygons made on the host; the check of its move (each listed block's matrix predicted from the first one's by the
// difference of their places: checked, worst difference in 16.16 units).
struct Stats {
    std::uint64_t records = 0, queued = 0, dropped = 0, kept = 0, vertices = 0, off_by_more = 0;
    double worst = 0;
    std::uint64_t far_blocks = 0, far_polys = 0, move_checked = 0;
    std::int64_t move_worst = 0;
    // The cars the 4:3 sphere test left out, made on the host (cars, polygons); the cars the game drew checked against
    // the host's matrix (count, worst word difference in 16.16).
    std::uint64_t wide_cars = 0, wide_car_polys = 0, car_checked = 0;
    std::int64_t car_worst = 0;
    // The best detail: cars the game drew with a bare body, drawn at full detail (cars, polygons); course blocks the
    // game drew from its middle or far table, drawn with the near model (blocks, polygons).
    std::uint64_t upgraded_cars = 0, upgraded_polys = 0, upgraded_blocks = 0, upgraded_block_polys = 0;
    // The HD shadow (D0008 point 12): casters made, course polygons captured as receivers, and those the wide list
    // found under a caster (count_shadowed); casters whose model had more than kShadowQuads quads (its footprint kept).
    std::uint64_t casters = 0, receivers = 0, shadowed = 0, shadow_boxed = 0;
};
const Stats& stats();
void count_shadowed(std::uint64_t receivers, std::uint64_t shadowed);

}  // namespace spe::game::wide
