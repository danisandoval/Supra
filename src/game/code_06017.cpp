// Ported from the decompiled main program (docs/porting.md): functions at 0x06017000-0x06017FFF, in address order.
// The LZ decoder's whole-group fast paths (hand-written SH-2 in the game).
#include "game/functions.h"

namespace spe::game {

namespace {

// Whole 16-item groups of the LZ format: a flag word (LSB first; a set bit is a literal byte pair), else a run of
// the last byte (top nibble 0: 12-bit count + 3) or a back reference with a 12-bit distance; `long_form` (mode 1)
// takes the length as nibble + 1 with nibble 1 meaning a following length byte + 17, mode 0 as nibble + 2.
// Stops after `groups` groups or when the input passes `limit`; returns the groups left.
int lz_groups_fast(Ptr<undefined4> out_at, Ptr<undefined4> in_at, uint limit, int groups, bool long_form)
{
  if (groups == 0) {
    return 0;
  }
  uint dst = *out_at;
  uint src = *in_at;
  for (;;) {
    uint flags = (uint(G<uchar>(src)) << 8) | G<uchar>(src + 1);
    src += 2;
    for (int items = 16; items != 0; --items) {
      const bool literal = (flags & 1) != 0;
      flags >>= 1;
      if (literal) {
        const uchar a = G<uchar>(src);
        const uchar b = G<uchar>(src + 1);
        src += 2;
        G<uchar>(dst) = a;
        G<uchar>(dst + 1) = b;
        dst += 2;
        continue;
      }
      const uint first = G<uchar>(src++);
      if ((first & 0xf0) == 0) {
        const uchar fill = G<uchar>(dst - 1);
        uint n = ((first << 8) | G<uchar>(src++)) + 3;
        do {
          G<uchar>(dst++) = fill;
        } while (--n != 0);
        continue;
      }
      uint high = first & 0xf;
      uint low;
      uint n;
      if (long_form && (first & 0xf0) == 0x10) {
        low = G<uchar>(src++);
        n = uint(G<uchar>(src++)) + 17;
      } else {
        low = G<uchar>(src++);
        n = ((first >> 4) & 0xf) + (long_form ? 1 : 2);
      }
      uint from = dst - ((high << 8) | low);
      do {
        G<uchar>(dst++) = G<uchar>(from++).get();
      } while (--n != 0);
    }
    if (--groups == 0 || src > limit) {
      break;
    }
  }
  *out_at = dst;
  *in_at = src;
  return groups;
}

}  // namespace

// 0x06017d60: the LZ decoder's fast path in mode 1: whole groups from *param_2 to *param_1 (both advanced) until
// param_4 groups are done or the input passes param_3; returns the groups left
int f_06017d60(Ptr<undefined4> param_1, Ptr<undefined4> param_2, Ptr<char> param_3, int param_4)
{
  return lz_groups_fast(param_1, param_2, param_3.addr, param_4, true);
}

// 0x06017e1e: the same in mode 0 (lengths nibble + 2, no long form)
int f_06017e1e(Ptr<undefined4> param_1, Ptr<undefined4> param_2, Ptr<char> param_3, int param_4)
{
  return lz_groups_fast(param_1, param_2, param_3.addr, param_4, false);
}

}  // namespace spe::game
