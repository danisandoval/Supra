// Ported from SRCRSLTU.BIN (the result screen, overlay at 0x06088000): functions at 0x0608A000-0x0608AFFF, in address
// order. These are compiler/SDK runtime routines that take their arguments in r0/r1.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0608a708: the SH-2 divider's quotient dividend / divisor (r0 = divisor, r1 = dividend; DVSR, DVCR = 0, DVDNT,
// then DVDNTL with interrupts masked), as 1.BIN's 0x06018D60.
int f_0608a708(int divisor, int dividend) {
  return f_06018d60(divisor, dividend);
}

// 0x0608a764: the compiler's variable shift left, value << count (r0 = value, r1 = count): a negative count leaves the
// value, a count of 32 or more gives 0.
uint f_0608a764(uint value, int count) {
  if (count < 0) return value;
  if (count >= 32) return 0;
  return value << count;
}

// 0x0608a824: the compiler's variable arithmetic shift right, value >> count (r0 = value, r1 = count): a negative
// count leaves the value, a count of 32 or more gives the sign (0 or 0xFFFFFFFF). The jump table at 0x0608a9e8 is
// its tail for counts above 8 on non-negative values.
uint f_0608a824(uint value, int count) {
  if (count < 0) return value;
  if (count >= 32) return ((value & 0x80000000u) != 0) ? 0xffffffffu : 0u;
  return (uint)((int)value >> count);
}

// 0x0608a91c (no Ghidra function: the C library's memmove, called through literal pools; from the disassembly): copy
// count bytes from src to dst, backwards when dst is above src; returns dst.
uint f_0608a91c(uint dst, uint src, uint count)
{
  if (dst == src) return dst;
  if (dst < src) {
    for (uint i = 0; i < count; i++) {
      G<byte>(dst + i) = G<byte>(src + i);
    }
  } else {
    for (uint i = count; i > 0; i--) {
      G<byte>(dst + i - 1) = G<byte>(src + i - 1);
    }
  }
  return dst;
}

// 0x0608a960 (no Ghidra function: the C library's memset, called through literal pools; from the disassembly): fill
// count bytes at dst with the byte value; returns dst.
uint f_0608a960(uint dst, uint value, uint count)
{
  for (uint i = 0; i < count; i++) {
    G<byte>(dst + i) = byte(value);
  }
  return dst;
}

// 0x0608a978 (no Ghidra function: the C library's strlen, a bra into its loop at 0x0608A97E with r5 = 0): the length
// of the string at s.
uint f_0608a978(uint s)
{
  uint n = 0;
  while (G<byte>(s + n) != 0) {
    n++;
  }
  return n;
}

// 0x0608a988: strncpy: copy at most param_3 bytes of the string param_2 to param_1 and pad with zeros; returns param_1
Ptr<char> f_0608a988(Ptr<char> param_1, Ptr<char> param_2, uint param_3) {
  uint count = 0;
  Ptr<char> dst = param_1;
  for (; (count < param_3) && (*param_2 != '\0'); param_2 = param_2 + 1) {
    count = count + 1;
    *dst = *param_2;
    dst = dst + 1;
  }
  for (; count < param_3; count = count + 1) {
    *dst = '\0';
    dst = dst + 1;
  }
  return param_1;
}

}  // namespace spe::game
