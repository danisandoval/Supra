// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D6000-0x060D6FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {
// The on-chip divide unit in 64/32 mode (DVSR, DVDNTH:DVDNTL): the quotient saturates on overflow or divide by zero
// (as code_060d3.cpp's). The slave's divide unit registers are not written: the port computes the quotient as the
// unit does.
inline uint div64(std::int64_t n, int d)
{
  if (d == 0) return n < 0 ? 0x80000000u : 0x7fffffffu;
  const std::int64_t q = n / d;
  if (q > 0x7fffffffLL) return 0x7fffffffu;
  if (q < -0x80000000LL) return 0x80000000u;
  return uint(q);
}

// One dmuls.l / mac.l product (MAC S bit clear: the sums wrap in 64 bits).
inline std::uint64_t mul(int a, int b)
{
  return std::uint64_t(std::int64_t(a) * std::int64_t(b));
}

// xtrct MACH,MACL: the middle 32 bits of the 64-bit MAC (the 16.16 fixed-point product).
inline int mid(std::uint64_t mac)
{
  return int(uint(mac >> 16));
}

inline int neg(int v)
{
  return int(0u - uint(v));
}

// The current matrix (3 rows of 4 words: 3x3 rotation, translation in the last column), at the address in 0x060D939C.
inline uint cur()
{
  return G<uint>(0x060d939c);
}

// The sine table at 0x060D6D70 (0x800 entries of two halfwords: sine, cosine; 1.0 = 0x4000) indexed by an angle in
// 16.16 radians: times 1/(2 pi) (0x517C), the high word of that turn fraction kept, 11 bits of it.
inline uint trig_entry(int angle)
{
  int a = mid(mul(angle, 0x517c)) >> 1;
  a = short(a);
  a >>= 5;
  if (a >= 0) {
    while (a >= 0x800) a -= 0x800;
  } else {
    while (a < 0) a += 0x800;
  }
  return 0x060d6d70 + uint(a) * 4;
}

// The translation of the current matrix moved by the vector (x, y, z) in its own axes (0x060D6680's body).
void translate(int x, int y, int z)
{
  const uint m = cur();
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    G<int>(r + 12) = int(uint(mid(mul(G<int>(r), x) + mul(G<int>(r + 4), y) + mul(G<int>(r + 8), z))) +
                         uint(G<int>(r + 12)));
  }
}

// The scratch pair at 0x060D6C74 that 0x060D6C7C fills (-sine, cosine), for the rotations.
constexpr uint kSinCos = 0x060d6c74;

// The quotient the on-chip divide unit holds (DVDNTL, 0xFFFFFF14) after 0x060D6220 started a division. The port has no
// divide unit registers: 0x060D6220 computes the quotient and 0x060D624C reads it back.
uint g_divide_quotient = 0;

// The rotations' bodies, entered with the turn fraction (the 16-bit index 0x060D6C7C takes) already made from the angle.
void rotate_x(int index)
{
  f_060d6c7c(short(index), P<int>(kSinCos));
  const int ms = G<int>(kSinCos);
  const int c = G<int>(kSinCos + 4);
  const int s = neg(ms);
  const uint m = cur();
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    const int y = G<int>(r + 4);
    const int z = G<int>(r + 8);
    G<int>(r + 4) = mid(mul(c, y) + mul(ms, z));
    G<int>(r + 8) = mid(mul(y, s) + mul(c, z));
  }
}

void rotate_y(int index)
{
  f_060d6c7c(short(index), P<int>(kSinCos));
  const int ms = G<int>(kSinCos);
  const int c = G<int>(kSinCos + 4);
  const int s = neg(ms);
  G<int>(kSinCos) = s;
  const uint m = cur();
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    const int x = G<int>(r);
    const int z = G<int>(r + 8);
    G<int>(r) = mid(mul(c, x) + mul(z, s));
    G<int>(r + 8) = mid(mul(x, ms) + mul(z, c));
  }
}

void rotate_z(int index)
{
  f_060d6c7c(short(index), P<int>(kSinCos));
  const int ms = G<int>(kSinCos);
  const int c = G<int>(kSinCos + 4);
  const int s = neg(ms);
  const uint m = cur();
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    const int x = G<int>(r);
    const int y = G<int>(r + 4);
    G<int>(r) = mid(mul(x, c) + mul(y, ms));
    G<int>(r + 4) = mid(mul(x, s) + mul(y, c));
  }
}

