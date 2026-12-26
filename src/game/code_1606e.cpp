// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x1606E000-0x1606EFFF, in address
// order (SH-2 addresses 0x0606E000-0x0606EFFF). The compiler runtime (16.16 multiply, variable shifts, memmove, memset,
// strncpy and the divide unit helpers) lives here.
#include "game/extras.h"
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x1606e1d8: 16.16 fixed-point multiply (the middle 32 bits of the 64-bit product); a result of -1 becomes 0
uint f_1606e1d8(int param_1, int param_2)
{
  long long product = (long long)param_2 * (long long)param_1;
  uint result = (uint)((int)((unsigned long long)product >> 32) << 16) | ((uint)product >> 16);
  if (result != 0xffffffff) {
    return result;
  }
  return 0;
}

// 0x1606e430: signed divide through the SH-2 divide unit: dividend (r1) / divisor (r0), returns the quotient
int f_1606e430(int divisor, int dividend)
{
  if (divisor == 0) {
    return 0;
  }
  if (divisor == -1) {
    return int(0u - uint(dividend));
  }
  return dividend / divisor;
}

// 0x1606e46c: signed divide through the SH-2 divide unit: dividend (r1) / divisor (r0), returns the remainder
int f_1606e46c(int divisor, int dividend)
{
  if (divisor == 0 || divisor == -1) {
    return 0;
  }
  return dividend % divisor;
}

// 0x1606e4a8: unsigned remainder by 32 division steps: dividend (r1) % divisor (r0); a zero divisor stores 0x44e at
// 0x0606e1d4 and gives 0
uint f_1606e4a8(uint divisor, uint dividend)
{
  if (divisor == 0) {
    G<undefined4>(0x0606e1d4) = 0x44e;
    return 0;
  }
  return dividend % divisor;
}

// 0x1606e56c: copy count bytes (a multiple of 4, at most 0x40) from src (r2) to dest (r1), a word at a time
void f_1606e56c(Ptr<undefined4> dest, Ptr<undefined4> src, int count)
{
  for (int i = 0; i < count / 4; i++) {
    dest[i] = src[i];
  }
}

// 0x1606e624: shift r0 left by r1 (0..31 shifts, 32 and above give 0, negative counts leave the value alone)
uint f_1606e624(uint value, int shift)
{
  if (shift < 0) {
    return value;
  }
  if (shift >= 32) {
    return 0;
  }
  return value << shift;
}

// 0x1606e6e4: arithmetic shift of r0 right by r1 (0..31 shifts, 32 and above give the sign, negative counts leave the
// value alone)
int f_1606e6e4(int value, int shift)
{
  if (shift < 0) {
    return value;
  }
  if (shift >= 32) {
    return value < 0 ? -1 : 0;
  }
  return value >> shift;
}

// 0x1606e8d2: arithmetic shift of r0 right by 10 (an entry into the shift-right-arithmetic chain)
int f_1606e8d2(int value)
{
  return value >> 10;
}

// 0x1606e928: memmove(dest, src, count); returns dest
Ptr<undefined1> f_1606e928(Ptr<undefined1> param_1, Ptr<undefined1> param_2, uint param_3)
{
  if (param_1 == param_2) {
    return param_1;
  }
  if (param_1 < param_2) {
    for (uint i = 0; i < param_3; i++) {
      param_1[i] = param_2[i];
    }
  }
  else {
    for (uint i = param_3; i != 0; i--) {
      param_1[i - 1] = param_2[i - 1];
    }
  }
  return param_1;
}

// 0x1606e96c: memset(dest, value, count); returns dest
Ptr<undefined1> f_1606e96c(Ptr<undefined1> param_1, undefined1 param_2, uint param_3)
{
  for (uint i = 0; i < param_3; i++) {
    param_1[i] = param_2;
  }
  return param_1;
}

// 0x1606e984: convert a double (high word, low word on the stack) to an int, truncating; out of range gives 0
int f_1606e984(uint high, uint low)
{
  int exponent = int(high >> 20 & 0x7ff) - 0x3ff;
  if (exponent < 0 || exponent > 0x53) {
    return 0;
  }
  uint result = high & 0xfffff | 0x100000;
  int shift = exponent - 0x14;
  if (shift < 0) {
    result >>= -shift;
  }
  else if (shift < 0x20) {
    if (shift > 0) {
      result = result << shift | low >> (32 - shift);
    }
  }
  else {
    result = low << (shift - 0x20);
  }
  if ((high & 0x80000000) != 0) {
    result = 0u - result;
  }
  return int(result);
}

