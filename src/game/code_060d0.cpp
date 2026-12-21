// Ported from M2E_STCF.BIN (resident code at 0x060D0000, loaded by 1.BIN's init; D0002): functions at
// 0x060D0000-0x060D0FFF, in address order. M2E_STCF holds the slave SH-2's side of the frame: the master posts jobs
// (0x060D8D70) that the slave's loop (0x060D2FEA) runs; in the port a job runs where it is posted (decision 0001).
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {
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

inline int neg(int v) { return int(0u - uint(v)); }
inline int iabs(int v) { return v < 0 ? neg(v) : v; }

// 0x060D8F46 (its argument in r0): the table angle (exts.w) times 0x648 (mul.l, low 32 bits), shifted right 8:
// radians in 16.16.
inline int table_angle_to_rad(int a) { return int(uint(a) * 0x648u) >> 8; }

// 0x060d02c8's body (0x02C8, 0x0310, 0x0356, 0x039C differ only in the flag bytes +11 and +12): once the slave's
// last job is done, the current matrix copied to 0x060D8FDC (0x060D6434), then the block at 0x060D8FCC (+0 that
// matrix, +4 data, +8 the halfword, +10 the low byte of mode, +11 and +12 the flags) posted to the job 0x060D3B44.
void post_object(undefined4 data, ushort half, uint mode, byte flag11, byte flag12)
{
  f_060d8d88();
  f_060d6434(P<undefined4>(0x060d8fdc));
  G<uint>(0x060d8fcc) = 0x060d8fdc;
  G<undefined4>(0x060d8fd0) = data;
  G<byte>(0x060d8fd6) = byte(mode);
  G<byte>(0x060d8fd7) = flag11;
  G<ushort>(0x060d8fd4) = half;
  G<byte>(0x060d8fd8) = flag12;
  f_060d8d70(0x060d3b44, 0x060d8fcc);
}

// 0x060d0976 and 0x060d0b22's common part: for the vector (x, y, z), L = |(x, y, z)| and H = |(x, z)| (each from
// the 64-bit sum of squares, 0x060D6194/0x060D6180 then 0x060D62E0, scaled down by the largest component first when
// one is over 1.0), then sin = y / L, cos = H / L, a = x / H and b = z / H (16.16; 1/H on the divide unit,
// 0x060D6220 then 0x060D624C, computed natively here).
void look_terms(int x, int y, int z, int& c, int& s, int& a, int& b)
{
  SatStack frame;
  Ptr<uint> sum = frame.alloc<uint>(2);
  const int ax = iabs(x);
  const int ay = iabs(y);
  const int az = iabs(z);
  int len;
  if (ax > 0x10000 || ay > 0x10000 || az > 0x10000) {
    int m = ax;
    if (ay > m) m = ay;
    if (az > m) m = az;
    const int k = int(f_060d61e8(0x10000, m));
    const uint sz = f_060d615c(az, k);
    const uint sy = f_060d615c(ay, k);
    const uint sx = f_060d615c(ax, k);
    f_060d6194(sx, sy, int(sz), sum);
    len = int(f_060d615c(int(f_060d62e0(int(sum[0]), sum[1])), m));
  } else {
    f_060d6194(uint(x), uint(y), z, sum);
    len = int(f_060d62e0(int(sum[0]), sum[1]));
  }
  int h;
  if (ax > 0x10000 || az > 0x10000) {
    int m = ax;
    if (az > m) m = az;
    const int k = int(f_060d61e8(0x10000, m));
    const uint sz = f_060d615c(az, k);
    const uint sx = f_060d615c(ax, k);
    f_060d6180(sx, int(sz), sum);
    h = int(f_060d615c(int(f_060d62e0(int(sum[0]), sum[1])), m));
  } else {
    f_060d6180(uint(x), z, sum);
    h = int(f_060d62e0(int(sum[0]), sum[1]));
  }
  const int inv_len = int(f_060d61e8(0x10000, len));
  const int inv_h = int(div64(std::int64_t(0x10000) << 16, h));
  s = int(f_060d615c(y, inv_len));
  c = int(f_060d615c(h, inv_len));
  a = int(f_060d615c(x, inv_h));
  b = int(f_060d615c(z, inv_h));
}

// The vector table of 0x060D0EEC-0x060D0FE8: 12-byte (x, y, z) entries at 0x060CD800.
inline uint vec(int i) { return 0x060cd800 + uint(i) * 12; }
}  // namespace

