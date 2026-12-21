// Ported from the decompiled main program (docs/porting.md): functions at 0x06019000-0x06019fff, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

double as_double(uint hi, uint lo)
{
  const std::uint64_t bits = (std::uint64_t(hi) << 32) | lo;
  double d;
  std::memcpy(&d, &bits, sizeof d);
  return d;
}

std::uint64_t as_bits(double d)
{
  std::uint64_t bits;
  std::memcpy(&bits, &d, sizeof bits);
  return bits;
}

}  // namespace

// 0x0601903c: value shifted left by shift (a negative count leaves it, a count of 32 or more gives 0)
uint f_0601903c(uint value, uint shift)
{
  const int s = int(shift);
  if (s < 0) return value;
  if (s >= 32) return 0;
  return value << s;
}

// 0x060190fc: value shifted right, logical, by shift (a negative count leaves it, 32 or more gives 0)
uint f_060190fc(uint value, uint shift)
{
  const int s = int(shift);
  if (s < 0) return value;
  if (s >= 32) return 0;
  return value >> s;
}

// 0x0601928e: arithmetic shift right of r0 by 12
int f_0601928e(int value)
{
  return value >> 12;
}

// 0x06019296: arithmetic shift right of r0 by 8
int f_06019296(int value)
{
  return value >> 8;
}

// 0x060192e8: memmove(dst, src, n), byte by byte; overlapping ranges are copied in the safe direction
Ptr<undefined1> f_060192e8(Ptr<undefined1> param_1, Ptr<undefined1> param_2, uint param_3)
{
  if (param_1.addr == param_2.addr) return param_1;
  if (param_1.addr < param_2.addr) {
    for (uint i = 0; i < param_3; ++i) {
      G<uchar>(param_1.addr + i) = G<uchar>(param_2.addr + i).get();
    }
  } else {
    for (uint i = param_3; i-- > 0;) {
      G<uchar>(param_1.addr + i) = G<uchar>(param_2.addr + i).get();
    }
  }
  return param_1;
}

// 0x0601932c: memset(dst, value, n); returns dst
Ptr<undefined1> f_0601932c(Ptr<undefined1> param_1, undefined1 param_2, uint param_3)
{
  for (uint i = 0; i < param_3; ++i) {
    G<uchar>(param_1.addr + i) = uchar(param_2);
  }
  return param_1;
}

// 0x06019344: a double (high and low word on the stack) truncated to a 32-bit integer. The value is 0 below 1.0 and
// from 2^84 up; otherwise the integer part, kept to its low 32 bits, with the sign applied.
int f_06019344(uint hi, uint lo)
{
  int e = int((hi >> 20) & 0x7ff) - 0x3ff;
  if (e < 0 || e > 83) return 0;
  uint r0 = (hi & 0xfffff) | 0x100000;  // mantissa high part with the hidden bit
  uint r1 = lo;
  e -= 20;
  if (e >= 0) {
    if (e >= 32) {
      r0 = r1;
      for (e -= 32; e > 0; --e) r0 <<= 1;
    } else {
      for (; e > 0; --e) {
        r0 = (r0 << 1) | (r1 >> 31);
        r1 <<= 1;
      }
    }
  } else {
    for (int k = -e; k > 0; --k) r0 >>= 1;
  }
  if ((hi & 0x80000000u) != 0) r0 = 0u - r0;
  return int(r0);
}

