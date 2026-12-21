// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D3000-0x060D3FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/wide.h"

namespace spe::game {

namespace {
constexpr uint kVdp1Vram = 0x05c00000;

// The on-chip divide unit in 64/32 mode (DVSR, DVDNTH:DVDNTL): the quotient saturates on overflow or divide by zero
// (as code_06018.cpp's).
inline uint div64(std::int64_t n, int d)
{
  if (d == 0) return n < 0 ? 0x80000000u : 0x7fffffffu;
  const std::int64_t q = n / d;
  if (q > 0x7fffffffLL) return 0x7fffffffu;
  if (q < -0x80000000LL) return 0x80000000u;
  return uint(q);
}

// The MAC unit (S bit clear): a signed 32 x 32 product as a 64-bit accumulator value, and its middle word (bits
// 16-47, what xtrct mach,macl gives).
inline std::uint64_t mul(int a, int b)
{
  return std::uint64_t(std::int64_t(a) * std::int64_t(b));
}

inline int mid(std::uint64_t mac)
{
  return int(uint(mac >> 16));
}

// The address of vector `index` in the 12-byte table at 0x060CD800.
uint vec(int index)
{
  return 0x060cd800 + uint(index) * 12;
}

// The shared tail (0x060D356C) of the point tests: relative points (x, y) whose neighbouring crosses (the high words of
// the 2D crosses of each point with the next, the last with the first; 0x060D3420) do not all have one sign (all >= 0
// or all < 0).
bool mixed_crosses(const int* x, const int* y, int n)
{
  bool any_pos = false;
  bool any_neg = false;
  for (int i = 0; i < n; ++i) {
    const int j = i + 1 == n ? 0 : i + 1;
    const int c = int(uint((mul(int(0u - uint(x[j])), y[i]) + mul(x[i], y[j])) >> 32));
    if (c >= 0) any_pos = true; else any_neg = true;
  }
  return any_pos && any_neg;
}

// The point tests of 0x060D342E / 0x060D3502: n packed x:y points (halfwords, shifted left by 8) made relative to the
// position's x and z scaled by 0x2666. True (T set) when the position is outside (0x060D356C's test).
bool outside_polygon(Ptr<uint> pts, Ptr<int> pos, int n)
{
  const int sz = mid(mul(pos[2], 0x2666));
  const int sx = mid(mul(pos[0], 0x2666));
  int x[4];
  int y[4];
  for (int i = 0; i < n; ++i) {
    const uint w = pts[i];
    x[i] = int(uint(int(short(w >> 16)) << 8) - uint(sx));
    y[i] = int(uint(int(short(w)) << 8) - uint(sz));
  }
  return mixed_crosses(x, y, n);
}

// 0x060D36C0's miss: the result word d[0] = code, height d[2] = 0, and the normal (0x060D9178) straight up.
void ground_miss(Ptr<int> d, uint code)
{
  d[0] = int(code);
  d[2] = 0;
  const uint n = G<uint>(0x060d9178);
  G<int>(n) = 0;
  G<int>(n + 8) = 0;
  G<int>(n + 4) = 0x10000;
}

// 0x060D36C0's hit (0x060D37D4): a polygon with bit 15 of its attribute word (+32) set goes to 0x060D2660; otherwise
// d[0] = the attribute, the normal (+16, +20, +24) to 0x060D9178, and the height d[2] = -(normal . a + plane word +28).
void ground_hit(uint poly, Ptr<int> a, Ptr<int> b, Ptr<int> d)
{
  const uint attr = G<uint>(poly + 32);
  if (attr & 0x8000) {
    f_060d2660(P<short>(poly), a, b, Ptr<uint>(d.addr));
    return;
  }
  d[0] = int(attr);
  const int nx = G<int>(poly + 16);
  const int ny = G<int>(poly + 20);
  const int nz = G<int>(poly + 24);
  const uint n = G<uint>(0x060d9178);
  G<int>(n) = nx;
  G<int>(n + 4) = ny;
  G<int>(n + 8) = nz;
  const int h = int(uint(mid(mul(a[0], nx) + mul(a[1], ny) + mul(a[2], nz))) + uint(G<int>(poly + 28)));
  d[2] = int(0u - uint(h));
}
}  // namespace

// 0x060d302e: the slave SH-2 started: the "slave ready" word 0x060D9184 cleared, the master's FRT input capture
// interrupt enabled (TIER = 1), SSHOFF, a short delay, the slave's entry 0x060D2FE8 set through the BIOS
// (0x06000310, vector 0x94), SSHON, then a wait for the slave to set 0x060D9184. The port has no slave CPU: its jobs
// run where they are posted (0x060D8D70), so the SMPC commands are sent and the slave's start (0x060D2FE8, which
// sets the word to 1 before its job loop) is done here. Not modelled: the delay, the BIOS slave vector.
void f_060d302e()
{
  G<uint>(0x060d9184) = 0;
  G<byte>(0xfffffe10) = 1;
  while ((G<byte>(0x20100063) & 1) == 1) {
  }
  G<byte>(0x20100063) = 1;
  G<byte>(0x2010001f) = 3;  // SSHOFF
  while ((G<byte>(0x20100063) & 1) != 0) {
  }
  while ((G<byte>(0x20100063) & 1) == 1) {
  }
  G<byte>(0x20100063) = 1;
  G<byte>(0x2010001f) = 2;  // SSHON
  while ((G<byte>(0x20100063) & 1) != 0) {
  }
  G<uint>(0x060d9184) = 1;
}

// 0x060d30b0 (no Ghidra function): a slave job that purges the slave's cache (CCR 0xFFFFFE92 = 0x10, then 0x11: purge,
// cache on). The port has no CPU cache: nothing to do.
void f_060d30b0() {}

// 0x060d30f4: the list's first 0x80 bytes (the fixed commands at 0x060DB414) to VDP1 VRAM by SCU DMA, and the first
// command's control word 0x5000 (system clip... a jump to the linked list).
void f_060d30f4()
{
  f_060d6128(0x25c00000, 0x060db414, 0x80);
  G<ushort>(0x25c00080) = 0x5000;
}

// 0x060d310c: two VDP1 commands put at the list's next command slot (0x060D91A0, rounded down to a multiple of 4):
// a user clip command (8) with the words 0x060D91B0 and 0x060D91B4 at +12 and +20, then a local coordinate command
// (0x100A) with the word 0x060D91B8 at +12; the command index goes up by 8.
void f_060d310c()
{
  constexpr uint kState = 0x060d9188;
  uint cmd = kVdp1Vram + ((uint(G<ushort>(kState + 24)) << 3) & ~0x1fu);
  G<ushort>(cmd) = 8;
  G<undefined4>(cmd + 12) = G<undefined4>(kState + 40);
  G<undefined4>(cmd + 20) = G<undefined4>(kState + 44);
  cmd += 32;
  G<ushort>(cmd) = 0x100a;
  G<undefined4>(cmd + 12) = G<undefined4>(kState + 48);
  G<ushort>(kState + 24) = ushort(G<ushort>(kState + 24) + 8);
}

// 0x060d3144: the VDP1 list's state reset (the block at 0x060D9188): buffer half 0 (0x060D919C), end command 0x14
// (0x060D91A0), the list from 0x05C00080, the clip words, 0x8000 at 0x060D91BC; the fixed commands written
// (0x060D30F4), the list's first command ended (0x8000 at 0x25C00080), and 16 colour words from 0x060DB494 to VDP1
// VRAM 0x25C17FE0.
void f_060d3144()
{
  G<ushort>(0x060d919c) = 0;
  G<uint>(0x060d9198) = 0;
  G<uint>(0x060d91c0) = 0;
  G<uint>(0x060d91c4) = 0;
  G<ushort>(0x060d91a0) = 0x14;
  G<uint>(0x060d9194) = 0x05c00080;
  G<uint>(0x060d91a8) = 0xb00070;
  G<uint>(0x060d91ac) = 0x27c02a0;
  G<uint>(0x060d91bc) = 0x8000;
  G<ushort>(0x060d919e) = 0;
  f_060d30f4();
  G<ushort>(0x25c00080) = 0x8000;
  for (uint i = 0; i < 16; ++i) G<ushort>(0x25c17fe0 + i * 2) = G<ushort>(0x060db494 + i * 2);
  wide::list_restart();  // (host capture only, read-only: the enhanced renderer)
}

// 0x060d319e: like 0x060D3230 (the sort buckets' commands linked into one list), but the list continues from the
// current end command: the previous end (0x060D9194) is kept as the chain's start, the new end command is the one at
// index 0x060D91A0, and the buckets are walked from the last: each bucket has a signed byte count read backwards from
// `counts`, `stride` halfwords of command indexes below `entries`. Every command is linked after the previous one
// (link word +2 of its 8-byte entry at 0x05C00000); the new end command's index closes the chain. Then the fixed
// commands (0x060D310C).
void f_060d319e(Ptr<char> counts, int entries, int buckets, int stride)
{
  wide::buckets_linked();  // (host capture only, read-only: the enhanced renderer)
  uint bucket = uint(entries) - uint(stride) * 2;
  uint last = G<uint>(0x060d9194);
  G<uint>(0x060d9194) = 0x05c00020 + uint(G<ushort>(0x060d91a0)) * 8;
  do {
    counts = counts - 1;
    int n = int(*counts);
    uint p = bucket;
    while (--n >= 0) {
      const ushort command = G<ushort>(p);
      p += 2;
      G<ushort>(last + 2) = command;
      last = 0x05c00000 + uint(command) * 8;
    }
    --buckets;
    bucket -= uint(stride) * 2;
  } while (buckets > 0);
  G<ushort>(last + 2) = G<ushort>(0x060d91a0);
  f_060d310c();
}

// 0x060d3230: links the VDP1 commands of the sort buckets into one list: the end command (index 0x060D91A0) gets
// 0x8000 (end), then from the last bucket to the first (`counts` read backwards, one signed byte each), every entry
// (halfword command indexes, `stride` halfwords a bucket, the buckets below `entries`) is linked after the previous
// command (its link word +2), starting from the command at 0x060D9194; the last one links to the end command. Then
// the fixed commands (0x060D30F4).
void f_060d3230(Ptr<char> counts, int entries, int buckets, int stride)
{
  wide::buckets_linked();  // (host capture only, read-only: the enhanced renderer)
  G<ushort>(kVdp1Vram + uint(G<ushort>(0x060d91a0)) * 8) = 0x8000;
  uint bucket = uint(entries) - uint(stride) * 2;
  uint cmd = G<uint>(0x060d9194);
  do {
    counts = counts - 1;
    int n = int(*counts);
    uint e = bucket;
    while (n = n - 1, -1 < n) {
      const ushort next = G<ushort>(e);
      e += 2;
      G<ushort>(cmd + 2) = next;
      cmd = kVdp1Vram + uint(next) * 8;
    }
    buckets = buckets - 1;
    bucket -= uint(stride) * 2;
  } while (0 < buckets);
  G<ushort>(cmd + 2) = G<ushort>(0x060d91a0);
  f_060d30f4();
}

// 0x060d32d4 (slave job posted by 0x060D05F0 with 0x060D90C0): the next list's set-up: when the drawing started
// (*started), the VDP1 buffer half swaps (0x060D919C; the end command 0x14 or 0x1808 by it); the list restarts at
// command 0x10 (0x05C00080) and the counters and the clip words are reset.
void f_060d32d4(Ptr<int> started)
{
  f_060d3e24(started.addr, 4);
  if (*started == 0) {
    G<ushort>(0x060d91a0) = G<ushort>(0x060d919c) == 0 ? 0x14 : 0x1808;
  } else {
    G<ushort>(0x060d91a0) = G<ushort>(0x060d919c) != 0 ? 0x14 : 0x1808;
    G<ushort>(0x060d919c) = ushort(G<ushort>(0x060d919c) == 0);
  }
  G<uint>(0x060d9194) = 0x05c00080;
  G<uint>(0x060d9198) = 0;
  G<uint>(0x060d91c0) = 0;
  G<uint>(0x060d91c4) = 0;
  G<uint>(0x060d91a8) = 0xb00070;
  G<uint>(0x060d91ac) = 0x27c02a0;
  wide::list_restart();  // (host capture only, read-only: the enhanced renderer)
}

// 0x060d32ea: a VDP1 line command put in the batch's staging buffer (0x060D9190): command word 0x1006, colour 0x0CC0,
// the given mode halfword, and the two points' words at +12 and +16. The command index (0x060D91A0) goes up by 4 and
// the command counts (0x060D9198, 0x060D9188) by 1, the staging pointer by 0x20 bytes. Returns the command's index,
// or 0 when the list holds 0x5FC commands already.
int f_060d32ea(Ptr<undefined4> param_1, undefined2 param_2)
{
  if (G<int>(0x060d9198) >= 0x5fc) return 0;
  const uint record = G<uint>(0x060d9190);
  G<ushort>(record) = 0x1006;
  G<ushort>(record + 4) = 0x0cc0;
  G<undefined2>(record + 6) = param_2;
  G<undefined4>(record + 12) = param_1[0];
  G<undefined4>(record + 16) = param_1[1];
  const int index = G<short>(0x060d91a0);
  G<short>(0x060d91a0) = short(index + 4);
  G<int>(0x060d9198) = G<int>(0x060d9198) + 1;
  G<uint>(0x060d9190) = record + 0x20;
  G<int>(0x060d9188) = G<int>(0x060d9188) + 1;
  return index;
}

// 0x060d332e: a command batch opened: its VDP1 VRAM target (0x25C00000 + the next command index 0x060D91A0 * 8) at
// 0x060D918C, the staging buffer 0x060C8000 at 0x060D9190, its count 0x060D9188 = 0.
void f_060d332e()
{
  G<uint>(0x060d918c) = 0x25c00000 + uint(G<ushort>(0x060d91a0)) * 8;
  G<uint>(0x060d9190) = 0x060c8000;
  G<uint>(0x060d9188) = 0;
}

// 0x060d3378: the batch's commands (0x20 bytes each) copied from 0x060C8000 to VDP1 VRAM (0x060D6128), when it has any.
void f_060d3378()
{
  const int count = G<int>(0x060d9188);
  if (count > 0) f_060d6128(G<uint>(0x060d918c), 0x060c8000, count << 5);
}

// 0x060d3398: the command colour halfword (0x060D91A2) set, and the draw mode bits 0x060D91A4 = 0x100 when mode is
// non-zero, else 0.
void f_060d3398(int colour, int mode)
{
  G<ushort>(0x060d91a2) = ushort(colour);
  G<ushort>(0x060d91a4) = mode != 0 ? 0x100 : 0;
}

// 0x060d33ae: a model's colour (0x060D91A6) and mode (0x060D91A4: 0x100 when non-zero) set.
void f_060d33ae(undefined2 colour, int mode)
{
  G<ushort>(0x060d91a6) = colour;
  G<ushort>(0x060d91a4) = mode != 0 ? 0x100 : 0;
}

// 0x060d33c4: a model's rectangle state at 0x060D91A8..0x060D91B8 set: the words at 0x060D91B0, 0x060D91B4 and
// 0x060D91B8 from a, b and c, the word at 0x060D91A8 from d (two halfwords), and the halfwords 0x060D91AC and
// 0x060D91AE set to those two plus 0x40.
void f_060d33c4(undefined4 a, undefined4 b, undefined4 c, undefined4 d)
{
  G<undefined4>(0x060d91b0) = a;
  G<undefined4>(0x060d91b4) = b;
  G<undefined4>(0x060d91b8) = c;
  G<undefined4>(0x060d91a8) = d;
  G<ushort>(0x060d91ac) = ushort(G<ushort>(0x060d91a8) + 0x40);
  G<ushort>(0x060d91ae) = ushort(G<ushort>(0x060d91aa) + 0x40);
}

// 0x060d33f2: a command's word (read after 0x060D3E24 takes 4 bytes of the block) into 0x060D91BC, 0x8000 when not
// positive (the tail at 0x060D33E4).
void f_060d33f2(Ptr<undefined4> param_1)
{
  f_060d3e24(param_1.addr, 4);
  const int v = int(param_1[0]);
  G<int>(0x060d91bc) = v < 1 ? 0x8000 : v;
}

// 0x060d3420: the high word of the 64-bit 2D cross product a[0] * b[1] - b[0] * a[1].
uint f_060d3420(Ptr<uint> a, Ptr<int> b)
{
  const std::uint64_t s = std::uint64_t(std::int64_t(int(0u - uint(b[0]))) * std::int64_t(int(a[1]))) +
                          std::uint64_t(std::int64_t(int(a[0])) * std::int64_t(b[1]));
  return uint(s >> 32);
}

// 0x060d342e: the triangle test (the SH-2 code returns it in T): true when position a (x, z) is outside the 3 packed
// points of tri.
bool f_060d342e(Ptr<uint> tri, Ptr<int> a)
{
  return outside_polygon(tri, a, 3);
}

// 0x060d34c8: the quad test for 4 points given as (x, z) word pairs (8 ints at `quad`): made relative to position
// a (x = a[0], z = a[2]) and tested as 0x060D3502 does (0x060D356C). Returns 1 when a is inside (r0; T is its
// opposite), else 0.
undefined4 f_060d34c8(Ptr<int> param_1, Ptr<int> param_2)
{
  int x[4];
  int y[4];
  for (int i = 0; i < 4; ++i) {
    x[i] = int(uint(param_1[i * 2]) - uint(param_2[0]));
    y[i] = int(uint(param_1[i * 2 + 1]) - uint(param_2[2]));
  }
  return mixed_crosses(x, y, 4) ? 0 : 1;
}

// 0x060d3502: the quad test (the SH-2 code returns it in T; r0 holds the opposite): true when position a (x, z) is
// outside the 4 packed points of quad.
bool f_060d3502(Ptr<uint> quad, Ptr<int> a)
{
  return outside_polygon(quad, a, 4);
}

// 0x060d35ca: the 2D cross a[0] * b[1] - b[0] * a[1] (64-bit) divided by d on the divide unit; 0 when its middle word
// is -1.
int f_060d35ca(Ptr<int> a, Ptr<int> b, int d)
{
  const std::uint64_t s = mul(int(0u - uint(b[0])), a[1]) + mul(a[0], b[1]);
  if (mid(s) == -1) return 0;
  return int(div64(std::int64_t(s), d));
}

// 0x060d35f4 (vector-table entry 0x060D01C8): the ground under vector a (by index) found in the course's 300 road
// pieces (0x060D36C0), searching both ways from the piece in d[1]: up to 150 steps each way; vector c is the normal's
// target (0x060D9178), b is passed on. Not found: d[0] = 0x80000000, height 0, normal straight up.
void f_060d35f4(int ia, int ib, int ic, int id)
{
  G<uint>(0x060d9178) = vec(ic);
  const Ptr<int> d(vec(id));
  const Ptr<int> b(vec(ib));
  const Ptr<int> a(vec(ia));
  int up = d[1];
  int down = up - 1;
  if (down < 0) down += 300;
  for (int tries = 150;;) {
    if (!f_060d36c0(up, a, b, d)) return;
    if (++up >= 300) up = 0;
    if (down == up) break;
    if (!f_060d36c0(down, a, b, d)) return;
    if (--down < 0) down += 300;
    if (down == up) break;
    if (--tries == 0) break;
  }
  ground_miss(d, 0x80000000u);
}

// 0x060d36c0 (run by 0x060D35F4 with a, b and d in r11-r13): road piece `index` (d[1] = index; 24-byte records at
// 0x00288018: a quad, a polygon count +16, the 36-byte polygons at +20) tested under a; returns true (T) when a is
// outside the piece. Inside: the first polygon under a (bit 0 of +32: triangle, else quad) gives the ground
// (0x060D37D4); pieces 281, 284 and 285 fall back on a triangle in the library (0x060D378C, 0x060D37B0). No polygon:
// d[0] = 0x80000001 (an empty piece) or 0x80000002, height 0, normal straight up.
bool f_060d36c0(int index, Ptr<int> a, Ptr<int> b, Ptr<int> d)
{
  d[1] = index;
  const uint rec = 0x00288018 + uint(index) * 24;
  if (f_060d3502(P<uint>(rec), a)) return true;
  int n = G<int>(rec + 16);
  if (n <= 0) {
    ground_miss(d, 0x80000001u);
    return false;
  }
  for (uint poly = G<uint>(rec + 20); n != 0; --n, poly += 36) {
    const bool out = (G<uint>(poly + 32) & 1) ? f_060d342e(P<uint>(poly), a) : f_060d3502(P<uint>(poly), a);
    if (!out) {
      ground_hit(poly, a, b, d);
      return false;
    }
  }
  const int k = int(uint(index) - 254);
  uint tri = 0;
  if (k == 27) tri = 0x060d378c;
  else if (k == 30 || k == 31) tri = 0x060d37b0;
  if (tri != 0 && !f_060d342e(P<uint>(tri), a)) {
    ground_hit(tri, a, b, d);
    return false;
  }
  ground_miss(d, 0x80000002u);
  return false;
}

// 0x060d3824 (slave job posted by 0x060D056C): the VDP1 list's start: state reset (0x060D3144), scale 1.0 by 1.0
// (0x060D388A), the clip block 0x060D3848 (0x060D3898), the buckets cleared (0x060D38A4) and the first list linked
// (0x060D2CC0).
void f_060d3824()
{
  f_060d3144();
  f_060d388a(0x10000, 0x10000);
  f_060d3898(0x060d3848);
  f_060d38a4();
  f_060d2cc0();
}

// 0x060d387c (slave job posted by 0x060D05CE): the scale words from the master's block param_1.
void f_060d387c(Ptr<undefined4> param_1)
{
  f_060d3e24(param_1.addr, 8);
  G<undefined4>(0x060d920c) = param_1[0];
  G<undefined4>(0x060d9210) = param_1[1];
}

// 0x060d388a: the scale words (0x060D920C, 0x060D9210) set.
void f_060d388a(undefined4 param_1, undefined4 param_2)
{
  G<undefined4>(0x060d920c) = param_1;
  G<undefined4>(0x060d9210) = param_2;
}

// 0x060d3898: the clip block's address (0x060D91DC) set.
void f_060d3898(undefined4 param_1)
{
  G<undefined4>(0x060d91dc) = param_1;
}

// 0x060d38a4 (slave job posted by 0x060D05F0): the 0x400 bucket counts below 0x060DF400 cleared.
Ptr<undefined4> f_060d38a4()
{
  uint p = 0x060df400;
  for (int i = 0x20; i != 0; --i) {
    for (uint k = 1; k <= 8; ++k) G<uint>(p - 4 * k) = 0;
    p -= 0x20;
  }
  return P<undefined4>(p);
}

// 0x060d38c8: n model vertices (3 halfwords each, shifted left by 8) transformed by the draw record's matrix (its
// address at 0x060D91DC, rows in 0x060D6434's order: z, y, x, each with its translation second) to 16-byte records at
// `out` (x, y, z, then the screen x:y halfwords). A z at or beyond the near plane (0x060D91BC) is projected: q = 2^32 /
// z on the divide unit, the screen x = high word of x * (q * scale x 0x060D920C), y = -(high word of y * (q * scale y
// 0x060D9210)), either one off screen (beyond +-0x7FFF) set to 0x8000. The code is pipelined: after a projected vertex
// it computes the next one's z first, so the last projected vertex also writes the z of the 3 halfwords after the
// array to the record after the last. Returns 1. The code sets the MAC's S bit (48-bit saturation; these sums stay far
// below it) and drives the divide unit through GBR; neither is modelled.
undefined4 f_060d38c8(int n, Ptr<short> v, Ptr<int> out)
{
  wide::set_projection(false);  // (host capture only: the vertices of the model projection)
  const int sx = G<int>(0x060d920c);
  const int sy = G<int>(0x060d9210);
  const int near_z = G<int>(0x060d91bc);
  const uint m = G<uint>(0x060d91dc);
  const auto a = [&](uint i) { return std::int64_t(G<int>(m + i * 4)); };
  const auto row = [&](uint base, int x, int y, int z) {
    const std::uint64_t s = std::uint64_t(a(base) * x) + std::uint64_t(a(base + 2) * y) +
                            std::uint64_t(a(base + 3) * z);
    return int(uint(s >> 16) + uint(a(base + 1)));
  };
  uint vp = v.addr;
  uint op = out.addr;
  int x = 0;
  int y = 0;
  int z = 0;
  const auto load = [&]() {
    x = int(uint(int(G<short>(vp))) << 8);
    y = int(uint(int(G<short>(vp + 2))) << 8);
    z = int(uint(int(G<short>(vp + 4))) << 8);
    vp += 6;
  };
  // The high word of c * k; off screen (beyond +-0x7FFF) is reported as 0x8000.
  const auto screen = [](int c, int k, bool& off) {
    const int h = int(std::int64_t(c) * std::int64_t(k) >> 32);
    off = h >= 0x8000 || h <= -0x8000;
    return h;
  };
  uint count = uint(n);
  if (count == 0) return 1;
  load();
  int vz = row(0, x, y, z);
  G<int>(op + 8) = vz;
  for (;;) {
    if (vz >= near_z) {
      const int q = int(div64(std::int64_t(1) << 32, vz));
      const int vy = row(4, x, y, z);
      G<int>(op + 4) = vy;
      const int vx = row(8, x, y, z);
      G<int>(op) = vx;
      load();
      vz = row(0, x, y, z);
      G<int>(op + 24) = vz;
      bool offx = false;
      bool offy = false;
      const int hx = screen(vx, int(uint(std::uint64_t(std::int64_t(q) * sx) >> 16)), offx);
      const int hy = screen(vy, int(uint(std::uint64_t(std::int64_t(q) * sy) >> 16)), offy);
      const uint shx = offx ? 0x8000u : uint(hx) & 0xffff;
      const uint shy = offy ? 0x8000u : (0u - uint(hy)) & 0xffff;
      G<uint>(op + 12) = (shx << 16) | shy;
      op += 16;
      if (--count == 0) return 1;
    } else {
      --count;
      G<int>(op + 4) = row(4, x, y, z);
      G<int>(op) = row(8, x, y, z);
      op += 16;
      if (count == 0) return 1;
      load();
      vz = row(0, x, y, z);
      G<int>(op + 8) = vz;
    }
  }
}

// 0x060d3a2c: n camera-space points (x, y, z ints) projected to 16-byte records (x, y, z, then the screen x and y
// halfwords): with q = 2^32 / z from the divide unit (64/32), sx = high word of q * x, sy = -(high word of q * y).
// A point with z <= 0 stops it (its z is stored, nothing else): returns 0; all projected: 1. The slave's divide unit
// registers (0xFFFFFF00-0xFFFFFF14) are not written: the port computes the quotient as the unit does.
int f_060d3a2c(int n, Ptr<int> src, Ptr<int> dst)
{
  wide::set_projection(true);  // (host capture only: points projected with focal 1)
  for (; n != 0; --n, src += 3, dst += 4) {
    const int z = src[2];
    dst[2] = z;
    if (z <= 0) return 0;
    const int q = int(div64(std::int64_t(1) << 32, z));
    const int x = src[0];
    const int y = src[1];
    dst[0] = x;
    dst[1] = y;
    const uint hx = uint(std::uint64_t(std::int64_t(q) * x) >> 32);
    const uint hy = uint(std::uint64_t(std::int64_t(q) * y) >> 32);
    G<ushort>(dst.addr + 12) = ushort(hx);
    G<ushort>(dst.addr + 14) = ushort(0u - hy);
  }
  return 1;
}

// 0x060d3a7c: the facing test of a screen quad (4 packed x:y words): the 2D cross product of two edges (muls.w then
// mac.w, MAC S bit clear: the low 32 bits of the sum of two 16x16 products), from the corner p1, or from p2 when p0
// equals p1, or from p0 with p3 when p2 equals p1. Returns 1 when it faces the viewer for the winding `flip` selects
// (0: the front, non-zero: the back), else 0.
int f_060d3a7c(Ptr<uint> quad, int flip)
{
  const auto px = [&](int k) { return int(short(G<uint>(quad.addr + uint(k) * 4) >> 16)); };
  const auto py = [&](int k) { return int(short(G<uint>(quad.addr + uint(k) * 4))); };
  const auto cross = [](int a, int b, int c, int d) {
    return int(uint(int(short(a)) * int(short(b))) + uint(int(short(c)) * int(short(d))));
  };
  const int front = flip == 0 ? 1 : 0;
  const int x1 = px(1);
  const int y1 = py(1);
  const int ax = px(0) - x1;
  const int ay = 0 - (py(0) - y1);
  if (ax == 0 && ay == 0) {
    const int x2 = px(2);
    const int y2 = py(2);
    const int c = cross(px(3) - x2, 0 - (y1 - y2), x1 - x2, py(3) - y2);
    return c >= 0 ? front : 1 - front;
  }
  const int bx = px(2) - x1;
  const int by = py(2) - y1;
  if (bx == 0 && by == 0) {
    const int x0 = px(0);
    const int y0 = py(0);
    const int c = cross(0 - (px(3) - x0), ay, ax, 0 - (py(3) - y0));
    return c >= 0 ? 1 - front : front;
  }
  const int c = cross(bx, ay, ax, by);
  return c > 0 ? front : 1 - front;
}

// 0x060d3b44 (slave job): the master's block (16 bytes) and the clip block it points to (0x30 bytes, set by 0x060D3898)
// fetched; the block holds the clip block (+0), a model (+4: a vertex count n, n vertices of 3 halfwords padded to a
// word, then a polygon count and the polygon records), the colour halfword (+8), a flag byte (+10: non-zero draws
// the polygons with 0x060D3E50 and sets the colour as a model colour, 0x060D33AE; zero uses 0x060D3EC4 and the
// command colour, 0x060D3398), the mode byte (+11) and the mirror byte (+12, to 0x060D919E). The vertices are
// transformed to 0x060DD000 (0x060D38C8), a command batch opened (0x060D332E), the polygons drawn and the batch
// copied (0x060D3378).
void f_060d3b44(Ptr<undefined4> block)
{
  const uint b = block.addr;
  f_060d3e24(b, 0x10);
  f_060d3e24(block[0], 0x30);
  f_060d3898(block[0]);
  G<short>(0x060d919e) = G<signed char>(b + 12);
  uint model = G<uint>(b + 4);
  const int colour = int(G<ushort>(b + 8));
  const int mode = int(G<signed char>(b + 11));
  const bool model_colour = G<signed char>(b + 10) != 0;
  if (!model_colour) f_060d3398(colour, mode);
  else f_060d33ae(undefined2(colour), mode);
  const uint n = G<uint>(model);
  const uint vertices = model + 4;
  const uint polys = vertices + (n & 1) * 2 + n * 6;
  f_060d38c8(int(n), P<short>(vertices), P<int>(0x060dd000));
  f_060d332e();
  const int count = int(G<uint>(polys));
  if (!model_colour) f_060d3ec4(count, P<byte>(polys + 4));
  else f_060d3e50(count, P<byte>(polys + 4));
  f_060d3378();
}

// 0x060d3bf0: one model drawn: its colour and mode set (0x060D33AE), its vertex count and vertices (3 halfwords each,
// padded to a word) transformed and projected to 0x060DD000 (0x060D38C8), then its polygon count and 12-byte polygon
// records drawn (0x060D3E50).
void f_060d3bf0(Ptr<uint> model, undefined4 colour, undefined4 mode)
{
  f_060d33ae(undefined2(colour), int(mode));
  const uint n = model[0];
  const uint verts = model.addr + 4;
  f_060d38c8(int(n), P<short>(verts), P<int>(0x060dd000));
  const uint polys = verts + n * 6 + (n & 1) * 2;
  f_060d3e50(G<int>(polys), P<byte>(polys + 4));
}

// 0x060d3c38: the sort depth of a polygon record (+4: n vertex indexes into the projected points at 0x060DD000):
// -1 when a z is not beyond the near plane 0x060D91BC; else by the record's byte +2 (bits 6-5): the far z (0x40), the
// mean of near and far (0x20, 0x60) or the near z (0).
int f_060d3c38(int n, Ptr<byte> record)
{
  const int near_z = G<int>(0x060d91bc);
  Ptr<byte> index = record + 4;
  int z = G<int>(0x060dd008 + uint(*index++) * 16);
  if (!(z > near_z)) return -1;
  int lo = z;
  int hi = z;
  while (--n != 0) {
    z = G<int>(0x060dd008 + uint(*index++) * 16);
    if (!(z > near_z)) return -1;
    if (lo > z) {
      lo = z;
    } else if (z > hi) {
      hi = z;
    }
  }
  const uint mode = (uint(int(G<char>(record.addr + 2))) >> 1) & 0x60;
  if (mode == 0x40) return hi;
  if (mode == 0x20 || mode == 0x60) return int(uint(lo) + uint(hi)) >> 1;
  return lo;
}

// 0x060d3ca8: the screen cull of n packed x:y points (the SH-2 code returns it in T): true when a coordinate is
// -0x8000, or when their bounding box lies wholly outside +-(the clip half sizes at 0x060D91A8, x:y). Both callers
// have r14 = 0x060D9188, the base it reads the clip word from.
bool f_060d3ca8(Ptr<uint> points, int n)
{
  const uint first = points[0];
  int minx = short(first >> 16);
  int miny = short(first);
  int maxx = minx;
  int maxy = miny;
  do {
    const uint w = *points;
    ++points;
    const int x = short(w >> 16);
    const int y = short(w);
    if (x == -0x8000 || y == -0x8000) return true;
    if (!(x > minx)) minx = x;
    if (!(y > miny)) miny = y;
    if (!(maxx > x)) maxx = x;
    if (!(maxy > y)) maxy = y;
  } while (--n != 0);
  const uint clip = G<uint>(0x060d91a8);
  const int cx = short(clip >> 16);
  const int cy = short(clip);
  return minx >= cx || miny >= cy || -cx >= maxx || -cy >= maxy;
}

// 0x060d3d38: the screen test of n packed x:y points (sets r14 = 0x060D9188, the base 0x060D3D4C's callees read the
// clip limits from, then runs it). Returns what 0x060D3D4C returns.
int f_060d3d38(Ptr<uint> points, int n)
{
  return int(f_060d3d4c(points, n));
}

// 0x060d3d4c: 1 when some of the n points is inside the clip limit (0x060D3D88) and all of them are inside the
// screen limit (0x060D3D64), else 0.
undefined4 f_060d3d4c(Ptr<uint> points, int n)
{
  if (f_060d3d88(points, n) == 0) return 0;
  return f_060d3d64(points, n);
}

// 0x060d3d64 (run with r14 = 0x060D9188 by 0x060D3D38): 1 when n packed x:y points are all inside the screen limit at
// 0x060D91AC (neither halfword above it), else 0.
undefined4 f_060d3d64(Ptr<uint> param_1, int param_2)
{
  const uint limit = G<uint>(0x060d9188 + 0x24);
  const int limit_x = int(limit >> 16);
  const int limit_y = short(limit);
  do {
    const uint w = *param_1;
    ++param_1;
    if (int(w >> 16) > limit_x || short(w) > limit_y) return 0;
  } while (--param_2 != 0);
  return 1;
}

// 0x060d3d88 (run with r14 = 0x060D9188 by 0x060D3D38): 1 when one of n packed x:y points has both coordinates inside
// the clip limit at 0x060D91A8 (x < its high half, y < its low half, compared signed), else 0.
undefined4 f_060d3d88(Ptr<uint> param_1, int param_2)
{
  const uint limit = G<uint>(0x060d9188 + 0x20);
  const int limit_x = int(limit >> 16);
  const int limit_y = short(limit);
  for (;;) {
    const uint w = *param_1;
    ++param_1;
    if (limit_x > int(w >> 16) && limit_y > short(w)) return 1;
    if (--param_2 == 0) return 0;
  }
}

// 0x060d3dac (slave job posted by 0x060D8E0C with the draw list's header 0x060D93E8): the master's draw list (count,
// then the 56-byte records from 0x060CE100 that 0x060D8DE2 fills) drawn: a command batch opened (0x060D332E); per
// record its matrix (+8) made current for 0x060D38C8 (0x060D91DC), its first byte the mirror flag (0x060D919E), its
// model (+4) drawn with the colour (low halfword) and mode (bits 16-23) of its first word (0x060D3BF0); the batch
// copied to VDP1 VRAM (0x060D3378).
void f_060d3dac(Ptr<int> header)
{
  f_060d3e24(header.addr, 4);
  uint n = uint(header[0]);
  if (n == 0) return;
  f_060d3e24(0x060ce100, int(n * 56));
  f_060d332e();
  uint rec = 0x060ce100;
  do {
    G<uint>(0x060d91dc) = rec + 8;
    const uint w = G<uint>(rec);
    G<short>(0x060d919e) = short(G<char>(rec));
    wide::model_begin(int((rec - 0x060ce100) / 56), rec);  // (host capture only, read-only: the best detail)
    f_060d3bf0(P<uint>(G<uint>(rec + 4)), w & 0xffff, (w >> 16) & 0xff);
    wide::model_end();
    rec += 56;
  } while (--n != 0);
  f_060d3378();
}

// 0x060d3e24: the slave's cache lines of [address, address + bytes) purged (writes to the associative purge area
// 0x40000000). The port has no cache: nothing to do.
undefined4 f_060d3e24(uint address, int bytes)
{
  return 0;
}

// 0x060d3ec4: n polygon records (8 bytes: the attribute word, then 4 vertex indexes into 0x060DD000) drawn: for each
// one beyond the near plane (sort depth by 0x060D3C38), its 4 screen points to 0x060D9244 and their absolute values to
// 0x060D9254, the facing test (0x060D3A7C) unless bit 0 of its first halfword is set, the screen cull (0x060D3CA8),
// then a VDP1 command (0x060D5EEC) put in the depth's sort bucket (0x060D4E90). A full command list ends it.
void f_060d3ec4(int n, Ptr<byte> record)
{
  if (n == 0) return;
  constexpr uint kQuad = 0x060d9244;
  do {
    wide::record_begin(record.addr, false);  // (host capture only, read-only: the enhanced renderer)
    const int depth = f_060d3c38(4, record);
    if (depth >= G<int>(0x060d91bc)) {
      uint index = G<uint>(record.addr + 4);
      for (int k = 3; k >= 0; --k) {
        const uint w = G<uint>(0x060dd00c + (index & 0xff) * 16);
        index >>= 8;
        G<uint>(kQuad + uint(k) * 4) = w;
        int ax = short(w >> 16);
        if (ax < 0) ax = -ax;
        int ay = short(w);
        if (ay < 0) ay = -ay;
        G<uint>(kQuad + 16 + uint(k) * 4) = (uint(ax) << 16) | (uint(ay) & 0xffff);
      }
      bool facing = true;
      if ((G<ushort>(record.addr) & 1) == 0) facing = f_060d3a7c(P<uint>(kQuad), G<byte>(record.addr + 2) & 0x20) != 0;
      if (facing && !f_060d3ca8(P<uint>(kQuad), 4)) {
        const int command = f_060d5eec(G<uint>(record.addr), P<uint>(kQuad));
        if (command == 0) return wide::record_end();
        f_060d4e90(uint(depth), undefined2(command));
      }
    }
    wide::record_end();
    record += 8;
  } while (--n != 0);
}

}  // namespace spe::game
