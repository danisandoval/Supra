// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D2000-0x060D2FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {
// The collision bodies: 8 records of 124 bytes at 0x060CC000.
constexpr uint kBodies = 0x060cc000;
constexpr uint kBodySize = 124;

inline int fm(int a, int b)
{
  return int(f_060d615c(a, b));
}
}  // namespace

// 0x060d2054: bodies a and b (0x060CC000 records) pushed apart when their circles (centre +68, radius +24) overlap:
// half the overlap to 0x060D9128+8, the two bodies' relative frames to 0x060D9128 (+12..+24), 0x060D9144 and
// 0x060D915C, the contact solved both ways (0x060D1A38: a against b, then b against a with the frames mirrored), then
// the contact records each one added (+80, count +76) scaled by the mean of the two +12 words over the other's.
void f_060d2054(uint a, uint b)
{
  const uint pa = G<uint>(a + 68);
  const uint pb = G<uint>(b + 68);
  const int dx = int(G<uint>(pb) - G<uint>(pa));
  const int dz = int(G<uint>(pb + 8) - G<uint>(pa + 8));
  SatStack frame;
  Ptr<uint> sq = frame.alloc<uint>(2);
  f_060d6180(uint(dx), dz, sq);
  const int radii = int(G<uint>(b + 24) + G<uint>(a + 24));
  const int overlap = int(uint(radii) - f_060d62e0(int(sq[0]), sq[1]));
  if (overlap <= 0) return;
  constexpr uint k = 0x060d9128;
  constexpr uint u = 0x060d9144;
  constexpr uint v = 0x060d915c;
  G<int>(k + 8) = overlap >> 1;

  const uint qa = G<uint>(a + 56);
  const uint qb = G<uint>(b + 56);
  const int ex = int(G<uint>(qb) - G<uint>(qa));
  const int ez = int(G<uint>(qb + 8) - G<uint>(qa + 8));
  const int a28 = G<int>(a + 28);
  const int a32 = G<int>(a + 32);
  const int b28 = G<int>(b + 28);
  const int b32 = G<int>(b + 32);
  G<int>(k + 12) = int(uint(fm(a32, b28)) - uint(fm(a28, b32)));
  G<int>(k + 16) = int(uint(fm(a28, b28)) + uint(fm(a32, b32)));
  G<int>(u) = G<int>(k + 16);
  G<int>(u + 4) = G<int>(k + 12);
  G<int>(u + 8) = int(uint(fm(a28, ex)) + uint(fm(a32, ez)));
  G<int>(u + 12) = int(0u - G<uint>(k + 12));
  G<int>(u + 16) = G<int>(k + 16);
  G<int>(u + 20) = int(uint(fm(a28, ez)) - uint(fm(a32, ex)));
  const int u8b = int(0u - uint(fm(b28, ex)) - uint(fm(b32, ez)));
  const int u20b = int(uint(fm(b32, ex)) - uint(fm(b28, ez)));

  const int a36 = G<int>(a + 36);
  const int a40 = G<int>(a + 40);
  const int b36 = G<int>(b + 36);
  const int b40 = G<int>(b + 40);
  G<int>(k + 20) = int(uint(fm(a40, b36)) - uint(fm(a36, b40)));
  G<int>(k + 24) = int(uint(fm(a36, b36)) + uint(fm(a40, b40)));
  G<int>(v) = G<int>(k + 24);
  G<int>(v + 4) = G<int>(k + 20);
  G<int>(v + 8) = int(uint(fm(a36, dx)) + uint(fm(a40, dz)));
  G<int>(v + 12) = int(0u - G<uint>(k + 20));
  G<int>(v + 16) = G<int>(k + 24);
  G<int>(v + 20) = int(uint(fm(a36, dz)) - uint(fm(a40, dx)));
  const int v8b = int(0u - uint(fm(b36, dx)) - uint(fm(b40, dz)));
  const int v20b = int(uint(fm(b40, dx)) - uint(fm(b36, dz)));

  const int dy1 = int(G<uint>(G<uint>(b + 64) + 4) - G<uint>(G<uint>(a + 64) + 4));
  const int dy2 = int(G<uint>(G<uint>(b + 72) + 4) - G<uint>(G<uint>(a + 72) + 4));
  f_060d1a38(int(a), int(b), dy1, dy2);
  G<uint>(u + 4) = 0u - G<uint>(u + 4);
  G<uint>(u + 12) = 0u - G<uint>(u + 12);
  G<int>(u + 8) = u8b;
  G<int>(u + 20) = u20b;
  G<uint>(v + 4) = 0u - G<uint>(v + 4);
  G<uint>(v + 12) = 0u - G<uint>(v + 12);
  G<int>(v + 8) = v8b;
  G<int>(v + 20) = v20b;
  f_060d1a38(int(b), int(a), int(0u - uint(dy1)), int(0u - uint(dy2)));

  // The counts are read after both solves, so the loops below find no new records (as the code does).
  const int na = G<int>(a + 76);
  const int nb = G<int>(b + 76);
  const int half = int(G<uint>(a + 12) + G<uint>(b + 12)) >> 1;
  // The first scale's count folded by the compiler to -1, clamped to 0, plus one.
  const int fa = f_060d61fc(G<int>(b + 12), undefined4(fm(half, 1 << 16)));
  for (int i = 0; i < G<int>(a + 76) - na; ++i) {
    const uint c = G<uint>(a + 80 + uint(na + i) * 4);
    G<int>(c + 16) = fm(G<int>(c + 16), fa);
  }
  int n = G<int>(b + 76) - nb - 1;
  if (n < 0) n = 0;
  ++n;
  const int fb = f_060d61fc(G<int>(a + 12), undefined4(fm(half, int(uint(n) << 16))));
  for (int i = 0; i < G<int>(b + 76) - nb; ++i) {
    const uint c = G<uint>(b + 80 + uint(nb + i) * 4);
    G<int>(c + 16) = fm(G<int>(c + 16), fb);
  }
}

