// Ported from M2E_STCF.BIN (docs/porting.md): the polygon drawer with near-plane and screen-edge clipping
// (0x060D3E50, and everything under it in 0x060D3FDC-0x060D5EEB). The SH-2 code is hand-written assembly that keeps
// its state in registers across calls (r9 the polygon record, r11 the screen quad, r12 the sort depth, r13 the colour
// base, r14 = 0x060D9188 the draw state, r10 = 0x060DD000 the projected vertices; in the screen clipper r4 the
// attribute, r5/r6 the vertex lists and counts): here they are explicit arguments. Every write to Saturn memory is
// the game's, in its order.
#include "game/functions.h"
#include "game/port.h"
#include "game/wide.h"

namespace spe::game {

namespace {
constexpr uint kVerts = 0x060dd000;   // the projected vertices (16 bytes: x, y, z, packed screen x:y)
constexpr uint kNear = 0x060d91bc;    // the near plane z
constexpr uint kLimit = 0x060d91ac;   // the screen limits (x:y halves)
constexpr uint kQuad2 = 0x060d9284;   // the second quad of a near clip that makes two
constexpr uint kClipA = 0x060d9214;   // near-plane clip points (vertex layout)
constexpr uint kClipB = 0x060d9224;
constexpr uint kMid = 0x060d9234;
constexpr uint kOut = 0x060d92c4;     // the quad a screen clip emits (4 points, then their absolute values)
constexpr uint kIn = 0x060d92e4;      // the screen clipper's lists (8 bytes: packed point, outcode)
constexpr uint kListX = 0x060d930c;
constexpr uint kListY = 0x060d9344;
constexpr uint kSentinel = 0x80008000;

// The on-chip divide unit in 64/32 mode (DVSR, DVDNTH:DVDNTL): the quotient saturates on overflow or divide by zero
// (as code_060d3.cpp's).
inline uint div64(std::int64_t n, int d)
{
  if (d == 0) return n < 0 ? 0x80000000u : 0x7fffffffu;
  const std::int64_t q = n / d;
  if (q > 0x7fffffffLL) return 0x7fffffffu;
  if (q < -0x80000000LL) return 0x80000000u;
  return uint(q);
}

// The divide unit in 32/32 mode (DVSR, DVDNT), saturating the same way.
inline int div32(int n, int d)
{
  if (d == 0) return n < 0 ? int(0x80000000u) : 0x7fffffff;
  if (n == int(0x80000000u) && d == -1) return 0x7fffffff;
  return n / d;
}

int lim_x() { return int(G<uint>(kLimit) >> 16); }
int lim_y() { return int(G<uint>(kLimit) & 0xffff); }

// A packed x:y's absolute values, packed the same way.
uint abs_xy(uint xy)
{
  int x = short(xy >> 16);
  int y = short(xy);
  if (x < 0) x = -x;
  if (y < 0) y = -y;
  return (uint(x) << 16) | (uint(y) & 0xffff);
}

// A clip point (vertex layout) into slot k of the quad: its z, then (unless its packed x:y is the 0x80008000 that
// 0x060D41F8 leaves for a point it cannot project: false, stop) its x:y and their absolute values.
bool put(uint quad, uint k, uint point)
{
  G<int>(quad + 48 + k * 4) = G<int>(point + 8);
  const uint xy = G<uint>(point + 12);
  if (xy == kSentinel) return false;
  G<uint>(quad + k * 4) = xy;
  G<uint>(quad + 16 + k * 4) = abs_xy(xy);
  return true;
}

// The near-plane clip point of the edge between slots i and j (0x060D41F8 with their vertices).
void clip_edge(uint quad, uint i, uint j, uint out)
{
  f_060d41f8(P<int>(G<uint>(quad + 32 + i * 4)), P<int>(G<uint>(quad + 32 + j * 4)), P<int>(out));
}

// One quad of a screen-clipped list emitted (0x060D5CB4, 0x060D5EEC, 0x060D4E90): the entries at byte offsets a, b,
// c, d copied to 0x060D92C4. False when the command list is full (the rest of that polygon is skipped).
bool emit(uint attr, uint list, int depth, int a, int b, int c, int d)
{
  G<uint>(kOut + 0) = G<uint>(list + uint(a));
  G<uint>(kOut + 4) = G<uint>(list + uint(b));
  G<uint>(kOut + 8) = G<uint>(list + uint(c));
  G<uint>(kOut + 12) = G<uint>(list + uint(d));
  f_060d5cb4(0, 0, P<undefined4>(kOut));
  const int command = f_060d5eec(attr, P<uint>(kOut));
  if (command == 0) return false;
  f_060d4e90(uint(depth), undefined2(command));
  return true;
}

struct Split { int q[2][4]; };  // two quads, as list byte offsets

void emit2(uint attr, uint list, int depth, const Split& s)
{
  if (emit(attr, list, depth, s.q[0][0], s.q[0][1], s.q[0][2], s.q[0][3]))
    emit(attr, list, depth, s.q[1][0], s.q[1][1], s.q[1][2], s.q[1][3]);
}

// The midpoint of two packed points, packed (0x060D4F4A, 0x060D4F8C).
uint mid_xy(uint p, uint q)
{
  const int x = (int(short(p >> 16)) + int(short(q >> 16))) >> 1;
  const int y = (int(short(p)) + int(short(q))) >> 1;
  return (uint(x) << 16) | (uint(y) & 0xffff);
}

// 0x060D4F20: three points left: from the original list, the first inside vertex (outcode 0) picks the fourth
// point: vertex 0 inside: the midpoint of points 1 and 2 (between them); vertex 1-3: the midpoint of points 0 and 2
// (last); none: point 2 repeated. One quad emitted.
void clip_three(uint attr, uint list, int depth)
{
  int first = 4;
  for (int i = 0; i < 4; ++i) {
    if (G<uint>(kIn + uint(i) * 8 + 4) == 0) {
      first = i;
      break;
    }
  }
  if (first == 0) {
    G<uint>(kOut + 0) = G<uint>(list + 0);
    const uint p1 = G<uint>(list + 8);
    G<uint>(kOut + 4) = p1;
    const uint p2 = G<uint>(list + 16);
    G<uint>(kOut + 12) = p2;
    G<uint>(kOut + 8) = mid_xy(p1, p2);
  } else if (first < 4) {
    const uint p0 = G<uint>(list + 0);
    G<uint>(kOut + 0) = p0;
    G<uint>(kOut + 4) = G<uint>(list + 8);
    const uint p2 = G<uint>(list + 16);
    G<uint>(kOut + 8) = p2;
    G<uint>(kOut + 12) = mid_xy(p0, p2);
  } else {
    G<uint>(kOut + 0) = G<uint>(list + 0);
    G<uint>(kOut + 4) = G<uint>(list + 8);
    const uint p2 = G<uint>(list + 16);
    G<uint>(kOut + 8) = p2;
    G<uint>(kOut + 12) = p2;
  }
  f_060d5cb4(0, 0, P<undefined4>(kOut));
  const int command = f_060d5eec(attr, P<uint>(kOut));
  if (command != 0) f_060d4e90(uint(depth), undefined2(command));
}

// 0x060D5058, 0x060D5288, 0x060D54B0, 0x060D56DC: five points left after one original vertex (k) was outside: two
// quads, the split chosen by the side the vertex is out on (a corner picks the side it is further out on) and by
// comparing two of the clipped points (halfwords, words, or the words' low halves, per k).
void clip_five_one(uint attr, uint list, int depth, uint k)
{
  const uint xy = G<uint>(kIn + k * 8);
  const uint code = G<uint>(kIn + k * 8 + 4);
  const int x = short(xy >> 16);
  const int y = short(xy);
  const int lx = lim_x();
  const int ly = lim_y();
  char side;
  switch (code) {
    case 1: side = 'A'; break;
    case 2: side = 'C'; break;
    case 4: side = 'B'; break;
    case 8: side = 'D'; break;
    case 5: side = (-lx - x) > (-ly - y) ? 'A' : 'B'; break;
    case 6: side = (x - lx) > (-ly - y) ? 'C' : 'B'; break;
    case 9: side = (-lx - x) > (y - ly) ? 'A' : 'D'; break;
    case 10: side = (x - lx) > (y - ly) ? 'C' : 'D'; break;
    default: return;
  }
  const auto hw = [&](uint off) { return int(G<short>(list + off)); };
  const auto lw = [&](uint off) { return G<int>(list + off); };
  const auto lo = [&](uint off) { return int(short(G<uint>(list + off))); };
  // P/Q: the choices of sides A and C; R/S: of B and D.
  bool first = false;  // true: P (A, C) or R (B, D)
  switch (k) {
    case 0: {
      static constexpr Split kP = {{{32, 8, 16, 24}, {0, 8, 32, 32}}};
      static constexpr Split kQ = {{{0, 8, 16, 24}, {32, 0, 24, 24}}};
      if (side == 'A') first = hw(24) > hw(8);
      if (side == 'C') first = hw(8) > hw(24);
      if (side == 'B') first = hw(10) > hw(26);
      if (side == 'D') first = hw(26) > hw(10);
      const bool p = (side == 'A' || side == 'C') ? first : !first;  // R = Q, S = P
      emit2(attr, list, depth, p ? kP : kQ);
      return;
    }
    case 1: {
      static constexpr Split kP = {{{0, 8, 24, 32}, {8, 16, 24, 8}}};
      static constexpr Split kQ = {{{0, 16, 24, 32}, {0, 8, 16, 0}}};
      static constexpr Split kR = {{{0, 16, 24, 32}, {0, 8, 16, 16}}};
      static constexpr Split kS = {{{0, 8, 24, 32}, {8, 16, 24, 24}}};
      if (side == 'A') emit2(attr, list, depth, hw(0) > hw(24) ? kP : kQ);
      if (side == 'C') emit2(attr, list, depth, hw(24) > hw(0) ? kP : kQ);
      if (side == 'B') emit2(attr, list, depth, hw(26) > hw(2) ? kR : kS);
      if (side == 'D') emit2(attr, list, depth, hw(26) > hw(2) ? kS : kR);
      return;
    }
    case 2: {
      static constexpr Split kP = {{{0, 8, 16, 32}, {16, 16, 24, 32}}};
      static constexpr Split kQ = {{{0, 8, 24, 32}, {8, 8, 16, 24}}};
      if (side == 'A') emit2(attr, list, depth, lw(8) > lw(32) ? kP : kQ);
      if (side == 'C') emit2(attr, list, depth, lw(32) > lw(8) ? kP : kQ);
      if (side == 'B') emit2(attr, list, depth, lo(32) > lo(8) ? kQ : kP);  // R = Q, S = P
      if (side == 'D') emit2(attr, list, depth, lo(32) > lo(8) ? kP : kQ);
      return;
    }
    default: {
      static constexpr Split kP = {{{0, 8, 16, 24}, {0, 24, 24, 32}}};
      static constexpr Split kQ = {{{0, 8, 16, 32}, {32, 16, 16, 24}}};
      static constexpr Split kR = {{{0, 8, 16, 32}, {16, 24, 32, 16}}};
      if (side == 'A') emit2(attr, list, depth, lw(16) > lw(0) ? kP : kQ);
      if (side == 'C') emit2(attr, list, depth, lw(0) > lw(16) ? kP : kQ);
      if (side == 'B') emit2(attr, list, depth, lo(0) > lo(16) ? kR : kP);  // S = P
      if (side == 'D') emit2(attr, list, depth, lo(16) > lo(0) ? kR : kP);
      return;
    }
  }
}

// 0x060D5004: five points left: by how many original vertices were outside (and which: the last of them) one of
// the fixed splits into two quads.
void clip_five(uint attr, uint list, int depth)
{
  int outside = 0;
  uint last = 0;
  for (uint i = 0; i < 4; ++i) {
    if (G<uint>(kIn + i * 8 + 4) != 0) {
      ++outside;
      last = i;
    }
  }
  if (outside == 1) {
    clip_five_one(attr, list, depth, last);
  } else if (outside == 2) {  // 0x060D5908
    if (last == 1) {
      if ((G<uint>(kIn + 4) & 3) == 0) {
        emit2(attr, list, depth, {{{0, 16, 24, 32}, {0, 16, 8, 8}}});
      } else {
        emit2(attr, list, depth, {{{0, 8, 16, 24}, {0, 32, 32, 24}}});
      }
    } else if (last == 2) {
      emit2(attr, list, depth, {{{0, 8, 24, 32}, {16, 8, 24, 16}}});
    } else if (last == 3) {
      if (G<uint>(kIn + 4) == 0) {
        emit2(attr, list, depth, {{{0, 8, 16, 32}, {24, 24, 16, 32}}});
      } else {
        emit2(attr, list, depth, {{{0, 8, 16, 24}, {0, 32, 32, 24}}});
      }
    }
  } else if (outside == 3 || outside == 4) {  // 0x060D5AFC
    emit2(attr, list, depth, {{{0, 8, 16, 24}, {0, 24, 24, 32}}});
  }
}

// One edge of the screen clipper's x pass (the table at 0x060D4E3C) or y pass (0x060D4E5C): the handler for the
// pair of outcodes, appending to the list at `out`.
Sh2Pair clip_x(uint edge, uint out, int n)
{
  const uint a = G<uint>(edge + 4) & 3;
  const uint b = G<uint>(edge + 12) & 3;
  const Ptr<uint> e(edge);
  const Ptr<uint> o(out);
  switch ((a << 2) | b) {
    case 0: return f_060d5d34(e, o, n);
    case 1: return f_060d5d42(e, o, n);
    case 2: return f_060d5d5e(e, o, n);
    case 4: return f_060d5d78(e, o, n);
    case 6: return f_060d5db4(e, o, n);
    case 8: return f_060d5d8a(e, o, n);
    case 9: return f_060d5d9a(e, o, n);
    default: f_060d4e38(); return {out, uint(n)};
  }
}

Sh2Pair clip_y(uint edge, uint out, int n)
{
  const uint a = (G<uint>(edge + 4) >> 2) & 3;
  const uint b = (G<uint>(edge + 12) >> 2) & 3;
  const Ptr<uint> e(edge);
  const Ptr<uint> o(out);
  switch ((a << 2) | b) {
    case 0: return f_060d5d34(e, o, n);
    case 1: return f_060d5dce(e, o, n);
    case 2: return f_060d5dea(e, o, n);
    case 4: return f_060d5e04(e, o, n);
    case 6: return f_060d5e40(e, o, n);
    case 8: return f_060d5e16(e, o, n);
    case 9: return f_060d5e26(e, o, n);
    default: f_060d4e38(); return {out, uint(n)};
  }
}

// 0x060D4D58 (0x060D4D34 with some outcode set): the quad clipped to the screen limits. Its points and outcodes
// (one byte each in `codes`, point 0 the top byte) to 0x060D92E4, point 0 repeated; the x pass (left/right) to
// 0x060D930C, the y pass (top/bottom) to 0x060D9344, each list rotated by one (0x060D4EDC) when its first edge lies
// wholly out on one side; then by the count of points left (0x060D4E7C): 3 to 8 points emitted as 1 to 3 quads,
// fewer nothing.
void clip_screen(uint attr, Ptr<uint> quad, uint codes, int depth)
{
  for (uint k = 0; k < 4; ++k) {
    G<uint>(kIn + k * 8) = quad[int(k)];
    G<uint>(kIn + k * 8 + 4) = uint(int(char(codes >> (24 - 8 * k))));
  }
  G<uint>(kIn + 32) = quad[0];
  G<uint>(kIn + 36) = uint(int(char(codes >> 24)));
  Sh2Pair r{kListX, 0};
  for (uint k = 0; k < 4; ++k) r = clip_x(kIn + k * 8, r.a, int(r.b));
  int n = int(r.b);
  if (n == 0) return;
  if (((G<uint>(kIn + 4) & G<uint>(kIn + 12)) & 3) != 0) f_060d4edc(P<uint>(kListX), n);
  G<uint>(r.a) = G<uint>(kListX);
  G<uint>(r.a + 4) = G<uint>(kListX + 4);
  r = {kListY, 0};
  for (int k = 0; k < n; ++k) r = clip_y(kListX + uint(k) * 8, r.a, int(r.b));
  n = int(r.b);
  if (n == 0) return;
  if (((G<uint>(kListX + 4) & G<uint>(kListX + 12)) & 0xc) != 0) f_060d4edc(P<uint>(kListY), n);
  switch (n) {
    case 3: clip_three(attr, kListY, depth); return;
    case 4: emit(attr, kListY, depth, 0, 8, 16, 24); return;  // 0x060D4FD2
    case 5: clip_five(attr, kListY, depth); return;
    case 6: emit2(attr, kListY, depth, {{{0, 8, 16, 40}, {40, 16, 24, 32}}}); return;  // 0x060D5B56
    case 7:  // 0x060D5BB0
      if (emit(attr, kListY, depth, 0, 8, 16, 24) && emit(attr, kListY, depth, 0, 24, 32, 40))
        emit(attr, kListY, depth, 0, 40, 40, 48);
      return;
    case 8:  // 0x060D5C32
      if (emit(attr, kListY, depth, 0, 8, 16, 24) && emit(attr, kListY, depth, 0, 24, 32, 40))
        emit(attr, kListY, depth, 0, 40, 48, 56);
      return;
    default: return;  // 0x060D5D26: nothing
  }
}
}  // namespace

// 0x060d3e50: `count` 12-byte polygon records drawn (+0 the attribute word, its bit 0 "no facing test", byte +2 the
// sort mode and winding; +4 four vertex indexes into the projected points at 0x060DD000; +8 the colour, added to the
// base 0x060D91A6; +10 bit 0 a mode bit): per record its quad set up and near-clip mask found (0x060D3FDC), then the
// case for that mask (the table at 0x060D3EA0): none clipped is drawn as it is (0x060D414C), one to three corners
// behind the near plane are cut off (one or two quads), two opposite corners or all four (or a vertex with no
// projection) draw nothing.
void f_060d3e50(int count, Ptr<byte> polys)
{
  if (count == 0) return;
  constexpr uint kQuad = 0x060d9244;
  uint n = uint(count);
  Ptr<byte> rec = polys;
  do {
    wide::record_begin(rec.addr, true);  // (host capture only, read-only: the enhanced renderer)
    const Sh2Pair s = f_060d3fdc(rec, P<uint>(kQuad));
    const int colour = G<short>(0x060d91a6);
    const Ptr<uint> quad(kQuad);
    const int depth = int(s.b);
    switch (s.a >> 1) {
      case 0: f_060d414c(rec, quad, depth, colour); break;
      case 1: f_060d431e(rec, quad, colour); break;
      case 2: f_060d4444(rec, quad, colour); break;
      case 3: f_060d456c(rec, quad, colour); break;
      case 4: f_060d45f4(rec, quad, colour); break;
      case 6: f_060d470a(rec, quad, colour); break;
      case 7: f_060d47a4(rec, quad, colour); break;
      case 8: f_060d4866(rec, quad, colour); break;
      case 9: f_060d497c(rec, quad, colour); break;
      case 11: f_060d4a14(rec, quad, colour); break;
      case 12: f_060d4ad6(rec, quad, colour); break;
      case 13: f_060d4b5e(rec, quad, colour); break;
      case 14: f_060d4c20(rec, quad, colour); break;
      default: f_060d4ce2(); break;  // 5, 10, 15
    }
    wide::record_end();
    rec += 12;
  } while (--n != 0);
}

// 0x060d3fdc: a polygon record's quad set up from its 4 vertex indexes (the last index first, into slot 3): per slot
// the packed screen x:y (+0), the vertex address (+32), and when its z is beyond the near plane 0x060D91BC the z
// (+48) and the absolute x:y (+16). A coordinate of -0x8000 (no projection) stops it: offset 30 (nothing drawn).
// Returns in a (r1) the dispatch offset, twice the mask of the slots not beyond the near plane (slot k: bit k), and
// in b (r12) the sort depth: -1 when a slot was clipped, else by bits 14-13 of the record's first word the far z
// (0x40), the mean of near and far (0x20, 0x60) or the near z (0). (It also leaves the near and far z in r6/r7;
// no caller reads them.)
Sh2Pair f_060d3fdc(Ptr<byte> record, Ptr<uint> quad)
{
  const int near_z = G<int>(kNear);
  uint index = G<uint>(record.addr + 4);
  int clipped = 0;
  uint mask = 0;
  int lo = 0;
  int hi = 0;
  for (int k = 3; k >= 0; --k) {
    const uint v = kVerts + (index & 0xff) * 16;
    index >>= 8;
    const uint xy = G<uint>(v + 12);
    G<uint>(quad.addr + uint(k) * 4) = xy;
    const int z = G<int>(v + 8);
    if (short(xy >> 16) == -0x8000 || short(xy) == -0x8000) return {30, uint(clipped)};
    if (k == 3) lo = hi = z;
    G<uint>(quad.addr + 32 + uint(k) * 4) = v;
    if (!(z > near_z)) {
      clipped = -1;
      mask += 2u << k;
      continue;
    }
    G<int>(quad.addr + 48 + uint(k) * 4) = z;
    if (k != 3 && clipped >= 0) {
      if (z > lo) {
        if (!(hi > z)) hi = z;
      } else {
        lo = z;
      }
    }
    G<uint>(quad.addr + 16 + uint(k) * 4) = abs_xy(xy);
  }
  if (clipped < 0) return {mask, uint(-1)};
  const uint mode = (G<uint>(record.addr) >> 9) & 0x60;
  if (mode == 0x40) return {mask, uint(hi)};
  if (mode == 0x20 || mode == 0x60) return {mask, uint(int(uint(lo) + uint(hi)) >> 1)};
  return {mask, uint(lo)};
}

// 0x060d414c: a screen quad drawn: the facing test (0x060D3A7C, winding by bit 5 of the record's byte +2) unless bit
// 0 of its first halfword is set, the screen cull (0x060D3CA8); then the colour (record +8 plus the base `colour`)
// to 0x060D91A2, the mode (record +10 bit 0, as 0x100) to 0x060D91A4, and the quad drawn at `depth` (0x060D4D34).
void f_060d414c(Ptr<byte> record, Ptr<uint> quad, int depth, int colour)
{
  if ((G<ushort>(record.addr) & 1) == 0) {
    if (f_060d3a7c(quad, G<byte>(record.addr + 2) & 0x20) == 0) return;
  }
  f_060d431a(record, quad, depth, colour);
}

// 0x060d41a4: the midpoint of two clip points (vertex layout): x and y halved sums, a's z, and the packed screen
// halfwords halved sums, or both 0x8000 when one of them is -0x8000.
void f_060d41a4(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  const uint a = param_1.addr;
  const uint b = param_2.addr;
  const uint out = param_3.addr;
  G<int>(out + 0) = int(uint(G<int>(a + 0)) + uint(G<int>(b + 0))) >> 1;
  G<int>(out + 4) = int(uint(G<int>(a + 4)) + uint(G<int>(b + 4))) >> 1;
  G<int>(out + 8) = G<int>(a + 8);
  const int s = -0x8000;
  const int ax = G<short>(a + 12);
  if (ax != s) {
    const int bx = G<short>(b + 12);
    if (bx != s) {
      G<ushort>(out + 12) = ushort((ax + bx) >> 1);
      const int ay = G<short>(a + 14);
      if (ay != s) {
        const int by = G<short>(b + 14);
        if (by != s) {
          G<ushort>(out + 14) = ushort((ay + by) >> 1);
          return;
        }
      }
    }
  }
  G<ushort>(out + 12) = 0x8000;
  G<ushort>(out + 14) = 0x8000;
}

// 0x060d41f8: the point where the edge from vertex a to vertex b crosses the near plane z (0x060D91BC), in vertex
// layout: x = b.x + (b.x - a.x)(near - b.z) / (b.z - a.z) by the divide unit (64/32), y the same with the quotient's
// bit 0 set, z = near; then projected with 2^32 / near and the focal words 0x060D920C (x) and 0x060D9210 (y) (dmuls,
// the middle and high words), y negated, packed x:y at +12. A divide that overflows negative, or a projection
// outside +-0x7FFF, leaves the packed 0x80008000 (and x, y, z not all written).
void f_060d41f8(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  const uint a = param_1.addr;
  const uint b = param_2.addr;
  const uint out = param_3.addr;
  const int near_z = G<int>(kNear);
  const int dz = int(uint(G<int>(b + 8)) - uint(G<int>(a + 8)));
  const int dn = int(uint(near_z) - uint(G<int>(b + 8)));
  uint q = div64(std::int64_t(int(uint(G<int>(b + 0)) - uint(G<int>(a + 0)))) * dn, dz);
  if (q == 0x80000000u) {
    G<uint>(out + 12) = kSentinel;
    return;
  }
  G<int>(out + 0) = int(uint(G<int>(b + 0)) + q);
  q = div64(std::int64_t(int(uint(G<int>(b + 4)) - uint(G<int>(a + 4)))) * dn, dz);
  if (q == 0x80000000u) {
    G<uint>(out + 12) = kSentinel;
    return;
  }
  G<int>(out + 4) = int(uint(G<int>(b + 4)) + (q | 1));
  G<int>(out + 8) = near_z;
  const int k = int(div64(std::int64_t(1) << 32, near_z));
  const int kx = int(std::int64_t(k) * G<int>(0x060d920c) >> 16);
  const int sx = int(std::int64_t(kx) * G<int>(out + 0) >> 32);
  const int ky = int(std::int64_t(k) * G<int>(0x060d9210) >> 16);
  const int sy = int(std::int64_t(ky) * G<int>(out + 4) >> 32);
  if (sx >= 0x8000 || sy >= 0x8000 || sx <= -0x8000 || sy <= -0x8000) {
    G<uint>(out + 12) = kSentinel;
    return;
  }
  G<uint>(out + 12) = (uint(sx) << 16) | (uint(-sy) & 0xffff);
}

// 0x060d42c4: the sort depth of a quad's 4 z's (`z`, +48 of the quad) by the record's byte +2 bits 6-5: the far z
// (0x40), the mean of near and far (0x20, 0x60) or the near z (0).
int f_060d42c4(Ptr<int> z, Ptr<byte> record)
{
  int lo = z[0];
  int hi = lo;
  for (int k = 1; k < 4; ++k) {
    const int v = z[k];
    if (lo > v) {
      lo = v;
    } else if (v > hi) {
      hi = v;
    }
  }
  const uint mode = (uint(int(G<char>(record.addr + 2))) >> 1) & 0x60;
  if (mode == 0x40) return hi;
  if (mode == 0x20 || mode == 0x60) return int(uint(lo) + uint(hi)) >> 1;
  return lo;
}

// 0x060d431a: 0x060D414C without the facing test (the second quad of a near clip, and the clips that keep one
// vertex): the screen cull, colour and mode, the quad drawn.
void f_060d431a(Ptr<byte> record, Ptr<uint> quad, int depth, int colour)
{
  if (f_060d3ca8(quad, 4)) return;
  G<ushort>(0x060d91a2) = ushort(G<short>(record.addr + 8) + colour);
  G<ushort>(0x060d91a4) = ushort((G<ushort>(record.addr + 10) & 1) << 8);
  f_060d4d34(G<uint>(record.addr), quad, depth);
}

// 0x060d431e: slot 0 behind the near plane: its edges to slots 1 (0x060D9214) and 3 (0x060D9224) clipped; the
// nearer of slots 1 and 3 keeps the quad (slot 0 moved to the clip point on its side) and the other side's clip point
// makes a second quad at 0x060D9284 (two points repeated); both drawn (the second without the facing test).
void f_060d431e(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 0, 1, kClipA);
  clip_edge(q, 0, 3, kClipB);
  const auto Q = [&](uint off) { return G<uint>(q + off); };
  const auto S = [&](uint off, uint v) { G<uint>(kQuad2 + off) = v; };
  int depth;
  if (G<int>(q + 52) > G<int>(q + 60)) {
    if (!put(q, 0, kClipA)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    const uint b = G<uint>(kClipB + 12);
    S(16, Q(16));
    S(0, Q(0));
    S(28, Q(28));
    S(12, Q(12));
    S(4, b);
    S(8, b);
    S(20, abs_xy(b));
    S(24, abs_xy(b));
  } else {
    if (!put(q, 0, kClipB)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    const uint a = G<uint>(kClipA + 12);
    S(16, Q(16));
    S(0, Q(0));
    S(20, Q(20));
    S(24, Q(20));
    S(4, Q(4));
    S(8, Q(4));
    S(12, a);
    S(28, abs_xy(a));
  }
  f_060d414c(record, quad, depth, colour);
  f_060d431a(record, P<uint>(q + 64), depth, colour);
}

// 0x060d4444: slot 1 behind the near plane (edges to slots 0 and 2), as 0x060D431E.
void f_060d4444(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 1, 0, kClipA);
  clip_edge(q, 1, 2, kClipB);
  const auto Q = [&](uint off) { return G<uint>(q + off); };
  const auto S = [&](uint off, uint v) { G<uint>(kQuad2 + off) = v; };
  int depth;
  if (G<int>(q + 56) > G<int>(q + 48)) {
    if (!put(q, 1, kClipB)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(28, Q(16));
    S(16, Q(16));
    S(12, Q(0));
    S(0, Q(0));
    S(24, Q(20));
    S(8, Q(4));
    const uint a = G<uint>(kClipA + 12);
    S(4, a);
    S(20, abs_xy(a));
  } else {
    if (!put(q, 1, kClipA)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(28, Q(24));
    S(24, Q(24));
    S(12, Q(8));
    S(8, Q(8));
    S(16, Q(20));
    S(0, Q(4));
    const uint b = G<uint>(kClipB + 12);
    S(4, b);
    S(20, abs_xy(b));
  }
  f_060d414c(record, quad, depth, colour);
  f_060d431a(record, P<uint>(q + 64), depth, colour);
}

// 0x060d456c: slots 0 and 1 behind the near plane: slot 1 moved to its edge's clip point with slot 2, slot 0 to its
// edge's with slot 3; drawn.
void f_060d456c(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 1, 2, kClipA);
  clip_edge(q, 0, 3, kClipB);
  if (!put(q, 1, kClipA) || !put(q, 0, kClipB)) return;
  f_060d414c(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d45f4: slot 2 behind the near plane (edges to slots 1 and 3), as 0x060D431E.
void f_060d45f4(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 2, 1, kClipA);
  clip_edge(q, 2, 3, kClipB);
  const auto Q = [&](uint off) { return G<uint>(q + off); };
  const auto S = [&](uint off, uint v) { G<uint>(kQuad2 + off) = v; };
  int depth;
  if (G<int>(q + 60) > G<int>(q + 52)) {
    if (!put(q, 2, kClipB)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(20, Q(20));
    S(16, Q(20));
    S(4, Q(4));
    S(0, Q(4));
    S(24, Q(24));
    S(8, Q(8));
    const uint a = G<uint>(kClipA + 12);
    S(12, a);
    S(28, abs_xy(a));
  } else {
    if (!put(q, 2, kClipA)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(20, Q(24));
    S(24, Q(24));
    S(4, Q(8));
    S(8, Q(8));
    S(28, Q(28));
    S(12, Q(12));
    const uint b = G<uint>(kClipB + 12);
    S(0, b);
    S(16, abs_xy(b));
  }
  f_060d414c(record, quad, depth, colour);
  f_060d431a(record, P<uint>(q + 64), depth, colour);
}

// 0x060d470a: slots 1 and 2 behind the near plane: slot 2 moved to the clip point of edge 2-3, slot 1 to that of
// edge 0-1; drawn.
void f_060d470a(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 0, 1, kClipA);
  clip_edge(q, 2, 3, kClipB);
  if (!put(q, 2, kClipB) || !put(q, 1, kClipA)) return;
  f_060d414c(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d47a4: only slot 3 beyond the near plane: slot 2 moved to the clip point of edge 3-2, slot 0 to that of
// edge 3-0, slot 1 to their midpoint (0x060D41A4); drawn without the facing test.
void f_060d47a4(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 3, 2, kClipA);
  clip_edge(q, 3, 0, kClipB);
  f_060d41a4(P<int>(kClipA), P<int>(kClipB), P<int>(kMid));
  if (!put(q, 2, kClipA) || !put(q, 1, kMid) || !put(q, 0, kClipB)) return;
  f_060d431a(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4866: slot 3 behind the near plane (edges to slots 2 and 0), as 0x060D431E.
void f_060d4866(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 3, 2, kClipA);
  clip_edge(q, 3, 0, kClipB);
  const auto Q = [&](uint off) { return G<uint>(q + off); };
  const auto S = [&](uint off, uint v) { G<uint>(kQuad2 + off) = v; };
  int depth;
  if (G<int>(q + 48) > G<int>(q + 56)) {
    if (!put(q, 3, kClipB)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(28, Q(28));
    S(12, Q(12));
    S(20, Q(24));
    S(24, Q(24));
    S(4, Q(8));
    S(8, Q(8));
    const uint a = G<uint>(kClipA + 12);
    S(0, a);
    S(16, abs_xy(a));
  } else {
    if (!put(q, 3, kClipA)) return;
    depth = f_060d42c4(P<int>(q + 48), record);
    S(28, Q(28));
    S(12, Q(12));
    S(16, Q(16));
    S(20, Q(16));
    S(0, Q(0));
    S(4, Q(0));
    const uint b = G<uint>(kClipB + 12);
    S(8, b);
    S(24, abs_xy(b));
  }
  f_060d414c(record, quad, depth, colour);
  f_060d431a(record, P<uint>(q + 64), depth, colour);
}

// 0x060d497c: slots 0 and 3 behind the near plane: slot 3 moved to the clip point of edge 2-3, slot 0 to that of
// edge 0-1; drawn.
void f_060d497c(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 0, 1, kClipA);
  clip_edge(q, 2, 3, kClipB);
  if (!put(q, 3, kClipB) || !put(q, 0, kClipA)) return;
  f_060d414c(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4a14: only slot 2 beyond the near plane: slot 1 moved to the clip point of edge 2-1, slot 3 to that of edge
// 2-3, slot 0 to their midpoint; drawn without the facing test.
void f_060d4a14(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 2, 1, kClipA);
  clip_edge(q, 2, 3, kClipB);
  f_060d41a4(P<int>(kClipA), P<int>(kClipB), P<int>(kMid));
  if (!put(q, 3, kClipB) || !put(q, 1, kClipA) || !put(q, 0, kMid)) return;
  f_060d431a(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4ad6: slots 2 and 3 behind the near plane: slot 3 moved to the clip point of edge 3-0, slot 2 to that of
// edge 1-2; drawn.
void f_060d4ad6(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 1, 2, kClipA);
  clip_edge(q, 3, 0, kClipB);
  if (!put(q, 3, kClipB) || !put(q, 2, kClipA)) return;
  f_060d414c(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4b5e: only slot 1 beyond the near plane: slot 0 moved to the clip point of edge 1-0, slot 2 to that of edge
// 1-2, slot 3 to their midpoint; drawn without the facing test.
void f_060d4b5e(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 1, 0, kClipA);
  clip_edge(q, 1, 2, kClipB);
  f_060d41a4(P<int>(kClipA), P<int>(kClipB), P<int>(kMid));
  if (!put(q, 3, kMid) || !put(q, 2, kClipB) || !put(q, 0, kClipA)) return;
  f_060d431a(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4c20: only slot 0 beyond the near plane: slot 1 moved to the clip point of edge 0-1, slot 3 to that of edge
// 0-3, slot 2 to their midpoint; drawn without the facing test.
void f_060d4c20(Ptr<byte> record, Ptr<uint> quad, int colour)
{
  const uint q = quad.addr;
  clip_edge(q, 0, 1, kClipA);
  clip_edge(q, 0, 3, kClipB);
  f_060d41a4(P<int>(kClipA), P<int>(kClipB), P<int>(kMid));
  if (!put(q, 3, kClipB) || !put(q, 2, kMid) || !put(q, 1, kClipA)) return;
  f_060d431a(record, quad, f_060d42c4(P<int>(q + 48), record), colour);
}

// 0x060d4ce2: the near-clip cases that draw nothing (two opposite corners or all four behind the near plane, or a
// vertex with no projection).
void f_060d4ce2()
{
}

// 0x060d4cf4: the screen outcodes of a quad's 4 packed points against the limits at 0x060D91AC (x:y): one byte a
// point, point 0 in the top byte: 1 x <= -limit, 2 x >= limit, 4 y <= -limit, 8 y >= limit. (r1 = 0 on entry, r5
// the quad.)
uint f_060d4cf4(uint r4, Ptr<short> quad)
{
  const int lx = lim_x();
  const int ly = lim_y();
  uint codes = 0;
  for (uint k = 0; k < 4; ++k) {
    codes <<= 8;
    const int x = G<short>(quad.addr + k * 4);
    if (!(x > -lx)) {
      codes += 1;
    } else if (!(lx > x)) {
      codes += 2;
    }
    const int y = G<short>(quad.addr + k * 4 + 2);
    if (!(y > -ly)) {
      codes += 4;
    } else if (!(ly > y)) {
      codes += 8;
    }
  }
  return codes;
}

// 0x060d4d34: a screen quad drawn at `depth` (r12): wholly inside the screen limits, one VDP1 command (0x060D5EEC)
// put in the depth's sort bucket (0x060D4E90); else clipped to the limits first (0x060D4D58). A full command list
// drops it.
void f_060d4d34(uint attr, Ptr<uint> quad, int depth)
{
  const uint codes = f_060d4cf4(0, P<short>(quad.addr));
  if (codes != 0) {
    clip_screen(attr, quad, codes, depth);
    return;
  }
  const int command = f_060d5eec(attr, quad);
  if (command != 0) f_060d4e90(uint(depth), undefined2(command));
}

// 0x060d4e38: the screen clipper's edge cases with nothing to append.
void f_060d4e38()
{
}

// 0x060d4edc: a list of n 8-byte entries (r0) rotated by one (the last becomes the first); every register kept.
void f_060d4edc(Ptr<uint> list, int n)
{
  uint left = uint(n) - 1;
  if (left == 0) return;
  uint at = list.addr;
  uint a = G<uint>(at + left * 8);
  uint b = G<uint>(at + left * 8 + 4);
  do {
    const uint c = G<uint>(at);
    const uint d = G<uint>(at + 4);
    G<uint>(at) = a;
    G<uint>(at + 4) = b;
    a = c;
    b = d;
    at += 8;
  } while (--left != 0);
  G<uint>(at) = a;
  G<uint>(at + 4) = b;
}

// 0x060d5cb4: the absolute values of 4 packed points (r6) to +16..+28.
void f_060d5cb4(undefined4 param_1, undefined4 param_2, Ptr<undefined4> param_3)
{
  for (uint k = 0; k < 4; ++k) G<uint>(param_3.addr + 16 + k * 4) = abs_xy(G<uint>(param_3.addr + k * 4));
}

namespace {
void copy_entry(Ptr<uint> edge, Ptr<uint> out)
{
  G<uint>(out.addr) = G<uint>(edge.addr);
  G<uint>(out.addr + 4) = G<uint>(edge.addr + 4);
}
}  // namespace

// The screen clipper's edge handlers (r4 the edge: its two list entries, r5 the output, r6 its count; they return
// r5 in a and r6 in b): the start point copied when inside, the crossings with the limits appended.
// 0x060d5d34: both inside on this axis: the start point.
Sh2Pair f_060d5d34(Ptr<uint> edge, Ptr<uint> out, int n)
{
  copy_entry(edge, out);
  return {out.addr + 8, uint(n + 1)};
}

// 0x060d5d42: x: in, then out left: the start point and the crossing of x = -limit.
Sh2Pair f_060d5d42(Ptr<uint> edge, Ptr<uint> out, int n)
{
  copy_entry(edge, out);
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr + 8), -lim_x());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5d5e: x: in, then out right: the start point and the crossing of x = limit.
Sh2Pair f_060d5d5e(Ptr<uint> edge, Ptr<uint> out, int n)
{
  copy_entry(edge, out);
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr + 8), lim_x());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5d78: x: out left, then in: the crossing of x = -limit.
Sh2Pair f_060d5d78(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr), -lim_x());
  return {out.addr + 8, uint(n + 1)};
}

// 0x060d5d8a: x: out right, then in: the crossing of x = limit.
Sh2Pair f_060d5d8a(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr), lim_x());
  return {out.addr + 8, uint(n + 1)};
}

// 0x060d5d9a: x: out right, then out left: the crossings of x = limit and x = -limit.
Sh2Pair f_060d5d9a(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr), lim_x());
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr + 8), -lim_x());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5db4: x: out left, then out right: the crossings of x = -limit and x = limit.
Sh2Pair f_060d5db4(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr), -lim_x());
  f_060d5e5a(P<short>(edge.addr), P<short>(out.addr + 8), lim_x());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5dce: y: in, then out top: the start point and the crossing of y = -limit.
Sh2Pair f_060d5dce(Ptr<uint> edge, Ptr<uint> out, int n)
{
  copy_entry(edge, out);
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr + 8), -lim_y());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5dea: y: in, then out bottom: the start point and the crossing of y = limit.
Sh2Pair f_060d5dea(Ptr<uint> edge, Ptr<uint> out, int n)
{
  copy_entry(edge, out);
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr + 8), lim_y());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5e04: y: out top, then in: the crossing of y = -limit.
Sh2Pair f_060d5e04(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr), -lim_y());
  return {out.addr + 8, uint(n + 1)};
}

