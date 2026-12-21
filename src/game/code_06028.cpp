// Ported from the decompiled main program (docs/porting.md): functions at 0x06028000-0x06028FFF, in address order.
#include "game/functions.h"
#include "game/lib.h"

namespace spe::game {

// 0x06028020: return obj+0x48 and store obj+0x78 through the out pointer
int f_06028020(int param_1, Ptr<int> param_2)
{
  *param_2 = param_1 + 0x78;
  return param_1 + 0x48;
}

// 0x0602802c: copy the 0xe4-byte record param_2 to param_1, give it param_3 as its entry buffer (+0x18) and copy the
// source's entries (8 bytes each, count at +0x14) into it
void f_0602802c(int param_1, int param_2, undefined4 param_3)
{
  f_060192e8(Ptr<undefined1>(param_1), Ptr<undefined1>(param_2), 0xe4);
  G<undefined4>(param_1 + 0x18) = param_3;
  f_060192e8(Ptr<undefined1>(param_3), Ptr<undefined1>(G<uint>(param_2 + 0x18)), G<int>(param_1 + 0x14) << 3);
  // (the odd steps' pad entries go with their entries, lib.h)
  odd_pad_copy(G<uint>(param_2 + 0x18), uint(param_3), uint(G<int>(param_1 + 0x14)) << 3);
}

// 0x0602805c: set the two words at obj+4 and obj+8
void f_0602805c(int param_1, undefined4 param_2, undefined4 param_3)
{
  *(Ptr<undefined4>)(param_1 + 4) = param_2;
  *(Ptr<undefined4>)(param_1 + 8) = param_3;
}

// 0x06028062: read the two words at obj+4 and obj+8 through out pointers
void f_06028062(int param_1, Ptr<undefined4> param_2, Ptr<undefined4> param_3)
{
  *param_2 = *(Ptr<undefined4>)(param_1 + 4);
  *param_3 = *(Ptr<undefined4>)(param_1 + 8);
}

// 0x0602806c: set obj+0x40, +0x44, +0x80 and copy 0x60 bytes from param_5 to obj+0x84
void f_0602806c(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4, undefined4 param_5)
{
  *(Ptr<undefined4>)(param_1 + 0x40) = param_2;
  *(Ptr<undefined4>)(param_1 + 0x44) = param_3;
  *(Ptr<undefined4>)(param_1 + 0x80) = param_4;
  f_060192e8(as<Ptr<undefined1>>(param_1 + 0x84), as<Ptr<undefined1>>(param_5), 0x60);
}

// 0x0602808c: read obj+0x40, +0x44, +0x80 through out pointers and copy the 0x60 bytes at obj+0x84 to param_5
void f_0602808c(int param_1, Ptr<undefined4> param_2, Ptr<undefined4> param_3, Ptr<undefined4> param_4,
                undefined4 param_5)
{
  *param_2 = G<undefined4>(param_1 + 0x40);
  *param_3 = G<undefined4>(param_1 + 0x44);
  *param_4 = G<undefined4>(param_1 + 0x80);
  f_060192e8(Ptr<undefined1>(param_5), Ptr<undefined1>(param_1 + 0x84), 0x60);
}

// 0x060280b2: difference of the words at obj+0x14 and obj+0xc
int f_060280b2(int param_1)
{
  return *(Ptr<int>)(param_1 + 0x14) - *(Ptr<int>)(param_1 + 0xc);
}

// 0x060280ba: append one 8-byte entry to the record's buffer (count at +0xc, capacity at +0x14); -1 when full,
// else the new count. Runs the pad check 0x06028104 first when the word at +4 is above 10
int f_060280ba(int param_1, undefined4 param_2)
{
  if (10 < G<int>(param_1 + 4)) {
    f_06028104();
  }
  if (G<int>(param_1 + 0x14) <= G<int>(param_1 + 0xc)) {
    return -1;
  }
  f_060192e8(Ptr<undefined1>(G<int>(param_1 + 0xc) * 8 + G<int>(param_1 + 0x18)), Ptr<undefined1>(param_2), 8);
  int count = G<int>(param_1 + 0xc) + 1;
  G<int>(param_1 + 0xc) = count;
  return count;
}

// 0x06028104: act on the pad bits at 0x06006614: a direction bit (0x70) or 0x1000/0x4000/0x8000 sets the request at
// 0x06006788 (10, 7, 9, 8), 0x700 and 0x2000 hand over to 0x060234a8 / 0x0602371c (r0 is a scratch offset at the rts)
undefined4 f_06028104()
{
  const uint pad = G<ushort>(0x06006614);
  if ((pad & 0x70) != 0) {
    G<int>(0x06006788) = 10;
    return 0x588;
  }
  if ((pad & 0x700) != 0) {
    f_060234a8(0);
    return 0;
  }
  if ((pad & 0x1000) != 0) {
    G<int>(0x06006788) = 7;
    return 0x588;
  }
  if ((pad & 0x2000) != 0) {
    f_0602371c(0);
    return 0;
  }
  if ((pad & 0x4000) != 0) {
    G<int>(0x06006788) = 9;
    return 0x588;
  }
  if ((pad & 0x8000) != 0) {
    G<int>(0x06006788) = 8;
    return 0x588;
  }
  return 0x414;
}

// 0x06028192: replay the next recorded 8-byte pad entry of the record into 0x06045eb0 (none left: return 0): its
// pressed bits keep only those of the recorded button's mapping and 0x800; with param_3 set, bit 0x800 comes from
// the live pad at param_2 and the pad check 0x06028104 runs. Returns 0x06045eb0
Ptr<undefined> f_06028192(int param_1, int param_2, int param_3)
{
  if (G<int>(param_1 + 0xc) <= G<int>(param_1 + 0x10)) {
    return Ptr<undefined>(0u);
  }
  SatStack frame;
  Ptr<int> out = frame.alloc<int>(1);
  const int map = f_06028020(param_1, out);
  f_060192e8(P<undefined1>(0x06045eb0), Ptr<undefined1>(G<int>(param_1 + 0x10) * 8 + G<int>(param_1 + 0x18)), 8);
  G<int>(param_1 + 0x10) = G<int>(param_1 + 0x10) + 1;
  uint pressed = ~(uint)(int)G<short>(0x06045eb2);
  const int entry = (int)f_060217ac(0x06045eb0, 0);
  uint bits = 0;
  if (entry != -1) {
    bits = (uint)(int)G<short>(entry * 0x10 + map + 0xc);
  }
  pressed &= ~(bits | 0x800);
  if (param_3 == 0) {
    G<ushort>(0x06045eb2) = (ushort)~pressed;
  }
  else {
    pressed |= ~(uint)(int)G<short>(param_2 + 2) & 0x800;
    G<ushort>(0x06045eb2) = (ushort)~pressed;
    f_06028104();
  }
  return P<undefined>(0x06045eb0);
}

// 0x0602822a: clear obj+0x10 and return the word at obj+0xc
undefined4 f_0602822a(int param_1)
{
  *(Ptr<undefined4>)(param_1 + 0x10) = 0;
  return *(Ptr<undefined4>)(param_1 + 0xc);
}

// 0x06028232: save obj+0xc into slot param_2 (0..7) of the table at obj+0x1c; -1 if out of range
int f_06028232(int param_1, int param_2)
{
  if (7 < param_2) {
    return -1;
  }
  *(Ptr<undefined4>)(param_2 * 4 + param_1 + 0x1c) = *(Ptr<undefined4>)(param_1 + 0xc);
  return param_2;
}

// 0x06028270: restore obj+0x10 from slot param_2 (0..7) of the table at obj+0x1c; 0, or -1 if out of range
undefined4 f_06028270(int param_1, int param_2)
{
  if ((param_2 < 8) && (-1 < param_2)) {
    *(Ptr<undefined4>)(param_1 + 0x10) = *(Ptr<undefined4>)(param_2 * 4 + param_1 + 0x1c);
    return 0;
  }
  return 0xffffffff;
}

// 0x06028290: reset the state word at 0x06045eb8 and run 0x060279c4
void f_06028290()
{
  G<undefined4>(0x06045eb8) = 0;
  f_060279c4();
}

// 0x0602829a: poll 0x06027f80; when it reports 0 set the state word at 0x06045eb8 to 2; return the state
undefined4 f_0602829a()
{
  if (f_06027f80() == 0) {
    G<undefined4>(0x06045eb8) = 2;
  }
  return G<undefined4>(0x06045eb8);
}

// 0x060282c0: set the flag 0x06045ecc to whether 0x060066c4 is nonzero, clear the word at 0x06045ec0 and go to the
// next step (0x06045ebc)
void f_060282c0()
{
  G<uint>(0x06045ecc) = G<int>(0x060066c4) != 0 ? 1 : 0;
  G<int>(0x06045ec0) = 0;
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
}

// 0x060282e0: enter the new score (0x06045ec8) in the ranking: find the first entry it beats (lower is better) in the
// table of 5 records of 12 bytes (check mode 2, 0x060284e4) or of 10 records of 16 bytes (0x06028534), shift the lower
// entries down unless the check mode byte 0x06006b58 is 2, store the score, and leave the rank in 0x06045ec4 (-1 when
// it did not make the list); rank 0 sets 0x06006bf0 (mode 2) or 0x06006be8 (modes 4 to 6); go to the next step
void f_060282e0()
{
  f_0602a7e4(1);
  f_0603af04(0xff00, 4);
  G<int>(0x06045ec4) = -1;
  G<undefined4>(0x06006bf0) = 0;
  if (G<int>(0x06006228) != 0xb) {
    bool found = false;
    if (G<char>(0x06004e39) == 2) {
      const uint table = f_060284e4().addr;
      for (int i = 0; i < 5 && !found; i++) {
        const uint entry = table + i * 0xc;
        if (G<int>(0x06045ec8) < G<int>(entry)) {
          if ((G<uint>(0x06006b58) & 0xff) != 2) {
            for (int j = 4; j > i; j--) {
              const uint dst = table + j * 0xc;
              const uint src = table + (j - 1) * 0xc;
              G<undefined4>(dst) = G<undefined4>(src);
              for (int k = 0; k < 8; k++) {
                G<undefined1>(dst + 4 + k) = G<undefined1>(src + 4 + k);
              }
            }
            G<int>(entry) = G<int>(0x06045ec8);
          }
          found = true;
          G<int>(0x06045ec4) = i;
        }
      }
      if (G<int>(0x06045ec4) == 0) {
        G<undefined4>(0x06006bf0) = 1;
      }
    } else {
      const uint table = f_06028534().addr;
      for (int i = 0; i < 10 && !found; i++) {
        const uint entry = table + i * 0x10;
        if (G<int>(0x06045ec8) < G<int>(entry)) {
          if ((G<uint>(0x06006b58) & 0xff) != 2) {
            for (int j = 9; j > i; j--) {
              const uint dst = table + j * 0x10;
              const uint src = table + (j - 1) * 0x10;
              G<undefined4>(dst) = G<undefined4>(src);
              G<undefined1>(dst + 0xe) = G<undefined1>(src + 0xe);
              G<undefined1>(dst + 0xd) = G<undefined1>(src + 0xd);
              G<undefined1>(dst + 0xf) = G<undefined1>(src + 0xf);
              for (int k = 0; k < 8; k++) {
                G<undefined1>(dst + 4 + k) = G<undefined1>(src + 4 + k);
              }
            }
            G<int>(entry) = G<int>(0x06045ec8);
          }
          found = true;
          G<int>(0x06045ec4) = i;
          const char mode = G<char>(0x06004e39);
          if ((mode == 4 || mode == 5 || mode == 6) && i == 0) {
            G<undefined1>(0x06006be8) = 1;
          }
        }
      }
    }
  }
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  f_0601aea8();
}

// 0x0602848a: read the current selection into four out words: the byte at 0x06004e60 (param_1); the word at
// 0x06006228 folded to 4 when 10 or more, else reduced by 6 when above 5 (param_2); the word at 0x06006224 (param_3);
// the byte at 0x06006bac, with param_4 = 0 when it is -1, else 1. Returns that byte
int f_0602848a(Ptr<int> param_1, Ptr<int> param_2, Ptr<undefined4> param_3, Ptr<undefined4> param_4)
{
  *param_1 = (int)G<char>(0x06004e60);
  const int value = G<int>(0x06006228);
  *param_2 = value;
  if (value < 10) {
    if (5 < *param_2) {
      *param_2 = *param_2 - 6;
    }
  }
  else {
    *param_2 = 4;
  }
  *param_3 = G<undefined4>(0x06006224);
  const int pad = (int)G<char>(0x06006bac);
  if (pad == -1) {
    *param_4 = 0;
    return -1;
  }
  *param_4 = 1;
  return pad;
}

// 0x060284e4: address in the table at 0x060034b8 of the current selection: the four values of 0x0602848a scaled by
// 0x4b0, 0xf0, 0x78 (low byte) and 0x3c (signed byte) and added up
Ptr<undefined> f_060284e4()
{
  SatStack frame;
  Ptr<int> out = frame.alloc<int>(4);
  f_0602848a(out, out + 1, as<Ptr<undefined4>>(out + 2), as<Ptr<undefined4>>(out + 3));
  const int a = (short)((short)out[0] * 0x4b0);
  const int b = (short)((short)out[1] * 0xf0);
  const int c = ((uint)(ushort)out[2] * 0x78) & 0xff;
  const int d = (signed char)((short)out[3] * 0x3c);
  return Ptr<undefined>((uint)(0x060034b8 + d + c + b + a));
}

// 0x06028534: address of the record in the 0x06002ab8 / 0x06003058 / 0x06004c28 / 0x060032d8 tables chosen by the mode
// byte at 0x06004e39 (records of 0xa0 bytes, 0x1e0 per page); the sub-index comes from the bytes at 0x06004e5b and
// 0x06004e3c
Ptr<undefined> f_06028534()
{
  const int mode = G<char>(0x06004e39);
  const int sel = G<char>(0x06004e5b);
  const int row = (short)((ushort)G<byte>(0x06004e3c + sel) * 0xa0);
  int addr;
  if (mode == 3) {
    return Ptr<undefined>((uint)(int)(short)((short)G<int>(0x0600622c) * 0xa0) + 0x06003058);
  }
  if (mode == 4) {
    return Ptr<undefined>(0x06004c28);
  }
  if (mode == 5) {
    return Ptr<undefined>(0x06004c28 + 0xa0);
  }
  if (mode == 6) {
    return Ptr<undefined>(0x06004c28 + 0x140);
  }
  if (mode == 7) {
    addr = 0x060032d8 + row;
  }
  else if (sel != 0) {
    addr = 0x06002ab8 + row + 0x3c0;
  }
  else {
    addr = 0x06002ab8 + (short)((short)G<int>(0x06045ecc) * 0x1e0) + row;
  }
  return Ptr<undefined>((uint)addr);
}

// 0x06028600: advance the step index at 0x06045ebc by 1 (mode 2 with the flag at 0x06006be9 set, state not 11 and no
// save check mode 2) or by 3; by 1 also when 0x06045ec4 is not negative, the check mode is not 2 and bit 0 of the byte
// at 0x06004e3e is set (r0 at the rts is only scratch, so it returns nothing)
void f_06028600()
{
  if (G<byte>(0x06004e39) == 2 && G<char>(0x06006be9) == 1 && G<int>(0x06006228) != 0xb &&
      (G<uint>(0x06006b58) & 0xff) != 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
    return;
  }
  if (G<int>(0x06045ec4) < 0 || (G<uint>(0x06006b58) & 0xff) == 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 3;
  } else if ((G<byte>(0x06004e3e) & 1) != 1) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 3;
  } else {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
}

// 0x06028666: start a race-setup step: set up with 0x06020486(0x20), copy the setup words into 0x0600625c..0x06006264,
// run the handler at 0x0606e004 and count a frame
void f_06028666()
{
  f_06020486(0x20);
  G<undefined4>(0x06006840) = 2;
  G<uint>(0x06006260) = (uint)G<byte>(0x06004e3e);
  G<undefined4>(0x0600625c) = G<undefined4>(0x06006228);
  G<undefined4>(0x06006254) = G<undefined4>(0x0600620c);
  G<undefined4>(0x06006258) = G<undefined4>(0x06006224);
  G<undefined4>(0x06006264) = 0;
  CodeRef{G<uint>(0x0606e004)}();
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
}

// 0x060286ac: call the handler at 0x0606e004, count a frame when the state at 0x06006270 is 2, return the state
int f_060286ac()
{
  CodeRef{G<uint>(0x0606e004)}();
  if (G<int>(0x06006270) == 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
  return G<int>(0x06006270);
}

// 0x060286fc: write the player's name (0x06006274, 3 or 7 characters by the byte at 0x06004e3e, padded with 0x2e) into
// the ranking: for check mode 2 with the flag 0x06006be9 = 1, state not 0xb and check byte not 2, first into the
// record of the table at 0x06002478 chosen by the current selection (0x0602848a), then into the record of the rank
// 0x06045ec4 in the table of the mode (0x060284e4 or 0x06028534), with the course bytes and the 0x80 marks; go to
// the next step (r0 at the rts is scratch: it returns nothing)
void f_060286fc()
{
  SatStack frame;
  Ptr<int> out = frame.alloc<int>(4);
  const int rank = G<int>(0x06045ec4);
  const int count = (G<byte>(0x06004e3e) < 2) ? 3 : 7;
  const int state = G<int>(0x06006228);
  if (G<byte>(0x06004e39) == 2 && G<char>(0x06006be9) == 1 && state != 0xb &&
      (G<uint>(0x06006b58) & 0xff) != 2) {
    f_0602848a(out, out + 1, as<Ptr<undefined4>>(out + 2), as<Ptr<undefined4>>(out + 3));
    const int a = (short)((short)out[0] * 0xf0);
    const int b = (int)((uint)(out[1] * 0x30) & 0xff);
    const int c = (signed char)(out[2] * 0x18);
    const int d = (signed char)(out[3] * 0xc);
    const uint rec = 0x06002478 + a + b + c + d;
    for (int i = 0; i < 7; i++) {
      G<undefined1>(rec + 4 + i) = 0x2e;
    }
    for (int i = 0; i < count; i++) {
      G<undefined1>(rec + 4 + i) = G<undefined1>(0x06006274 + i);
    }
    if (state == 6 || state == 7 || state == 8 || state == 9) {
      G<byte>(rec + 4) = G<byte>(rec + 4) | 0x80;
    }
    G<undefined4>(rec) = G<undefined4>(0x06006c0c);
  }
  if (G<int>(0x06045ec4) < 0 || (G<uint>(0x06006b58) & 0xff) == 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
    return;
  }
  if (G<byte>(0x06004e39) == 2) {
    const uint rec = f_060284e4().addr + rank * 0xc;
    for (int i = 0; i < 7; i++) {
      G<undefined1>(rec + 4 + i) = 0x2e;
    }
    for (int i = 0; i < count; i++) {
      G<undefined1>(rec + 4 + i) = G<undefined1>(0x06006274 + i);
    }
    if (state == 6 || state == 7 || state == 8 || state == 9) {
      G<char>(rec + 4) = (char)(G<char>(rec + 4) | 0x80);
    }
  } else {
    const uint rec = f_06028534().addr + rank * 0x10;
    G<undefined1>(rec + 0xc) = G<undefined1>(0x06004e69);
    G<undefined1>(rec + 0xe) = G<undefined1>(0x0600625b);
    G<undefined1>(rec + 0xd) = G<undefined1>(0x06006257);
    G<undefined1>(rec + 0xf) = G<undefined1>(0x0600625f);
    for (int i = 0; i < 7; i++) {
      G<undefined1>(rec + 4 + i) = 0x2e;
    }
    for (int i = 0; i < count; i++) {
      G<undefined1>(rec + 4 + i) = G<undefined1>(0x06006274 + i);
    }
    if (G<byte>(0x06004e39) == 0 && G<char>(0x06004e37) != 1) {
      G<char>(rec + 0xf) = (char)(G<char>(rec + 0xf) | 0x80);
    }
  }
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
}

// 0x06028952: copy the ranking into the display tables: for the mode 2 table (0x060284e4, 5 records of 12 bytes) or the
// other (0x06028534, 10 of 16) unless the check byte 0x06006b58 is 2, set the rank 0x06006938 and the name length
// 0x06006858, the record pointers (0x060068e8, record + 4) and the values of the library call 0x060d01e4 (0x06006898)
// and, for the other table, the three course byte tables 0x0600685c, 0x06006870 and 0x06006884; clear 0x0600693c,
// run the handler at 0x0606e008 and go to the next step
void f_06028952()
{
  if (G<char>(0x06004e39) == 2) {
    const uint table = f_060284e4().addr;
    if ((G<uint>(0x06006b58) & 0xff) != 2) {
      G<undefined4>(0x06006938) = G<undefined4>(0x06045ec4);
      G<uint>(0x06006858) = (uint)G<byte>(0x06004e3e);
      for (int i = 0; i < 5; i++) {
        const uint entry = table + i * 0xc;
        G<uint>(0x060068e8 + i * 4) = entry + 4;
        G<uint>(0x06006898 + i * 4) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(entry));
      }
    }
  } else {
    const uint table = f_06028534().addr;
    if ((G<uint>(0x06006b58) & 0xff) != 2) {
      G<undefined4>(0x06006938) = G<undefined4>(0x06045ec4);
      G<uint>(0x06006858) = (uint)G<byte>(0x06004e3e);
      for (int i = 0; i < 10; i++) {
        const uint entry = table + i * 0x10;
        G<undefined1>(0x0600685c + i) = G<undefined1>(entry + 0xe);
        G<undefined1>(0x06006870 + i) = G<undefined1>(entry + 0xd);
        G<undefined1>(0x06006884 + i) = G<undefined1>(entry + 0xf);
        G<uint>(0x060068e8 + i * 4) = entry + 4;
        G<uint>(0x06006898 + i * 4) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(entry));
      }
    }
  }
  G<undefined4>(0x0600693c) = 0;
  CodeRef{G<uint>(0x0606e008)}();
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
}