// 0x060d2324: a body's contacts (+76 records at +80) summed into its push: per contact c, the 2D cross of its lever
// (c+8) with its normal (c+0), w = (+16 of the body) * (c+16) / (cross^2 + body +20); the force w * (c+8, c+12) and
// its turning moment added up; then the force rotated by the body's (+36, +40) to the word pair at +44 (x, z) and the
// moment to +48's +4, each scaled. No contact: those words cleared.
void f_060d2324(uint body)
{
  const uint out = G<uint>(body + 44);
  const uint turn = G<uint>(body + 48);
  if (!(G<int>(body + 76) > 0)) {
    G<uint>(out) = 0;
    G<uint>(out + 8) = 0;
    G<uint>(turn + 4) = 0;
    return;
  }
  SatStack frame;
  Ptr<int> force = frame.alloc<int>(2);
  uint sx = 0;
  uint sz = 0;
  uint moment = 0;
  for (int i = 0; i < G<int>(body + 76); ++i) {
    const uint c = G<uint>(body + 80 + uint(i) * 4);
    const int lever = int(f_060d6314(P<uint>(c + 8), P<int>(c)));
    const int den = int(f_060d615c(lever, lever) + G<uint>(body + 20));
    const int w = f_060d61c4(G<int>(body + 16), G<int>(c + 16), undefined4(den));
    force[0] = fm(w, G<int>(c + 8));
    force[1] = fm(w, G<int>(c + 12));
    sx += uint(force[0]);
    sz += uint(force[1]);
    moment += f_060d6314(P<uint>(c), force);
  }
  G<int>(turn + 4) = fm(int(moment), 0x4000);
  const int b36 = G<int>(body + 36);
  const int b40 = G<int>(body + 40);
  G<int>(out) = int(uint(fm(int(sx), b36)) - uint(fm(int(sz), b40)));
  G<int>(out + 8) = int(uint(fm(int(sx), b40)) + uint(fm(int(sz), b36)));
  G<int>(out) = fm(G<int>(out), 0x2000);
  G<int>(out + 8) = fm(G<int>(out + 8), 0x2000);
}

