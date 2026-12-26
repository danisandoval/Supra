// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16070000-0x16070FFF, in address
// order (SH-2 addresses 0x06070000-0x06070FFF).
#include "game/extras.h"
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x16070004: scene step: toggle the choice at 0x060778a4 on the pad bits, redraw the 0x41-cell block, count down the step
// timer and on the pad bits at 0x06077406 (or when it runs out) move to step 8 or 9 by the choice, else on 0x06077408
// to step 5
void f_16070004()
{
  G<undefined1>(0x060778a3) = 1;
  G<undefined1>(0x06006bac) = 0xff;
  if ((G<ushort>(0x06077404) & (G<ushort>(0x0607740a) | G<ushort>(0x0607740c))) != 0) {
    if (G<char>(0x060778a4) == 0) {
      G<char>(0x060778a4) = 1;
    }
    else {
      G<char>(0x060778a4) = 0;
    }
  }
  f_1606fbe2();
  f_160719d4();
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x41, 1);
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (((G<ushort>(0x06077406) & G<ushort>(0x06077404)) == 0) && (G<int>(0x06006218) >= 0)) {
    if ((G<ushort>(0x06077408) & G<ushort>(0x06077404)) != 0) {
      G<undefined1>(0x060778a3) = 0;
      G<int>(0x06006218) = 0x352;
      G<undefined4>(0x06006210) = 5;
    }
  }
  else {
    G<undefined1>(0x060778a3) = 0;
    f_1606fbe2();
    G<int>(0x06006218) = 0x352;
    if (G<char>(0x060778a4) == 1) {
      G<undefined1>(0x06006bac) = G<undefined1>(0x060778ae);
      G<undefined4>(0x06006210) = 8;
    }
    else {
      G<undefined4>(0x06006210) = 9;
    }
  }
}

// 0x16070118: scene step: move the selection at 0x06006bac (skipping entries whose two flag bytes at 0x060778a5 and
// 0x060778a9 are both zero) on the pad bits, redraw, count down the step timer and then go to step 6 (on 0x06077408),
// or on 0x06077406 / timeout play the cue, redraw and go to step 10
void f_16070118()
{
  G<undefined1>(0x060778a3) = 2;
  if ((G<ushort>(0x06077404) & G<ushort>(0x0607740a)) == 0) {
    if ((G<ushort>(0x0607740c) & G<ushort>(0x06077404)) != 0) {
      do {
        G<char>(0x06006bac) = G<char>(0x06006bac) + 1;
        if (G<char>(0x06006bac) > 3) {
          G<char>(0x06006bac) = 0;
        }
      } while ((G<char>(0x060778a5 + G<char>(0x06006bac)) == 0) && (G<char>(0x060778a9 + G<char>(0x06006bac)) == 0));
    }
  }
  else {
    do {
      G<char>(0x06006bac) = G<char>(0x06006bac) - 1;
      if (G<char>(0x06006bac) < 0) {
        G<char>(0x06006bac) = 3;
      }
    } while ((G<char>(0x060778a5 + G<char>(0x06006bac)) == 0) && (G<char>(0x060778a9 + G<char>(0x06006bac)) == 0));
  }
  G<uint>(0x06006224) = uint(G<char>(0x060778a5 + G<char>(0x06006bac)) != 1);
  G<uint>(0x06077824) = G<uint>(0x06006224);
  f_1606fbe2();
  f_160719d4();
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x41, 1);
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (((G<ushort>(0x06077406) & G<ushort>(0x06077404)) == 0) && (G<int>(0x06006218) >= 0)) {
    if ((G<ushort>(0x06077408) & G<ushort>(0x06077404)) != 0) {
      G<undefined1>(0x060778a3) = 0;
      f_1606fbe2();
      G<undefined4>(0x06006210) = 6;
    }
  }
  else {
    CodeRef{G<uint>(0x06006048)}();
    f_1607177a(1);
    f_16070f44(0, 1, G<uint>(0x06006224), 1);
    G<int>(0x06006218) = 0x1e;
    G<undefined4>(0x06006210) = 10;
  }
}