// 0x1606ea10: convert an int to a double and store it (high word, low word) at out
void f_1606ea10(int value, Ptr<uint> out)
{
  uint high = 0;
  uint low = 0;
  if (value != 0) {
    bool negative = value < 0;
    uint v = negative ? 0u - uint(value) : uint(value);
    int exponent = 0x41e;
    while ((v & 0x80000000) == 0) {
      v <<= 1;
      exponent--;
    }
    low = v << 21;
    high = (v & 0x7fffffff) >> 11 | uint(exponent) << 20 & 0x7fffffff | (negative ? 0x80000000u : 0u);
  }
  out[0] = high;
  out[1] = low;
}

// 0x1606eb08: double multiply by the SH-2 soft-float routine: a = a_hi:a_lo (r4:r5), b = b_hi:b_lo (r6:r7), the
// product's high and low word stored at out (a stack argument on the SH-2). Round to nearest even; NaN is the quiet-less
// pattern 0x7ff00000:1, an exponent below -53 gives a signed zero, denormals round once with a sticky bit
void f_1606eb08(uint a_hi, uint a_lo, uint b_hi, uint b_lo, Ptr<uint> out)
{
  const uint sign = (a_hi ^ b_hi) & 0x80000000u;
  int ea = int((a_hi >> 20) & 0x7ff);
  int eb = int((b_hi >> 20) & 0x7ff);
  uint ah = a_hi & 0xfffff;
  uint al = a_lo;
  uint bh = b_hi & 0xfffff;
  uint bl = b_lo;
  const bool a_mant = (ah | al) != 0;
  const bool b_mant = (bh | bl) != 0;
  const uint infinity = (0x7ffu << 20) | sign;
  const auto finish = [&](uint high, uint low) {
    out[0] = high;
    out[1] = low;
  };

  if (ea == 0x7ff) {
    if (a_mant || (eb == 0x7ff && b_mant) || (eb == 0 && !b_mant)) {
      finish(0x7ff00000u, 1);
    }
    else {
      finish(infinity, 0);
    }
    return;
  }
  if (eb == 0x7ff) {
    if (b_mant || (ea == 0 && !a_mant)) {
      finish(0x7ff00000u, 1);
    }
    else {
      finish(infinity, 0);
    }
    return;
  }
  if (ea == 0) {
    if (!a_mant) {
      finish(sign, 0);
      return;
    }
    ah = (ah << 1) | (al >> 31);
    al <<= 1;
    while (ah < 0x100000) {
      ah = (ah << 1) | (al >> 31);
      al <<= 1;
      ea--;
    }
  }
  if (eb == 0) {
    if (!b_mant) {
      finish(sign, 0);
      return;
    }
    bh = (bh << 1) | (bl >> 31);
    bl <<= 1;
    while (bh < 0x100000) {
      bh = (bh << 1) | (bl >> 31);
      bl <<= 1;
      eb--;
    }
  }
  int e = ea + eb - 0x3ff;
  if (e >= 0x7ff) {
    finish(infinity, 0);
    return;
  }
  if (e < -53) {
    finish(sign, 0);
    return;
  }

  // 106-bit product of the two 53-bit mantissas in four words (r9 r1 r0 r3)
  ah |= 0x100000;
  bh |= 0x100000;
  const uint64_t p00 = uint64_t(al) * bl;
  const uint64_t p11 = uint64_t(ah) * bh;
  const uint64_t p10 = uint64_t(ah) * bl;
  const uint64_t p01 = uint64_t(al) * bh;
  uint w3 = uint(p00);
  uint64_t t = uint64_t(uint(p10)) + uint(p00 >> 32);
  uint m1 = uint(t);
  t = uint64_t(uint(p01 >> 32)) + uint(p10 >> 32) + (t >> 32);
  uint m2 = uint(t);
  t = uint64_t(uint(p01)) + m1 + (t >> 32);
  uint w0 = uint(t);
  t = uint64_t(uint(p11)) + m2 + (t >> 32);
  uint w1 = uint(t);
  uint w9 = uint(uint64_t(uint(p11 >> 32)) + (t >> 32));
  if (w3 != 0) {
    w0 |= 1;
  }
  // keep the product shifted right by 17 in the three words (w1 w0 w3)
  const uint s3 = (w0 << 16) | (w3 >> 16);
  const uint s0 = (w1 << 16) | (w0 >> 16);
  const uint s1 = (w9 << 16) | (w1 >> 16);
  uint r1 = s1;
  uint r0 = s0;
  uint r3 = s3;
  const auto shift_right = [&]() {
    const uint carry1 = r1 & 1;
    const uint carry0 = r0 & 1;
    r1 >>= 1;
    r0 = (r0 >> 1) | (carry1 << 31);
    r3 = (r3 >> 1) | (carry0 << 31);
  };
  shift_right();
  if (r1 & 0x01000000u) {
    shift_right();
    e++;
    if (e == 0x7ff) {
      finish(infinity, 0);
      return;
    }
  }
  if (r3 != 0) {
    r0 |= 1;
  }
  const auto round_up = [&]() {
    if ((r0 & 4) != 0 && (r0 & 0xb) != 0) {
      const uint64_t sum = uint64_t(r0) + 8;
      r0 = uint(sum);
      r1 += uint(sum >> 32);
      return true;
    }
    return false;
  };
  if (e > 0) {
    if (round_up() && r1 >= 0x01000000u) {
      r0 = (r0 >> 1) | (r1 << 31);
      r1 >>= 1;
      e++;
    }
  }
  else {
    for (int n = 1 - e; n != 0; n--) {
      const uint out1 = r1 & 1;
      const uint out0 = r0 & 1;
      r1 >>= 1;
      r0 = ((r0 >> 1) | (out1 << 31)) | out0;
    }
    e = 0;
    if (round_up() && r1 >= 0x00800000u) {
      e = 1;
    }
  }
  r0 = (r0 >> 3) | (r1 << 29);
  r1 >>= 3;
  finish(((r1 & 0xfffff) | (uint(e) << 20)) & 0x7fffffffu | sign, r0);
}