// 0x060d02c8 (export +0x3C): an object posted to the slave (0x060D3B44) with flags 0, 0 (see post_object). r6 is
// not read.
void f_060d02c8(undefined4 data, ushort half, undefined4 unused, uint mode)
{
  (void)unused;
  post_object(data, half, mode, 0, 0);
}

// 0x060d030a (export +0x64): 0x060D02C8 with mode 1.
void f_060d030a(undefined4 data, ushort half)
{
  f_060d02c8(data, half, 0, 1);
}

// 0x060d0310 (export +0x58): an object posted to the slave with flags 0, 1.
void f_060d0310(undefined4 data, ushort half, undefined4 unused, uint mode)
{
  (void)unused;
  post_object(data, half, mode, 0, 1);
}

// 0x060d0350 (export +0x6C): 0x060D0310 with mode 1.
void f_060d0350(undefined4 data, ushort half)
{
  f_060d0310(data, half, 0, 1);
}

// 0x060d0356 (export +0x40): an object posted to the slave with flags 1, 0.
void f_060d0356(undefined4 data, ushort half, undefined4 unused, uint mode)
{
  (void)unused;
  post_object(data, half, mode, 1, 0);
}

// 0x060d0396 (export +0x68): 0x060D0356 with mode 1.
void f_060d0396(undefined4 data, ushort half)
{
  f_060d0356(data, half, 0, 1);
}

// 0x060d039c (export +0x5C): an object posted to the slave with flags 1, 1.
void f_060d039c(undefined4 data, ushort half, undefined4 unused, uint mode)
{
  (void)unused;
  post_object(data, half, mode, 1, 1);
}

// 0x060d03de (export +0x70): 0x060D039C with mode 1.
void f_060d03de(undefined4 data, ushort half)
{
  f_060d039c(data, half, 0, 1);
}

// 0x060d03e4 (export +0x44): one quad drawn by the slave: once its last job is done, the 4 camera-space points (x, y,
// z ints, 48 bytes) to 0x060D900C, the attribute word (as a halfword and two bytes) to 0x060D903C, mode 0 to
// 0x060D9040 and the colour halfword to 0x060D9044, then the job 0x060D2D2C posted with that block. r6 is not read.
void f_060d03e4(Ptr<byte> attr, Ptr<int> points, undefined4 unused, undefined2 colour)
{
  (void)unused;
  f_060d8d88();
  G<ushort>(0x060d903c) = G<ushort>(attr.addr);
  G<byte>(0x060d903e) = attr[2];
  G<byte>(0x060d903f) = attr[3];
  for (int i = 3; i >= 0; --i) {
    G<int>(0x060d900c + uint(i) * 12) = points[i * 3];
    G<int>(0x060d9010 + uint(i) * 12) = points[i * 3 + 1];
    G<int>(0x060d9014 + uint(i) * 12) = points[i * 3 + 2];
  }
  G<int>(0x060d9040) = 0;
  G<ushort>(0x060d9044) = colour;
  f_060d8d70(0x060d2d2c, 0x060d900c);
}