// 0x1607025c: scene step: pick the choice at 0x06006224 (0 or 1) on the pad bits (calling the routine at 0x06006040 when it
// changed), redraw, count down the step timer; on 0x06077408 go to step 5 or 6 by the byte at 0x060778ad, on 0x06077406 /
// timeout play the cue, redraw and advance the step
void f_1607025c()
{
  if ((G<ushort>(0x06077404) & G<ushort>(0x06077410)) == 0) {
    if ((G<ushort>(0x0607740e) & G<ushort>(0x06077404)) != 0) {
      G<int>(0x06006224) = 0;
    }
  }
  else {
    G<int>(0x06006224) = 1;
  }
  if (G<int>(0x06006224) != G<int>(0x06077824)) {
    CodeRef{G<uint>(0x06006040)}();
  }
  G<int>(0x06077824) = G<int>(0x06006224);
  f_1606fbe2();
  f_160719d4();
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x41, 1);
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (((G<ushort>(0x06077406) & G<ushort>(0x06077404)) == 0) && (G<int>(0x06006218) >= 0)) {
    if ((G<ushort>(0x06077408) & G<ushort>(0x06077404)) != 0) {
      if (G<char>(0x060778ad) < 1) {
        G<int>(0x06006210) = 5;
      }
      else {
        G<int>(0x06006210) = 6;
      }
    }
  }
  else {
    CodeRef{G<uint>(0x06006048)}();
    f_1607177a(1);
    f_16070f44(0, 1, G<uint>(0x06006224), 1);
    G<int>(0x06006218) = 0x1e;
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
}

// 0x1607036c: draw the 0x51e-cell block (or clear it when bit 3 of the flags at 0x060778b0 is set) and count down the
// step timer; at zero reload it, reset the scene state and advance the step counter
void f_1607036c()
{
  if ((G<uint>(0x060778b0) & 8) == 0) {
    f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x51e, 1);
  }
  else {
    f_1606f388(0, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x51e, 1);
  }
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (G<int>(0x06006218) < 0) {
    G<int>(0x06006218) = 0x1e;
    G<undefined4>(0x06077914) = 0x50;
    G<undefined4>(0x0607781c) = 0;
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
}

// 0x160703ce: scene step: scroll the block position at 0x0607788c left by 8 (at -0x60 redraw two 0x58 x 13 blocks), fade
// the value at 0x06077890, ease the four values at 0x06077868 (the one picked by 0x06006228 rises by 0xccc up to 0x10000,
// the others gain 0x10000), advance the offset at 0x0607781c, draw the block and count down the step timer
void f_160703ce()
{
  // (at 60, game/rate.h: the scroll, the panel width, the drops and the offset in half steps; the timer per tick)
  G<int>(0x0607788c) = G<int>(0x0607788c) - rate::half(8);
  if (G<int>(0x0607788c) <= -0x60) {
    G<int>(0x0607788c) = -0x60;
    f_1607170e(4, 0, 0x2b, 0x58, 0xd);
    f_1607170e(0x20, 0, 0x2b, 0x58, 0xd);
  }
  G<int>(0x06077890) = G<int>(0x06077890) - rate::half(0x200000);
  if (G<int>(0x06077890) <= 0) {
    G<int>(0x06077890) = 0;
  }
  for (int i = 0; i < 4; i++) {
    const uint slot = 0x06077868 + i * 4;
    if (G<int>(0x06006228) == i) {
      G<int>(slot) = G<int>(slot) + rate::half(0xccc);
      if (G<int>(slot) > 0x10000) {
        G<int>(slot) = 0x10000;
      }
    }
    else {
      G<int>(slot) = G<int>(slot) + rate::half(0x10000);
    }
  }
  G<int>(0x0607781c) = G<int>(0x0607781c) + rate::half(0x147);
  f_1606f388(1, G<int>(0x0607788c), G<undefined4>(0x06077918), G<int>(0x0607781c), 0xfffffae2, 0);
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (G<int>(0x06006218) < 0) {
    G<int>(0x06006218) = 0x1e;
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
}

// 0x160704d4: scene step: draw the block, count down the step timer; at zero go to step 0xd when the byte at 0x06004e39 is
// 3, else run 0x16070528, set 0x0600621c to 2 and go to step 0xf
void f_160704d4()
{
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), G<undefined4>(0x0607781c), 0xfffffae2, 0);
  if (rate::full()) G<int>(0x06006218) = G<int>(0x06006218) - 1;  // (per tick at 60, game/rate.h)
  if (G<int>(0x06006218) < 0) {
    if (G<char>(0x06004e39) == 3) {
      G<undefined4>(0x06006210) = 0xd;
      return;
    }
    f_16070528();
    G<undefined4>(0x0600621c) = 2;
    G<undefined4>(0x06006210) = 0xf;
  }
}