// 0x1606ec88: strncpy(dest, src, count): copies up to the terminator, pads with zeros; returns dest
Ptr<char> f_1606ec88(Ptr<char> param_1, Ptr<char> param_2, uint param_3)
{
  uint n = 0;
  Ptr<char> dst = param_1;
  for (; n < param_3 && *param_2 != '\0'; param_2 = param_2 + 1) {
    n++;
    *dst = *param_2;
    dst = dst + 1;
  }
  for (; n < param_3; n++) {
    *dst = '\0';
    dst = dst + 1;
  }
  return param_1;
}

// 0x1606ed7c: one field of the scene step: reset the pad words (first field) or derive them with auto-repeat, then run
// the scene routine chosen by the index at 0x06006210 (table at 0x06075da4; a null entry restarts the index at 0)
void f_1606ed7c()
{
  if (G<uint>(0x06006210) == 0) {
    f_1606edc2();
  } else {
    f_1606ee06();
    if (rate::full()) G<int>(0x060778b0) = G<int>(0x060778b0) + 2;  // (the blink count per tick, game/rate.h)
  }
  uint routine = G<uint>(0x06075da4 + (G<uint>(0x06006210) & 0xf) * 4);
  if (routine == 0) {
    G<uint>(0x06006210) = 0;
  } else {
    CodeRef{routine}();
  }
}

// 0x1606edc2: reset the pad words (0x06077404..0x06077416) to their button masks
void f_1606edc2()
{
  G<undefined2>(0x06077404) = 0;
  G<undefined2>(0x06077888) = 0xffff;
  G<undefined2>(0x06077406) = 0xe00;
  G<undefined2>(0x06077408) = 0x100;
  G<undefined2>(0x0607740a) = 0x1000;
  G<undefined2>(0x0607740c) = 0x2000;
  G<undefined2>(0x06077410) = 0x4000;
  G<undefined2>(0x0607740e) = 0x8000;
  G<undefined2>(0x06077414) = 8;
  G<undefined2>(0x06077412) = 0x80;
  G<undefined2>(0x06077416) = 0xf000;
}