// 0x060d246c: body `index` set up: its position (src +0, +4) and its length (the root of x^2 + y^2 to +24), the words
// src +8, +12 and +12 / +8 (16.16), the six contact entries (the 12-byte table at 0x060CD800) named by the bytes of
// `points` and the top two bytes of `points2`, the two words +68 and +72 = 0x060D90C8 + (signed byte) index * 12;
// marked in use (+0 = 1).
void f_060d246c(int index, Ptr<undefined4> src, uint points, uint points2)
{
  const uint body = kBodies + uint(index) * kBodySize;
  G<undefined4>(body + 4) = src[0];
  G<undefined4>(body + 8) = src[1];
  SatStack frame;
  Ptr<uint> sq = frame.alloc<uint>(2);
  f_060d6180(src[0], int(src[1]), sq);
  G<uint>(body + 24) = f_060d62e0(int(sq[0]), sq[1]);
  G<undefined4>(body + 12) = src[2];
  G<undefined4>(body + 16) = src[3];
  G<int>(body + 20) = f_060d61fc(int(src[3]), src[2]);
  const auto entry = [](uint b) { return 0x060cd800 + (b & 0xff) * 12; };
  G<uint>(body + 44) = entry(points2 >> 16);
  G<uint>(body + 48) = entry(points2 >> 24);
  G<uint>(body + 52) = entry(points);
  G<uint>(body + 56) = entry(points >> 8);
  G<uint>(body + 60) = entry(points >> 16);
  G<uint>(body + 64) = entry(points >> 24);
  const uint p = 0x060d90c8 + uint(int(char(uint(index) * 12)));
  G<uint>(body + 68) = p;
  G<uint>(body + 72) = p;
  G<uint>(body) = 1;
}

// 0x060d255a: body `index` marked free (+0 = 0).
void f_060d255a(int index)
{
  G<uint>(kBodies + uint(index) * kBodySize) = 0;
}

// 0x060d256a: all 8 bodies marked free.
void f_060d256a()
{
  for (int i = 0; i < 8; ++i) f_060d255a(i);
}

// 0x060d25a0: the bodies stepped: 0x060D9128 = 0 and 0x060D912C = 0x060CD000; each body's contact count (+76)
// cleared and, in use, its contacts found (0x060D180C); every pair in use pushed apart (0x060D2054); then each one in
// use summed (0x060D2324).
void f_060d25a0()
{
  G<uint>(0x060d9128) = 0;
  G<uint>(0x060d912c) = 0x060cd000;
  for (uint i = 0; i < 8; ++i) {
    const uint body = kBodies + i * kBodySize;
    G<uint>(body + 76) = 0;
    if (G<uint>(body) != 0) f_060d180c(int(body));
  }
  for (uint i = 0; i < 8; ++i) {
    const uint a = kBodies + i * kBodySize;
    if (G<uint>(a) == 0) continue;
    for (uint j = i + 1; j < 8; ++j) {
      const uint b = kBodies + j * kBodySize;
      if (G<uint>(b) != 0) f_060d2054(a, b);
    }
  }
  for (uint i = 0; i < 8; ++i) {
    const uint body = kBodies + i * kBodySize;
    if (G<uint>(body) != 0) f_060d2324(body);
  }
}

// 0x060d2630: the contact count (+76) of body `index` (0x060CC000 records), 0 when the body is not in use.
undefined4 f_060d2630(int index)
{
  const uint body = kBodies + uint(index) * kBodySize;
  if (G<uint>(body) != 0) return G<undefined4>(body + 76);
  return 0;
}

