#include "game/extras.h"
#include "game/functions.h"

namespace spe::game {

// 0x36072020: draw the screen's pieces: set up the layers, then tail-call 0x06071108
void f_36072020()

{
  f_36070888(0, 0x19, 6, 1);
  f_36072062(0, 0xe, 0x1c);
  f_360721b0(0, 0xc, 0x20, 0);
  f_360709de(0x33, 0x12, 0, 0);
  f_36070b14(0, 0, 0, 0);
  f_3607226c();
  f_36070f1a(0x33, 0x12);
  f_36070ff2();
  f_36071108();
}

// 0x36072062: draw the choice boxes of slot param_1 at (param_2, param_3) of the map at 0x25e40000: a 24x3 background,
// then, by the state byte at 0x0607402e: 1 = two pictures (0x3d, 0x3e; one of them lit by the byte at 0x06074030,
// both plain in the second half of the 40-step cycle of the word at 0x06074048), 2 = up to four pictures (0x3f + i,
// 6 cells apart) for the entries set in the tables at 0x06074034 and 0x0607403c
void f_36072062(int param_1, int param_2, undefined4 param_3)

{
  f_3607134a(param_2, param_3, 0x25e40000, 0, 0x18, 3);
  const int state = G<char>(0x0607402e + param_1);
  if (state == 1) {
    // 0x0606e314 is the compiler's unsigned remainder
    int left;
    int right;
    if (G<uint>(0x06074048) % 40 < 20) {
      if (G<char>(0x06074030 + param_1) != 0) {
        left = 0xe;
        right = 0xf;
      }
      else {
        left = 0xf;
        right = 0xe;
      }
    }
    else {
      left = 0xe;
      right = 0xe;
    }
    int entry = f_360711b8(0x060ac000, 0x3d);
    f_360711e6(param_2, param_3, 0x25e40000, as<Ptr<short>>(entry + 4), 2, left, 0xb, 3);
    entry = f_360711b8(0x060ac000, 0x3e);
    f_360711e6(param_2 + 0xb, param_3, 0x25e40000, as<Ptr<short>>(entry + 4), 2, right, 0xb, 3);
    return;
  }
  if (state != 2) {
    return;
  }
  int x = param_2;
  for (int i = 0; i < 4; i = i + 1) {
    if (G<char>(0x06074034 + i + param_1 * 4) == 1 || G<char>(0x0607403c + i + param_1 * 4) == 1) {
      int palette;
      if (i == G<char>(0x06006bac + param_1) &&
          (3 < G<int>(0x06074014 + param_1 * 4) || G<uint>(0x06074048) % 40 < 20)) {
        palette = 0xf;
      }
      else {
        palette = 0xe;
      }
      const int entry = f_360711b8(0x060ac000, i + 0x3f);
      f_360711e6(x, param_3, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 6, 3);
      x = x + 6;
    }
  }
}

// 0x360721b0: draw picture 0x43 at (param_2, param_3) of the map at 0x25e40000 when the byte at 0x06074029 is 1 and the
// entries of slot param_1 in the tables at 0x0607402a and 0x06074014 are 0, otherwise clear a 19x5 block there
void f_360721b0(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)

{
  if (G<char>(0x06074029) == 1 && G<char>(0x0607402a + param_1) == 0 && G<int>(0x06074014 + param_1 * 4) == 0) {
    const int entry = f_360711b8(0x060ac000, 0x43);
    f_360711e6(param_2, param_3, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 8, 0x13, 5);
    return;
  }
  f_3607134a(param_2, param_3, 0x25e40000, 0, 0x13, 5);
}

// 0x3607226c: draw three pictures in a row at line 47 of the map at 0x25e40000: 0x37 at 11 (lit 8 or plain 1 by the
// table at 0x06006b94 for the byte at 0x06004e60 and the byte at 0x06004e61), 0x1d at 36 and 0x1e at 46 (the two
// choice colours come from the byte at 0x06004e62 and from 9 / 2 by whether either word at 0x06074014 is 6)
void f_3607226c()

{
  const bool lit = G<int>(0x06006b94 + G<char>(0x06004e60) * 4) != 0 && G<char>(0x06004e61) != 1;
  const int colour = (G<int>(0x06074014) == 6 || G<int>(0x06074018) == 6) ? 9 : 2;
  int colourA;
  int colourB;
  if (G<char>(0x06004e62) == 1) {
    colourA = colour;
    colourB = 5;
  }
  else {
    colourA = 5;
    colourB = colour;
  }
  int entry = f_360711b8(0x060ac000, 0x37);
  f_360711e6(0xb, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, lit ? 8 : 1, 0x11, 3);
  entry = f_360711b8(0x060ac000, 0x1d);
  f_360711e6(0x24, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colourA, 5, 3);
  entry = f_360711b8(0x060ac000, 0x1e);
  f_360711e6(0x2e, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colourB, 6, 3);
}

// 0x36072370: copy param_3 halfwords from param_2 to param_1
void f_36072370(Ptr<undefined2> param_1, Ptr<undefined2> param_2, int param_3)

{
  int iVar1;

  iVar1 = 0;
  if (0 < param_3) {
    do {
      iVar1 = iVar1 + 1;
      *param_1 = *param_2;
      param_1 = param_1 + 1;
      param_2 = param_2 + 1;
    } while (iVar1 < param_3);
  }
}

// 0x3607238c: fill param_3 halfwords at param_1 with param_2
void f_3607238c(Ptr<undefined2> param_1, undefined2 param_2, int param_3)

{
  int iVar1;

  iVar1 = 0;
  if (0 < param_3) {
    do {
      *param_1 = param_2;
      iVar1 = iVar1 + 1;
      param_1 = param_1 + 1;
    } while (iVar1 < param_3);
  }
}

// 0x360723a2 (SRCSCAVU 0x060723A2; no Ghidra function: called through a literal pool; from the disassembly): copy
// count words from src to dst.
void f_360723a2(uint dst, uint src, int count)
{
  for (int i = 0; i < count; i++) {
    G<uint>(dst + 4 * i) = G<uint>(src + 4 * i);
  }
}

// 0x360723c0: update the pad latches, then run the handler picked by the step counter at 0x0600693c
void f_360723c0()

{
  if (G<uint>(0x0600693c) == 0) {
    f_3606e852();
  }
  else {
    f_3606e89e();
    G<int>(0x06074048) = G<int>(0x06074048) + 2;
  }
  Ptr<Ptr<undefined>> handlers = P<Ptr<undefined>>(0x06073338);
  if ((Ptr<code>)handlers[G<uint>(0x0600693c) & 0xf] == (Ptr<code>)0x0) {
    G<uint>(0x0600693c) = 0;
  }
  else {
    CodeRef{to_u32((Ptr<code>)handlers[G<uint>(0x0600693c) & 0xf])}();
  }
}

// 0x36072410: a scene's per-field step: reset the VDP copy, run the hooks, count one more in 0x0600693c
void f_36072410()

{
  f_3606ed44();
  f_360715e8(0);
  f_3606ed5c();
  f_36072448();
  f_3607026a();
  f_360717da();
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x0600693c) = G<int>(0x0600693c) + 1;
}

