// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D4000-0x060D4FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x060d4e90: a VDP1 command index put in the sort bucket of `depth` >> 14 (0x400 buckets: signed byte counts at
// 0x060DF000, 0x40 halfword entries each at 0x060E0000); a full bucket passes it to the next nearer one, and none
// left (or a depth past the last bucket) drops it.
void f_060d4e90(uint depth, undefined2 command)
{
  int bucket = int(depth >> 14);
  if (bucket >= 0x400) return;
  uint entries = 0x060e0000 + uint(bucket) * 0x80;
  uint count = 0x060df000 + uint(bucket);
  for (;;) {
    const int used = G<char>(count);
    if (bucket < 0) return;
    if (used != 0x40) {
      G<char>(count) = char(used + 1);
      G<ushort>(entries + uint(used) * 2) = command;
      return;
    }
    --count;
    --bucket;
    entries -= 0x80;
  }
}

}  // namespace spe::game