// The angle (16.16 radians) as the turn fraction index (the middle word of angle / 2 pi, halved).
inline int turn_index(int angle)
{
  return mid(mul(angle, 0x517c)) >> 1;
}
}  // namespace

// 0x060d604a (slave job posted by 0x060D075C): the word at 0x060D6078 (a literal of the slave's VDP1 code) set by the
// master's frame buffer mode *param_1: 0x00200000 for 0, else 0x10201000.
void f_060d604a(Ptr<int> param_1)
{
  f_060d3e24(param_1.addr, 4);
  G<uint>(0x060d6078) = *param_1 == 0 ? 0x00200000u : 0x10201000u;
}

// 0x060d607c: the VDP1 registers set (interrupts masked around it, not modelled): TVMR 0, FBCR 3, PTMR 0, EWDR 0,
// EWLR 0, EWRR 0x59FF.
void f_060d607c()
{
  G<ushort>(0x25d00000) = 0;
  G<ushort>(0x25d00002) = 3;
  G<ushort>(0x25d00004) = 0;
  G<ushort>(0x25d00006) = 0;
  G<ushort>(0x25d00008) = 0;
  G<ushort>(0x25d0000a) = 0x59ff;
}

// 0x060d60a0: the VDP1 start state at 0x060D6124 cleared (one word).
void f_060d60a0()
{
  G<uint>(0x060d6124) = 0;
}

// 0x060d60a8 (Ghidra found no function here; from the disassembly): when a start is pending (byte 0x060D6124), the
// frame buffer erased in this vblank (TVMR = 8, VBE) with a frame change (FBCR = 3), noted at byte 0x060D6127.
void f_060d60a8()
{
  if (G<byte>(0x060d6124) != 0) {
    G<ushort>(0x25d00000) = 8;
    G<ushort>(0x25d00002) = 3;
    G<byte>(0x060d6127) = 1;
    // (a frame every field, game/rate.h: the main loop's pass runs after vblank-in, before the vblank-out hook
    // 0x060D60C4 would clear the start state, so the handshake ends here and that pass may start its draw; the
    // change itself still happens at vblank-out)
    if (rate::field_frames) f_060d60c4();
  }
}

// 0x060d60c4 (from the disassembly): after that change (byte 0x060D6127), TVMR = 0 and the state bytes 0x060D6127 and
// 0x060D6124 cleared.
void f_060d60c4()
{
  if (G<byte>(0x060d6127) != 0) {
    G<ushort>(0x25d00000) = 0;
    G<byte>(0x060d6127) = 0;
    G<byte>(0x060d6124) = 0;
  }
}

// 0x060d60dc (from the disassembly): a start marked pending (the halfword 0x060D6124 = 0x100).
void f_060d60dc()
{
  G<ushort>(0x060d6124) = 0x100;
}

// 0x060d60e8: the VDP1 drawing started (PTMR = 1) unless a start is pending (0x060D6124) or the VDP1 is still
// drawing (EDSR bit 1, CEF... the current frame not ended); returns 1 when it started it.
undefined4 f_060d60e8()
{
  if (G<ushort>(0x060d6124) == 0 && (G<ushort>(0x25d00010) & 2) == 0) {
    G<ushort>(0x25d00004) = 1;
    G<ushort>(0x060d6124) = 1;
    G<byte>(0x060d6126) = 1;
    return 1;
  }
  return 0;
}

// 0x060d6108 (export +0x24 by a tail at 0x060D062A): when a draw was started (byte 0x060D6126), wait for its end
// (byte 0x060D6125, cleared when 0x060D60DC marks the next start, from an interrupt), then clear the mark.
undefined4 f_060d6108()
{
  if (G<byte>(0x060d6126) != 0) {
    while (G<byte>(0x060d6125) != 0) {
      wait_field();
    }
    G<byte>(0x060d6126) = 0;
  }
  return 0;
}