// 0x060d044a (export +0x48): a line drawn by the slave: once its last job is done, the 2 camera-space points (24
// bytes) to 0x060D9048 and the colour halfword to 0x060D9060, then the job 0x060D2E68 posted with that block.
void f_060d044a(Ptr<int> points, ushort colour)
{
  f_060d8d88();
  for (int i = 1; i >= 0; --i) {
    G<int>(0x060d9048 + uint(i) * 12) = points[i * 3];
    G<int>(0x060d904c + uint(i) * 12) = points[i * 3 + 1];
    G<int>(0x060d9050 + uint(i) * 12) = points[i * 3 + 2];
  }
  G<ushort>(0x060d9060) = colour;
  f_060d8d70(0x060d2e68, 0x060d9048);
}

// 0x060d048e (export +0x4C): a quad by the slave: once its last job is done, the 4 points (48 bytes) to 0x060D9068,
// the colour halfword to 0x060D909C and r7 to 0x060D9098, then the job 0x060D2ECA with 0x060D9064. r5 is not read.
void f_060d048e(Ptr<int> points, undefined4 unused, ushort colour, undefined4 attr)
{
  (void)unused;
  f_060d8d88();
  for (int i = 3; i >= 0; --i) {
    G<int>(0x060d9068 + uint(i) * 12) = points[i * 3];
    G<int>(0x060d906c + uint(i) * 12) = points[i * 3 + 1];
    G<int>(0x060d9070 + uint(i) * 12) = points[i * 3 + 2];
  }
  G<ushort>(0x060d909c) = colour;
  G<undefined4>(0x060d9098) = attr;
  f_060d8d70(0x060d2eca, 0x060d9064);
}

// 0x060d04dc (export +0x50): as 0x060D048E, with the current matrix copied to 0x060D8FDC (0x060D6434) and its address
// at 0x060D9064, and the job 0x060D2F5C.
void f_060d04dc(Ptr<int> points, undefined4 unused, ushort colour, undefined4 attr)
{
  (void)unused;
  f_060d8d88();
  f_060d6434(P<undefined4>(0x060d8fdc));
  G<uint>(0x060d9064) = 0x060d8fdc;
  for (int i = 3; i >= 0; --i) {
    G<int>(0x060d9068 + uint(i) * 12) = points[i * 3];
    G<int>(0x060d906c + uint(i) * 12) = points[i * 3 + 1];
    G<int>(0x060d9070 + uint(i) * 12) = points[i * 3 + 2];
  }
  G<ushort>(0x060d909c) = colour;
  G<undefined4>(0x060d9098) = attr;
  f_060d8d70(0x060d2f5c, 0x060d9064);
}

// 0x060d056c: M2E_STCF's entry (the word at 0x060D0000, called by 1.BIN's 0x06020AA0; Ghidra found no function here,
// ported from the disassembly): the VDP1 start state cleared (0x060D60A0) and its registers set (0x060D607C), the
// slave SH-2 started (0x060D302E), the VDP1 list set up by a slave job (0x060D3824) before and after the first draw
// (PTMR = 1), the scale words (0x060D05CE) and the frame buffer mode (0x060D075C) by slave jobs, then FBCR = 3.
void f_060d056c()
{
  f_060d60a0();
  f_060d607c();
  f_060d302e();
  f_060d8d70(0x060d3824, 0);
  f_060d8d88();
  G<ushort>(0x25d00004) = 1;
  f_060d8d70(0x060d3824, 0);
  f_060d05ce(0x10000, 0x10000);
  f_060d075c(0);
  G<ushort>(0x25d00002) = 3;
}

// 0x060d05b8 (export +0x04): nothing (rts).
void f_060d05b8() {}

// 0x060d05bc (export +0x08): the slave job 0x060D30B0 posted once its last job is done.
void f_060d05bc()
{
  f_060d8d88();
  f_060d8d70(0x060d30b0, 0);
}

// 0x060d05ce: the two scale words (0x060D8FC4, 0x060D8FC8) set, and handed to the slave's copy by a job (0x060D387C)
// once its last job is done.
void f_060d05ce(undefined4 param_1, undefined4 param_2)
{
  G<undefined4>(0x060d8fc4) = param_1;
  G<undefined4>(0x060d8fc8) = param_2;
  f_060d8d88();
  f_060d8d70(0x060d387c, 0x060d8fc4);
}

