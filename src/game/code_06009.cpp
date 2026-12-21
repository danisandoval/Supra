// Ported from the decompiled main program (docs/porting.md): functions at 0x06009000-0x06009FFF, in address order.
// Compiler runtime (shifts, copies, int to float).
#include "game/functions.h"
#include "game/port.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>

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

// 0x06009000: 0.BIN's entry (the BIOS jumps here after the boot load): its crt0, a word cleared, then the system
// start 0x0600B060, which loads and enters 1.BIN and never returns.
void f_06009000()
{
  f_06009026();
  G<int>(0x06014aac) = 0;
  f_0600b060();
  for (;;) wait_field();
}

// 0x06009026: crt0: two BSS ranges cleared and two data ranges copied, bounds from the literal pool (0.BIN's own:
// BSS 0x06014AB0-0x06017D60, the copies empty).
void f_06009026()
{
  for (uint a = G<uint>(0x060146e0); a < G<uint>(0x060146e4); ++a) mem().w8(a, 0);
  for (uint d = G<uint>(0x060146d8), s = G<uint>(0x060146d4); d < G<uint>(0x060146dc); ++d, ++s) mem().w8(d, mem().r8(s));
  for (uint a = G<uint>(0x060144b8); a < G<uint>(0x060144bc); ++a) mem().w8(a, 0);
  for (uint d = G<uint>(0x060144b0), s = G<uint>(0x060144ac); d < G<uint>(0x060144b4); ++d, ++s) mem().w8(d, mem().r8(s));
}

// 0x060090d4: r0 shifted left by r1 (a negative count leaves it, a count of 32 or more gives 0); the SH-2 does it with
// a jump table into a cascade of single shifts
uint f_060090d4(uint value, int shift)
{
  if (shift < 0) return value;
  if (shift >= 32) return 0;
  return value << shift;
}

// 0x06009174: memset(dst, value, n); returns dst
Ptr<undefined1> f_06009174(Ptr<undefined1> dst, undefined1 value, uint n)
{
  for (uint i = 0; i < n; ++i) mem().w8(dst.addr + i, std::uint8_t(value));
  return dst;
}

// 0x060091e4: single-precision divide: r1 (dividend) / r0 (divisor). A NaN or infinity-by-infinity or 0/0 gives
// 0x7f800001 (no sign); an infinity or x/0 takes the quotient's sign; a quotient that underflows to less than half the
// smallest denormal is a signed zero. Every other quotient is rounded to nearest even as IEEE does (denormal operands
// are normalised first by the routine, which the native division does too).
uint f_060091e4(uint divisor, uint dividend)
{
  const uint sign = ((dividend ^ divisor) >> 31) << 31;
  const uint ea = (dividend >> 23) & 0xff;
  const uint eb = (divisor >> 23) & 0xff;
  const bool fa = (dividend << 9) != 0;
  const bool fb = (divisor << 9) != 0;
  const uint nan = 0x7f800001;
  const uint inf = sign | 0x7f800000;
  if (ea == 0xff) {
    if (fa) return nan;
    return eb != 0xff ? inf : nan;
  }
  if (eb == 0xff) return fb ? nan : sign;
  if (ea == 0 && !fa) return (eb != 0 || fb) ? sign : nan;
  if (eb == 0 && !fb) return inf;
  const float q = std::bit_cast<float>(dividend) / std::bit_cast<float>(divisor);
  return (std::bit_cast<uint>(q) & 0x7fffffffu) | sign;
}

// 0x06009324: convert the signed integer in r0 to an IEEE single (round to nearest even); 0 gives 0
uint f_06009324(uint value)
{
  return std::bit_cast<uint>(float(int(value)));
}

// 0x0600937c: the single in r0 truncated to a 32-bit integer. 0 below 1.0 and from 2^55 up; otherwise the integer part
// (kept to its low 32 bits) with the sign applied.
int f_0600937c(uint value)
{
  const int e = int((value >> 23) & 0xff) - 127;
  if (e < 0 || e > 54) return 0;
  uint m = 0x80000000u | ((value & 0x7fffffu) << 8);  // the mantissa with its hidden bit at bit 31
  const int s = e - 31;
  if (s > 0) m <<= s;
  else if (s < 0) m >>= -s;
  if ((value & 0x80000000u) != 0) m = 0u - m;
  return int(m);
}