// 0x060d6128: an SCU DMA (level 0, started at once) of `bytes` bytes from `src` to `dst`; returns the level's
// registers' address, or 0x7FFFFFF when there is nothing to copy.
Ptr<undefined4> f_060d6128(uint dst, uint src, int bytes)
{
  if (bytes != 0) {
    G<uint>(0x25fe0000) = src & 0x7ffffff;
    G<uint>(0x25fe0004) = dst & 0x7ffffff;
    G<int>(0x25fe0008) = bytes;
    G<uint>(0x25fe000c) = 0x101;
    G<uint>(0x25fe0014) = 7;
    G<uint>(0x25fe0010) = 0x101;
    G<uint>(0x25fe0010) = 0;
    return P<undefined4>(0x25fe0000);
  }
  return P<undefined4>(0x7ffffff);
}

// 0x060d615c: the 16.16 product a * b (the middle word of the 64-bit product); -1 becomes 0.
uint f_060d615c(int a, int b)
{
  const int r = mid(mul(a, b));
  return r == -1 ? 0u : uint(r);
}

// 0x060d6180: a^2 + b^2 as a 64-bit value to out[0] (high word) and out[1] (low word); a is stored at 0x060D938C, the
// word the MAC reads it from.
void f_060d6180(uint a, int b, Ptr<uint> out)
{
  G<uint>(0x060d938c) = a;
  const std::uint64_t s = mul(b, b) + mul(int(a), int(a));
  out[0] = uint(s >> 32);
  out[1] = uint(s);
}

// 0x060d6194: a^2 + b^2 + c^2 as a 64-bit value to out[0] (high word) and out[1] (low word); a and b are stored at
// 0x060D938C / 0x060D9390, the words the MAC reads them from.
void f_060d6194(uint a, uint b, int c, Ptr<uint> out)
{
  G<uint>(0x060d938c) = a;
  G<uint>(0x060d9390) = b;
  const std::uint64_t s = mul(c, c) + mul(int(a), int(a)) + mul(int(b), int(b));
  out[0] = uint(s >> 32);
  out[1] = uint(s);
}

// 0x060d61c4: a * b / c (the 64-bit product divided on the divide unit); 0x80000000 becomes 0x80000001.
int f_060d61c4(int a, int b, undefined4 c)
{
  uint q = div64(std::int64_t(a) * std::int64_t(b), int(c));
  if (q == 0x80000000u) q |= 1;
  return int(q);
}

// 0x060d61e8: the raw 16.16 quotient a / b (a << 16 divided on the divide unit, no fix of 0x80000000: 0x060D61FC's
// without its tail).
undefined4 f_060d61e8(int a, undefined4 b)
{
  return div64(std::int64_t(a) * 0x10000, int(b));
}

// 0x060d61fc: the 16.16 quotient a / b (a << 16 divided on the divide unit); 0x80000000 becomes 0x80000001.
int f_060d61fc(int a, undefined4 b)
{
  uint q = div64(std::int64_t(a) * 0x10000, int(b));
  if (q == 0x80000000u) q |= 1;
  return int(q);
}

// 0x060d6220: a division started on the divide unit: (a << 16) / b (64/32), the quotient kept for 0x060D624C.
void f_060d6220(int param_1, undefined4 param_2)
{
  g_divide_quotient = div64(std::int64_t(param_1) * 0x10000, int(param_2));
}

// 0x060d624c: the quotient of the division 0x060D6220 started (the divide unit's DVDNTL).
undefined4 f_060d624c()
{
  return g_divide_quotient;
}

// 0x060d6276: the 16.16 dot product of two 3-word vectors.
uint f_060d6276(Ptr<uint> a, Ptr<uint> b)
{
  return uint(mid(mul(int(a[0]), int(b[0])) + mul(int(a[1]), int(b[1])) + mul(int(a[2]), int(b[2]))));
}

// 0x060d62ac (Ghidra found no function here; from the disassembly): the 16.16 square root of v by Newton steps on
// the divide unit, from max(v, 1.0); returns the estimate before the one that stopped falling (0 for v <= 0).
int f_060d62ac(int v)
{
  if (v <= 0) return 0;
  int x = 0x10000 > v ? 0x10000 : v;
  int prev;
  do {
    const uint q = div64(std::int64_t(v) * 0x10000, x);
    prev = x;
    x = int(uint(x) + q) >> 1;
  } while (prev > x);
  return prev;
}