// 0x36072448: empty
void f_36072448()

{
}

// 0x3607244c: when the two halfwords at 0x06073fac and 0x06073fb0 share a bit, run the hooks and set 0x06006944 to 2
void f_3607244c()

{
  if ((G<ushort>(0x06073fb0) & G<ushort>(0x06073fac)) != 0) {
    CodeRef{G<uint>(0x06006018)}(0);
    CodeRef{G<uint>(0x0600607c)}(2);
    f_360715e8(1);
    f_3606fcd4();
    G<undefined4>(0x06006944) = 2;
  }
}

// 0x360724cc: update the pad latches, then run the handler picked by the step counter at 0x06006210
void f_360724cc()

{
  if (G<uint>(0x06006210) == 0) {
    f_3606e852();
  }
  else {
    f_3606e89e();
    G<int>(0x06074048) = G<int>(0x06074048) + 2;
  }
  Ptr<Ptr<undefined>> handlers = P<Ptr<undefined>>(0x06073378);
  if ((Ptr<code>)handlers[G<uint>(0x06006210) & 0xf] == (Ptr<code>)0x0) {
    G<uint>(0x06006210) = 0;
  }
  else {
    CodeRef{to_u32((Ptr<code>)handlers[G<uint>(0x06006210) & 0xf])}();
  }
}