// 0x16070528: run the routines at 0x06006074 (0), 0x06006018 (0) and 0x0600607c (2), pick the selection at 0x06006228 from
// the flag bytes at 0x06077895, 0x060778a1, 0x0607789e and 0x0607789c, run 0x16071a62 and, when 0x0607789c or 0x0607789e
// is 1, copy 0x9600 words from 0x00258800 to 0x0020a800 and 0x5a00 words from 0x002a3800 to 0x25c1f800
void f_16070528()
{
  CodeRef{G<uint>(0x06006074)}(0);
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x0600607c)}(2);
  if (G<char>(0x06077895) == 1) {
    if (G<int>(0x06006228) == 0) {
      G<int>(0x06006228) = 5;
    }
    else if (G<int>(0x06006228) == 3) {
      G<int>(0x06006228) = 4;
    }
  }
  if (G<char>(0x060778a1) == 1) {
    if (G<char>(0x0607789e) == 1) {
      G<int>(0x06006228) = 0xb;
    }
    else {
      G<int>(0x06006228) = 10;
    }
  }
  else if ((G<char>(0x0607789c) == 1) && (G<int>(0x06006228) < 4)) {
    G<int>(0x06006228) = G<int>(0x06006228) + 6;
  }
  f_16071a62(1);
  if ((G<char>(0x0607789c) != 1) && (G<char>(0x0607789e) != 1)) {
    return;
  }
  f_160725b6(Ptr<undefined4>(0x0020a800), Ptr<undefined4>(0x00258800), 0x9600);
  f_160725b6(Ptr<undefined4>(0x25c1f800), Ptr<undefined4>(0x002a3800), 0x5a00);
}

// 0x160705f6: reset the menu state (0x16070680), run the routines at 0x06006074, 0x06006018, 0x0600607c and 0x0600603c,
// clear four 0x58 x 0x40 areas, run 0x16071320 and 0x160721be / 0x160721c8, run 0x06006018 (1) and go to step 0xe
void f_160705f6()
{
  f_16070680();
  CodeRef{G<uint>(0x06006074)}(0);
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x0600607c)}(2);
  CodeRef{G<uint>(0x0600603c)}(8, 2);
  f_1607170e(4, 0, 0, 0x58, 0x40);
  f_1607170e(8, 0, 0, 0x58, 0x40);
  f_1607170e(0x10, 0, 0, 0x58, 0x40);
  f_1607170e(0x20, 0, 0, 0x58, 0x40);
  f_16071320(0);
  f_160721be();
  f_160721c8();
  CodeRef{G<uint>(0x06006018)}(1);
  G<undefined4>(0x06006210) = 0xe;
}

// 0x16070680: reset the menu selection bytes at 0x06077896-0x06077899 and set the entry counts (0x0607789a: 4 when the
// byte at 0x06004e14 is 1, else 3; 0x0607789b: 0xc)
void f_16070680()
{
  G<undefined1>(0x06077896) = 0;
  G<undefined1>(0x06077897) = 0;
  G<undefined1>(0x06077898) = 0;
  G<undefined1>(0x06077899) = 0;
  if (extras::unlock_arcade_course() == 1) {
    G<undefined1>(0x0607789a) = 4;
  }
  else {
    G<undefined1>(0x0607789a) = 3;
  }
  G<undefined1>(0x0607789b) = 0xc;
}