// 0x060d62e0: the square root of the 64-bit value hi:lo by Newton steps on the divide unit, from its middle word (or
// 1.0 when hi is 0); returns the estimate before the one that stopped falling (0 for a value <= 0).
uint f_060d62e0(int hi, uint lo)
{
  int x;
  if (hi > 0) {
    x = int((uint(hi) << 16) | (lo >> 16));
  } else if (hi == 0 && lo != 0) {
    x = 0x10000;
  } else {
    return 0;
  }
  const std::int64_t n = std::int64_t((std::uint64_t(uint(hi)) << 32) | lo);
  int prev;
  do {
    const uint q = div64(n, x);
    prev = x;
    x = int(uint(x) + q) >> 1;
  } while (prev > x);
  return uint(prev);
}

// 0x060d6314: the 2D cross product a[0] * b[1] - b[0] * a[1] (16.16); -1 becomes 0.
uint f_060d6314(Ptr<uint> a, Ptr<int> b)
{
  const int r = mid(mul(neg(b[0]), int(a[1])) + mul(int(a[0]), b[1]));
  return r == -1 ? 0u : uint(r);
}

// 0x060d6356: dst = -(a x b) in 16.16 (dst = b x a): dst[0] = a2*b1 - a1*b2, dst[1] = a0*b2 - a2*b0,
// dst[2] = a1*b0 - a0*b1; a product of exactly -1 becomes 0 before the negation. dst may be a or b.
void f_060d6356(Ptr<int> dst, Ptr<uint> a, Ptr<uint> b)
{
  int z = mid(mul(neg(int(b[0])), int(a[1])) + mul(int(a[0]), int(b[1])));
  int x = mid(mul(neg(int(b[1])), int(a[2])) + mul(int(a[1]), int(b[2])));
  int y = mid(mul(neg(int(b[2])), int(a[0])) + mul(int(a[2]), int(b[0])));
  if (z == -1) z = 0;
  dst[2] = neg(z);
  if (x == -1) x = 0;
  dst[0] = neg(x);
  if (y == -1) y = 0;
  dst[1] = neg(y);
}

// 0x060d63b4: the matrix stack popped (0x060D939C back by one 48-byte matrix).
void f_060d63b4()
{
  G<uint>(0x060d939c) = G<uint>(0x060d939c) - 48;
}

// 0x060d63be: the matrix stack pushed: the current matrix copied to the next slot (0x060D63C8), which becomes current.
void f_060d63be()
{
  const uint old = G<uint>(0x060d939c);
  G<uint>(0x060d939c) = old + 48;
  f_060d63c8(P<undefined4>(old));
}

// 0x060d63c8: 12 words copied from `src` to the block whose address is at 0x060D939C.
void f_060d63c8(Ptr<undefined4> src)
{
  const uint dst = G<uint>(0x060d939c);
  for (int i = 0; i < 12; ++i) G<uint>(dst + uint(i) * 4) = src[i];
}

// 0x060d63fe: the current matrix's 12 words copied to `dst`.
void f_060d63fe(Ptr<undefined4> dst)
{
  const uint m = cur();
  for (uint i = 0; i < 12; ++i) dst[int(i)] = G<uint>(m + i * 4);
}

// 0x060d6434: the current matrix copied to `dst` with its rows in reverse order and each row's translation second:
// dst = (m8, m11, m9, m10, m4, m7, m5, m6, m0, m3, m1, m2).
void f_060d6434(Ptr<undefined4> dst)
{
  const uint m = cur();
  static constexpr int kFrom[12] = {8, 11, 9, 10, 4, 7, 5, 6, 0, 3, 1, 2};
  for (int i = 0; i < 12; ++i) dst[i] = G<uint>(m + uint(kFrom[i]) * 4);
}

// 0x060d646a: the current matrix's translation (words 3, 7 and 11) copied to `out`.
void f_060d646a(Ptr<undefined4> param_1)
{
  const uint m = cur();
  param_1[0] = G<undefined4>(m + 12);
  param_1[1] = G<undefined4>(m + 28);
  param_1[2] = G<undefined4>(m + 44);
}

// 0x060d647c: the block at `block` becomes current (0x060D939C) and gets the 12 default words at 0x060D6488.
void f_060d647c(undefined4 block)
{
  G<uint>(0x060d939c) = block;
  f_060d63c8(P<undefined4>(0x060d6488));
}

// 0x060d6480 (Ghidra found no function here; 0x060D647C's tail): the current matrix set to the identity at 0x060D6488.
void f_060d6480()
{
  f_060d63c8(P<undefined4>(0x060d6488));
}