// 0x1606ee06: derive this field's pad press word (0x06077404) from the held and pressed words, with auto-repeat: while
// the held buttons stay the same for 7 fields the held ones count as pressed again
void f_1606ee06()
{
  if (!rate::full()) {  // (the odd pass at 60: no pads read, no presses; the repeat counts per tick, game/rate.h)
    G<ushort>(0x06077404) = 0;
    return;
  }
  G<ushort>(0x06077404) = G<ushort>(0x06006614);
  if ((G<ushort>(0x06077416) & G<ushort>(0x06006614)) == 0) {
    if ((G<ushort>(0x06006610) & G<ushort>(0x06077416)) == (G<ushort>(0x06077888) & G<ushort>(0x06077416))) {
      G<int>(0x06077884) = G<int>(0x06077884) + 1;
      if (6 < G<int>(0x06077884)) {
        G<int>(0x06077884) = 0;
        G<ushort>(0x06077404) = G<ushort>(0x06006614) | (G<ushort>(0x06077416) & G<ushort>(0x06006610));
      }
    }
  }
  else {
    G<int>(0x06077884) = 0;
  }
  G<ushort>(0x06077888) = G<ushort>(0x06006610);
}

// 0x1606eeb4: one step of the scene's set-up: the pad, the scene routines, the scene reset, then the next step
void f_1606eeb4()
{
  f_16071a62(0);
  G<undefined4>(0x060065c4) = 0;
  f_1606eefa();
  CodeRef{G<uint>(0x06006018)}(1);
  CodeRef{G<uint>(0x06006000)}();
  f_1606ef8c();
  f_16070ce0(0);
  f_16070d32();
  CodeRef{G<uint>(0x06006060)}();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x1606eefa: set up eight 0x58 x 0x40 regions: four sizes (4, 8, 0x10, 0x20) at each of two offsets (0, 0x40)
void f_1606eefa()
{
  f_1607170e(4, 0, 0, 0x58, 0x40);
  f_1607170e(8, 0, 0, 0x58, 0x40);
  f_1607170e(0x10, 0, 0, 0x58, 0x40);
  f_1607170e(0x20, 0, 0, 0x58, 0x40);
  f_1607170e(4, 0, 0x40, 0x58, 0x40);
  f_1607170e(8, 0, 0x40, 0x58, 0x40);
  f_1607170e(0x10, 0, 0x40, 0x58, 0x40);
  f_1607170e(0x20, 0, 0x40, 0x58, 0x40);
}

// 0x1606ef8c: reset the scene's state (offsets, flags, the digit and mode bytes), enabling the choice flags from the
// game mode bytes
void f_1606ef8c()
{
  G<undefined4>(0x06077918) = 0xfffffe01;
  G<undefined4>(0x0600621c) = 0;
  G<undefined4>(0x06006214) = 0;
  G<uint>(0x0600620c) = G<uint>(0x0600620c) & 7;
  f_1606f05a();
  G<undefined4>(0x0607788c) = 0;
  G<undefined1>(0x06077894) = 0;
  if (G<char>(0x06004e5b) == '\x01' && (G<char>(0x06004e39) == '\0' || G<char>(0x06004e39) == '\a') &&
      2 < extras::unlock_arcade() && 2 < extras::unlock_saturn()) {
    G<undefined1>(0x06077894) = 1;
  }
  G<undefined1>(0x06077895) = 0;
  G<undefined4>(0x06077890) = 0;
  f_16071794(0);
  G<undefined1>(0x0607789c) = 0;
  G<undefined1>(0x0607789d) = 0;
  G<undefined1>(0x0607789e) = 0;
  G<undefined1>(0x0607789f) = 0;
  G<undefined1>(0x060778a0) = 0;
  if (G<char>(0x06004e39) != '\x04' && G<char>(0x06004e39) != '\x05' && G<char>(0x06004e39) != '\x06' &&
      G<char>(0x06004e5b) == '\x01' && 1 < extras::unlock_saturn()) {
    G<undefined1>(0x060778a0) = 1;
  }
  G<undefined1>(0x060778a1) = 0;
  G<undefined1>(0x060778a2) = 0;
  G<undefined1>(0x060778a3) = 0;
  G<undefined1>(0x060778a4) = 0;
  G<undefined1>(0x06006bac) = 0xff;
  G<undefined4>(0x06006b80) = 0;
  G<undefined4>(0x06006b84) = 0;
}

}  // namespace spe::game