// 0x16070708: menu step: run the selection handler of the column in 0x06077896 (0x160707e6 or 0x16070894), switch column
// on the pad bits, on 0x06077406 pick the entry (step 0xf) and on 0x06077408 leave to step 0; play the move cue when the
// column changed, then redraw the menu
void f_16070708()
{
  if (G<char>(0x06077896) == 0) {
    f_160707e6();
  }
  else {
    f_16070894();
  }
  if ((G<ushort>(0x06077404) & G<ushort>(0x0607740a)) == 0) {
    if ((G<ushort>(0x06077404) & G<ushort>(0x0607740c)) == 0) {
      if ((G<ushort>(0x06077404) & G<ushort>(0x06077406)) == 0) {
        if ((G<ushort>(0x06077408) & G<ushort>(0x06077404)) != 0) {
          CodeRef{G<uint>(0x06006074)}(0);
          CodeRef{G<uint>(0x06006078)}(0x62);
          CodeRef{G<uint>(0x0600607c)}(0x14);
          G<undefined4>(0x06006210) = 0;
        }
      }
      else {
        CodeRef{G<uint>(0x06006078)}(99);
        CodeRef{G<uint>(0x0600607c)}(0x14);
        G<int>(0x0600622c) = G<char>(0x06077898);
        if (G<int>(0x0600622c) == 4) {
          G<int>(0x0600622c) = 3;
        }
        G<int>(0x06006250) = G<int>(0x0600622c);
        f_16070528();
        G<undefined4>(0x0600621c) = 2;
        G<undefined4>(0x06006210) = 0xf;
      }
    }
    else {
      G<char>(0x06077896) = 1;
    }
  }
  else {
    G<char>(0x06077896) = 0;
  }
  if (G<char>(0x06077896) != G<char>(0x06077897)) {
    CodeRef{G<uint>(0x06006078)}(0x61);
  }
  G<char>(0x06077897) = G<char>(0x06077896);
  f_1607228c();
  f_160723ae();
  f_16072420(0, 0, 0, 0);
  G<char>(0x06077899) = G<char>(0x06077898);
}

// 0x160707e6: move the selection at 0x06077898 up or down (wrapping at the count in 0x0607789a) on the pad bits at
// 0x06077404, playing sound 0x61
void f_160707e6()
{
  if ((G<ushort>(0x06077404) & G<ushort>(0x06077410)) == 0) {
    if ((G<ushort>(0x0607740e) & G<ushort>(0x06077404)) != 0) {
      CodeRef{G<uint>(0x06006078)}(0x61);
      G<char>(0x06077898) = G<char>(0x06077898) + 1;
      if (G<char>(0x0607789a) <= G<char>(0x06077898)) {
        G<char>(0x06077898) = 0;
      }
    }
  }
  else {
    CodeRef{G<uint>(0x06006078)}(0x61);
    G<char>(0x06077898) = G<char>(0x06077898) - 1;
    if (G<char>(0x06077898) < 0) {
      G<char>(0x06077898) = G<char>(0x0607789a) - 1;
    }
  }
}

// 0x16070894: move the selection at 0x06004e67 up or down (wrapping at the count in 0x0607789b) on the pad bits at
// 0x06077404, playing sound 0x61
void f_16070894()
{
  if ((G<ushort>(0x06077404) & G<ushort>(0x06077410)) == 0) {
    if ((G<ushort>(0x0607740e) & G<ushort>(0x06077404)) != 0) {
      CodeRef{G<uint>(0x06006078)}(0x61);
      G<char>(0x06004e67) = G<char>(0x06004e67) + 1;
      if (G<char>(0x0607789b) - 1 < int(G<char>(0x06004e67))) {
        G<char>(0x06004e67) = 0;
      }
    }
  }
  else {
    CodeRef{G<uint>(0x06006078)}(0x61);
    G<char>(0x06004e67) = G<char>(0x06004e67) - 1;
    if (G<char>(0x06004e67) < 0) {
      G<char>(0x06004e67) = G<char>(0x0607789b) - 1;
    }
  }
}

// 0x16070902: reset the scene step counter
void f_16070902()
{
  G<undefined4>(0x06006210) = 0;
}

// 0x1607090a: endless loop (never reached in play)
void f_1607090a()
{
  for (;;) {
    wait_field();
  }
}