// 0x060093d4: signed 32-bit divide on the SH-2 divide unit: r1 (dividend) / r0 (divisor); returns the quotient
// (DVDNTL; overflow and divide by zero saturate, as the unit does with its interrupt off)
int f_060093d4(int divisor, int dividend)
{
  if (divisor == 0) return dividend < 0 ? INT32_MIN : INT32_MAX;
  if (divisor == -1) return dividend == INT32_MIN ? INT32_MAX : -dividend;
  return dividend / divisor;
}

// 0x06009410: copy r0 bytes (a multiple of 4, at most 0x40) from the address in r2 to the address in r1, a word at a time
void f_06009410(uint count, uint dst, uint src)
{
  for (uint i = 0; i < count; i += 4) mem().w32(dst + i, mem().r32(src + i));
}

// 0x060094b4: copies r0 bytes from the address in r2 to the address in r1 (a count of 0 copies nothing)
void f_060094b4(uint count, uint dst, uint src)
{
  for (uint i = 0; i < count; ++i) mem().w8(dst + i, mem().r8(src + i));
}

// The library's double math functions (cos 0x060094EC, sqrt 0x06009E98) work in its own extended format (unpack
// 0x06009FD0, the function 0x0600A38C / 0x0600A0C4, pack 0x0600A1F8, with some 40 helpers that pass 96-bit operands on
// the stack). Their one user is the ADX decoder's coefficient set-up 0x06010FD0 (sqrt 2 - cos(2 pi f / rate), ...),
// which truncates the results to 16-bit coefficients. The port computes the two functions natively in IEEE double
// (stand-ins: src/game/remaining.tsv), and keeps the wrapper's error code. sqrt is correctly rounded either way; cos
// may differ from the library's in the last bit, which moves a coefficient only on an exact integer boundary.
static uint64_t double_bits(uint hi, uint lo)
{
  return (uint64_t(hi) << 32) | lo;
}

static void put_double(Ptr<uint> result, double v)
{
  const uint64_t b = std::bit_cast<uint64_t>(v);
  result[0] = uint(b >> 32);
  result[1] = uint(b);
}

// 0x060094ec: cos of a double (the result address, then its high and low word, on the stack). A result with an
// all-ones exponent sets the error code at 0x06014AAC: 0x44c for an infinity, 0x44d for a NaN.
void f_060094ec(Ptr<uint> dest, uint hi, uint lo)
{
  SatStack frame;
  Ptr<uint> result = frame.alloc<uint>(2);
  put_double(result, std::cos(std::bit_cast<double>(double_bits(hi, lo))));
  if ((result[0] & 0x7ff00000) == 0x7ff00000) {
    G<int>(0x06014aac) = ((result[0] & 0xfffff) == 0 && result[1] == 0) ? 0x44c : 0x44d;
  }
  dest[0] = result[0];
  dest[1] = result[1];
}

// 0x0600957c: memcmp(a, b, n): 0 when n is 0 or all bytes are equal, else the difference of the first differing bytes
int f_0600957c(Ptr<char> a, Ptr<char> b, uint n)
{
  for (uint i = 0; i < n; ++i) {
    const uint ca = mem().r8(a.addr + i);
    const uint cb = mem().r8(b.addr + i);
    if (ca != cb) return int(ca - cb);
  }
  return 0;
}

// 0x060095b0: memmove(dst, src, n), byte by byte; overlapping ranges are copied in the safe direction; returns dst
Ptr<undefined1> f_060095b0(Ptr<undefined1> dst, Ptr<undefined1> src, uint n)
{
  if (dst == src) return dst;
  if (dst < src) {
    for (uint i = 0; i < n; ++i) mem().w8(dst.addr + i, mem().r8(src.addr + i));
  } else {
    for (uint i = n; i-- > 0;) mem().w8(dst.addr + i, mem().r8(src.addr + i));
  }
  return dst;
}

