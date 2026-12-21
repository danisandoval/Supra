// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06063000-0x06063FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06063b54: the SH-2 divider's quotient dividend / divisor (r0 = divisor, r1 = dividend; DVSR, DVCR = 0, DVDNT,
// then DVDNTL with interrupts masked), as 1.BIN's 0x06018D60.
int f_06063b54(int divisor, int dividend)
{
  return f_06018d60(divisor, dividend);
}

// 0x06063b90: the compiler's unsigned quotient dividend / divisor (r0 = divisor, r1 = dividend; div0u and 32 div1
// steps); a zero divisor stores 0x44E at 0x060638F8 and returns 0.
uint f_06063b90(uint divisor, uint dividend)
{
  if (divisor == 0) {
    G<uint>(0x060638f8) = 0x44e;
    return 0;
  }
  return dividend / divisor;
}

// 0x06063c38: the SH-2 divider's remainder dividend % divisor (as 0x06063B54 but reading DVDNTH; the remainder has
// the dividend's sign).
int f_06063c38(int divisor, int dividend)
{
  if (divisor == 0 || divisor == -1) return 0;
  return dividend % divisor;
}

// 0x06063c74: the compiler's unsigned remainder dividend % divisor (r0 = divisor, r1 = dividend; div0u and 32 div1
// steps); a zero divisor stores 0x44E at 0x060638F8 and returns 0.
uint f_06063c74(uint divisor, uint dividend)
{
  if (divisor == 0) {
    G<uint>(0x060638f8) = 0x44e;
    return 0;
  }
  return dividend % divisor;
}

// 0x060638fc: 16.16 product of a and b (the middle 32 bits of the 64-bit product, as dmuls.l and xtrct); the result
// 0xFFFFFFFF becomes 0.
uint f_060638fc(int a, int b)
{
  const std::int64_t product = (std::int64_t)a * (std::int64_t)b;
  const uint result = (uint)((std::uint64_t)product >> 16);
  return result == 0xffffffffu ? 0u : result;
}

// 0x06063988: a / b in 16.16 on the SH-2 divide unit in 64/32 mode: the dividend is a << 16 as a 64-bit value (DVDNTH =
// the sign-extended upper half of a, DVDNTL = a << 16), the divisor DVSR = b; returns DVDNTL, which saturates on
// overflow or divide by zero.
int f_06063988(int a, int b)
{
  const std::int64_t n = (std::int64_t)a << 16;
  if (b == 0) return n < 0 ? INT32_MIN : INT32_MAX;
  const std::int64_t q = n / b;
  if (q > INT32_MAX) return INT32_MAX;
  if (q < INT32_MIN) return INT32_MIN;
  return (int)q;
}

// 0x06063d2c: copy r0 bytes (a multiple of 4, at most 0x40) from the address in r2 to the address in r1, a word at a
// time (the SH-2 jumps into an unrolled run of word moves).
void f_06063d2c(uint count, uint dst, uint src)
{
  for (uint i = 0; i < count; i += 4) mem().w32(dst + i, mem().r32(src + i));
}

// 0x06063d38: the same copy as 0x06063D2C (count in r0, destination r1, source r2), with other scratch registers.
void f_06063d38(uint count, uint dst, uint src)
{
  for (uint i = 0; i < count; i += 4) mem().w32(dst + i, mem().r32(src + i));
}

// 0x06063dd0: copy r0 bytes (a multiple of 4) from the address in r2 to the address in r1, a word at a time (up to
// 0x40 bytes by an unrolled run of word moves, more by a loop of two words).
void f_06063dd0(uint count, uint dst, uint src)
{
  for (uint i = 0; i + 4 <= count; i += 4) mem().w32(dst + i, mem().r32(src + i));
}

// 0x06063eb0: r0 shifted left by r1 (a negative count leaves it, a count of 32 or more gives 0). The SH-2 does it
// with a jump table into a cascade of single shifts.
uint f_06063eb0(uint value, uint shift)
{
  const int s = int(shift);
  if (s < 0) return value;
  if (s >= 32) return 0;
  return value << s;
}

// 0x06063f70: r0 shifted right arithmetically by r1 (a negative count leaves it, a count of 32 or more gives the
// sign). The SH-2 does it with a jump table into a cascade of single shifts.
uint f_06063f70(uint value, uint shift)
{
  const int s = int(shift);
  if (s < 0) return value;
  if (s >= 32) return int(value) < 0 ? 0xffffffffu : 0u;
  return uint(int(value) >> s);
}

}  // namespace spe::game