// 0x060d2660 (0x060D36C0's hit on a polygon with attribute bit 15): the ground from the polygon's edges: its packed
// points (halfwords << 8, scaled by 0x6AAAA; count in attribute bits 0-2, edge flags in bits 8-11, two of them cleared
// for some shapes when bits 15 and 2 are set); for each flagged edge, its 2D normal and plane word (0x060D35CA) and the
// distance of b from its line; the edge whose span holds a (the signs of the crosses with b), else any, nearest b
// wins. The normal (x, 0, z; turned to face a) to 0x060D9178, d[0] = the attribute, d[2] = |distance of a|. Returns 1.
undefined4 f_060d2660(Ptr<short> poly, Ptr<int> a, Ptr<int> b, Ptr<uint> d)
{
  uint attr = G<uint>(poly.addr + 32);
  if ((attr & 0x8000) != 0 && (attr & 4) != 0) {
    const uint shape = attr & 0xf00;
    if (shape == 0xe00 || shape == 0xb00) {
      attr &= 0xfffffaffu;
    } else if (shape == 0xd00 || shape == 0x700) {
      attr &= 0xfffff5ffu;
    }
  }
  const int bx = b[0];
  const int bz = b[2];
  const int ax = a[0];
  const int az = a[2];
  bool found = false;
  uint edges = (attr >> 8) & 0xf;
  int px = fm(int(poly[0]) << 8, 0x6aaaa);
  int pz = fm(int(poly[1]) << 8, 0x6aaaa);
  Ptr<short> next = poly + 2;
  int best_nx = 0;
  int best_nz = 0;
  int best_w = 0;
  int best = 0x7fffffff;
  uint n = attr & 7;
  SatStack frame;
  Ptr<int> u = frame.alloc<int>(2);
  Ptr<int> v = frame.alloc<int>(2);
  const auto sign = [](uint c) { return int(c) == 0 ? 0 : (int(c) < 0 ? -1 : 1); };
  do {
    int cx;
    int cz;
    if (n == 1) {
      cx = fm(int(poly[0]) << 8, 0x6aaaa);
      cz = fm(int(poly[1]) << 8, 0x6aaaa);
    } else {
      cx = fm(int(next[0]) << 8, 0x6aaaa);
      cz = fm(int(next[1]) << 8, 0x6aaaa);
      next = next + 2;
    }
    if ((edges & 1) == 0) {
      const int ex = int(uint(px) - uint(cx));
      const int ez = int(uint(cz) - uint(pz));
      f_060d6180(uint(ex), ez, Ptr<uint>(u.addr));
      const int len = int(f_060d62e0(u[0], uint(u[1])));
      int nx;
      int nz;
      int w;
      int dist;
      if (len == 0) {
        nx = 0;
        nz = 0;
        w = 0;
        dist = 0;
      } else {
        nx = f_060d61fc(ez, len);
        nz = f_060d61fc(ex, len);
        u[0] = px;
        u[1] = pz;
        v[0] = cx;
        v[1] = cz;
        w = int(0u - uint(f_060d35ca(u, v, len)));
        const int t = f_060d61c4(ez, bx, len);
        dist = int(uint(w) + uint(f_060d61c4(ex, bz, len)) + uint(t));
        if (dist < 0) dist = int(0u - uint(dist));
      }
      u[0] = int(uint(ax) - uint(bx));
      u[1] = int(uint(az) - uint(bz));
      v[0] = int(uint(cx) - uint(bx));
      v[1] = int(uint(cz) - uint(bz));
      const int s0 = sign(f_060d3420(Ptr<uint>(u.addr), v));
      v[0] = int(uint(px) - uint(bx));
      v[1] = int(uint(pz) - uint(bz));
      const int s1 = sign(f_060d3420(Ptr<uint>(v.addr), u));
      u[0] = int(uint(cx) - uint(px));
      u[1] = ez;
      v[0] = int(uint(ax) - uint(px));
      v[1] = int(uint(az) - uint(pz));
      const int s2 = sign(f_060d3420(Ptr<uint>(u.addr), v));
      v[0] = int(uint(bx) - uint(px));
      v[1] = int(uint(bz) - uint(pz));
      const int s3 = sign(f_060d3420(Ptr<uint>(v.addr), u));
      if (s0 * s1 < 0 || s2 * s3 < 0) {
        if (!found && dist < best) {
          best = dist;
          best_nx = nx;
          best_nz = nz;
          best_w = w;
        }
      } else if (!found || dist < best) {
        found = true;
        best = dist;
        best_nx = nx;
        best_nz = nz;
        best_w = w;
      }
    }
    edges >>= 1;
    px = cx;
    pz = cz;
  } while (--n != 0);
  const int t = fm(best_nx, ax);
  int h = int(uint(best_w) + uint(fm(best_nz, az)) + uint(t));
  if (h < 0) {
    h = int(0u - uint(h));
  } else {
    best_nx = int(0u - uint(best_nx));
    best_nz = int(0u - uint(best_nz));
  }
  const uint nrm = G<uint>(0x060d9178);
  G<int>(nrm) = best_nx;
  G<int>(nrm + 4) = 0;
  G<int>(nrm + 8) = best_nz;
  d[0] = attr;
  d[2] = uint(h);
  return 1;
}

