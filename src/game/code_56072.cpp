// LIVE.BIN (0STC/LIVE.BIN, overlay tag 5): its maths and copy helpers at 0x06072000-0x06072380, ported from the
// SH-2 code (sh2dis.py).
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06072084: 16.16 product of param_1 and param_2 (the middle 32 bits of the 64-bit product; -1 gives 0), as
// 0x06018b08
uint f_56072084(int param_1, int param_2)
{
  return f_06018b08(param_1, param_2);
}

// 0x06072110: param_1 / param_2 in 16.16 by the divide unit, as 0x06018b94 (the same instructions)
int f_56072110(int param_1, int param_2)
{
  return f_06018b94(param_1, param_2);
}

// 0x060722dc / 0x060722e8: copy bytes (a multiple of 4, at most 64) from src to dst, one word at a time from the
// last; on the SH-2 dst is r1, src r2 and the count r0 (a jump into the unrolled copy through the table at
// 0x0607233c). The two entries differ only in the register the first word is loaded into.
void f_560722dc(uint dst, uint src, uint bytes)
{
  for (uint off = bytes; off != 0; off -= 4) {
    G<uint>(dst + off - 4) = G<uint>(src + off - 4);
  }
}

void f_560722e8(uint dst, uint src, uint bytes)
{
  f_560722dc(dst, src, bytes);
}

}  // namespace spe::game