// 0x060d05e4 (export +0x1C): the two scale words to *param_1 and *param_2.
void f_060d05e4(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  *param_1 = G<undefined4>(0x060d8fc4);
  *param_2 = G<undefined4>(0x060d8fc8);
}

// 0x060d05f0: M2E_STCF's hook after the scene (the word at 0x060D0020; the main loop calls it every pass): three
// slave jobs in turn, each after the last one is done: the VDP1 command list linked from the sort buckets
// (0x060D2CC0), the VDP1 drawing started (0x060D60E8, its result kept at 0x060D90C0) and the next list's set-up
// (0x060D32D4), then the buckets cleared (0x060D38A4).
void f_060d05f0()
{
  f_060d8d88();
  f_060d8d70(0x060d2cc0, 0);
  f_060d8d88();
  G<uint>(0x060d90c0) = f_060d60e8();
  f_060d8d70(0x060d32d4, 0x060d90c0);
  f_060d8d88();
  f_060d8d70(0x060d38a4, 0);
}

// 0x060d062a (export +0x24): a tail call of 0x060D6108 (wait for the VDP1 draw started last).
undefined4 f_060d062a()
{
  return f_060d6108();
}

// 0x060d0630 (export +0x28): the three words at 0x060D90B4 to param_1 in reverse order (+0 gets +8, +8 gets +0).
void f_060d0630(Ptr<undefined4> param_1)
{
  param_1[0] = G<undefined4>(0x060d90bc);
  param_1[1] = G<undefined4>(0x060d90b8);
  param_1[2] = G<undefined4>(0x060d90b4);
}

// 0x060d0640 (export +0x30): the scene's end with a window: the 4 halfwords of rect and the centre (cx, cy) to
// 0x060D90A0, then the half extents: max(|x0 - x2| / 2, |x0 - cx|, |x2 - cx|) and the same in y (halfwords at +12,
// +14); then three slave jobs, each after the last: 0x060D2F86 (that block), 0x060D2CCC and 0x060D38A4.
void f_060d0640(Ptr<short> rect, int cx, int cy)
{
  G<short>(0x060d90a0) = rect[0];
  G<short>(0x060d90a2) = rect[1];
  G<short>(0x060d90a4) = rect[2];
  G<short>(0x060d90a6) = rect[3];
  G<ushort>(0x060d90a8) = ushort(cx);
  G<ushort>(0x060d90aa) = ushort(cy);
  int hx = f_060d8f98(int(rect[0]) - int(rect[2])) >> 1;
  int hy = f_060d8f98(int(rect[1]) - int(rect[3])) >> 1;
  int d = f_060d8f98(int(uint(int(rect[0])) - uint(cx)));
  if (d > hx) hx = d;
  d = f_060d8f98(int(uint(int(rect[2])) - uint(cx)));
  if (d > hx) hx = d;
  d = f_060d8f98(int(uint(int(rect[1])) - uint(cy)));
  if (d > hy) hy = d;
  d = f_060d8f98(int(uint(int(rect[3])) - uint(cy)));
  if (d > hy) hy = d;
  G<ushort>(0x060d90ac) = ushort(hx);
  G<ushort>(0x060d90ae) = ushort(hy);
  f_060d8d88();
  f_060d8d70(0x060d2f86, 0x060d90a0);
  f_060d8d88();
  f_060d8d70(0x060d2ccc, 0);
  f_060d8d88();
  f_060d8d70(0x060d38a4, 0);
}

// 0x060d0720 (export +0x34): nothing (rts).
void f_060d0720() {}

// 0x060d0724 (export +0x38): nothing (rts).
void f_060d0724() {}