// 0x06028a90: call the handler at 0x0606e008, count a frame when the state at 0x06006944 is 2, return the state
int f_06028a90()
{
  CodeRef{G<uint>(0x0606e008)}();
  if (G<int>(0x06006944) == 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
  return G<int>(0x06006944);
}

// 0x06028ab8: run the step at index (0x06045ebc & 15) of the table at 0x0603e484; at a null entry restart the index at
// 0. Returns the step's result, or the table address at a null entry (r0 at the rts)
Ptr<Ptr<undefined>> f_06028ab8()
{
  const uint step = G<uint>(0x0603e484 + (G<uint>(0x06045ebc) & 0xf) * 4);
  if (step == 0) {
    G<uint>(0x06045ebc) = 0;
    return Ptr<Ptr<undefined>>(0x0603e484u);
  }
  return Ptr<Ptr<undefined>>(CodeRef{step}());
}

// 0x06028ab0: set the word at 0x06045ec0 to 2
void f_06028ab0()
{
  G<undefined4>(0x06045ec0) = 2;
}

// 0x06028ae0: restart the step counter, remember param_1 at 0x06045ec8 and run the current step of the table at
// 0x0603e4d8 (0x06028b68) when 0x06006948 is 1 or the mode byte is 8, else of the table at 0x0603e484
void f_06028ae0(undefined4 param_1)
{
  G<undefined4>(0x06045ebc) = 0;
  G<undefined4>(0x06045ec8) = param_1;
  if ((G<int>(0x06006948) != 1) && (G<char>(0x06004e39) != '\b')) {
    f_06028ab8();
    return;
  }
  f_06028b68();
}

// 0x06028b34: run the current step of the table at 0x0603e4d8 (0x06028b68) when 0x06006948 is 1 or the mode byte
// is 8, else of the table at 0x0603e484; returns 2 when the word at 0x06045ec0 is 2, else 1
undefined4 f_06028b34()
{
  if ((G<int>(0x06006948) == 1) || (G<char>(0x06004e39) == '\b')) {
    f_06028b68();
  }
  else {
    f_06028ab8();
  }
  return G<int>(0x06045ec0) == 2 ? 2 : 1;
}

// 0x06028b68: run the step at index (0x06045ebc & 15) of the table at 0x0603e4d8; at a null entry restart the index
void f_06028b68()
{
  const uint step = G<uint>(0x0603e4d8 + (G<uint>(0x06045ebc) & 0xf) * 4);
  if (step != 0) {
    CodeRef{step}();
    return;
  }
  G<uint>(0x06045ebc) = 0;
}

// 0x06028b92: run f_060200c0 on the 0x0603e518 / 0x0606e000 pair, clear both state words and count one
void f_06028b92()
{
  f_060200c0(as<undefined4>(P<char>(0x0603e518)), as<undefined4>(P<undefined4>(0x0606e000)));
  G<undefined4>(0x0600693c) = 0;
  G<undefined4>(0x06006944) = 0;
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
}

// 0x06028bb6: call the handler at 0x0606e004, count a frame when the state at 0x06006944 is 2, return the state
int f_06028bb6()
{
  CodeRef{G<uint>(0x0606e004)}();
  if (G<int>(0x06006944) == 2) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
  return G<int>(0x06006944);
}

// 0x06028bd6: clear the word at 0x06006658 and set the word at 0x06045ec0 to 2
void f_06028bd6()
{
  G<int>(0x06006658) = 0;
  G<int>(0x06045ec0) = 2;
}

// 0x06028c18: set up the VDP2 screens through the library table at 0x06006000: clear the pages of screens 4 and 0x10
// (blank scroll data from 0x00200000), pass param_1 and the table at 0x06041210, and bind the two screens' pattern
// areas (0x25e60000/0x25e64000, and 0x25e68000/0x25e6c000 for screen 0x10 when param_2 is set)
void f_06028c18(undefined4 param_1, int param_2)
{
  const uint lib = 0x06006000;
  SatStack frame;
  const uint cfg = frame.alloc<undefined1>(28).addr;  // 7 words: flags in the first bytes, four pointers at +12
  CodeRef{G<uint>(lib + 0x18)}(0);
  G<undefined2>(0x060472d2) = 0;
  // r6 = 3 too (0x06028C32, copied to r4 in the delay slot; Ghidra drops it): 704-wide hi-res, as the oracle's trophy
  // screen shows (the port drew it 320 wide until 2026-12-17, gate dwp_trophy300).
  CodeRef{G<uint>(lib + 0x6c)}(3, 0, 3);
  CodeRef{G<uint>(lib + 0x70)}(4, 6, 0);
  CodeRef{G<uint>(lib + 0x70)}(0x10, 5, 0);
  CodeRef{G<uint>(lib + 0x28)}(4);
  CodeRef{G<uint>(lib + 0x30)}(0, 0x00200000);
  CodeRef{G<uint>(lib + 0x64)}(0x00010000, 0x00010000);
  CodeRef{G<uint>(lib + 0x28)}(0x10);
  CodeRef{G<uint>(lib + 0x30)}(0, 0x00200000);
  CodeRef{G<uint>(lib + 0x64)}(0x00010000, 0x00010000);
  CodeRef{G<uint>(lib + 0x2c)}();
  G<undefined1>(cfg) = 0;
  CodeRef{G<uint>(lib + 0x68)}(4, cfg);
  G<undefined1>(cfg) = 0;
  CodeRef{G<uint>(lib + 0x68)}(0x10, cfg);
  CodeRef{G<uint>(lib + 0xf8)}(param_1);
  CodeRef{G<uint>(lib + 0x108)}(0x06041210);
  G<undefined1>(cfg) = 1;
  G<undefined1>(cfg + 2) = 0;
  G<undefined1>(cfg + 1) = 0;
  G<undefined1>(cfg + 6) = 0;
  G<undefined1>(cfg + 5) = 1;
  G<undefined1>(cfg + 3) = 0;
  G<uint>(cfg + 12) = 0x25e60000;
  G<uint>(cfg + 16) = 0x25e64000;
  G<uint>(cfg + 20) = 0x25e60000;
  G<uint>(cfg + 24) = 0x25e64000;
  CodeRef{G<uint>(lib + 0x68)}(4, cfg);
  if (param_2 == 0) {
    CodeRef{G<uint>(lib + 0x3c)}(4, 7);
  }
  else {
    CodeRef{G<uint>(lib + 0x3c)}(4, 6);
    G<uint>(cfg + 12) = 0x25e68000;
    G<uint>(cfg + 16) = 0x25e6c000;
    G<uint>(cfg + 20) = 0x25e68000;
    G<uint>(cfg + 24) = 0x25e6c000;
    CodeRef{G<uint>(lib + 0x68)}(0x10, cfg);
  }
  CodeRef{G<uint>(lib + 0x3c)}(0x10, 7);
  CodeRef{G<uint>(lib + 0x18)}(1);
}

// 0x06028d68: when neither of the bytes 0x06004e16 / 0x06004e17 is 3 move the step 0x06045ebc on by 5; else run
// 0x06028c18 with the screen of the side below 3 (or the one for both) and set the byte(s) to 4, start 0x060254fe(0x7e),
// move the step on by 1 and tail call 0x0602a1c0(0x13c)
void f_06028d68()
{
  if (G<char>(0x06004e16) != 3 && G<char>(0x06004e17) != 3) {
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 5;
    return;
  }
  if (G<char>(0x06004e16) < 3) {
    f_06028c18(0x0603e528, 0);
    G<char>(0x06004e17) = 4;
  } else if (G<char>(0x06004e17) < 3) {
    f_06028c18(0x0603e534, 0);
    G<char>(0x06004e16) = 4;
  } else {
    f_06028c18(0x0603e540, 0);
    G<char>(0x06004e16) = 4;
    G<char>(0x06004e17) = 4;
  }
  f_060254fe(0x7e);
  G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  f_0602a1c0(0x13c);
}

// 0x06028de4: when 0x0602a292 reports 0 and a button of mask 0xe00 is down in the pad word 0x06006614, start
// 0x0602a20e(0x13c) and move the step 0x06045ebc on by 1 when both bytes 0x06004e16 / 0x06004e17 are 3 or more, else by 3
void f_06028de4()
{
  if (f_0602a292() == 0 && (G<ushort>(0x06006614) & 0xe00) != 0) {
    f_0602a20e(0x13c);
    if (G<char>(0x06004e16) >= 3 && G<char>(0x06004e17) >= 3) {
      G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
    }
    else {
      G<int>(0x06045ebc) = G<int>(0x06045ebc) + 3;
    }
  }
}

// 0x06028e30: when 0x0602a292 reports 0, set up the screens for 0x0603e54c, count a step and start 0x0602a1c0(0x13c)
int f_06028e30()
{
  int result = f_0602a292();
  if (result == 0) {
    f_06028c18(0x0603e54c, 0);
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
    result = f_0602a1c0(0x13c);
  }
  return result;
}

// 0x06028e8e: when 0x0602a292 reports 0 and a button of 0xe00 is pressed, run 0x0602a20e(0x13c) and count a step
int f_06028e8e()
{
  int result = f_0602a292();
  if ((result == 0) && ((G<ushort>(0x06006614) & 0xe00) != 0)) {
    result = f_0602a20e(0x13c);
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
  return result;
}

// 0x06028ebc: when 0x0602a292 reports 0, run 0x0602a49a(0) and 0x0603ba90(0, 0x13c, 0, 0, 0) and count a step
// (0x06045ebc)
void f_06028ebc()
{
  if (f_0602a292() == 0) {
    f_0602a49a(0);
    f_0603ba90(0, 0x13c, 0, 0, 0);
    G<int>(0x06045ebc) = G<int>(0x06045ebc) + 1;
  }
}

// 0x06028ef0: set up the screens for 0x0603e558 with the second screen's pattern areas
void f_06028ef0()
{
  f_06028c18(0x0603e558, 1);
}

// 0x06028f18: CRC-16 (polynomial 0x1021, start 0xffff) of param_2 bytes at param_1 followed by the two bytes of
// param_3 (high first): 0 when param_3 is the stored CRC of the data; the result is sign-extended
int f_06028f18(Ptr<undefined1> param_1, uint param_2, uint param_3)
{
  uint acc = (uint(param_1[0]) << 16) | (uint(param_1[1]) << 8) | uint(param_1[2]);
  acc ^= 0x00ffff00;
  const std::uint8_t tail[2] = {std::uint8_t(param_3 >> 8), std::uint8_t(param_3)};
  uint next = 3;
  int tail_used = 0;
  bool feed = false;
  for (;;) {
    acc <<= 4;
    const uint top = acc >> 24;
    if (top != 0) {
      acc ^= top * 0x01102100u;
    }
    if (feed) {
      if (next < param_2) {
        acc = (acc & ~0xffu) | uint(param_1[next]);
        next++;
      }
      else if (tail_used == 0 || tail_used == 1) {
        acc = (acc & ~0xffu) | tail[tail_used];
        tail_used++;
      }
      else {
        break;
      }
    }
    feed = !feed;
  }
  return (int)(short)(ushort)(acc >> 8);
}

// 0x06028fea: query the backup devices into the status words at param_3 (0x0603bc98) and note at 0x06045ed0 whether
// a second device (the cartridge) is there
undefined4 f_06028fea(undefined4 param_1, undefined4 param_2, int param_3)
{
  undefined4 result = f_0603bc98(param_1, param_2, param_3);
  G<int>(0x06045ed0) = (G<short>(param_3 + 4) != 0) ? 1 : 0;
  return result;
}

}  // namespace spe::game