// 0x1607090e: empty
void f_1607090e()
{
}

// 0x16070912: empty
void f_16070912()
{
}

// 0x16070934: clear the scene's state block at 0x060778b4 and set its four-entry tables
void f_16070934()
{
  G<undefined4>(0x06006778) = 1;
  G<undefined4>(0x060778bc) = 0;
  G<undefined4>(0x060778b8) = 0;
  G<undefined4>(0x060778b4) = 0;
  G<undefined4>(0x060778c8) = 0;
  G<undefined4>(0x060778c4) = 0;
  G<undefined4>(0x060778c0) = 0;
  G<undefined4>(0x060778d4) = 0;
  G<undefined4>(0x060778d0) = 0;
  G<undefined4>(0x060778cc) = 0;
  G<undefined4>(0x060778d8) = 0;
  G<undefined4>(0x060778dc) = 0;
  G<undefined1>(0x06077900) = 0;
  G<undefined1>(0x06077907) = 0;
  G<undefined1>(0x06077903) = 0;
  G<undefined4>(0x060778d0) = f_1606e1d8(0xffd80000, 0x477);
  for (int i = 0; i < 4; i++) {
    G<undefined4>(0x060778e0 + i * 4) = 0x1999;
    G<undefined4>(0x060778f0 + i * 4) = 0x12c0000;
  }
}

// 0x16070c38: call the rectangle routine at 0x060d0030 with the box (x, y, x + w, y + h) and then the routine at 0x060d0018
// with two values scaled from param_5 (0xf00000 and 0x1068000 / 0xc80000 by the byte at 0x06004e35)
void f_16070c38(ushort param_1, ushort param_2, ushort param_3, ushort param_4, undefined4 param_5)
{
  SatStack frame;
  const Ptr<short> box = frame.alloc<short>(4);
  box[0] = param_3;
  box[1] = param_4;
  box[2] = short(param_1 + param_3);
  box[3] = short(param_2 + param_4);
  CodeRef{G<uint>(0x060d0030)}(box, uint(param_1 >> 1) + uint(param_3), uint(param_4) + uint(param_2 >> 1));
  const uint routine = G<uint>(0x060d0018);
  const uint a = f_1606e1d8((G<char>(0x06004e35) == 1) ? 0x1068000 : 0xc80000, param_5);
  const uint b = f_1606e1d8(0xf00000, param_5);
  CodeRef{routine}(b, a);
}

// 0x16070ce0: clear three VDP2 areas, run the routine at 0x060060f8 with the string chosen by param_1 and tail-call the
// routine at 0x06006038 (0x600, 0x100, 0x06098200)
void f_16070ce0(int param_1)
{
  f_160725a0(Ptr<undefined2>(0x25e00000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e20000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e60000), 0, 0x20);
  CodeRef{G<uint>(0x060060f8)}((param_1 == 0) ? 0x0607602c : 0x06076038);
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, 0x06098200);
}

// 0x16070d32: zero the two counters at 0x06079fb0/4 and copy 0x1340 halfwords of entry 0 of the table at 0x060a8000 to
// 0x06077930
void f_16070d32()
{
  G<undefined4>(0x06079fb0) = 0;
  G<undefined4>(0x06079fb4) = 0;
  const uint src = uint(f_16071380(0x060a8000, 0)) + 4;
  for (uint i = 0; i < 0x1340; i++) {
    G<ushort>(0x06077930 + i * 2) = G<ushort>(src + i * 2);
  }
}