// 0x0600960c: double subtract: the second double minus the first. The stack holds the result address, then the two
// doubles (high, low); the routine flips the sign of the first and joins the add at 0x060096c4.
void f_0600960c(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo)
{
  f_060096c4(dest, a_hi ^ 0x80000000, a_lo, b_hi, b_lo);
}

// 0x060096c4: double add. The stack holds the result address, then the two doubles (high, low); dest gets the sum's
// high word, then its low word. A NaN operand or infinity minus infinity gives 0x7ff00000:1 (no sign); an infinity
// with anything else, or an overflow, gives an infinity of the larger operand's sign; zero plus zero is -0 only when
// both are -0, and a sum of exact opposites is +0. Every other sum is rounded to nearest even as IEEE does (denormals
// included, as the routine normalises and denormalises them), so the native addition stands in for the routine.
void f_060096c4(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo)
{
  const double a = as_double(a_hi, a_lo);
  const double b = as_double(b_hi, b_lo);
  const double sum = a + b;
  uint hi;
  uint lo;
  if (std::isnan(sum)) {  // a NaN operand, or inf - inf
    hi = 0x7ff00000;
    lo = 1;
  } else {
    const std::uint64_t bits = as_bits(sum);
    hi = uint(bits >> 32);
    lo = uint(bits);
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x06009a10: double divide. The stack holds the result address, then the divisor (high, low) and the dividend (high,
// low); dest gets the quotient's high word, then its low word. A NaN, infinity/infinity or 0/0 gives 0x7ff00000:1 (no
// sign), an infinity or x/0 an infinity with the quotient's sign, an operand that is infinite under a finite one or zero
// over a finite value a signed zero, and an exponent below -52 a signed zero. Other quotients round to nearest even
// as IEEE does.
void f_06009a10(Ptr<uint> dest, uint d_hi, uint d_lo, uint n_hi, uint n_lo)
{
  const uint sign = (n_hi ^ d_hi) >> 31;
  int ea = int((n_hi >> 20) & 0x7ff);
  int eb = int((d_hi >> 20) & 0x7ff);
  const bool a_mant = ((n_hi & 0xfffff) | n_lo) != 0;
  const bool b_mant = ((d_hi & 0xfffff) | d_lo) != 0;
  uint hi = 0;
  uint lo = 0;
  auto nan = [&] { hi = 0x7ff00000; lo = 1; };
  auto inf = [&] { hi = 0x7ff00000 | (sign << 31); lo = 0; };
  auto zero = [&] { hi = sign << 31; lo = 0; };
  // A denormal operand is shifted up until its hidden bit is in place, the exponent lowered with it.
  auto normalise = [](uint mant_hi, uint mant_lo, int& e) {
    std::uint64_t m = (std::uint64_t(mant_hi & 0xfffff) << 32) | mant_lo;
    m <<= 1;
    while (m < (std::uint64_t(0x100000) << 32)) {
      m <<= 1;
      --e;
    }
  };
  bool special = true;
  if (ea == 0x7ff) {
    if (a_mant) nan();
    else if (eb != 0x7ff) inf();
    else nan();
  } else if (eb == 0x7ff) {
    if (b_mant) nan();
    else zero();
  } else if (ea == 0 && !a_mant) {
    if (eb != 0 || b_mant) zero();
    else nan();
  } else if (eb == 0 && !b_mant) {
    inf();
  } else {
    special = false;
    if (ea == 0) normalise(n_hi, n_lo, ea);
    if (eb == 0) normalise(d_hi, d_lo, eb);
  }
  if (!special) {
    const int e = ea - eb + 0x3ff;
    if (e < -52) {
      zero();
    } else {
      const std::uint64_t bits = as_bits(as_double(n_hi, n_lo) / as_double(d_hi, d_lo));
      hi = uint(bits >> 32);
      lo = uint(bits);
    }
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x06009b84: a double (high and low word on the stack) truncated to a 32-bit integer. The value is 0 below 1.0 and
// from 2^84 up; otherwise the integer part, kept to its low 32 bits, with the sign applied.
int f_06009b84(uint hi, uint lo)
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

// 0x06009c10: the signed integer value converted to a double; the high word goes to dest[0], the low word to dest[1]
void f_06009c10(int value, Ptr<uint> dest)
{
  uint hi = 0;
  uint lo = 0;
  if (value != 0) {
    const bool negative = value < 0;
    uint m = negative ? 0u - uint(value) : uint(value);
    int exponent = 0x41f;
    bool top;
    do {  // shift until the top bit (the hidden bit) has been shifted out
      top = (m & 0x80000000u) != 0;
      m <<= 1;
      --exponent;
    } while (!top);
    lo = m << 20;
    hi = (m >> 12) | (uint(exponent) << 20) | (negative ? 0x80000000u : 0u);
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x06009d08: double multiply. The stack holds the result address, then the two doubles (high, low); dest gets the
// product's high word, then its low word. A NaN, or infinity times zero, gives 0x7ff00000:1 (no sign); an infinity
// otherwise, or an exponent of 0x7ff or more, an infinity with the product's sign; a zero operand or an exponent
// (denormal operands normalised first) below -53 a signed zero. Other products are rounded to nearest even as IEEE does.
void f_06009d08(Ptr<uint> dest, uint a_hi, uint a_lo, uint b_hi, uint b_lo)
{
  const uint sign = (a_hi ^ b_hi) >> 31;
  int ea = int((a_hi >> 20) & 0x7ff);
  int eb = int((b_hi >> 20) & 0x7ff);
  const bool a_mant = ((a_hi & 0xfffff) | a_lo) != 0;
  const bool b_mant = ((b_hi & 0xfffff) | b_lo) != 0;
  uint hi = 0;
  uint lo = 0;
  auto nan = [&] { hi = 0x7ff00000; lo = 1; };
  auto inf = [&] { hi = 0x7ff00000 | (sign << 31); lo = 0; };
  auto zero = [&] { hi = sign << 31; lo = 0; };
  // A denormal operand is shifted up until its hidden bit is in place, the exponent lowered with it.
  auto normalise = [](uint mant_hi, uint mant_lo, int& e) {
    std::uint64_t m = (std::uint64_t(mant_hi & 0xfffff) << 32) | mant_lo;
    m <<= 1;
    while (m < (std::uint64_t(0x100000) << 32)) {
      m <<= 1;
      --e;
    }
  };
  if (ea == 0x7ff) {
    if (a_mant) nan();
    else if (eb == 0x7ff) { if (b_mant) nan(); else inf(); }
    else if (eb != 0 || b_mant) inf();
    else nan();
  } else if (eb == 0x7ff) {
    if (b_mant) nan();
    else if (ea != 0 || a_mant) inf();
    else nan();
  } else if ((ea == 0 && !a_mant) || (eb == 0 && !b_mant)) {
    zero();
  } else {
    if (ea == 0) normalise(a_hi, a_lo, ea);
    if (eb == 0) normalise(b_hi, b_lo, eb);
    const int e = ea + eb - 0x3ff;
    if (e > 0x7fe) {
      inf();
    } else if (e <= -0x36) {
      zero();
    } else {
      const std::uint64_t bits = as_bits(as_double(a_hi, a_lo) * as_double(b_hi, b_lo));
      hi = uint(bits >> 32);
      lo = uint(bits);
    }
  }
  dest[0] = hi;
  dest[1] = lo;
}

// 0x06009e78: a double (high and low word on the stack after the result address) negated: the sign bit flipped
void f_06009e78(Ptr<uint> dest, uint hi, uint lo)
{
  dest[0] = hi ^ 0x80000000u;
  dest[1] = lo;
}

// 0x06009e98: sqrt of a double (the result address, then its high and low word, on the stack; native, see 0x060094EC
// above). A result with an all-ones exponent sets the error code at 0x06014AAC: 0x44c for an infinity, 0x44d for a NaN.
void f_06009e98(Ptr<uint> dest, uint hi, uint lo)
{
  SatStack frame;
  Ptr<uint> result = frame.alloc<uint>(2);
  put_double(result, std::sqrt(std::bit_cast<double>(double_bits(hi, lo))));
  if ((result[0] & 0x7ff00000) == 0x7ff00000) {
    G<int>(0x06014aac) = ((result[0] & 0xfffff) == 0 && result[1] == 0) ? 0x44c : 0x44d;
  }
  dest[0] = result[0];
  dest[1] = result[1];
}

// 0x06009f28: unsigned 32-bit divide, r1 / r0 (DIV0U, then 32 x ROTCL + DIV1 with r2 = 0). A divisor of 0 stores 0x44e
// at 0x06014aac and returns 0.
uint f_06009f28(uint divisor, uint dividend)
{
  if (divisor == 0) {
    G<uint>(0x06014aac) = 0x44e;
    return 0;
  }
  // DIV1 with M = 0 (DIV0U), stepped exactly as the hardware does, so a divisor with bit 31 set gives the same result
  uint quotient = dividend;  // r1
  uint remainder = 0;        // r2
  uint q = 0;
  uint t = 0;
  for (int i = 0; i < 32; ++i) {
    const uint carry = quotient >> 31;  // ROTCL r1: T enters at the bottom, bit 31 becomes T
    quotient = (quotient << 1) | t;
    t = carry;
    // DIV1 r0,r2 (M = 0): the previous Q picks subtract or add; the new Q starts as bit 31 of r2; the new T is (Q == 0)
    const uint old_q = q;
    q = remainder >> 31;
    remainder = (remainder << 1) | t;
    const uint shifted = remainder;
    remainder = old_q == 0 ? remainder - divisor : remainder + divisor;
    const uint tmp1 = old_q == 0 ? (remainder > shifted ? 1u : 0u) : (remainder < shifted ? 1u : 0u);
    q = q == 0 ? tmp1 : (tmp1 == 0 ? 1u : 0u);
    t = q == 0 ? 1u : 0u;
  }
  return (quotient << 1) | t;  // the last ROTCL r1
}

// 0x06009fd0: a double (high and low word on the stack after the result address) unpacked to the library's extended
// form: dest[0] the sign in bit 31 and the 16-bit biased exponent (0x7fff for an infinity or NaN, 0x8001 for a zero),
// dest[1..2] the 64-bit mantissa with its top bit set (all ones for a NaN, which also loses its sign).
void f_06009fd0(Ptr<uint> dest, uint hi, uint lo)
{
  uint sign = hi;
  int e = int((hi >> 20) & 0x7ff);
  uint m_hi = hi & 0xfffff;
  uint m_lo = lo;
  if (e == 0x7ff) {
    e = 0x7fff;
    if (m_hi != 0 || m_lo != 0) {
      sign = 0;
      m_hi = 0xffffffffu;
      m_lo = 0xffffffffu;
    } else {
      m_hi = 0;
      m_lo = 0;
    }
  } else if (e == 0 && m_hi == 0 && m_lo == 0) {
    e = int(0xffff8001u);
  } else {
    if (e == 0) {  // a denormal: shifted up until its leading bit is the hidden bit's place
      auto shift1 = [&] {
        m_hi = (m_hi << 1) | (m_lo >> 31);
        m_lo <<= 1;
      };
      shift1();
      while (m_hi < 0x100000) {
        --e;
        shift1();
      }
    }
    e -= 0x3ff;
    for (int i = 0; i < 11; ++i) {
      m_hi = (m_hi << 1) | (m_lo >> 31);
      m_lo <<= 1;
    }
    m_hi |= 0x80000000u;
  }
  dest[0] = (sign & 0x80000000u) | (uint(e) & 0xffffu);
  dest[1] = m_hi;
  dest[2] = m_lo;
}

}  // namespace spe::game