// 0x060d0740 (export +0x54): the word v to 0x060D90B0 (before the wait), then the slave job 0x060D33F2 with it once
// its last job is done.
void f_060d0740(undefined4 v)
{
  G<undefined4>(0x060d90b0) = v;
  f_060d8d88();
  f_060d8d70(0x060d33f2, 0x060d90b0);
}

// 0x060d075c: the frame buffer mode word (0x060D90C4) handed to the slave by a job (0x060D604A) once its last job is
// done.
void f_060d075c(undefined4 param_1)
{
  f_060d8d88();
  G<undefined4>(0x060d90c4) = param_1;
  f_060d8d70(0x060d604a, 0x060d90c4);
}

// 0x060d07e8 (export +0x80): a tail call of 0x060D647C(0x060DE000), as 0x060D096E.
void f_060d07e8()
{
  f_060d647c(0x060de000);
}

// 0x060d07f0 (export +0x84): nothing (rts).
void f_060d07f0() {}

// 0x060d07f4 (export +0x90): returns 0.
undefined4 f_060d07f4()
{
  return 0;
}

// 0x060d07fe (export +0x98): param_1 clamped to [-|param_2|, |param_2|].
int f_060d07fe(int param_1, int param_2)
{
  if (param_2 < 0) param_2 = -param_2;
  if (param_1 < 0) {
    if (-param_1 > param_2) return -param_2;
    return param_1;
  }
  if (param_1 > param_2) return param_2;
  return param_1;
}

// 0x060d0820 (export +0xAC): atan2(y, x) in 16.16 radians: 0 for (0, 0), pi/2 or 3pi/2 on the y axis, else the
// table arctangent (0x060D2C08) of y / |x| (0x060D61FC), taken from 0x8000 for x < 0, times 0x648 >> 8.
int f_060d0820(int y, int x)
{
  if (x == 0) {
    if (y == 0) return 0;
    return y > 0 ? 0x1921f : 0x4b65f;
  }
  int a;
  if (x < 0) {
    a = 0x8000 - int(short(f_060d2c08(f_060d61fc(y, neg(x)))));
  } else {
    a = int(short(f_060d2c08(f_060d61fc(y, x))));
  }
  return table_angle_to_rad(a);
}

// 0x060d0886 (export +0xB0): an angle (16.16 radians) brought into [-pi, pi) by steps of 2pi (0x6487E).
int f_060d0886(int a)
{
  if (a >= 0) {
    while (a >= 0x3243f) a -= 0x6487e;
  } else {
    while (a < -0x3243f) a += 0x6487e;
  }
  return a;
}

// 0x060d08dc (export +0xB4): the 4 uniform cubic B-spline weights at t (16.16) to out: (1-t)^3/6, t^3/2 - t^2 + 2/3,
// (t^2 + t - t^3)/2 + 1/6, t^3/6 (products by 0x060D615C, 1/6 = 0x2AAA).
void f_060d08dc(int t, Ptr<int> out)
{
  const int u = 0x10000 - t;
  const int t2 = int(f_060d615c(t, t));
  const int t3 = int(f_060d615c(t2, t));
  const int u2 = int(f_060d615c(u, u));
  const int u3 = int(f_060d615c(u2, u));
  out[0] = int(f_060d615c(u3, 0x2aaa));
  const int h3 = t3 >> 1;
  out[1] = int(uint(h3) - uint(t2) + 0xaaaau);
  out[2] = int(uint(t2 >> 1) + uint(t >> 1) - uint(h3) + 0x2aaau);
  out[3] = int(f_060d615c(t3, 0x2aaa));
}

// 0x060d0952 (export +0xC0): the current matrix copied to a 48-byte local (0x060D6434) and that local's address set
// as the clip block (0x060D3898; it is left pointing at the freed stack, as on the Saturn).
void f_060d0952()
{
  SatStack frame;
  Ptr<undefined4> m = frame.alloc<undefined4>(12);
  f_060d6434(m);
  f_060d3898(m.addr);
}