// 0x060d64b8: the point v transformed by the current matrix (rotation, then translation) to out; a coordinate of -1
// becomes 0. v may be out.
void f_060d64b8(Ptr<int> v, Ptr<int> out)
{
  const uint m = cur();
  const int x = v[0];
  const int y = v[1];
  const int z = v[2];
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    int c = int(uint(mid(mul(G<int>(r), x) + mul(G<int>(r + 4), y) + mul(G<int>(r + 8), z))) + uint(G<int>(r + 12)));
    if (c == -1) c = 0;
    out[int(row)] = c;
  }
}

// 0x060d6516: the vector v rotated by the current matrix (no translation) to out: out[i] = row i of the 3x3 times v
// (16.16). out may be v.
void f_060d6516(Ptr<uint> v, Ptr<uint> out)
{
  const uint m = cur();
  int c[3];
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    c[row] = mid(mul(G<int>(r), int(v[0])) + mul(G<int>(r + 4), int(v[1])) + mul(G<int>(r + 8), int(v[2])));
  }
  out[0] = uint(c[0]);
  out[1] = uint(c[1]);
  out[2] = uint(c[2]);
}

// 0x060d6554: the current matrix multiplied by the matrix `a` (each row of the current one times a's 3x3, a's
// translation plus the row's own); a is first laid out by columns at 0x060D93B4 with 1.0 after it (the words the MAC
// reads). Returns the address after the current matrix (r0 as the code leaves it).
Ptr<uint> f_060d6554(Ptr<int> a)
{
  constexpr uint s = 0x060d93b4;
  static constexpr int kFrom[12] = {0, 4, 8, 1, 5, 9, 2, 6, 10, 3, 7, 11};
  for (int i = 0; i < 12; ++i) G<int>(s + uint(i) * 4) = a[kFrom[i]];
  G<int>(s + 48) = 0x10000;
  const uint m = cur();
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    const int c0 = G<int>(r);
    const int c1 = G<int>(r + 4);
    const int c2 = G<int>(r + 8);
    const int c3 = G<int>(r + 12);
    int out[4];
    for (uint j = 0; j < 3; ++j) {
      const uint k = s + j * 12;
      out[j] = mid(mul(G<int>(k), c0) + mul(G<int>(k + 4), c1) + mul(G<int>(k + 8), c2));
    }
    out[3] = mid(mul(G<int>(s + 36), c0) + mul(G<int>(s + 40), c1) + mul(G<int>(s + 44), c2) +
                 mul(G<int>(s + 48), c3));
    for (uint j = 0; j < 4; ++j) G<int>(r + j * 4) = out[j];
  }
  return P<uint>(m + 48);
}

// 0x060d6680: the current matrix translated by v (in its own axes).
void f_060d6680(Ptr<int> v)
{
  translate(v[0], v[1], v[2]);
}

// 0x060d66ca: the current matrix translated by v with its y raised by dy (0x060D6680's, y + dy).
void f_060d66ca(Ptr<int> param_1, int param_2)
{
  translate(param_1[0], int(uint(param_1[1]) + uint(param_2)), param_1[2]);
}

// 0x060d6724: the current matrix translated by (-x, dy - y, -z) of v.
void f_060d6724(Ptr<int> param_1, int param_2)
{
  translate(neg(param_1[0]), int(uint(param_2) - uint(param_1[1])), neg(param_1[2]));
}

// 0x060d6784 (Ghidra found no function here; from the disassembly): the current matrix translated by -v.
void f_060d6784(Ptr<int> v)
{
  translate(neg(v[0]), neg(v[1]), neg(v[2]));
}

// 0x060d67e2: the current matrix translated by a vector of 3 halfwords, each shifted left by 8.
void f_060d67e2(Ptr<short> v)
{
  translate(int(uint(int(v[0])) << 8), int(uint(int(v[1])) << 8), int(uint(int(v[2])) << 8));
}

// 0x060d6840: the current matrix translated by a vector of 3 halfwords, the first negated, each shifted left by 8
// (0x060D67E2's with -x).
void f_060d6840(Ptr<short> v)
{
  translate(int(uint(neg(int(v[0]))) << 8), int(uint(int(v[1])) << 8), int(uint(int(v[2])) << 8));
}