// 0x060193d0: the signed integer value converted to a double; the high word goes to dest[0], the low word to dest[1]
void f_060193d0(int value, Ptr<uint> dest)
{
  uint hi = 0;
  uint lo = 0;
  if (value != 0) {
    const bool negative = value < 0;
    uint m = negative ? 0u - uint(value) : uint(value);
    int exponent = 0x41f;
    uint top;
    do {  // shift until the top bit (the hidden bit) has been shifted out
      top = m;
      --exponent;
      m = top << 1;
    } while ((top & 0x80000000u) == 0);
    lo = top << 21;
    hi = ((top & 0x7fffffffu) >> 11) | (uint(exponent) * 0x100000u & 0x7fffffffu) | (negative ? 0x80000000u : 0u);
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x060194c8: double multiply. The two doubles (high, low) are on the stack after the result address, which gets the
// product's high word, then its low word. Infinities and NaNs follow the routine's rules (NaN is 0x7ff00000:00000001,
// an infinity takes the sign of the product), a zero operand or an exponent below -53 gives a signed zero; other
// products round to nearest even as IEEE does (denormal operands were not compared).
void f_060194c8(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo)
{
  const uint sign = (a_hi ^ b_hi) >> 31;
  const int ea = int((a_hi >> 20) & 0x7ff);
  const int eb = int((b_hi >> 20) & 0x7ff);
  const bool a_mant = ((a_hi & 0xfffff) | a_lo) != 0;
  const bool b_mant = ((b_hi & 0xfffff) | b_lo) != 0;
  uint hi = 0;
  uint lo = 0;
  auto nan = [&] { hi = 0x7ff00000; lo = 1; };
  auto inf = [&] { hi = 0x7ff00000 | (sign << 31); lo = 0; };
  auto zero = [&] { hi = sign << 31; lo = 0; };
  if (ea == 0x7ff) {
    if (a_mant) nan();
    else if (eb == 0x7ff) { if (b_mant) nan(); else inf(); }
    else if (eb != 0 || b_mant) inf();
    else nan();
  } else if (eb == 0x7ff) {
    if (b_mant) nan();
    else if (ea != 0 || a_mant) inf();
    else nan();
  } else if (ea == 0 && !a_mant) {
    zero();
  } else if (eb == 0 && !b_mant) {
    zero();
  } else {
    const int e = ea + eb - 0x3ff;
    if (e >= 0x7ff) inf();
    else if (e < -53) zero();
    else {
      const std::uint64_t bits = as_bits(as_double(a_hi, a_lo) * as_double(b_hi, b_lo));
      hi = uint(bits >> 32);
      lo = uint(bits);
    }
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x06019638: advance the random seed at 0x06040868 (linear congruential) and return its bits 16-30
uint f_06019638()
{
  uint seed = G<uint>(0x06040868).get() * 0x41c64e6du + 0x3039u;
  G<uint>(0x06040868) = seed;
  return (seed >> 16) & 0x7fff;
}

// 0x06019664: signed 32-bit divide by div1 steps (r0 = divisor, r1 = dividend); a divisor of 0 stores the error code
// 0x44e at 0x060418c4 and returns 0
int f_06019664(int divisor, int dividend)
{
  if (divisor == 0) {
    G<uint>(0x060418c4) = 0x44e;
    return 0;
  }
  if (divisor == -1) {
    return (int)(0u - (uint)dividend);
  }
  return dividend / divisor;
}

// 0x06019718: 16-bit fixed divide: the sign-extended low words of param_2 (r1, dividend) over param_1 (r0, divisor)
// by 16 DIV1 steps; the quotient carries one fraction bit (<< 1 with the last step's T, plus the quotient's sign bit).
// A divisor of 0 stores the error code 0x44e at 0x060418c4 and returns 0.
int f_06019718(int param_1, int param_2)
{
  const int divisor = (short)param_1;
  if (divisor == 0) {
    G<uint>(0x060418c4) = 0x44e;
    return 0;
  }
  uint rn = uint((int)(short)param_2);
  rn -= (int)rn < 0 ? 1u : 0u;  // div0s r2,r1 / subc r2,r1 with r2 = 0
  const uint rm = uint(divisor) << 16;
  const bool m = (rm >> 31) != 0;
  bool q = (rn >> 31) != 0;
  bool t = m != q;  // div0s
  for (int i = 0; i < 16; ++i) {  // div1 r0,r1
    const bool old_q = q;
    q = (rn >> 31) != 0;
    rn = (rn << 1) | (t ? 1u : 0u);
    const uint tmp0 = rn;
    bool tmp1;
    if (old_q == m) {
      rn -= rm;
      tmp1 = rn > tmp0;
    } else {
      rn += rm;
      tmp1 = rn < tmp0;
    }
    // Q after the step: the carry out of the add or subtract, combined with the bit shifted out and M (DIV1's table)
    q = m ? (q ? tmp1 : !tmp1) : (q ? !tmp1 : tmp1);
    t = (q == m);
  }
  const uint r0 = uint((int)(short)rn);
  return int(((r0 << 1) | (t ? 1u : 0u)) + (r0 >> 31));
}

// 0x06019768: clear the slot count at 0x0604256a
void f_06019768()
{
  G<ushort>(0x0604256a) = 0;
}

// 0x06019770: initialise a slot (0x60 bytes): clear its flags, link words and fields, store two parameters at +0x10/+0x14
void f_06019770(Ptr<undefined1> param_1, undefined4 param_2, undefined4 param_3)
{
  const uint a = param_1.addr;
  for (uint i = 0; i < 5; ++i) G<uchar>(a + i) = 0;
  G<uint>(a + 8) = 0;
  G<uint>(a + 0xc) = 0;
  G<uint>(a + 0x10) = uint(param_2);
  G<uint>(a + 0x14) = uint(param_3);
  G<uint>(a + 0x4c) = 0;
  G<uint>(a + 0x50) = 0;
  G<uint>(a + 0x54) = 0;
  G<uint>(a + 0x58) = 0;
  G<ushort>(a + 0x5c) = 0;
}

// 0x0601979c: set up the slot pool (param_1 slots of 0x60 bytes at param_2): limit, counts and table at
// 0x06042568-0x06042574, then initialise the slots' links (the game passes the first slot every time)
void f_0601979c(int param_1, int param_2)
{
  G<short>(0x06042568) = (short)param_1;
  G<short>(0x0604256a) = 0;
  G<int>(0x06042574) = param_2;
  G<short>(0x0604256c) = 0;
  G<int>(0x06042570) = 0;
  int slots = G<int>(0x06042574);
  f_06019770(P<undefined1>(slots), 0, slots + 0x60);
  for (int i = 1; i < param_1 - 1; ++i) {
    f_06019770(P<undefined1>(slots), slots - 0x60, slots + 0x60);
  }
  f_06019770(P<undefined1>(slots), slots - 0x60, 0);
}

// 0x060197fc: take the next free slot of the pool (0x60 bytes each), counting it; 0 when the pool is full
int f_060197fc()
{
  short used = G<short>(0x0604256a);
  if (!(G<short>(0x06042568) > used)) {
    return 0;
  }
  int slot = used * 0x60 + G<int>(0x06042574);
  G<short>(0x0604256a) = (short)(G<short>(0x0604256a) + 1);
  G<int>(0x06042570) = G<int>(0x06042570) + 1;
  return slot;
}

// 0x06019830: call the callback at +8 of each of the slots (0x60 bytes each, count at 0x0604256a, table pointer at
// 0x06042574), passing the slot
void f_06019830()
{
  uint slot = G<uint>(0x06042574).get();
  for (int n = G<short>(0x0604256a).get(); n > 0; --n) {
    const uint cb = G<uint>(slot + 8).get();
    if (cb != 0) CodeRef{cb}(slot);
    slot += 0x60;
  }
}

// 0x0601985e: call the callback at +0xc of each of the slots that has a nonzero word at +8 (slots of 0x60 bytes, count
// at 0x0604256a, table pointer at 0x06042574), passing the slot
void f_0601985e()
{
  uint slot = G<uint>(0x06042574).get();
  for (int n = G<short>(0x0604256a).get(); n > 0; --n) {
    if (G<uint>(slot + 8).get() != 0) {
      CodeRef{G<uint>(slot + 0xc).get()}(slot);
    }
    slot += 0x60;
  }
}

// 0x0601988c: copy six words from param_2 to param_1
void f_0601988c(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  for (int i = 0; i < 6; ++i) {
    G<uint>(param_1.addr + i * 4) = G<uint>(param_2.addr + i * 4).get();
  }
}

// 0x060198a6: 1 when the mode byte at 0x06004e39 is 2, else the word at 0x0600684c limited to 3
int f_060198a6()
{
  if (G<uchar>(0x06004e39) == 2) return 1;
  const int v = G<int>(0x0600684c);
  return v > 3 ? 3 : v;
}

// Fill the 24-byte records at 0x06041944: a cos/sin pair (the hook calls at 0x060d00a0 / 0x060d009c on the object's
// value at +0x1c) as a 2x2 rotation, and two offsets from the object's words at +0 and +8 combined with it, for the
// first 0x06041a24 objects of the table at 0x06046cac; each object is remembered in 0x06041a04
static void fill_object_records_060198c8()
{
  uint record = 0x06041944;
  uint table = 0x06046cac;
  G<int>(0x06041a24) = f_060198a6();
  for (int i = 0; i < G<int>(0x06041a24); ++i) {
    const uint obj = G<uint>(table).get();
    const uint c = CodeRef{G<uint>(0x060d00a0).get()}(G<uint>(obj + 0x1c).get());
    const uint s = CodeRef{G<uint>(0x060d009c).get()}(G<uint>(obj + 0x1c).get());
    G<uint>(record) = c;
    G<uint>(record + 4) = 0u - s;
    G<uint>(record + 8) = s;
    G<uint>(record + 12) = c;
    const uint x = G<uint>(obj).get();
    const uint z = G<uint>(obj + 8).get();
    G<uint>(record + 16) = 0u - f_06018b08((int)s, (int)z) - f_06018b08((int)c, (int)x);
    G<uint>(record + 20) = f_06018b08((int)s, (int)x) - f_06018b08((int)c, (int)z);
    record += 24;
    G<uint>(0x06041a04 + i * 4) = obj;
    table += 4;
  }
}

// Choose the callback at 0x060418dc: the word at 0x060d01f8, or the one at 0x060d0078 when 0x06006b80 is 0
static void finish_object_records_060198c8()
{
  G<uint>(0x060418dc) = G<uint>(0x060d01f8).get();
  if (G<int>(0x06006b80) == 0) {
    G<uint>(0x060418dc) = G<uint>(0x060d0078).get();
  }
}

// 0x060198c8: set up the object records unless 0x06006948 is set, choose the callback at 0x060418dc, then run
// 0x06019830 (the slots' callbacks)
void f_060198c8()
{
  if (G<int>(0x06006948) == 0) {
    fill_object_records_060198c8();
  }
  finish_object_records_060198c8();
  f_06019830();
}

// 0x06019986: as 0x060198c8 with the object records always set up, ending with 0x0601985e (the slots' second callbacks)
void f_06019986()
{
  fill_object_records_060198c8();
  finish_object_records_060198c8();
  f_0601985e();
}

// 0x06019a7a: a slot's movement step (slot of 0x60 bytes: position +0x18, angles +0x24, velocity +0x30, spin
// +0x3c, state +0x50). State 5 tests the object records at 0x06041944 for a hit and launches it (state 4); 4 flies
// with ground contact through the hooks at 0x060d01cc/01c8/01d0, 3 and 2 fall; the model is drawn when 0x0601b25c
// says so. The early exit (flag bit 31 from the contact hook in state 4) skips the closing hook at 0x060d00cc.
void f_06019a7a(int param_1)
{
  const uint s = uint(param_1);
  auto W = [s](uint off) -> decltype(G<int>(0u)) { return G<int>(s + off); };
  auto V = [](uint a) -> decltype(G<int>(0u)) { return G<int>(a); };
  auto hook = [](uint slot) { return CodeRef{G<uint>(slot).get()}; };
  const Ptr<int> pos = P<int>(s + 0x18);

  SatStack frame;
  Ptr<int> ground = frame.alloc<int>(3);   // filled by the hook at 0x060d01a0; [2] is tested
  Ptr<int> depth = frame.alloc<int>();     // contact depth from the hook at 0x060d01d0 (state 4)
  Ptr<uint> flags4 = frame.alloc<uint>();  // contact flags (state 4)
  Ptr<int> depth3 = frame.alloc<int>();    // contact depth (state 3, unused)
  Ptr<uint> flags3 = frame.alloc<uint>();  // contact flags (state 3)

  uint record = 0x06041944;
  hook(0x060d00c8)();
  hook(0x060d00e0)(pos.addr);
  hook(0x060d01a0)(ground.addr);
  const int g = ground[2];
  // (the state machine, the launch and the flight are UPDATE; the odd pass's redraw only draws the slot as the even
  // pass left it)
  const bool full = rate::full();
  if (full && W(0x50) == 1) {
    if (-0x40000 < g && g < 0x640001) {
      W(0x50) = 5;
    }
  } else if (full && W(0x50) == 5 && (g < -0x3ffff || 0x640000 < g)) {
    W(0x50) = 1;
  }
  if (1 < W(0x50)) {
    if (!full) {
      // (the odd pass's redraw: no step, the slot drawn below as it stands)
    } else if (W(0x50) == 5) {
      for (int i = 0; i < V(0x06041a24); ++i) {
        const uint cur = record;
        const Ptr<int> obj = P<int>(G<uint>(0x06041a04 + uint(i) * 4).get());
        record += 24;
        if (f_060180cc(pos, cur, obj) == 0) continue;
        if (G<short>(s + 0x5c) != 1) {
          G<short>(0x0604256c) = short(G<short>(0x0604256c) + 1);
          V(0x06042570) = V(0x06042570) - 1;
          G<short>(s + 0x5c) = 1;
        }
        V(0x060cd830) = obj[3];
        V(0x060cd834) = obj[4];
        V(0x060cd838) = obj[5];
        const uint len = hook(0x060d0150)(4, 4);  // r4 = r5 = 4 (the delay slot's mov r5,r4; Ghidra showed one)
        int t = int(f_06018b08(int(len), 0x7333));
        const int speed = 0xcccc + t;
        int pitch;
        if (speed < 0x26667) {
          t = int(f_06018b08(0x6666 + t, 0x1999));
          pitch = int(f_06018b08(0x1921f, 0x1999 + t));
        } else {
          pitch = 0x506c;
        }
        const uint up = hook(0x060d00a4)(uint(pitch), uint(speed));
        const uint fwd = hook(0x060d00a8)(uint(pitch), uint(speed));
        W(0x50) = 4;
        V(0x060cd834) = 0;
        V(0x060cd830) = pos[0] - obj[0];
        V(0x060cd838) = W(0x20) - obj[2];
        hook(0x060d0158)(4, 4, fwd);
        W(0x30) = V(0x060cd830);
        W(0x34) = V(0x060cd834);
        W(0x38) = V(0x060cd838);
        W(0x34) = int(up);
        const int sn = int(hook(0x060d009c)(uint(obj[7])));
        const int cs = int(hook(0x060d00a0)(uint(obj[7])));
        V(0x060cd83c) = -sn;
        V(0x060cd840) = 0;
        V(0x060cd844) = cs;
        W(0x3c) = int(f_06018b08(speed, 0x1999));
        const uint dot = f_06018c22(P<uint>(0x060cd830), P<uint>(0x060cd83c));
        W(0x40) = int(f_06018b08(0x1999, int(dot)));
        if (i == 0) {
          f_060254fe(0x34);
        }
      }
    } else if (W(0x50) == 4) {
      V(0x060cd830) = W(0x30);
      V(0x060cd834) = W(0x34);
      V(0x060cd838) = W(0x38);
      V(0x060cd848) = pos[0];
      V(0x060cd84c) = W(0x1c);
      V(0x060cd850) = W(0x20);
      int a = W(0x24);
      if (a < 0) a = -a;
      int oz = V(0x0603c6d8), ox = V(0x0603c6d0), oy = V(0x0603c6d4);
      if (a < 0x860a) {
        oz = V(0x0603c6cc);
        ox = V(0x0603c6c4);
        oy = V(0x0603c6c8);
      }
      V(0x060cd840) = V(0x060cd84c) + V(0x060cd834) + oy;
      V(0x060cd83c) = V(0x060cd848) + V(0x060cd830) + ox;
      V(0x060cd844) = V(0x060cd850) + V(0x060cd838) + oz;
      hook(0x060d01cc)(8, uint(W(0x54)));
      hook(0x060d01c8)(5, 6, 7, 8);
      hook(0x060d01d0)(8, depth.addr, flags4.addr, s + 0x54);
      if ((*flags4 & 0x80000000u) != 0) {
        W(8) = 0;
        return;
      }
      const int d = *depth;
      if (d < 1) {
        W(0x58) = d;
        V(0x060cd830) = V(0x060cd830) + V(0x0603c6e8);
        V(0x060cd834) = V(0x060cd834) + V(0x0603c6ec);
        V(0x060cd838) = V(0x060cd838) + V(0x0603c6f0);
        W(0x30) = V(0x060cd830);
        W(0x34) = V(0x060cd834);
        W(0x38) = V(0x060cd838);
        V(0x060cd848) = V(0x060cd848) + V(0x060cd830);
        V(0x060cd84c) = V(0x060cd84c) + V(0x060cd834);
        V(0x060cd850) = V(0x060cd850) + V(0x060cd838);
        W(0x18) = V(0x060cd848);
        W(0x1c) = V(0x060cd84c);
        W(0x20) = V(0x060cd850);
        V(0x060cd830) = W(0x24) + W(0x3c);
        V(0x060cd834) = W(0x28) + W(0x40);
        V(0x060cd838) = W(0x2c) + W(0x44);
        hook(0x060d0160)(4, 4);  // r4 = r5 = 4 (delay slot), as the two below
        W(0x24) = V(0x060cd830);
        W(0x28) = V(0x060cd834);
        W(0x2c) = V(0x060cd838);
      } else if ((*flags4 & 0x8000u) == 0) {
        // bounce: reflect the velocity on the contact normal at 0x060cd854 and damp it
        uint k = f_06018c22(P<uint>(0x060cd830), P<uint>(0x060cd854));
        k = f_06018b08(int(0xfffe0000u), int(k));
        V(0x060cd860) = int(f_06018b08(V(0x060cd854), int(k)));
        V(0x060cd864) = int(f_06018b08(V(0x060cd858), int(k)));
        V(0x060cd868) = int(f_06018b08(V(0x060cd85c), int(k)));
        V(0x060cd830) = V(0x060cd830) + V(0x060cd860);
        V(0x060cd834) = V(0x060cd834) + V(0x060cd864);
        V(0x060cd838) = V(0x060cd838) + V(0x060cd868);
        V(0x060cd830) = int(f_06018b08(V(0x060cd830), 0xb333));
        V(0x060cd834) = int(f_06018b08(V(0x060cd834), 0xb333));
        const int vz = int(f_06018b08(V(0x060cd838), 0xb333));
        V(0x060cd830) = V(0x060cd830) + V(0x0603c6dc);
        V(0x060cd834) = V(0x060cd834) + V(0x0603c6e0);
        V(0x060cd838) = vz + V(0x0603c6e4);
        W(0x30) = V(0x060cd830);
        W(0x34) = V(0x060cd834);
        W(0x38) = V(0x060cd838);
        if (W(0x34) < 0) {
          // came to rest: push out of the ground and settle
          W(0x50) = 5;
          V(0x060cd860) = int(f_06018b08(V(0x060cd854), d));
          V(0x060cd864) = int(f_06018b08(V(0x060cd858), d));
          V(0x060cd868) = int(f_06018b08(V(0x060cd85c), d));
          V(0x060cd83c) = V(0x060cd83c) + V(0x060cd860);
          V(0x060cd840) = V(0x060cd840) + V(0x060cd864);
          V(0x060cd844) = V(0x060cd844) + V(0x060cd868);
          W(0x18) = V(0x060cd83c);
          W(0x1c) = V(0x060cd840);
          W(0x20) = V(0x060cd844);
          W(0x30) = 0;
          W(0x34) = 0;
          W(0x38) = 0;
          int r = W(0x24);
          if (r < 0) r = -r;
          if (r < 0x860a) {
            W(0x24) = 0;
          } else {
            if (W(0x24) < 1) {
              W(0x24) = 0x1f6a7;
              W(0x28) = int(hook(0x060d00b0)(uint(0x3243f + W(0x28))));
            } else {
              W(0x24) = 0x1f6a7;
            }
            W(0x1c) = 0x4ccc + W(0x1c);
          }
        }
      } else {
        if (W(0x58) < -0x28000) {
          W(0x50) = 3;
        } else {
          uint k = f_06018c22(P<uint>(0x060cd830), P<uint>(0x060cd854));
          k = f_06018b08(int(0xfffe0000u), int(k));
          V(0x060cd860) = int(f_06018b08(V(0x060cd854), int(k)));
          V(0x060cd864) = int(f_06018b08(V(0x060cd858), int(k)));
          V(0x060cd868) = int(f_06018b08(V(0x060cd85c), int(k)));
          V(0x060cd830) = V(0x060cd830) + V(0x060cd860);
          V(0x060cd834) = V(0x060cd834) + V(0x060cd864);
          V(0x060cd838) = V(0x060cd838) + V(0x060cd868);
          W(0x30) = V(0x060cd830);
          W(0x34) = V(0x060cd834);
          W(0x38) = V(0x060cd838);
        }
        V(0x060cd848) = V(0x060cd848) + V(0x060cd830);
        V(0x060cd84c) = V(0x060cd84c) + V(0x060cd834);
        V(0x060cd850) = V(0x060cd850) + V(0x060cd838);
        W(0x18) = V(0x060cd848);
        W(0x1c) = V(0x060cd84c);
        W(0x20) = V(0x060cd850);
      }
    } else if (W(0x50) == 3) {
      V(0x060cd830) = W(0x30);
      V(0x060cd834) = W(0x34);
      V(0x060cd838) = W(0x38);
      V(0x060cd848) = pos[0];
      V(0x060cd84c) = W(0x1c);
      V(0x060cd850) = W(0x20);
      int a = W(0x24);
      if (a < 0) a = -a;
      int oz = V(0x0603c708), ox = V(0x0603c700), oy = V(0x0603c704);
      if (a < 0x860a) {
        oz = V(0x0603c6fc);
        ox = V(0x0603c6f4);
        oy = V(0x0603c6f8);
      }
      V(0x060cd840) = V(0x060cd84c) + V(0x060cd834) + oy;
      V(0x060cd83c) = V(0x060cd848) + V(0x060cd830) + ox;
      V(0x060cd844) = V(0x060cd850) + V(0x060cd838) + oz;
      hook(0x060d01cc)(8, uint(W(0x54)));
      hook(0x060d01c8)(5, 6, 7, 8);
      hook(0x060d01d0)(8, depth3.addr, flags3.addr, s + 0x54);
      if ((*flags3 & 0x80000000u) == 0) {
        if ((*flags3 & 0x8000u) == 0) {
          W(0x50) = 4;
        }
      } else {
        W(0x50) = 2;
      }
      V(0x060cd848) = W(0x30) + V(0x0603c70c);
      V(0x060cd84c) = W(0x34) + V(0x0603c710);
      V(0x060cd850) = W(0x38) + V(0x0603c714);
      V(0x060cd83c) = W(0x18) + V(0x060cd848);
      V(0x060cd840) = W(0x1c) + V(0x060cd84c);
      V(0x060cd844) = W(0x20) + V(0x060cd850);
      W(0x30) = V(0x060cd848);
      W(0x34) = V(0x060cd84c);
      W(0x38) = V(0x060cd850);
      W(0x18) = V(0x060cd83c);
      W(0x1c) = V(0x060cd840);
      W(0x20) = V(0x060cd844);
      V(0x060cd830) = W(0x24) + W(0x3c);
      V(0x060cd834) = W(0x28) + W(0x40);
      V(0x060cd838) = W(0x2c) + W(0x44);
      hook(0x060d0160)(4, 4);  // r4 = r5 = 4 (delay slot)
      W(0x24) = V(0x060cd830);
      W(0x28) = V(0x060cd834);
      W(0x2c) = V(0x060cd838);
    } else if (W(0x50) == 2) {
      V(0x060cd848) = W(0x30) + V(0x0603c718);
      V(0x060cd84c) = W(0x34) + V(0x0603c71c);
      V(0x060cd850) = W(0x38) + V(0x0603c720);
      V(0x060cd83c) = W(0x18) + V(0x060cd848);
      V(0x060cd840) = W(0x1c) + V(0x060cd84c);
      V(0x060cd844) = W(0x20) + V(0x060cd850);
      W(0x30) = V(0x060cd848);
      W(0x34) = V(0x060cd84c);
      W(0x38) = V(0x060cd850);
      W(0x18) = V(0x060cd83c);
      W(0x1c) = V(0x060cd840);
      W(0x20) = V(0x060cd844);
      V(0x060cd830) = W(0x24) + W(0x3c);
      V(0x060cd834) = W(0x28) + W(0x40);
      V(0x060cd838) = W(0x2c) + W(0x44);
      hook(0x060d0160)(4, 4);  // r4 = r5 = 4 (delay slot)
      W(0x24) = V(0x060cd830);
      W(0x28) = V(0x060cd834);
      W(0x2c) = V(0x060cd838);
      if (W(0x1c) < -0x50000) {
        W(8) = 0;
        W(0x50) = 0;
      }
    }
    if (f_0601b25c(G<uint>(s + 0x54) & 0xfffu) == 1) {
      hook(0x060d00ec)(uint(W(0x28)));
      hook(0x060d00e8)(uint(W(0x24)));
      hook(0x060d00e4)(0x18000u, 0x18000u, 0x18000u);
      hook(0x060418dc)(uint(W(0x48)), 0x400u);
    }
  }
  hook(0x060d00cc)();
}

}  // namespace spe::game
