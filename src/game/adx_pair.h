// Two-channel ADX block decoding shared by 0x06013d74 (8-bit output) and 0x06014088 (16-bit output).
// Blocks alternate between the channels: the first block of each pair goes to the left output with the history at
// hist[0], the second to the right output with the history at hist[1].
#pragma once
#include "game/functions.h"

namespace spe::game::adx {

// One block (a scale word and 8 words of 4 nibbles) to 32 samples at dst: the high byte of each sample, or all 16 bits
// when wide. Each sample is the nibble (bits 12-15, signed) times the scale plus the two predictor taps, as the SH-2
// does it with 16-bit signed multiplies and logical shifts. Leaves src after the block and the history updated.
inline void block(Ptr<ushort>& src, uint& dst, short coef1, short coef2, uint& prev1, uint& prev2, bool wide)
{
  const uint mul = (uint((*src).get()) << 3) | 7;
  ++src;
  for (int w = 0; w < 8; ++w) {
    const uint word = uint(int(short((*src).get())));
    ++src;
    for (int k = 0; k < 4; ++k) {
      const uint nibble = word << (4 * k);
      uint s = (uint(int(short(nibble & 0xf000)) * int(short(mul))) >> 16) * 2;
      s += uint(int(short(prev1)) * int(coef1)) >> 8;
      s += uint(int(short(prev2)) * int(coef2)) >> 8;
      prev2 = uint(int(short(prev1)));
      prev1 = s;
      if (wide) {
        G<ushort>(dst) = ushort(s);
        dst += 2;
      } else {
        G<uchar>(dst) = uchar(s >> 8);
        dst += 1;
      }
    }
  }
}

// Blocks in pairs until `count` are done or an end mark 0x8001 is read; returns the blocks decoded. An odd count never
// reaches zero (the game counts down by two), so it runs to the end mark.
inline int decode_pair(Ptr<ushort> src, int count, uint dst_left, uint dst_right, short coef1, short coef2,
                       Ptr<short> hist1, Ptr<short> hist2, bool wide)
{
  int left = count;
  while (left != 0) {
    if ((*src).get() == 0x8001) {
      break;
    }
    uint p1 = uint(int(short((*hist1).get())));
    uint p2 = uint(int(short((*hist2).get())));
    block(src, dst_left, coef1, coef2, p1, p2, wide);
    *hist1 = short(p1);
    *hist2 = short(p2);
    if (left - 1 == 0) {
      left = 0;
      break;
    }
    if ((*src).get() == 0x8001) {
      left -= 1;
      break;
    }
    p1 = uint(int(short((hist1[1]).get())));
    p2 = uint(int(short((hist2[1]).get())));
    block(src, dst_right, coef1, coef2, p1, p2, wide);
    hist1[1] = short(p1);
    hist2[1] = short(p2);
    left -= 2;
  }
  return count - left;
}

}  // namespace spe::game::adx