// 0x060d68a0 (Ghidra found no function here; from the disassembly): the current matrix scaled: its 3x3 columns
// times sx, sy and sz (16.16).
void f_060d68a0(int sx, int sy, int sz)
{
  const uint m = cur();
  const int s[3] = {sx, sy, sz};
  for (uint col = 0; col < 3; ++col) {
    for (uint row = 0; row < 3; ++row) {
      const uint p = m + row * 16 + col * 4;
      G<int>(p) = mid(mul(s[col], G<int>(p)));
    }
  }
}

// 0x060d6912: the vector v rotated by the transpose of the current matrix (no translation) to out:
// out[i] = column i of the 3x3 times v (16.16). The first coordinate is kept in a register, the others are read from v
// as the MACs reach them (out may be v).
void f_060d6912(Ptr<int> v, Ptr<uint> out)
{
  const uint m = cur();
  const int x = v[0];
  out[0] = uint(mid(mul(G<int>(m), x) + mul(G<int>(m + 16), v[1]) + mul(G<int>(m + 32), v[2])));
  out[1] = uint(mid(mul(x, G<int>(m + 4)) + mul(G<int>(m + 20), v[1]) + mul(G<int>(m + 36), v[2])));
  out[2] = uint(mid(mul(x, G<int>(m + 8)) + mul(G<int>(m + 24), v[1]) + mul(G<int>(m + 40), v[2])));
}

// 0x060d6962: the current matrix inverted as a rigid transform: its 3x3 transposed, the translation replaced by
// -(R^T t) with the old translation.
void f_060d6962()
{
  const uint m = cur();
  const auto swap = [&](uint i, uint j) {
    const uint a = G<uint>(m + i * 4);
    G<uint>(m + i * 4) = G<uint>(m + j * 4);
    G<uint>(m + j * 4) = a;
  };
  swap(1, 4);
  swap(2, 8);
  swap(6, 9);
  const int tx = G<int>(m + 12);
  const int ty = G<int>(m + 28);
  const int tz = G<int>(m + 44);
  for (uint row = 0; row < 3; ++row) {
    const uint r = m + row * 16;
    G<int>(r + 12) = neg(mid(mul(tx, G<int>(r)) + mul(G<int>(r + 4), ty) + mul(G<int>(r + 8), tz)));
  }
}

// 0x060d69ce: the address of the current matrix (the word at 0x060D939C).
undefined4 f_060d69ce()
{
  return G<undefined4>(0x060d939c);
}

// 0x060d69dc: the 2D point v transformed by the 2x3 matrix m (rows m0 m1 m2, m3 m4 m5) to out.
void f_060d69dc(Ptr<int> m, Ptr<int> v, Ptr<int> out)
{
  const int x = v[0];
  out[0] = int(uint(mid(mul(x, m[0]) + mul(m[1], v[1]))) + uint(m[2]));
  out[1] = int(uint(mid(mul(x, m[3]) + mul(v[1], m[4]))) + uint(m[5]));
}

// 0x060d6a06: a point p (3 words, 16.16) with depth offset dz is transformed by the current matrix and projected with
// the 4 scale/limit words stored at 0x060D6AE4 by 0x060D6AD4 (g0..g3): z = row 3 . p + dz; a depth <= 0 (or a point
// outside the limits) gives -1. q = 2^32 / z on the divide unit; the screen x and y are tested against g2 and g3 with
// the tolerances `tx` and `ty` (each widened by the depth-scaled dz); the result is the scaled depth's term doubled.
int f_060d6a06(int param_1, int param_2, Ptr<int> param_3, int param_4)
{
  const uint m = cur();
  const int px = param_3[0];
  const int py = param_3[1];
  const int pz = param_3[2];
  const auto row = [&](uint r) {
    return int(uint(mid(mul(G<int>(m + r), px) + mul(G<int>(m + r + 4), py) + mul(G<int>(m + r + 8), pz))) +
               uint(G<int>(m + r + 12)));
  };
  const int z = int(uint(row(32)) + uint(param_4));
  if (z <= 0) return -1;
  uint q = div64(std::int64_t(1) << 32, z);
  if (q == 0x80000000u) q |= 1;
  const int x = row(0);
  const int y = row(16);
  constexpr uint kScale = 0x060d6ae4;
  const int a = mid(mul(G<int>(kScale), int(q)));
  int sx = mid(mul(x, a)) - G<int>(kScale + 8);
  const int tx = param_1 + mid(mul(a, param_4));
  if (sx < 0) sx = neg(sx);
  if (sx > tx) return -1;
  const int b = mid(mul(G<int>(kScale + 4), int(q)));
  int sy = mid(mul(y, b)) - G<int>(kScale + 12);
  const int u = mid(mul(b, param_4));
  const int ty = param_2 + u;
  if (sy < 0) sy = neg(sy);
  if (sy > ty) return -1;
  return int(uint(u) << 1);
}