// 0x060d096e: M2E_STCF's hook before the scene (the word at 0x060D00C4): a tail call of 0x060D647C(0x060DE000).
void f_060d096e()
{
  f_060d647c(0x060de000);
}

// 0x060d0976 (export +0xFC): the current matrix turned to look along (x, y, z): the X rotation at 0x060D0200 (cos,
// -sin / sin, cos of the pitch) and the Y rotation at 0x060D0230 (z/H, -x/H / x/H, z/H) multiplied in (0x060D6554).
void f_060d0976(int x, int y, int z)
{
  int c, s, a, b;
  look_terms(x, y, z, c, s, a, b);
  G<int>(0x060d0214) = c;
  G<int>(0x060d0218) = neg(s);
  G<int>(0x060d0224) = s;
  G<int>(0x060d0228) = c;
  f_060d6554(P<int>(0x060d0200));
  G<int>(0x060d0230) = b;
  G<int>(0x060d0238) = neg(a);
  G<int>(0x060d0250) = a;
  G<int>(0x060d0258) = b;
  f_060d6554(P<int>(0x060d0230));
}

// 0x060d0b22 (export +0x100): as 0x060D0976 with the opposite rotations: X at 0x060D0260 (cos, sin / -sin, cos),
// then Y at 0x060D0290 (z/H, x/H / -x/H, z/H).
void f_060d0b22(int x, int y, int z)
{
  int c, s, a, b;
  look_terms(x, y, z, c, s, a, b);
  G<int>(0x060d0274) = c;
  G<int>(0x060d0278) = s;
  G<int>(0x060d0284) = neg(s);
  G<int>(0x060d0288) = c;
  f_060d6554(P<int>(0x060d0260));
  G<int>(0x060d0290) = b;
  G<int>(0x060d0298) = a;
  G<int>(0x060d02b0) = neg(a);
  G<int>(0x060d02b8) = b;
  f_060d6554(P<int>(0x060d0290));
}

// 0x060d0d00 (export +0x104): the matrix i of the table at 0x060CDE00 (48 bytes each) multiplied into the current
// one (0x060D6554).
void f_060d0d00(int i)
{
  f_060d6554(P<int>(0x060cde00 + uint(i) * 48));
}

// 0x060d0d18 (export +0x108): 0x060D63FE with the matrix i of the table at 0x060CDE00.
void f_060d0d18(int i)
{
  f_060d63fe(P<undefined4>(0x060cde00 + uint(i) * 48));
}

// 0x060d0d30 (export +0x10C): 0x060D63C8 with the matrix i of the table at 0x060CDE00.
void f_060d0d30(int i)
{
  f_060d63c8(P<undefined4>(0x060cde00 + uint(i) * 48));
}

// 0x060d0d48 (export +0x110): a position and rotation (halfwords: +6, +8, +10 the angles) applied to the current
// matrix: 0x060D67E2, then the rotations 0x060D6BFE, 0x060D6B7C and 0x060D6B00 by the three angles.
void f_060d0d48(Ptr<short> pose)
{
  f_060d67e2(pose);
  CodeRef{0x060d6bfe}(int(pose[3]));
  CodeRef{0x060d6b7c}(int(pose[4]));
  CodeRef{0x060d6b00}(int(pose[5]));
}

// 0x060d0d6e (export +0x118): as 0x060D0D48 mirrored: 0x060D6840, the first two angles negated, then the first
// column of the current matrix (0x060D69CE) negated.
void f_060d0d6e(Ptr<short> pose)
{
  f_060d6840(pose);
  CodeRef{0x060d6bfe}(neg(int(pose[3])));
  CodeRef{0x060d6b7c}(neg(int(pose[4])));
  CodeRef{0x060d6b00}(int(pose[5]));
  Ptr<int> m = P<int>(uint(f_060d69ce()));
  m[0] = neg(int(m[0]));
  m[4] = neg(int(m[4]));
  m[8] = neg(int(m[8]));
}