// 0x36072516: a scene's set-up step: reset the VDP copy, set the flag at 0x060065c4 from the byte at 0x06004e39,
// run the hooks and count one more in 0x06006210
void f_36072516()

{
  f_3606ed44();
  f_360715e8(0);
  G<uint>(0x060065c4) = (uint)(G<char>(0x06004e39) == '\x02');
  f_3606ed5c();
  f_360725bc();
  f_3606eae2();
  f_36071158(0);
  f_360700b0(0);
  f_36070106();
  CodeRef{G<uint>(0x06006060)}();
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x360725bc: reset the scene's state: clear the flags and words around 0x0607402e and 0x06074014, set the entry count
// at 0x06074024 (3, 4 with the byte at 0x06004e17 above 0, one more with the byte at 0x06004e15 equal to 1), the
// slot flags and the two selections, and the byte at 0x06004e62 from 0x06004e6a unless the table at 0x06006b94 has
// none for the byte at 0x06004e60 or the byte at 0x06004e61 is 1
void f_360725bc()

{
  G<undefined1>(0x0607402e) = 0;
  G<undefined1>(0x0607402f) = 0;
  G<undefined4>(0x060740b0) = 0xfffffe01;
  G<undefined4>(0x06076bac) = 1;
  G<undefined4>(0x0600621c) = 0;
  G<undefined4>(0x06006214) = 0;
  G<uint>(0x0600620c) = G<uint>(0x0600620c) & 7;
  f_360726bc();
  G<undefined4>(0x06074014) = 0;
  G<undefined4>(0x06074018) = 0;
  G<undefined4>(0x0607401c) = 0;
  G<undefined4>(0x06074020) = 0;
  G<char>(0x06074024) = 3;
  G<undefined1>(0x0606e030) = 0 < extras::unlock_saturn();
  if (G<undefined1>(0x0606e030) != 0) {
    G<char>(0x06074024) = 4;
  }
  G<undefined1>(0x0606e02f) = extras::unlock_saturn_course() == 1;
  if (G<undefined1>(0x0606e02f) != 0) {
    G<char>(0x06074024) = G<char>(0x06074024) + 1;
  }
  G<undefined1>(0x06074025) = 0;
  G<undefined1>(0x06074026) = 0;
  G<undefined1>(0x06074027) = G<undefined1>(0x06074025);
  G<undefined1>(0x06074028) = G<undefined1>(0x06074026);
  G<undefined1>(0x06074029) = 1 < extras::unlock_saturn();
  G<undefined1>(0x0607402a) = 0;
  G<undefined1>(0x0607402b) = 0;
  G<undefined1>(0x0607402c) = 0;
  for (int i = 0; i < 2; i = i + 1) {
    G<undefined1>(0x06074030 + i) = 0;
    G<undefined1>(0x06074032 + i) = G<undefined1>(0x06074030 + i);
    G<undefined1>(0x06006bac + i) = 0xff;
  }
  G<undefined4>(0x06006b80) = 0;
  G<undefined4>(0x06006b84) = 0;
  if (G<int>(0x06006b94 + G<char>(0x06004e60) * 4) == 0 || G<char>(0x06004e61) == 1) {
    G<undefined1>(0x06004e62) = 0;
  }
  else {
    G<undefined1>(0x06004e62) = G<undefined1>(0x06004e6a);
  }
}

// 0x360726bc: clear the word at 0x06076bb0
void f_360726bc()

{
  G<undefined4>(0x06076bb0) = 0;
}

// 0x3607271c: call 0x06070136 with 0x14; when it returns 2, count one more in 0x06006210
int f_3607271c()

{
  int iVar1;

  iVar1 = f_36070136(0x14);
  if (iVar1 == 2) {
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  return iVar1;
}

// 0x36072738: start a scene: set 0x06006218 to 0x352, clear 0x06006224 and 0x06076b98, pick the index at 0x06076b94
// (the byte at 0x06004e3a minus 1, or bits 1-2 of the word at 0x06074048 when it is 0; modulo 8) and its word of the
// table at 0x060733a8 for 0x06006228, set 0x0600622c to -1, draw, send two strings (0x060733e0, 0x060733ec) through
// the hook at 0x060060f8 and 0x2d through the one at 0x06006078, clear 0x06076ba4 and count one more in 0x06006210
void f_36072738()

{
  G<undefined4>(0x06006218) = 0x352;
  G<undefined4>(0x06006224) = 0;
  G<undefined4>(0x06076b98) = 0;
  const uint choice = G<byte>(0x06004e3a);
  if (choice == 0) {
    G<uint>(0x06076b94) = (G<uint>(0x06074048) >> 1) & 3;
  }
  else {
    G<uint>(0x06076b94) = choice - 1;
  }
  G<uint>(0x06076b94) = G<uint>(0x06076b94) & 7;
  G<uint>(0x06006228) = G<uint>(0x060733a8 + G<uint>(0x06076b94) * 4);
  G<undefined4>(0x0600622c) = 0xffffffff;
  f_36071e30();
  f_36071e60();
  CodeRef{G<uint>(0x060060f8)}(0x060733e0);
  CodeRef{G<uint>(0x060060f8)}(0x060733ec);
  CodeRef{G<uint>(0x06006078)}(0x2d);
  f_3606fd08();
  G<undefined4>(0x06076ba4) = 0;
  f_360715c4();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x360727c8: call 0x06070136 with 0x14; when it returns 1, make 0x06072858 the hook through 0x06006074 and count
// one more in 0x06006210; then run 0x060728b6
void f_360727c8()

{
  int iVar1;

  iVar1 = f_36070136(0x14);
  if (iVar1 == 1) {
    CodeRef{G<uint>(0x06006074)}(0x06072858);
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  f_360728b6(1, 0, G<int>(0x060740b0), 0, 0, 1);
}

// 0x36072858: when the player slot, the flags at 0x06074025/0x0607402a or the word at 0x06074014 changed since the last
// call, run 0x06070526(0, 0x10); then remember the current values
void f_36072858()

{
  if ((((G<int>(0x06006228) != G<int>(0x06073fe4)) || (G<char>(0x06074025) != G<char>(0x06074027))) ||
      (G<char>(0x0607402a) != G<char>(0x0607402c))) || (G<int>(0x06074014) != G<int>(0x0607401c))) {
    f_36070526(0, 0x10);
  }
  G<char>(0x06074027) = G<char>(0x06074025);
  G<int>(0x06073fe4) = G<int>(0x06006228);
  G<char>(0x0607402c) = G<char>(0x0607402a);
  G<int>(0x0607401c) = G<int>(0x06074014);
}

// 0x360728b6: run 0x06072020, then move the two words at 0x06076ba4 one step (8) towards 0: a positive one loses 8 and
// is cleared when it goes below 0, a negative one gains 8 and is cleared when it goes above 0
void f_360728b6(int, int, int, int, int, int)

{
  f_36072020();
  for (int i = 0; i < 2; i = i + 1) {
    const int value = G<int>(0x06076ba4 + i * 4);
    if (value == 0) {
      continue;
    }
    if (0 < value) {
      G<int>(0x06076ba4 + i * 4) = value - 8;
      if (value - 8 < 0) {
        G<undefined4>(0x06076ba4 + i * 4) = 0;
      }
    }
    else {
      G<int>(0x06076ba4 + i * 4) = value + 8;
      if (0 < value + 8) {
        G<undefined4>(0x06076ba4 + i * 4) = 0;
      }
    }
  }
}

// 0x36072958: one-player set-up menu step: move the cursor of the row at 0x06074014 (0 car, 1 yes/no, 2 bank entry,
// 3 option, 4..6 settings at 0x06004e60..62/6a) by the pad, run 0x360728b6, then step the row up/down/confirm/cancel
// by the pad (sound 0x61/0x62/99 through 0x06006078). r0 at the rts is a leftover: void.
void f_36072958()

{
  auto pressed = [](uint32_t mask) { return (G<ushort>(mask) & G<ushort>(0x06073fac)) != 0; };
  const int state = G<int>(0x06074014);
  if (state == 0) {
    G<char>(0x06006bac) = -1;
    G<undefined1>(0x0607402e) = 0;
    if (G<int>(0x06076ba4) == 0 && G<char>(0x0607402a) == 0) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8)) {
          G<int>(0x06006228) = G<int>(0x06006228) - 1;
          if (G<int>(0x06006228) < 0) {
            G<int>(0x06006228) = 3;
          }
          G<int>(0x06076ba4) = -0x5a;
          CodeRef{G<uint>(0x06006044)}();
        }
      }
      else {
        G<int>(0x06006228) = G<int>(0x06006228) + 1;
        if (3 < G<int>(0x06006228)) {
          G<int>(0x06006228) = 0;
        }
        G<int>(0x06076ba4) = 0x5a;
        CodeRef{G<uint>(0x06006044)}();
      }
    }
  }
  else if (state == 1) {
    G<undefined1>(0x0607402e) = 1;
    G<char>(0x06006bac) = -1;
    if (!pressed(0x06073fba)) {
      if (pressed(0x06073fb8)) {
        G<char>(0x06074030) = 1;
      }
    }
    else {
      G<char>(0x06074030) = 0;
    }
    if (G<char>(0x06074030) != G<char>(0x06074032)) {
      CodeRef{G<uint>(0x06006078)}(0x61);
    }
    G<char>(0x06074032) = G<char>(0x06074030);
  }
  else if (state == 2) {
    G<undefined1>(0x0607402e) = 2;
    auto entry_empty = []() {
      const int sel = G<char>(0x06006bac);
      return G<undefined1>(0x06074034 + sel) == 0 && G<undefined1>(0x0607403c + sel) == 0;
    };
    if (!pressed(0x06073fba)) {
      if (pressed(0x06073fb8)) {
        if (1 < G<char>(0x06074044)) {
          CodeRef{G<uint>(0x06006078)}(0x61);
        }
        do {
          G<char>(0x06006bac) = (char)(G<char>(0x06006bac) + 1);
          if (3 < G<char>(0x06006bac)) {
            G<char>(0x06006bac) = 0;
          }
        } while (entry_empty());
      }
    }
    else {
      if (1 < G<char>(0x06074044)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
      }
      do {
        G<char>(0x06006bac) = (char)(G<char>(0x06006bac) - 1);
        if (G<char>(0x06006bac) < 0) {
          G<char>(0x06006bac) = 3;
        }
      } while (entry_empty());
    }
    G<uint>(0x06006224) = (uint)(G<undefined1>(0x06074034 + (int)G<char>(0x06006bac)) != 1);
    G<uint>(0x06076b98) = G<uint>(0x06006224);
  }
  else if (state == 3) {
    if (!pressed(0x06073fb4)) {
      if (pressed(0x06073fb6)) {
        G<uint>(0x06006224) = 1;
      }
    }
    else {
      G<uint>(0x06006224) = 0;
    }
    if (G<uint>(0x06006224) != G<uint>(0x06076b98)) {
      CodeRef{G<uint>(0x06006040)}();
    }
    G<uint>(0x06076b98) = G<uint>(0x06006224);
  }
  else if (state == 4) {
    if (!pressed(0x06073fba)) {
      if (pressed(0x06073fb8)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        do {
          G<char>(0x06004e60) = (char)(G<char>(0x06004e60) + 1);
          if (4 < G<char>(0x06004e60)) {
            G<char>(0x06004e60) = 0;
          }
        } while (G<undefined1>(0x0606e02c + (int)G<char>(0x06004e60)) == 0);
      }
    }
    else {
      CodeRef{G<uint>(0x06006078)}(0x61);
      do {
        G<char>(0x06004e60) = (char)(G<char>(0x06004e60) - 1);
        if (G<char>(0x06004e60) < 0) {
          G<char>(0x06004e60) = 4;
        }
      } while (G<undefined1>(0x0606e02c + (int)G<char>(0x06004e60)) == 0);
    }
  }
  else if (state == 5) {
    if (!pressed(0x06073fba)) {
      if (pressed(0x06073fb8) && G<char>(0x06004e61) < 1) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<char>(0x06004e61) = (char)(G<char>(0x06004e61) + 1);
      }
    }
    else if (0 < G<char>(0x06004e61)) {
      CodeRef{G<uint>(0x06006078)}(0x61);
      G<char>(0x06004e61) = (char)(G<char>(0x06004e61) - 1);
    }
  }
  else if (state == 6) {
    // The test reads the shown value (0x06004e62), the step changes the kept one (0x06004e6a).
    if (!pressed(0x06073fba)) {
      if (pressed(0x06073fb8) && 0 < G<char>(0x06004e62)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<char>(0x06004e6a) = (char)(G<char>(0x06004e6a) - 1);
      }
    }
    else if (G<char>(0x06004e62) < 1) {
      CodeRef{G<uint>(0x06006078)}(0x61);
      G<char>(0x06004e6a) = (char)(G<char>(0x06004e6a) + 1);
    }
  }
  if (G<int>(0x06006b94 + (int)G<char>(0x06004e60) * 4) == 0 || G<char>(0x06004e61) == 1) {
    G<char>(0x06004e62) = 0;
  }
  else {
    G<char>(0x06004e62) = G<char>(0x06004e6a);
  }
  f_360728b6(1, 0, G<int>(0x060740b0), 0, 0x41, 1);
  if (G<int>(0x06074014) == 0) {
    if (G<char>(0x0607402a) == 0 &&
        ((G<ushort>(0x06073fb4) | G<ushort>(0x06073fb6)) & G<ushort>(0x06006610)) != 0) {
      G<char>(0x06074025) = 1;
    }
    else {
      G<char>(0x06074025) = 0;
    }
    if (G<char>(0x0607402a) == 1) {
      if ((G<ushort>(0x06073fac) & 0x40) != 0) {
        G<char>(0x0607402a) = 0;
      }
    }
    else if ((G<ushort>(0x06073fac) & 0x40) != 0 && G<char>(0x06074029) == 1) {
      G<char>(0x0607402a) = 1;
    }
  }
  const uint32_t row = 0x06074014;
  if (!pressed(0x06073fb0) && -1 < G<int>(0x06006218)) {
    if (!pressed(0x06073fb2)) {
      if (!pressed(0x06073fb6)) {
        if (pressed(0x06073fb4) && 4 < G<int>(row)) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          G<int>(row) = G<int>(row) - 1;
        }
      }
      else if (3 < G<int>(row) && G<int>(row) < 6 &&
               (G<int>(row) != 5 ||
                (G<int>(0x06006b94 + (int)G<char>(0x06004e60) * 4) != 0 && G<char>(0x06004e61) != 1))) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<int>(row) = G<int>(row) + 1;
      }
    }
    else if (G<int>(row) == 0) {
      CodeRef{G<uint>(0x06006018)}(0);
      G<int>(0x06006210) = 7;
      CodeRef{G<uint>(0x06006024)}();
      CodeRef{G<uint>(0x06006078)}(0x62);
    }
    else if (0 < G<int>(row) && G<int>(row) < 5) {
      G<int>(row) = G<int>(row) - 1;
      if (G<int>(row) == 2) {
        if (0 < G<char>(0x06074044)) {
          if (G<char>(0x06074030) == 0) {
            G<int>(row) = 1;
          }
          return;
        }
      }
      else {
        if (G<int>(row) != 3) {
          return;
        }
        if (G<char>(0x0607402a) != 1 || G<char>(0x06074025) != 1) {
          if (G<char>(0x06074030) == 1) {
            G<int>(row) = 2;
          }
          return;
        }
      }
      G<int>(row) = 0;
    }
  }
  else if (G<int>(row) < 4) {
    CodeRef{G<uint>(0x06006078)}(99);
    const int next = G<int>(row) + 1;
    G<int>(row) = next;
    if (next == 1) {
      if (G<char>(0x0607402a) == 1 && G<char>(0x06074025) == 1) {
        G<int>(row) = 4;
      }
      else {
        f_36072f7a(0);
        if (G<char>(0x06074044) < 1) {
          G<int>(row) = 3;
        }
      }
    }
    else if (next == 2) {
      if (G<char>(0x06074030) == 0) {
        G<undefined1>(0x0607402e) = 0;
        G<int>(row) = 3;
      }
      else {
        G<char>(0x06006bac) = G<char>(0x06074046);
      }
    }
    else if (next == 3) {
      G<int>(row) = 4;
    }
  }
  else {
    CodeRef{G<uint>(0x06006078)}(99);
    G<int>(0x06006218) = 10;
    G<int>(0x06006210) = 5;
  }
}