// 0x060d2a98 (from the disassembly): 0x060D9174 = param_1 + 24.
void f_060d2a98(uint param_1)
{
  G<uint>(0x060d9174) = param_1 + 24;
}

// 0x060d2aa0 (from the disassembly): record `index` of the 12-byte table at 0x060CD800 set to (0, value, 0).
void f_060d2aa0(int index, undefined4 value)
{
  const uint p = 0x060cd800 + uint(index) * 12;
  G<uint>(p) = 0;
  G<undefined4>(p + 4) = value;
  G<uint>(p + 8) = 0;
}

// 0x060d2ab6 (from the disassembly): record `index` of the table at 0x060CD800 read out: its words +0, +4 and +8 to
// *first (r6), *second (r7) and *third (r5).
void f_060d2ab6(int index, Ptr<undefined4> third, Ptr<undefined4> first, Ptr<undefined4> second)
{
  const uint p = 0x060cd800 + uint(index) * 12;
  *first = G<undefined4>(p);
  *second = G<undefined4>(p + 4);
  *third = G<undefined4>(p + 8);
}

// 0x060d2ae0 (from the disassembly): 0x060D917C = param_1, 0x060D9180 cleared.
void f_060d2ae0(undefined4 param_1)
{
  G<undefined4>(0x060d917c) = param_1;
  G<uint>(0x060d9180) = 0;
}

// 0x060d2aec: finds the slot (60 records of 0x30 bytes at 0x060D917C) that 0x060D34C8 accepts for the vector at
// `vec`, searching outwards from the last hit (0x060D9180): offsets 0, +1, -1, +2, -2, ... wrapped into 0..59. A hit
// copies the slot's vector (+0x20) to vector 4 (0x060D0EEC), remembers the slot and returns it. With no hit vector 4
// is set from 0x060D93F0, the remembered slot cleared and 0 returned.
int f_060d2aec(undefined4 vec)
{
  for (int i = 0; i < 60; ++i) {
    int offset = (i + 1) >> 1;
    if (i & 1) offset = -offset;
    int slot = int(G<uint>(0x060d9180)) + offset;
    do {
      slot += 60;
    } while (slot < 0);
    while (slot >= 60) slot -= 60;
    const uint record = G<uint>(0x060d917c) + uint(slot) * 0x30;
    if (f_060d34c8(P<int>(record), P<int>(vec)) != 0) {
      f_060d0eec(4, P<int>(record + 0x20));
      G<uint>(0x060d9180) = uint(slot);
      return slot;
    }
  }
  f_060d0eec(4, P<int>(0x060d93f0));
  G<uint>(0x060d9180) = 0;
  return 0;
}

// 0x060d2b8e: the slot for a vector (0x060D646A writes it to a 12-byte stack buffer between 0x060D63BE/0x060D6962 and
// 0x060D63B4) found by 0x060D2AEC; first the +0x0C, +0x1C and +0x2C words of the 0x060D69CE block cleared and vector 1
// set from 0x060D93F0. Returns the slot.
undefined4 f_060d2b8e()
{
  f_060d63be();
  f_060d6962();
  SatStack frame;
  Ptr<undefined4> vec = frame.alloc<undefined4>(3);
  f_060d646a(vec);
  const uint block = uint(f_060d69ce());
  G<uint>(block + 0x2c) = 0;
  G<uint>(block + 0x1c) = 0;
  G<uint>(block + 0x0c) = 0;
  f_060d16ba(1, P<int>(0x060d93f0));
  const undefined4 slot = undefined4(f_060d2aec(vec.addr));
  f_060d63b4();
  return slot;
}

// 0x060d2c08: the index (times 8, negated for a negative value) of `value`'s absolute value in the ascending table of
// 0x800 words at 0x060D93FC, found by binary search; zero gives 0.
int f_060d2c08(int param_1)
{
  if (param_1 == 0) return 0;
  const bool negative = param_1 < 0;
  if (negative) param_1 = -param_1;
  int lo = 0;
  int hi = 0x7ff;
  int mid;
  do {
    mid = (lo + hi) >> 1;
    if (param_1 < G<int>(0x060d93fc + uint(mid) * 4)) {
      hi = mid;
    } else {
      lo = mid;
    }
  } while (lo + 1 < hi);
  return negative ? -(mid << 3) : mid << 3;
}