// 0x060d0dd8: a time as BCD digits. `time` holds a count of seconds in its high halfword (signed) and a 16-bit
// fraction of a second in its low halfword. The result packs, from the low nibble up, one digit each: the hours
// (units only), minute tens, minute units, second tens, second units, then the fraction in thousandths
// (fraction * 1000 / 65536) as hundreds, tens and units in the top three nibbles.
uint f_060d0dd8(uint time)
{
  int seconds = int(short(time >> 16));
  const int fraction = int(time & 0xffff);
  const int hours = f_060d8e30(0xe10, seconds);
  seconds -= hours * 0xe10;
  const int minutes = f_060d8e30(0x3c, seconds);
  seconds -= minutes * 0x3c;
  const uint hour_digit = uint(f_060d8fa8(10, hours));
  const uint minute_tens = uint(f_060d8e30(10, minutes));
  const uint minute_units = uint(f_060d8fa8(10, minutes));
  const uint second_tens = uint(f_060d8e30(10, seconds));
  const uint second_units = uint(f_060d8fa8(10, seconds));
  int thousandths = f_060d8e30(0x10000, fraction * 1000);
  const int hundreds = f_060d8e30(100, thousandths);
  thousandths -= hundreds * 100;
  const int tens = f_060d8e30(10, thousandths);
  const int units = thousandths - tens * 10;
  return (uint(units) << 28) | (uint(tens) << 24) | (uint(hundreds) << 20) | (second_units << 16) |
         (second_tens << 12) | (minute_units << 8) | (minute_tens << 4) | hour_digit;
}

// 0x060d0eb4 (export +0xB8): arcsin-like table angle of s (0x060D2C5E, s clamped to [-1, 1]) in 16.16 radians.
int f_060d0eb4(int s)
{
  return table_angle_to_rad(int(short(f_060d2c5e(s))));
}

// 0x060d0eec (export +0x120): vector i = *src.
void f_060d0eec(int i, Ptr<int> src)
{
  G<int>(vec(i)) = src[0];
  G<int>(vec(i) + 4) = src[1];
  G<int>(vec(i) + 8) = src[2];
}

// 0x060d0f06 (export +0x124): *dst = vector i.
void f_060d0f06(Ptr<int> dst, int i)
{
  dst[0] = G<int>(vec(i));
  dst[1] = G<int>(vec(i) + 4);
  dst[2] = G<int>(vec(i) + 8);
}

// 0x060d0f20 (export +0x128): vector i = vector j.
void f_060d0f20(int i, int j)
{
  for (uint k = 0; k < 12; k += 4) G<int>(vec(i) + k) = G<int>(vec(j) + k);
}

// 0x060d0f44 (export +0x12C): vector i = vector j + vector k.
void f_060d0f44(int i, int j, int k)
{
  for (uint o = 0; o < 12; o += 4) G<int>(vec(i) + o) = int(uint(G<int>(vec(j) + o)) + uint(G<int>(vec(k) + o)));
}

// 0x060d0f7e (export +0x130): vector i = vector j + *v.
void f_060d0f7e(int i, int j, Ptr<int> v)
{
  for (uint o = 0; o < 12; o += 4) G<int>(vec(i) + o) = int(uint(G<int>(vec(j) + o)) + uint(G<int>(v.addr + o)));
}

// 0x060d0fae (export +0x134): vector i = vector j - vector k.
void f_060d0fae(int i, int j, int k)
{
  for (uint o = 0; o < 12; o += 4) G<int>(vec(i) + o) = int(uint(G<int>(vec(j) + o)) - uint(G<int>(vec(k) + o)));
}

// 0x060d0fe8 (export +0x138): vector i = vector j - *v.
void f_060d0fe8(int i, int j, Ptr<int> v)
{
  for (uint o = 0; o < 12; o += 4) G<int>(vec(i) + o) = int(uint(G<int>(vec(j) + o)) - uint(G<int>(v.addr + o)));
}

}  // namespace spe::game