// 0x36072f7a: for slot param_1 (0x24 bytes apart in the table at 0x06006228): pick a code (11/12, or a byte from the
// tables at 0x060733d8/0x060733dc) and run it through the hook at 0x06006140 for both banks at 0x06074034 and
// 0x0607403c; then count the set entries in 0x06074044 and keep the first one's index in 0x06074046
void f_36072f7a(int param_1)

{
  int iVar1;
  int iVar2;

  SatStack frame;
  Ptr<undefined1> local_20 = frame.alloc<undefined1>(8);

  if (G<char>(0x0607402a + param_1) == '\x01') {
    if (G<char>(0x06074025 + param_1) == '\x01') {
      local_20[0] = 0xc;
    }
    else {
      local_20[0] = 0xb;
    }
  }
  else {
    iVar1 = (int)(char)((char)param_1 * '$');
    if (G<char>(0x06074025 + param_1) == '\x01') {
      local_20[0] = G<undefined1>(0x060733dc + G<int>(0x06006228 + iVar1));
    }
    else {
      local_20[0] = G<undefined1>(0x060733d8 + G<int>(0x06006228 + iVar1));
    }
  }
  local_20[5] = 0;
  iVar2 = param_1 * 4;
  CodeRef{G<uint>(0x06006140)}(local_20.addr, 0x06074034 + iVar2);
  local_20[5] = 1;
  CodeRef{G<uint>(0x06006140)}(local_20.addr, 0x0607403c + iVar2);
  iVar1 = 0;
  G<undefined1>(0x06074044 + param_1) = 0;
  G<undefined1>(0x06074046 + param_1) = 0xff;
  do {
    if (((G<char>(0x06074034 + iVar1 + iVar2) == '\x01') || (G<char>(0x0607403c + iVar1 + iVar2) == '\x01')) &&
        (G<undefined1>(0x06074044 + param_1) = G<undefined1>(0x06074044 + param_1) + 1,
         G<undefined1>(0x06074046 + param_1) == 0xff)) {
      G<undefined1>(0x06074046 + param_1) = (undefined1)iVar1;
    }
    iVar1 = iVar1 + 1;
  } while (iVar1 < 4);
}


}  // namespace spe::game