// 0x060d2c5e: `value` clamped to +-0x10000, then its position in the table at 0x060D6D70 (the first signed halfword of
// each 4-byte entry, scaled by -4) found by binary search between 0x200 and 0x5FF; the index minus 0x400, times 0x20.
int f_060d2c5e(int param_1)
{
  if (param_1 > 0x10000) {
    param_1 = 0x10000;
  } else if (param_1 < -0x10000) {
    param_1 = -0x10000;
  }
  int lo = 0x200;
  int hi = 0x5ff;
  int mid;
  do {
    mid = (lo + hi) >> 1;
    if (param_1 < G<short>(0x060d6d70 + uint(mid) * 4) * -4) {
      hi = mid;
    } else {
      lo = mid;
    }
  } while (lo + 1 < hi);
  return (mid - 0x400) * 0x20;
}

// 0x060d2cc0 (slave job posted by 0x060D05F0): the VDP1 command list linked from the 0x400 sort buckets (counts at
// 0x060DF000-0x060DF3FF, entries 0x40 halfwords each below 0x06100000).
void f_060d2cc0()
{
  f_060d3230(P<char>(0x060df400), 0x06100000, 0x400, 0x40);
}

// 0x060d2ccc: like 0x060D2CC0 (the sort-bucket command list linked) through 0x060D319E.
void f_060d2ccc()
{
  f_060d319e(P<char>(0x060df400), 0x06100000, 0x400, 0x40);
}

// 0x060d2cd8: one quad: mirror flag 0x060D919E cleared, colour and mode set (0x060D3398), the 4 points projected to
// 0x060DD000 (0x060D3A2C); when all 4 are in front, a command batch opened (0x060D332E), the one-polygon record
// {attr, vertices 0,1,2,3} on the stack drawn (0x060D3EC4) and the batch copied to VDP1 VRAM (0x060D3378).
void f_060d2cd8(uint attr, Ptr<int> points, int colour, int mode)
{
  G<ushort>(0x060d919e) = 0;
  f_060d3398(short(colour), mode);
  if (f_060d3a2c(4, points, P<int>(0x060dd000)) == 1) {
    f_060d332e();
    SatStack frame;
    Ptr<uint> record = frame.alloc<uint>(2);
    record[0] = attr;
    record[1] = 0x00010203;
    f_060d3ec4(1, Ptr<byte>(record));
    f_060d3378();
  }
}

// 0x060d2d2c (slave job posted by 0x060D03E4 with 0x060D900C): 0x060D2CD8 on the master's block: the attribute word
// (+0x30), the points (+0), the colour (+0x38, signed halfword) and the mode (+0x34).
void f_060d2d2c(Ptr<byte> block)
{
  f_060d3e24(block.addr, 0x3c);
  f_060d2cd8(G<uint>(block.addr + 0x30), Ptr<int>(block), int(G<short>(block.addr + 0x38)),
             G<int>(block.addr + 0x34));
}

