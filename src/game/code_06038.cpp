// Ported from the decompiled main program (docs/porting.md): functions at 0x06038000-0x06038FFF, in address order.
#include "game/functions.h"
#include "game/lib.h"
#include "game/port.h"

namespace spe::game {

// 0x06038610: clear the 0x17c-byte record of player param_1 (0 or 1) at 0x06046ee0 and set its first words to
// param_2, param_2 + 1, param_2 + 2, param_2 + 0x14, the player number and the pointer into the table at 0x0600677c;
// 1 when param_1 < 2, else 0
bool f_06038610(int param_1, int param_2)
{
  if (param_1 >= 2) {
    return false;
  }
  const uint rec = 0x06046ee0 + (short)(param_1 * 0x17c);
  f_0601932c(P<undefined1>(rec), 0, 0x17c);
  G<int>(rec) = param_2;
  G<int>(rec + 4) = param_2 + 1;
  G<int>(rec + 8) = param_2 + 2;
  G<int>(rec + 0xc) = param_2 + 0x14;
  G<int>(rec + 0x20) = param_1;
  G<uint>(rec + 0x24) = 0x0600677c + param_1 * 4;
  return true;
}

// 0x06038666: select the record of player param_1 (0 or 1) at 0x06046ee0: its address to 0x060471e8 and the
// addresses of its fields +0x9c, +0x90, +0xcc, +0xd8, +0x114, +0xf8 to 0x060471d8, dc, e0, e4, ec, f0; returns the
// record, 0 when param_1 >= 2
Ptr<undefined> f_06038666(int param_1)
{
  if (param_1 >= 2) {
    return (Ptr<undefined>)0x0;
  }
  const uint rec = 0x06046ee0 + (short)(param_1 * 0x17c);
  G<uint>(0x060471e8) = rec;
  G<uint>(0x060471d8) = rec + 0x9c;
  G<uint>(0x060471dc) = rec + 0x90;
  G<uint>(0x060471e0) = rec + 0xcc;
  G<uint>(0x060471e4) = rec + 0xd8;
  G<uint>(0x060471ec) = rec + 0x114;
  G<uint>(0x060471f0) = rec + 0xf8;
  return P<undefined1>(rec);
}

// 0x060386f8: param_1 + param_2 * (signed byte param_3)
int f_060386f8(int param_1, int param_2, char param_3)
{
  return param_3 * param_2 + param_1;
}

// 0x06038702: *param_1 = param_3 * 0x11f03 and *param_2 = param_4 * 0xa171d (16.16)
void f_06038702(Ptr<undefined4> param_1, Ptr<undefined4> param_2, undefined4 param_3, undefined4 param_4)
{
  *param_1 = f_06018b08(param_3, 0x11f03);
  *param_2 = f_06018b08(param_4, 0xa171d);
}

// 0x06038734: convert a 24-word animation/pose record param_2 into param_1: most words copied, the position and
// size words scaled by 0x2de, 0x477 and 0x20000/0x10000 (16.16), the two fixed-point pairs through 0x06038702, the
// two palette indexes (top halfwords of words 0x15, 0x16) turned into table 0x06041804 entries and also kept in the
// player record at 0x060471e8 (+0x174, +0x178); param_3 (when not 0) is a set of signed per-part adjustments
// (bytes +2..+7) applied on top, param_4 == 12 picks the other value stored at the pointer 0x060471e0
void f_06038734(Ptr<undefined4> param_1, Ptr<undefined4> param_2, int param_3, int param_4)
{
  param_1[0] = param_2[0];
  param_1[1] = f_06018b08(param_2[1], 0x2de);
  param_1[2] = f_06018b08(param_2[2], 0x2de);
  param_1[3] = f_06018b08(param_2[3], 0x477);
  param_1[4] = param_2[4];
  param_1[5] = f_06018b08(param_2[5], 0x20000);
  param_1[6] = param_2[6];
  param_1[7] = param_2[7];
  param_1[8] = param_2[8];
  param_1[9] = param_2[9];
  param_1[10] = f_06018b08(param_2[10], 0x10000);
  param_1[0xb] = param_2[0xb];
  param_1[0xc] = param_2[0xc];
  param_1[0xd] = f_06018b08(param_2[0xd], 0x2de);
  param_1[0xe] = f_06018b08(param_2[0xe], 0x2de);
  param_1[0xf] = f_06018b08(f_06018b08(param_2[0xf], 0x20000), 0x2de);
  f_06038702(param_1 + 0x10, param_1 + 0x11, param_2[0x10] - 0x1eb85, param_2[0x11]);
  if (G<char>(0x06004e5b) == 1) {
    f_06038702(param_1 + 0x12, param_1 + 0x13, param_2[0x12] + 0x17333, param_2[0x13]);
  } else {
    f_06038702(param_1 + 0x12, param_1 + 0x13, param_2[0x12], param_2[0x13]);
  }
  param_1[0x14] = param_2[0x14];
  const int colour1 = (short)((uint)param_2[0x15] >> 16);
  const int colour2 = (short)((uint)param_2[0x16] >> 16);
  param_1[0x15] = G<uint>(0x06041804 + (uint)colour1 * 4);
  param_1[0x16] = G<uint>(0x06041804 + (uint)colour2 * 4);
  param_1[0x17] = param_2[0x17];
  G<int>(G<uint>(0x060471e8) + 0x174) = colour1;
  G<int>(G<uint>(0x060471e8) + 0x178) = colour2;
  if (param_4 == 0xc) {
    G<uint>(G<uint>(0x060471e0)) = 0xb333;
  }
  if (param_3 != 0) {
    param_1[0xf] = f_06018b08(f_06018b08(f_060386f8(param_2[0xf], 0x1900000, G<char>(param_3 + 7)), 0x20000), 0x2de);
    param_1[0xd] = f_06018b08(f_060386f8(param_2[0xd], (int)0xfc180000, G<char>(param_3 + 4)), 0x2de);
    f_06038702(param_1 + 0x10, param_1 + 0x11,
               f_060386f8(param_2[0x10] - 0x1eb85, 0x2e666, G<char>(param_3 + 5)), param_2[0x11]);
    if (G<char>(0x06004e5b) == 1) {
      f_06038702(param_1 + 0x12, param_1 + 0x13,
                 f_060386f8(param_2[0x12] + 0x17333, 0x2e666, G<char>(param_3 + 6)), param_2[0x13]);
    } else {
      f_06038702(param_1 + 0x12, param_1 + 0x13, f_060386f8(param_2[0x12], 0x2e666, G<char>(param_3 + 6)),
                 param_2[0x13]);
    }
    param_1[0x17] = G<uint>(0x06041814 + (G<char>(param_3 + 2) + 5) * 4) + param_2[0x17];
    const int adjust = G<char>(param_3 + 3) * 0xa3d;
    G<uint>(G<uint>(0x060471e0)) = (param_4 == 0xc ? 0xb333 : 0x8000) - adjust;
  }
}

// 0x0603899c: copy 21 words from param_2 to param_1
void f_0603899c(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  for (int i = 0; i < 0x15; i++) {
    param_1[i] = param_2[i];
  }
}

// 0x060389fc: copy the 21-word record param_2 to param_1, then rebuild words +0x54 (table 0x06041804 entry chosen by
// the low byte of param_2's +0x54), +0x58 (entry chosen by the next byte) and +0x5c from param_2, store param_2's
// +0x58 at the pointer 0x060471e0 and the top halfword of +0x54 as a byte at +0x29 of the record 0x060471e8
void f_060389fc(int param_1, int param_2)
{
  f_0603899c(as<Ptr<undefined4>>(param_1), as<Ptr<undefined4>>(param_2));
  const uint packed = G<uint>(param_2 + 0x54);
  G<uint>(param_1 + 0x54) = G<uint>(0x06041804 + (packed & 0xff) * 4);
  G<uint>(param_1 + 0x58) = G<uint>(0x06041804 + ((uint)f_06019296((int)packed) & 0xff) * 4);
  G<uint>(param_1 + 0x5c) = G<uint>(param_2 + 0x5c);
  G<uint>(G<uint>(0x060471e0)) = G<uint>(param_2 + 0x58);
  G<char>(G<uint>(0x060471e8) + 0x29) = (char)(short)(packed >> 16);
}

// 0x06038a52: select player param_1's record, copy its 21-word block (0x060471ec) to param_2 and pack the player's
// bytes +0x174, +0x178 and +0x29 into param_2's +0x54, with +0x58 from the pointer 0x060471e0 and +0x5c from the block
void f_06038a52(undefined4 param_1, int param_2)
{
  f_06038666((int)param_1);
  f_0603899c(as<Ptr<undefined4>>(param_2), as<Ptr<undefined4>>(G<uint>(0x060471ec)));
  const uint rec = G<uint>(0x060471e8);
  G<uint>(param_2 + 0x54) =
      (G<uint>(rec + 0x174) & 0xff) | ((G<uint>(rec + 0x178) & 0xff) << 8) | ((uint)G<byte>(rec + 0x29) << 16);
  G<uint>(param_2 + 0x58) = G<uint>(G<uint>(0x060471e0));
  G<uint>(param_2 + 0x5c) = G<uint>(G<uint>(0x060471ec) + 0x5c);
}

// 0x06038afc: entry of the 16-byte table at 0x06004ec0 chosen by the signed byte at 0x06006bac[param_1[3]]; 0 when -1
Ptr<undefined1> f_06038afc(int param_1)
{
  const char index = G<char>(0x06006bac + G<byte>(param_1 + 3));
  if (index == -1) {
    return (Ptr<undefined1>)0x0;
  }
  return P<undefined1>(0x06004ec0 + index * 0x10);
}

// 0x06038b26: for each of the four 16-byte entries at 0x06004ec0, set param_2[i] to 1 when its first two bytes
// match param_1[0] and param_1[5], else 0
void f_06038b26(Ptr<byte> param_1, int param_2)
{
  uint entry = 0x06004ec0;
  for (int i = 0; i < 4; i++) {
    if ((int)(uint)param_1[0] == (int)G<char>(entry) && (int)(uint)param_1[5] == (int)G<char>(entry + 1)) {
      G<byte>(param_2 + i) = 1;
    } else {
      G<byte>(param_2 + i) = 0;
    }
    entry += 0x10;
  }
}

// 0x06038b6a: when param_3 is not 0, copy-and-rebuild the record (0x060389fc); else build param_2 from the pose
// record of table 0x06040304 (0x60 bytes each) chosen by the byte at 0x06041840[*param_1], +8 in mode 1 or +4 when
// 0x060066c4 is set for entries below 8 (0x06038734)
void f_06038b6a(Ptr<byte> param_1, undefined4 param_2, int param_3)
{
  if (param_3 != 0) {
    f_060389fc((int)param_2, param_3);
    return;
  }
  const uint entry = (uint)f_06038afc(as<int>(param_1)).addr;
  uint pose = G<byte>(0x06041840 + *param_1);
  if (*param_1 < 8) {
    if (G<char>(0x06004e5b) == 1) {
      pose += 8;
    } else if (G<int>(0x060066c4) != 0) {
      pose += 4;
    }
  }
  f_06038734(as<Ptr<undefined4>>(param_2), as<Ptr<undefined4>>(0x06040304 + (short)(pose * 0x60)), (int)entry, (int)pose);
}

// 0x06038bf8: wait until the sound command queue is idle, post the sound commands (0x14, 0x18), (0x1e, 0) and
// (0x1f, 0), and wait for the queue to drain again
void f_06038bf8()
{
  while (f_06025418() != 1) {
  }
  f_060254ba(0x14, 0x18);
  f_060254ba(0x1e, 0);
  f_060254ba(0x1f, 0);
  while (f_06025418() != 1) {
  }
}

// 0x06038c2c: set sound commands 0x1e and 0x1f to 0x7f minus the distance (scaled by 0x26666) from param_1 to the
// nearest used entry of the 60-entry table at 0x06060840 (16 bytes each, nonzero word +12 = used, searched up to 15
// entries forward and back from param_1 / 5, wrapping); 0 at least
void f_06038c2c(int param_1)
{
  const int start = f_06018d60(5, param_1);
  int forward = 0x80;
  int pos = start;
  for (int tries = 0; tries < 15; tries++, pos++) {
    if (pos > 0x3b) {
      pos = 0;
    }
    if (G<int>(0x06060840 + pos * 16 + 12) != 0) {
      forward = pos;
      break;
    }
  }
  int backward = 0x80;
  pos = start;
  for (int tries = 0; tries < 15; tries++, pos--) {
    if (pos < 0) {
      pos = 0x3b;
    }
    if (G<int>(0x06060840 + pos * 16 + 12) != 0) {
      backward = pos;
      break;
    }
  }
  int distForward = forward * 5 - param_1;
  if (distForward < 0) {
    distForward = param_1 - forward * 5;
  }
  int distBackward = backward * 5 - param_1;
  if (distBackward < 0) {
    distBackward = param_1 - backward * 5;
  }
  const int nearest = distBackward < distForward ? distBackward : distForward;
  int volume = 0x7f - (short)((uint)(nearest * 0x26666) >> 16);
  if (volume < 0) {
    volume = 0;
  }
  f_060254ba(0x1e, volume);
  f_060254ba(0x1f, volume);
}

// 0x06038d20: address of entry param_2 of an offset table (count at +0, offsets from the table at +4), 0 when out of range
int f_06038d20(Ptr<uint> param_1, uint param_2)
{
  if (*param_1 <= param_2) {
    return 0;
  }
  return param_1[param_2 + 1] + (int)param_1;
}

// 0x06038d38: copy param_3 halfwords from param_2 to param_1
void f_06038d38(Ptr<undefined2> param_1, Ptr<undefined2> param_2, int param_3)
{
  for (; param_3 != 0; param_3 = param_3 + -1) {
    *param_1 = *param_2;
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x06038d52: copy param_3 bytes from param_2 to param_1 as halfwords; an odd count copies one more byte, the
// first, onto the first
void f_06038d52(Ptr<undefined1> param_1, Ptr<undefined1> param_2, uint param_3)
{
  if (param_3 > 2) {
    const uint half = param_3 >> 1;
    f_06038d38(P<undefined2>(param_1.addr), P<undefined2>(param_2.addr), (int)half);
    param_3 = param_3 - half * 2;
  }
  if (param_3 != 0) {
    *param_1 = (undefined1)*param_2;
  }
}

// 0x06038d8c: clear a 13-word structure (three words, then ten more); returns 10
undefined4 f_06038d8c(Ptr<undefined4> param_1)
{
  param_1[0] = 0;
  param_1[1] = 0;
  param_1[2] = 0;
  for (int i = 0; i < 10; i++) {
    param_1[3 + i] = 0;
  }
  return 10;
}

// 0x06038dae: push param_2 onto the ten-entry ring at param_1 (write index, read index, count, entries); 1 when
// pushed, 0 when full
undefined4 f_06038dae(Ptr<int> param_1, int param_2)
{
  if ((int)param_1[2] < 10) {
    param_1[(int)param_1[0] + 3] = param_2;
    const int next = (int)param_1[0] + 1;
    param_1[0] = next;
    if (next > 9) {
      param_1[0] = 0;
    }
    param_1[2] = (int)param_1[2] + 1;
    return 1;
  }
  return 0;
}

// 0x06038de2: pop the oldest entry of the ring at param_1 (clearing its slot); 0 when empty
undefined4 f_06038de2(int param_1)
{
  if (G<int>(param_1 + 8) == 0) {
    return 0;
  }
  const uint slot = (uint)(G<int>(param_1 + 4) * 4 + param_1 + 0xc);
  const undefined4 v = G<undefined4>(slot);
  G<undefined4>(slot) = 0;
  G<int>(param_1 + 4) = G<int>(param_1 + 4) + 1;
  G<int>(param_1 + 8) = G<int>(param_1 + 8) + -1;
  if (G<int>(param_1 + 4) > 9) {
    G<int>(param_1 + 4) = 0;
  }
  return v;
}

// 0x06038e16: reset the sound command interface at param_1: state 0, area -1, the command and reply words in
// sound RAM (0x25a03c20, 0x25a03efe), an empty command ring
void f_06038e16(Ptr<undefined4> param_1)
{
  param_1[0] = 0;
  param_1[1] = 0xffffffff;
  param_1[2] = 0x25a03c20;
  param_1[3] = 0x25a03efe;
  f_06038d8c(param_1 + 4);
}

// 0x06038e32: where a sound data block (16-byte entry param_1: kind, size, offset) goes in sound RAM: *param_2 the
// address (0x25a04000 for a kind > 0 without an offset), *param_3 the size; returns the offset (or the kind)
int f_06038e32(Ptr<int> param_1, Ptr<undefined4> param_2, Ptr<int> param_3)
{
  int r = param_1[2];
  uint dest = 0x25a00000;
  if (r == -1) {
    r = 0;
    if ((int)param_1[0] != 0) {
      r = param_1[0];
      *param_2 = 0x25a04000;
      *param_3 = (int)param_1[1];
      return r;
    }
  } else {
    dest = 0x25a00000 + (uint)(int)param_1[2];
  }
  *param_2 = dest;
  *param_3 = (int)param_1[1];
  return r;
}

// 0x06038e56: hand a block to the sound driver through its transfer window: wait for the command word to clear,
// post the transfer command, wait for the driver's 0xffff, copy param_2 bytes from param_1 to 0x25a04000 and clear
// the reply word (the 68000's side of this handshake: lib_snd.cpp's stand-in, polled in the waits)
undefined4 f_06038e56(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  G<undefined4>(0x060471f8) = param_3;
  while (G<int>(G<uint>(0x060471fc)) != 0) {
    sound_cpu_poll();
  }
  G<uint>(G<uint>(0x060471fc)) = 0xa00005ff;
  while (G<ushort>(G<uint>(0x06047200)) != 0xffff) {
    sound_cpu_poll();
  }
  f_06038d52(P<undefined1>(0x25a04000), P<undefined1>(param_1), param_2);
  G<ushort>(G<uint>(0x06047200)) = 0;
  return 0;
}

// 0x06038e9c: load the sound data file param_1 (an offset table whose entry 0 lists the blocks, kind 3 ending
// it) into sound RAM: kind 0 copied straight, kind 1 through the driver once it runs (0x060471f4 == 1)
void f_06038e9c(undefined4 param_1)
{
  f_06038d8c(P<undefined4>(0x06047204));
  Ptr<int> entry(f_06038d20(Ptr<uint>(param_1), 0));
  SatStack frame;
  Ptr<int> size = frame.alloc<int>(2);  // [0] the block's size, [1] its address
  for (int i = 1; (int)entry[0] != 3; i++) {
    f_06038e32(entry, P<undefined4>((size + 1).addr), size);
    if ((int)entry[0] == 0) {
      const int src = f_06038d20(Ptr<uint>(param_1), (uint)i);
      f_06038d52(P<undefined1>((uint)(int)size[1]), P<undefined1>(src), (uint)(int)size[0]);
    } else if ((int)entry[0] == 1) {
      G<int>(0x060471f8) = entry[3];
      if (G<int>(0x060471f4) == 1) {
        const int src = f_06038d20(Ptr<uint>(param_1), (uint)i);
        f_06038e56((undefined4)src, (undefined4)(int)size[0], (undefined4)(int)entry[3]);
      } else {
        const int src = f_06038d20(Ptr<uint>(param_1), (uint)i);
        f_06038d52(P<undefined1>((uint)(int)size[1]), P<undefined1>(src), (uint)(int)size[0]);
      }
    }
    entry += 4;
  }
}

// 0x06038f2e: return the word at 0x060471f8
undefined4 f_06038f2e()
{
  return G<undefined4>(0x060471f8);
}

// 0x06038f50: load the sound driver and its data: sound CPU off (SMPC SNDOFF), reset the command interface, set
// the sound chip's memory mode, clear 44 KB of sound RAM, load the file param_1, sound CPU on (SNDON) and wait for
// the driver's "OK" at 0x25a03c2a
void f_06038f50(undefined4 param_1)
{
  while ((G<byte>(0x20100063) & 1) == 1) {
  }
  G<byte>(0x20100063) = 1;
  G<byte>(0x2010001f) = 7;
  while ((G<byte>(0x20100063) & 1) != 0) {
  }
  f_06038e16(P<undefined4>(0x060471f4));
  G<ushort>(0x25b00400) = 0x200;
  f_0601932c(P<undefined1>(0x25a00000), 0, 0xb000);
  f_06038e9c(param_1);
  while ((G<byte>(0x20100063) & 1) == 1) {
  }
  G<byte>(0x20100063) = 1;
  G<byte>(0x2010001f) = 6;
  while ((G<byte>(0x20100063) & 1) != 0) {
  }
  while (G<ushort>(0x25a03c2a) != 0x4f4b) {
    sound_cpu_poll();
  }
  G<int>(0x060471f4) = 1;
}

// 0x06038fc8: when the sound command word is free, post the next queued command (0x06047204); 1 when the queue was
// empty, else 0 (the driver's stand-in takes the last command first: it would have by the next check)
undefined4 f_06038fc8()
{
  sound_cpu_poll();
  if (G<int>(G<uint>(0x060471fc)) == 0) {
    const int cmd = (int)f_06038de2(0x06047204);
    if (cmd == 0) {
      return 1;
    }
    G<int>(G<uint>(0x060471fc)) = cmd;
  }
  return 0;
}

// 0x06038ff4: send the sound command *param_1 (low byte forced to 0xff): straight to the command word when the
// queue is idle, else queued; returns 1 when sent or queued, 0 when the queue is full
undefined4 f_06038ff4(Ptr<uint> param_1)
{
  const uint cmd = *param_1 | 0xff;
  if (f_06038fc8() == 1) {
    G<uint>(G<uint>(0x060471fc)) = cmd;
    return 1;
  }
  return f_06038dae(P<int>(0x06047204), (int)cmd);
}

}  // namespace spe::game