// 0x060d5e16: y: out bottom, then in: the crossing of y = limit.
Sh2Pair f_060d5e16(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr), lim_y());
  return {out.addr + 8, uint(n + 1)};
}

// 0x060d5e26: y: out bottom, then out top: the crossings of y = limit and y = -limit.
Sh2Pair f_060d5e26(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr), lim_y());
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr + 8), -lim_y());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5e40: y: out top, then out bottom: the crossings of y = -limit and y = limit.
Sh2Pair f_060d5e40(Ptr<uint> edge, Ptr<uint> out, int n)
{
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr), -lim_y());
  f_060d5eac(P<short>(edge.addr), P<short>(out.addr + 8), lim_y());
  return {out.addr + 16, uint(n + 2)};
}

// 0x060d5e5a: the crossing of the edge (entries a, b) with the vertical x (r0), as a list entry: x, then y = a.y +
// (a.y - b.y)(x - a.x) / (a.x - b.x) (muls.w of the low halfwords, 32/32 divide), its outcode the x bits of a | b
// with y's bits against the limit. (A quotient of 0x80000000 makes the SH-2 code loop forever; the edges it gets
// cross the line, so a.x != b.x and the quotient is small.)
void f_060d5e5a(Ptr<short> edge, Ptr<short> out, int x)
{
  const uint e = edge.addr;
  const uint o = out.addr;
  G<ushort>(o) = ushort(x);
  const int ax = G<short>(e + 0);
  const int r1 = int(uint(x) - uint(ax));
  const int d = ax - G<short>(e + 8);
  const int ay = G<short>(e + 2);
  const int r2 = ay - G<short>(e + 10);
  const int q = div32(int(short(r2)) * int(short(r1)), d);
  const int y = int(uint(q) + uint(ay));
  G<ushort>(o + 2) = ushort(y);
  const int ly = lim_y();
  uint code = (G<uint>(e + 4) | G<uint>(e + 12)) & 3;
  if (!(ly > y)) code += 8;
  if (!(y > -ly)) code += 4;
  G<uint>(o + 4) = code;
}

// 0x060d5eac: the crossing of the edge (entries a, b) with the horizontal y (r0), as a list entry: y, then x = a.x +
// (a.x - b.x)(y - a.y) / (a.y - b.y) the same way, its outcode a | b. (The same endless loop on 0x80000000.)
void f_060d5eac(Ptr<short> edge, Ptr<short> out, int y)
{
  const uint e = edge.addr;
  const uint o = out.addr;
  G<ushort>(o + 2) = ushort(y);
  const int ay = G<short>(e + 2);
  const int r1 = int(uint(y) - uint(ay));
  const int d = ay - G<short>(e + 10);
  const int ax = G<short>(e + 0);
  const int r2 = ax - G<short>(e + 8);
  const int q = div32(int(short(r2)) * int(short(r1)), d);
  G<ushort>(o) = ushort(int(uint(q) + uint(ax)));
  G<uint>(o + 4) = G<uint>(e + 4) | G<uint>(e + 12);
}

}  // namespace spe::game