// 0x16070d60: one field of the 0x58 x 0x38 picture wipe: the counter 0x06079fb0 advances by 6; rows below it (with a
// dithered edge 0x10 cells wide) show entry 0x06079fb4 of the table at 0x060a8000 (blank cells 0xffff beyond), the other
// way round once the counter passes 0x90; the buffer 0x06077930 goes to the map 0x25e48000 (0x16071622). Returns 0 while
// it wipes in, 2 from 0x90, 1 past 0x120.
undefined4 f_16070d60()
{
  uint src = uint(f_16071380(0x060a8000, G<int>(0x06079fb4))) + 4;
  uint dst = 0x06077930;
  int edge = 0x10;
  const int counter = G<int>(0x06079fb0) + rate::half(6);  // (half steps at 60, game/rate.h)
  int line = counter;
  if (0x90 < counter) line = counter - 0x90;
  if (0x90 < line) line = 0x90;
  G<int>(0x06079fb0) = counter;
  for (int row = 0; row < 0x38; ++row) {
    int shown = line - row;
    if (shown > 0x58) shown = 0x58;
    else if (shown < 0) shown = 0;
    for (int col = 0; col < 0x58; ++col) {
      const bool inside = col < shown || (col < shown + edge && ((col + row) & 1) != 0);
      const bool picture = inside == (G<int>(0x06079fb0) < 0x91);
      G<ushort>(dst) = picture ? G<ushort>(src) : ushort(0xffff);
      src += 2;
      dst += 2;
    }
    if (shown == 0 && --edge < 0) edge = 0;
  }
  f_16071622(0x25e48000, 0x06077930, 2, 6);
  if (G<int>(0x06079fb0) > 0x120) return 1;
  return G<int>(0x06079fb0) < 0x90 ? 0 : 2;
}

// 0x16070e94: set up the menu screen: clear three VDP2 areas, run the routine at 0x060060f8 with the string at 0x06076044,
// draw the 0x58 x 0x38 block of entry 0 and the 0x15 x 3 block of entry 1 of the table at 0x060ae000, the header (0x16070f44
// with param_3), the 0x16071058 / 0x16071090 blocks and the entries for param_1 and param_2, then tail-call the routine at
// 0x06006038 (0x500, 0x100, 0x06098800)
void f_16070e94(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  f_160725a0(Ptr<undefined2>(0x25e00000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e20000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e60000), 0, 0x20);
  CodeRef{G<uint>(0x060060f8)}(0x06076044);
  int entry = f_16071380(0x060ae000, 0);
  f_160713fa(0, 0, 0x25e50000, Ptr<short>(entry + 4), 2, 6, 0x58, 0x38);
  entry = f_16071380(0x060ae000, 1);
  f_160713fa(0x40, 0x20, 0x25e58000, Ptr<short>(entry + 4), 2, 6, 0x15, 3);
  f_16070f44(0, 0, param_3, 0);
  f_16071058(0, 0, 0, 0);
  CodeRef{G<uint>(0x06006038)}(0x700, 0xa0, 0x06098600);
  f_16071090(0);
  f_160710c6(0, param_1, 0, 0);
  f_1607110e(param_2, 0, 0, 0);
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, 0x06098800);
}

// 0x16070f44: draw the 0x40-column header block (cells 0x15 x 6) for the table at 0x060ae000, picking the entry from
// param_1..param_4, then for param_1 == 0 the 0x15 x 3 block at row 0x20
void f_16070f44(int param_1, int param_2, uint param_3, int param_4)
{
  const int row = (param_1 == 1) ? 0x28 : 0x23;
  param_3 = param_3 & 1;
  int index;
  if (param_1 == 0) {
    if (param_2 == 1) {
      index = param_3 + 3;
      if (param_4 == 1) {
        index = param_3 + 5;
      }
    }
    else {
      index = 2;
    }
  }
  else {
    index = param_3 + 1;
  }
  const bool blank = (G<char>(0x060778a1) == 1) && (G<char>(0x0607789e) == 1);
  if (blank) {
    f_1607154a(0x40, row, 0x25e58000, 0, 0x15, 6);
  }
  else {
    const int entry = f_16071380(0x060ae000, index);
    f_160713fa(0x40, row, 0x25e58000, Ptr<short>(entry + 4), 2, 6, 0x15, 6);
  }
  if (param_1 == 0) {
    if (blank) {
      f_1607154a(0x40, 0x20, 0x25e58000, 0, 0x15, 3);
    }
    else {
      const int entry = f_16071380(0x060ae000, 1);
      f_160713fa(0x40, 0x20, 0x25e58000, Ptr<short>(entry + 4), 2, 6, 0x15, 3);
    }
  }
}

}  // namespace spe::game