// 0x060d6ad4: the four words at 0x060D6AE4 (the projection's scale and limit words that 0x060D6A06 reads) set.
void f_060d6ad4(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  G<undefined4>(0x060d6ae4) = param_1;
  G<undefined4>(0x060d6ae8) = param_2;
  G<undefined4>(0x060d6aec) = param_3;
  G<undefined4>(0x060d6af0) = param_4;
}

// 0x060d6af4: the current matrix rotated about X by `angle` (16.16 radians): (-sine, cosine) to 0x060D6C74
// (0x060D6C7C), then each row's (y, z) = (y cos - z sin, y sin + z cos). r5-r7 are set here, not read: the other
// parameters are unused.
void f_060d6af4(int angle, undefined4, int, int)
{
  rotate_x(turn_index(angle));
}

// 0x060d6b00 (0x060D6AF4 after the angle's conversion): the rotation about X by the turn fraction in r4.
void f_060d6b00(undefined4 param_1, undefined4, int, int)
{
  rotate_x(int(param_1));
}

// 0x060d6b70: the current matrix rotated about Y by `angle`: the pair at 0x060D6C74 becomes (sine, cosine), then each
// row's (x, z) = (x cos + z sin, -x sin + z cos). The other parameters are unused (as 0x060D6AF4's).
void f_060d6b70(int angle, undefined4, int, uint)
{
  rotate_y(turn_index(angle));
}

// 0x060d6b7c (0x060D6B70 after the angle's conversion): the rotation about Y by the turn fraction in r4.
void f_060d6b7c(undefined4 param_1, undefined4, int, uint)
{
  rotate_y(int(param_1));
}

// 0x060d6bf2: the current matrix rotated about Z by `angle`: each row's (x, y) = (x cos - y sin, x sin + y cos). The
// other parameters are unused (as 0x060D6AF4's).
void f_060d6bf2(int angle, undefined4, int, int)
{
  rotate_z(turn_index(angle));
}

// 0x060d6bfe (0x060D6BF2 after the angle's conversion): the rotation about Z by the turn fraction in r4.
void f_060d6bfe(undefined4 param_1, undefined4, int, int)
{
  rotate_z(int(param_1));
}

// 0x060d6c7c: (-sine, cosine) of a 16-bit turn fraction (the sine table at 0x060D6D70, 1.0 = 0x10000) to out.
void f_060d6c7c(short angle, Ptr<int> out)
{
  int a = int(angle) >> 5;
  if (a >= 0) {
    while (a >= 0x800) a -= 0x800;
  } else {
    while (a < 0) a += 0x800;
  }
  const uint e = 0x060d6d70 + uint(a) * 4;
  out[0] = neg(int(uint(int(G<short>(e))) << 2));
  out[1] = int(uint(int(G<short>(e + 2))) << 2);
}

// 0x060d6cbe (Ghidra found no function here; from the disassembly): the 16.16 product cos(angle) * scale.
int f_060d6cbe(int angle, int scale)
{
  return mid(mul(f_060d6cd2(angle), scale));
}

// 0x060d6cd2: the cosine of `angle` (16.16 radians) from the table at 0x060D6D70 (1.0 = 0x10000).
int f_060d6cd2(int angle)
{
  return int(uint(int(G<short>(trig_entry(angle) + 2))) << 2);
}

// 0x060d6d16 (Ghidra found no function here; from the disassembly): the 16.16 product sin(angle) * scale.
int f_060d6d16(int angle, int scale)
{
  return mid(mul(f_060d6d2a(angle), scale));
}

// 0x060d6d2a: the sine of `angle` (16.16 radians) from the table at 0x060D6D70 (1.0 = 0x10000).
int f_060d6d2a(int angle)
{
  return int(uint(int(G<short>(trig_entry(angle)))) << 2);
}

}  // namespace spe::game
