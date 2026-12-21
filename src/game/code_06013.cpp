// Ported from the decompiled main program (docs/porting.md): functions at 0x06013000-0x06013FFF, in address order.
// The stream loader's sound bank reader (block type 2): a header with a table of offsets, 32-byte entries, and the
// CRI ADX streams they point at, decoded to 8- or 16-bit PCM. The input comes in pieces: bytes the reader cannot
// use yet wait in a 19-byte ring at 0x06017c28.
#include "game/adx_pair.h"
#include "game/functions.h"

namespace spe::game {

namespace {

Ref<int> ring_in() { return G<int>(0x06017c4c); }   // ring write index
Ref<int> ring_out() { return G<int>(0x06017c50); }  // ring read index
Ref<uint> src_at() { return G<uint>(0x06017c1c); }  // the piece's read position
Ref<int> src_left() { return G<int>(0x06017c20); }  // the piece's bytes left
Ref<int> bank_state() { return G<int>(0x06017c18); }

// Bytes waiting in the ring (the game wraps the count by 18 although the ring holds 19).
int ring_count()
{
  if (ring_in() < ring_out()) {
    return (ring_in() - ring_out()) + 18;
  }
  return ring_in() - ring_out();
}

// One ADX sample: the nibble (in bits 12-15, signed) times the block's scale, plus the two predictor taps, as the
// SH-2 does it with 16-bit signed multiplies and logical shifts (only the low 16 bits of the sum are used).
uint adx_sample(uint nibble, uint scale, short coef1, short coef2, uint prev1, uint prev2)
{
  uint s = (uint(int(short(nibble & 0xf000)) * int(short(scale))) >> 16) * 2;
  s += uint(int(coef1) * int(short(prev1))) >> 8;
  s += uint(int(coef2) * int(short(prev2))) >> 8;
  return s;
}

// ADX blocks (a scale word and 8 words of 4 nibbles, 32 samples) to 8-bit (the high byte) or 16-bit samples, until
// `blocks` are done or the end mark 0x8001 is read; the predictor history is kept at hist1 / hist2. Returns the
// blocks decoded.
int adx_decode(Ptr<ushort> src, int blocks, uint dst, short coef1, short coef2, Ptr<short> hist1, Ptr<short> hist2,
               bool wide)
{
  uint prev1 = uint(int((*hist1).get()));
  uint prev2 = uint(int((*hist2).get()));
  int n = blocks;
  while (n != 0) {
    const ushort scale = *src;
    ++src;
    if (scale == 0x8001) {
      break;
    }
    const uint mul = (uint(scale) << 3) | 7;
    for (int w = 0; w < 8; ++w) {
      const uint word = uint(int(short((*src).get())));
      ++src;
      for (int k = 0; k < 4; ++k) {
        const uint s = adx_sample(word << (4 * k), mul, coef1, coef2, prev1, prev2);
        prev2 = prev1;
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
    --n;
  }
  *hist1 = short(prev1);
  *hist2 = short(prev2);
  return blocks - n;
}

}  // namespace

// 0x06013328: move param_1 bytes of the piece into the ring
void f_06013328(int param_1)
{
  for (int i = 0; i < param_1; ++i) {
    G<uchar>(0x06017c28 + ring_in()) = G<uchar>(src_at()).get();
    ring_in() = ring_in() + 1;
    if (ring_in() > 18) {
      ring_in() = 0;
    }
    src_at() = src_at() + 1;
  }
}

// 0x06013366: keep the rest of the piece in the ring for the next one
void f_06013366()
{
  f_06013328(src_left());
  src_left() = 0;
}

// 0x06013378: the bytes readable now (the ring and the piece)
int f_06013378()
{
  return src_left() + ring_count();
}

// 0x06013398: read param_2 bytes to param_1, from the ring first and then the piece; 0 (and the read undone) when
// the piece runs out
undefined4 f_06013398(Ptr<undefined1> param_1, int param_2)
{
  const int out = ring_out();
  const int left = src_left();
  const uint at = src_at();
  for (int i = 0; i < param_2; ++i) {
    if (ring_out() == ring_in()) {
      *param_1 = G<uchar>(src_at()).get();
      src_at() = src_at() + 1;
      src_left() = src_left() - 1;
      if (src_left() < 0) {
        src_at() = at;
        src_left() = left;
        ring_out() = out;
        return 0;
      }
    } else {
      *param_1 = G<uchar>(0x06017c28 + ring_out()).get();
      ring_out() = ring_out() + 1;
      if (ring_out() > 18) {
        ring_out() = 0;
      }
    }
    param_1 = param_1 + 1;
  }
  return 1;
}

// 0x06013420: skip to stream position param_1 (relative to the skip already pending at 0x06017c24): through the
// ring, then the piece; 0 with the rest pending when the piece ends first
undefined4 f_06013420(int param_1)
{
  int n = param_1 - G<int>(0x06017c24);
  const int queued = ring_count();
  if (n <= queued) {
    // The game wraps the ring index by 36 here (the remainder call 0x0600a300).
    ring_out() = f_0600a300(36, ring_out() + n);
  } else {
    n -= queued;
    ring_out() = ring_in().get();
    if (src_left() < n) {
      src_at() = src_at() + uint(src_left().get());
      G<int>(0x06017c24) = G<int>(0x06017c24) + src_left();
      src_left() = 0;
      return 0;
    }
    src_at() = src_at() + uint(n);
    src_left() = src_left() - n;
  }
  G<int>(0x06017c24) = 0;
  return 1;
}

// 0x0601349a: state 0: the bank's header size word, copied to the output; the offset table's entries follow
Ptr<ushort> f_0601349a(Ptr<ushort> param_1)
{
  SatStack frame;
  Ptr<ushort> word = frame.alloc<ushort>(2);
  if (f_06013398(Ptr<undefined1>(word), 2) == 0) {
    f_06013366();
    return param_1;
  }
  *param_1 = (*word).get();
  G<uint>(0x06017c60) = (uint(*word) - 8) >> 1;
  G<int>(0x06017c54) = int(uint(*word)) - 2;
  bank_state() = 1;
  return param_1 + 1;
}

// 0x060134e2: copy what can be read of the 0x06017c54 bytes still due to param_1; the next state when all are done
int f_060134e2(int param_1)
{
  int n = f_06013378();
  if (G<int>(0x06017c54) < n) {
    n = G<int>(0x06017c54);
  }
  f_06013398(Ptr<undefined1>(param_1), n);
  G<int>(0x06017c54) = G<int>(0x06017c54) - n;
  if (G<int>(0x06017c54) < 1) {
    bank_state() = bank_state() + 1;
  }
  return param_1 + n;
}

// 0x06013528: the smallest offset in the table (entries from param_1 + 8) above param_2, or 0xffff
uint f_06013528(int table, ushort above)
{
  uint best = 0xffff;
  for (int i = 0; i < G<int>(0x06017c60); ++i) {
    const short v = G<short>(uint(table) + 8 + uint(i) * 2);
    if (above < ushort(v) && ushort(v) < ushort(best)) {
      best = uint(int(v));
    }
  }
  return best;
}

// 0x06013584: state 2: the first entry's offset; the bytes up to it are copied next (state 3)
int f_06013584(Ptr<ushort> param_1)
{
  const uint first = f_06013528(int(param_1.addr), 0);
  G<ushort>(0x06017c64) = ushort(first);
  G<int>(0x06017c54) = int(uint(ushort(first)) - uint(*param_1));
  bank_state() = 3;
  return G<int>(0x06017c54);
}

// 0x060135ae: state 4: clear the stream list and its lowest offset before the entries
void f_060135ae()
{
  G<int>(0x06017c68) = 0;
  G<int>(0x06017d5c) = 0;
  G<int>(0x06017cd0) = 0x7fffffff;
  bank_state() = 5;
}

// 0x060135c6: state 5: an entry's 4-byte head to param_1 (byte 2: its 32-byte records - 1, 0xff none); the
// records are copied next (state 6)
int f_060135c6(int param_1)
{
  if (f_06013398(Ptr<undefined1>(param_1), 4) == 0) {
    f_06013366();
    return param_1;
  }
  const uint records = G<uchar>(uint(param_1) + 2);
  G<int>(0x06017cd4) = records == 0xff ? 0 : int(records) + 1;
  param_1 = param_1 + 4;
  G<int>(0x06017c54) = G<int>(0x06017cd4) << 5;
  bank_state() = 6;
  G<int>(0x06017c5c) = param_1;
  return param_1;
}

// 0x0601361a: true when param_2 is among the param_3 words at param_1
undefined4 f_0601361a(Ptr<int> param_1, int param_2, int param_3)
{
  for (int i = 0; i < param_3; ++i) {
    if (param_2 == param_1[i]) {
      return 1;
    }
  }
  return 0;
}

// 0x06013638: add each record's 20-bit stream offset (from param_1, 32 bytes a record) to the list at 0x06017c6c
// (25 at most: 0 when it is full) and keep the lowest at 0x06017cd0
undefined4 f_06013638(int param_1)
{
  for (int i = 0; i < G<int>(0x06017cd4); ++i) {
    const uint at = uint(param_1);
    const uint offset = ((uint(G<ushort>(at + 2)) & 0xf) << 16) | G<ushort>(at + 4);
    const int count = G<int>(0x06017c68);
    if (count >= 25) {
      return 0;
    }
    if (f_0601361a(P<int>(0x06017c6c), int(offset), count) == 0) {
      G<uint>(0x06017c6c + uint(count) * 4) = offset;
      G<int>(0x06017c68) = count + 1;
    }
    if (G<int>(0x06017cd0) > int(offset)) {
      G<int>(0x06017cd0) = int(offset);
    }
    param_1 = param_1 + 0x20;
  }
  return 1;
}

// 0x060136de: state 6: copy the entry's records; once done, list their streams and set the bytes up to the next
// entry (or the first stream) to copy (state 7); 0 when the list is full
int f_060136de(int dst)
{
  const int r = f_060134e2(dst);
  if (bank_state() != 6) {
    if (f_06013638(G<int>(0x06017c5c)) == 0) {
      return 0;
    }
    G<ushort>(0x06017c66) = ushort(f_06013528(G<int>(0x06017c58), G<ushort>(0x06017c64)));
    if (G<ushort>(0x06017c66) == 0xffff) {
      G<ushort>(0x06017c66) = G<ushort>(0x06017cd2).get();
    }
    const int gap = int(uint(G<ushort>(0x06017c66)) - uint(G<ushort>(0x06017c64)));
    G<int>(0x06017c54) = gap - (G<int>(0x06017cd4) * 0x20 + 4);
  }
  return r;
}

// 0x0601374a: state 8: the next entry (state 5), or after the last the streams (state 9)
int f_0601374a()
{
  G<ushort>(0x06017c64) = G<ushort>(0x06017c66).get();
  G<int>(0x06017d5c) = G<int>(0x06017d5c) + 1;
  const int entries = G<int>(0x06017c60);
  if (G<int>(0x06017d5c) < entries) {
    bank_state() = 5;
  } else {
    bank_state() = 9;
    G<int>(0x06017d5c) = 0;
  }
  return entries;
}

// 0x06013778: state 9: a stream's 4-byte head (its size at 0x06017cdc)
void f_06013778()
{
  if (f_06013398(P<undefined1>(0x06017cdc), 4) == 0) {
    f_06013366();
    return;
  }
  G<int>(0x06017cd8) = 0;
  bank_state() = 10;
}

// 0x0601379a: state 10: the stream's sample width (the top byte of the next word: 8 or 16)
void f_0601379a()
{
  if (f_06013398(P<undefined1>(0x06017d04), 4) == 0) {
    f_06013366();
    return;
  }
  G<int>(0x06017d04) = int(sbyte(G<uint>(0x06017d04) >> 24));
  bank_state() = 11;
}

// 0x060137c2: state 11: the stream's 16-byte ADX header
void f_060137c2()
{
  if (f_06013398(P<undefined1>(0x06017ce0), 0x10) == 0) {
    f_06013366();
    return;
  }
  G<int>(0x06017cd8) = G<int>(0x06017cd8) + 0x10;
  bank_state() = 12;
}

// 0x060137e6: state 12: set the stream up from its ADX header (mono only) to decode at param_1: skip to its data,
// the blocks to decode, the bytes past the last whole block saved (restored at the end), the predictor
// coefficients (0x06010fd0, from the sample rate) and history cleared; 0 on a bad header
undefined4 f_060137e6(int param_1)
{
  SatStack frame;
  Ptr<undefined4> s = frame.alloc<undefined4>(7);  // [0] samples, +4 data offset, +8 channels, +12 rate, +20, +24
  G<int>(0x06017c5c) = param_1;
  const int r = f_06011160(P<ushort>(0x06017ce0), 0x10, Ptr<short>(s.addr + 4), Ptr<undefined1>(s.addr + 20),
                           Ptr<undefined1>(s.addr + 24), P<undefined1>(0x06017d10), Ptr<undefined1>(s.addr + 8),
                           Ptr<undefined4>(s.addr + 12), Ptr<undefined4>(s.addr), P<undefined4>(0x06017d00));
  if (r < 0 || sbyte(G<uchar>(s.addr + 8).get()) != 1) {
    return 0;
  }
  const int skip = int(G<short>(s.addr + 4)) - 0x10;
  if (f_06013420(skip) == 0) {
    return 1;
  }
  G<int>(0x06017cd8) = G<int>(0x06017cd8) + skip;
  const int samples = int(s[0].get());
  const int per_block = G<int>(0x06017d00);
  G<int>(0x06017cfc) = f_060093d4(per_block, per_block + samples - 1);
  const int bytes = f_060093d4(8, G<int>(0x06017d04));
  G<int>(0x06017d54) = bytes * samples + param_1;
  G<int>(0x06017d58) = (G<int>(0x06017cfc) * 0x20 - samples) * bytes;
  f_060095b0(P<undefined1>(0x06017d11), Ptr<undefined1>(G<uint>(0x06017d54).get()), G<uint>(0x06017d58));
  f_06010fd0(500, G<uint>(s.addr + 12), P<short>(0x06017d08), P<short>(0x06017d0a));
  G<int>(0x06017cf8) = 0;
  G<int>(0x06017cf4) = 0;
  G<short>(0x06017d0e) = 0;
  G<short>(0x06017d0c) = 0;
  bank_state() = 13;
  return 1;
}

// 0x06013918: state 13: decode the whole blocks readable now (a block split between pieces is gathered at
// 0x06017ce0 first), keeping the split tail for the next piece; at the stream's end the saved bytes go back
// (state 14). Returns the decode position.
int f_06013918()
{
  const int pending = G<int>(0x06017cf4);
  int fill;
  uint src;
  int readable;
  if (pending > 0) {
    fill = int(sbyte(G<uchar>(0x06017d10).get())) - pending;
    f_06013398(P<undefined1>(0x06017ce0 + uint(pending)), fill);
    G<int>(0x06017cd8) = G<int>(0x06017cd8) + fill;
    readable = 1;
    src = 0x06017ce0;
  } else {
    src = src_at();
    fill = src_left();
    readable = f_060093d4(18, fill);
  }
  const int due = G<int>(0x06017cfc) - G<int>(0x06017cf8);
  const int n = readable < due ? readable : due;
  int done;
  int width;
  if (G<int>(0x06017d04) == 8) {
    done = f_060112cc(Ptr<ushort>(src), n, G<uint>(0x06017c5c), P<short>(0x06017d0c), G<short>(0x06017d08),
                      G<short>(0x06017d0a));
    width = 1;
  } else {
    done = f_06011224(Ptr<ushort>(src), n, G<uint>(0x06017c5c), P<short>(0x06017d0c), G<short>(0x06017d08),
                      G<short>(0x06017d0a));
    width = 2;
  }
  G<int>(0x06017cf8) = G<int>(0x06017cf8) + done;
  if (G<int>(0x06017cf4) == 0) {
    f_06013420(done * 18);
    G<int>(0x06017cd8) = G<int>(0x06017cd8) + done * 18;
  }
  if (done < n || G<int>(0x06017cfc) <= G<int>(0x06017cf8)) {
    f_060095b0(Ptr<undefined1>(G<uint>(0x06017d54).get()), P<undefined1>(0x06017d11), G<uint>(0x06017d58));
    bank_state() = 14;
  } else {
    G<int>(0x06017c5c) = G<int>(0x06017c5c) + G<int>(0x06017d00) * done * width;
    if (G<int>(0x06017cf4) == 0) {
      G<int>(0x06017cf4) = fill - n * 18;
      f_06013398(P<undefined1>(0x06017ce0), G<int>(0x06017cf4));
      G<int>(0x06017cd8) = G<int>(0x06017cd8) + G<int>(0x06017cf4);
    } else {
      G<int>(0x06017cf4) = 0;
    }
  }
  return G<int>(0x06017c5c);
}

// 0x06013aa6: state 14: skip to the stream's end; then the next stream (state 9), or the end (state 15)
int f_06013aa6()
{
  int r = int(f_06013420(G<int>(0x06017cdc) - G<int>(0x06017cd8)));
  if (r == 1) {
    G<int>(0x06017d5c) = G<int>(0x06017d5c) + 1;
    if (G<int>(0x06017d5c) < G<int>(0x06017c68)) {
      r = 9;
      bank_state() = 9;
    } else {
      bank_state() = 15;
    }
  }
  return r;
}

// 0x06013adc: the sound bank reader: take param_3 bytes at param_1 (a new bank at param_2 when param_4 is set)
// through the states above; returns the output position, 0 when a state fails
int f_06013adc(undefined4 param_1, int param_2, int param_3, int param_4)
{
  if (param_4 != 0) {
    bank_state() = 0;
    G<int>(0x06017c58) = param_2;
    ring_in() = 0;
    ring_out() = 0;
    G<int>(0x06017c24) = 0;
  }
  src_at() = param_1;
  src_left() = param_3;
  int dst = param_2;
  while (src_left() > 0) {
    const int base = G<int>(0x06017c58);
    switch (uint(bank_state().get())) {
    case 0:
      dst = int(f_0601349a(Ptr<ushort>(dst)).addr);
      break;
    case 1:
      dst = f_060134e2(dst);
      break;
    case 2:
      f_06013584(Ptr<ushort>(base));
      dst = f_060134e2(dst);
      break;
    case 3:
      dst = f_060134e2(dst);
      break;
    case 4:
      f_060135ae();
      dst = f_060135c6(dst);
      break;
    case 5:
      dst = f_060135c6(dst);
      break;
    case 6:
      dst = f_060136de(dst);
      if (dst == 0) {
        return 0;
      }
      break;
    case 7:
      dst = f_060134e2(dst);
      break;
    case 8:
      f_0601374a();
      break;
    case 9:
      f_06013778();
      break;
    case 10:
      f_0601379a();
      break;
    case 11:
      f_060137c2();
      break;
    case 12:
      if (f_060137e6(G<int>(0x06017c6c + uint(G<int>(0x06017d5c)) * 4) + base) == 0) {
        return 0;
      }
      break;
    case 13:
      dst = f_06013918();
      break;
    case 14:
      f_06013aa6();
      break;
    default:
      dst = 0;
      src_left() = 0;
      break;
    }
  }
  return dst;
}

// 0x06013c58: ADX blocks at param_1 to 8-bit samples at param_3 (param_4 unused), coefficients param_5 / param_6,
// history *param_7 / *param_8; returns the blocks decoded (fewer at the end mark 0x8001)
int f_06013c58(Ptr<ushort> param_1, int param_2, Ptr<undefined1> param_3, undefined4 param_4, short param_5,
               short param_6, Ptr<short> param_7, Ptr<short> param_8)
{
  (void)param_4;
  return adx_decode(param_1, param_2, param_3.addr, param_5, param_6, param_7, param_8, false);
}

// 0x06013d74: two-channel ADX to 8-bit samples: blocks alternate between the outputs param_3 (left, history
// param_7[0] / param_8[0]) and param_4 (right, history param_7[1] / param_8[1]); returns the blocks decoded
int f_06013d74(Ptr<ushort> param_1, int param_2, Ptr<undefined1> param_3, Ptr<undefined1> param_4, short param_5,
               short param_6, Ptr<short> param_7, Ptr<short> param_8)
{
  return adx::decode_pair(param_1, param_2, param_3.addr, param_4.addr, param_5, param_6, param_7, param_8, false);
}

// 0x06013f7c: the same to 16-bit samples
int f_06013f7c(Ptr<ushort> param_1, int param_2, Ptr<short> param_3, undefined4 param_4, short param_5,
               short param_6, Ptr<short> param_7, Ptr<short> param_8)
{
  (void)param_4;
  return adx_decode(param_1, param_2, param_3.addr, param_5, param_6, param_7, param_8, true);
}

}  // namespace spe::game