// 0x060d2d48: a line (two points of 3 words, x and y negated-y as halfwords from their high halves, z kept) projected
// to 0x060DD00C and 0x060DD01C; when the sort depth of its record at 0x060DB3FC (0x060D3C38) is valid and both
// points pass the screen test (0x060D3D38 on their absolute values), a command batch is opened, the line's command
// put in (0x060D32EA) and, when it got one, the batch copied (0x060D3378) and the command put in its sort bucket.
void f_060d2d48(Ptr<undefined4> param_1, short param_2)
{
  G<ushort>(0x060d919e) = 0;
  G<ushort>(0x060dd00c) = ushort(uint(param_1[0]) >> 16);
  G<ushort>(0x060dd00e) = ushort(uint(-int(param_1[1])) >> 16);
  G<undefined4>(0x060dd008) = param_1[2];
  G<ushort>(0x060dd01c) = ushort(uint(param_1[3]) >> 16);
  G<ushort>(0x060dd01e) = ushort(uint(-int(param_1[4])) >> 16);
  G<undefined4>(0x060dd018) = param_1[5];
  const int depth = f_060d3c38(2, P<byte>(0x060db3fc));
  if (depth == -1) return;
  SatStack frame;
  Ptr<uint> s = frame.alloc<uint>(4);  // the two points, then their absolute values
  s[0] = G<uint>(0x060dd00c);
  s[1] = G<uint>(0x060dd01c);
  const uint abs1 = s.addr + 8;
  const uint abs2 = s.addr + 12;
  const int x1 = G<short>(0x060dd00c);
  const int y1 = G<short>(0x060dd00e);
  const int x2 = G<short>(0x060dd01c);
  const int y2 = G<short>(0x060dd01e);
  G<ushort>(abs1) = ushort(x1 < 0 ? -x1 : x1);
  G<ushort>(abs1 + 2) = ushort(y1 < 0 ? -y1 : y1);
  G<ushort>(abs2) = ushort(x2 < 0 ? -x2 : x2);
  G<ushort>(abs2 + 2) = ushort(y2 < 0 ? -y2 : y2);
  if (f_060d3d38(P<uint>(abs1), 2) == 1) {
    f_060d332e();
    const int command = f_060d32ea(Ptr<undefined4>(s), param_2);
    if ((command & 0xffff) != 0) {
      f_060d3378();
      f_060d4e90(uint(depth), undefined2(command));
    }
  }
}

// 0x060d2e80: one quad like 0x060D2CD8 but with a colour/mode pair (0x060D3398) and a different polygon record
// (0x060DB404); its points are the 4 given. (The SH-2 code leaves a stray r0; nothing uses it.)
void f_060d2e80(undefined4 param_1, short param_2, undefined4 param_3)
{
  G<ushort>(0x060d919e) = 0;
  f_060d3398(param_2, int(param_3));
  if (f_060d3a2c(4, Ptr<int>(param_1), P<int>(0x060dd000)) == 1) {
    f_060d332e();
    f_060d3ec4(1, P<byte>(0x060db404));
    f_060d3378();
  }
}

// 0x060d2eca: the master's block `block` (0x3C bytes) fetched (0x060D3E24), then a quad drawn from its points (+4),
// colour (halfword +0x38) and mode (+0x34) by 0x060D2E80.
void f_060d2eca(int block)
{
  f_060d3e24(uint(block), 0x3c);
  f_060d2e80(uint(block) + 4, G<short>(uint(block) + 0x38), G<undefined4>(uint(block) + 0x34));
}

// 0x060d2ee6: like 0x060D2E80 but the 4 points' components are 3 ints each (12 words), each reduced by 0x060D8F46
// to a halfword, and the polygon record is the one at 0x060DB40C; the points go through the vertex transform
// 0x060D38C8.
void f_060d2ee6(undefined4 param_1, short param_2, undefined4 param_3)
{
  G<ushort>(0x060d919e) = 0;
  f_060d3398(param_2, int(param_3));
  SatStack frame;
  Ptr<short> points = frame.alloc<short>(12);
  for (int i = 0; i < 12; ++i) points[i] = short(f_060d8f46(G<int>(param_1 + uint(i) * 4)));
  if (f_060d38c8(4, points, P<int>(0x060dd000)) == 1) {
    f_060d332e();
    f_060d3ec4(1, P<byte>(0x060db40c));
    f_060d3378();
  }
}

// 0x060d2f5c: the master's block (0x3C bytes) fetched, the clip block it points to (0x30 bytes, at word 0) fetched and
// set (0x060D3898), then a quad drawn by 0x060D2EE6 from the points (+4), colour (halfword +0x38) and mode (+0x34).
void f_060d2f5c(Ptr<undefined4> block)
{
  f_060d3e24(block.addr, 0x3c);
  f_060d3e24(block[0], 0x30);
  f_060d3898(block[0]);
  f_060d2ee6(block.addr + 4, G<short>(block.addr + 0x38), G<undefined4>(block.addr + 0x34));
}

// 0x060d2f86: the master's block (16 bytes) fetched, then the rectangle state set from its 4 words (0x060D33C4).
void f_060d2f86(Ptr<undefined4> block)
{
  f_060d3e24(block.addr, 0x10);
  f_060d33c4(block[0], block[1], block[2], block[3]);
}

}  // namespace spe::game
