// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16073000-0x16073FFF, in address
// order (SH-2 addresses 0x06073000-0x06073FFF).
#include "game/functions.h"

namespace spe::game {

// 0x16073036: tail call of the function at the pointer 0x0600601c
void f_16073036()
{
  CodeRef{G<uint>(0x0600601c)}();
}

// 0x1607303e: zero the four words at 0x0607ab90, 0x0607ab94, 0x0607ab98 and 0x0607ab9c, resetting the corner records
// (0x16071794) between the first two and the last two
void f_1607303e()
{
  G<uint>(0x0607ab90) = 0;
  G<uint>(0x0607ab94) = 0;
  f_16071794(1);
  G<uint>(0x0607ab98) = 0;
  G<uint>(0x0607ab9c) = 0;
}

// 0x16073060: run the transition step 0x16070d60 (0x14); when it reports 2 set the flag at 0x06006270, advance the stage
// (word 0x06006264) and return 100, else return what it returned
int f_16073060()
{
  int result = int(f_16070d60());
  if (result == 2) {
    G<uint>(0x06006270) = 1;
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
    result = 100;
  }
  return result;
}

// 0x1607326e: fill the eight bytes at 0x06006274 with 0x2e for the first n entries and 0 for the rest, n being the word at
// offset 0 of entry (word 0x06006260) of the table at 0x06076524 (0x10 bytes each); returns 8
undefined4 f_1607326e()
{
  const int count = G<int>(0x06076524 + G<int>(0x06006260) * 0x10);
  for (int i = 0; i < 8; i++) {
    G<byte>(0x06006274 + i) = (i < count) ? 0x2e : 0;
  }
  return 8;
}

// 0x160730d0: set up a menu screen from the saved selection words (0x06006224, 0x06006228), clamp the selection fields,
// pick the row base (0x5be or 0x352 by the mode word 0x06006260), draw the screen and bump the stage counter
void f_160730d0()
{
  G<int>(0x0600625c) = G<int>(0x06006228);
  G<uint>(0x06006258) = G<uint>(0x06006224);
  G<byte>(0x0600625f) = byte(G<int>(0x06006228));
  G<char>(0x0607aba0) = char(G<int>(0x0600625c));
  f_16070934();
  G<byte>(0x06077900) = byte(G<uint>(0x06075ef0 + uint(G<int>(0x0600625c)) * 4));
  G<byte>(0x06077907) = 9;
  G<uint>(0x0607ab78) = 0x002d0000;
  G<uint>(0x0607ab7c) = 0xa0000;
  G<uint>(0x06006260) = G<uint>(0x06006260) & 3;
  G<uint>(0x06006254) = G<uint>(0x06006254) & 7;
  G<uint>(0x06006258) = G<uint>(0x06006258) & 1;
  if (G<int>(0x0600625c) < 0xc) {
    if (G<int>(0x0600625c) < 0) {
      G<int>(0x0600625c) = 0;
    }
  }
  else {
    G<int>(0x0600625c) = 0xb;
  }
  G<int>(0x0600626c) = (G<uint>(0x06006260) < 2) ? 0x5be : 0x352;
  G<uint>(0x0607ab70) = 0;
  G<uint>(0x0607ab64) = 0;
  G<uint>(0x0607ab68) = 0;
  G<uint>(0x0607ab6c) = 0;
  f_1607326e();
  f_16071910();
  f_1607170e(4, 0, 0x1c, 0x58, 0x38);
  f_1607170e(0x20, 0, 0x1c, 0x58, 0x38);
  G<int>(0x0607ab90) = G<int>(0x0607ab90) - 0x180;
  int rest;
  if (int(G<uint>(0x06006260)) < 2) {
    rest = f_1606e46c(120, f_1606e430(150, G<int>(0x0600626c)));
  }
  else {
    rest = f_1606e46c(60, f_1606e430(90, G<int>(0x0600626c)));
  }
  f_1606e46c(10, rest);
  f_16071cec(int(G<char>(0x0607aba0)));
  CodeRef{G<uint>(0x06006078)}(0x2d);
  f_160732a8();
  f_16071f18(int(G<uint>(0x06006260)));
  G<uint>(0x0607ab80) = 0;
  G<uint>(0x0607ab84) = 0;
  G<int>(0x06006264) = G<int>(0x06006264) + 1;
}

// 0x160732a8: scroll the window of 0x1b menu rows (first row word 0x0607ab98) so that the selected row (word 0x0607ab68)
// stays inside it, then draw the rows: the selected row as an image (0x16071ddc) and a marker (0x16071d80), the others
// as a marker, an image and a plain image, advancing 4 or 3 columns
void f_160732a8()
{
  int column = 0;
  const int selected = G<int>(0x0607ab68);
  if (G<int>(0x0607ab9c) == selected - 1) {
    if (selected == 0x18 && G<int>(0x0607ab98) == 0) {
      G<int>(0x0607ab98) = 1;
    }
  }
  else if (G<int>(0x0607ab9c) == selected + 1 && selected == 4 && G<int>(0x0607ab98) == 2) {
    G<int>(0x0607ab98) = 1;
  }
  if (selected < 0x19) {
    if (selected < 4) {
      G<int>(0x0607ab98) = 0;
    }
  }
  else {
    G<int>(0x0607ab98) = 2;
  }
  G<int>(0x0607ab9c) = selected;
  for (int row = G<int>(0x0607ab98); row < G<int>(0x0607ab98) + 0x1b; row++) {
    if (selected == row) {
      f_16071ddc(1, column, 1, row);
      f_16071d80(1, column, (G<uint>(0x060778b0) & 8) != 0, 0);
      column += 4;
    }
    else {
      f_16071d80(0, column, 0, 0);
      f_16071ddc(0, column, 1, 0);
      f_16071ddc(1, column, 0, row);
      column += 3;
    }
  }
}

// 0x160733c8: step the transition 0x16070d60 (0x14): on 2 grow the words 0x0607ab94 (by 0x100000, up to 0x1000000),
// 0x0607ab90 (by 0x10 when not 0) and shrink 0x0607ab7c (by 0x6666, down to 0); on 1 clear the block 0x16071eac, zero
// 0x0607ab7c, call 0x0600603c (8, 3) and advance the stage word 0x06006264. Then redraw (0x16073464)
void f_160733c8()
{
  const int step = int(f_16070d60());
  if (step == 2) {
    G<int>(0x0607ab94) = G<int>(0x0607ab94) + 0x100000;
    if (G<int>(0x0607ab94) > 0x1000000) {
      G<int>(0x0607ab94) = 0x1000000;
    }
    if (G<int>(0x0607ab90) != 0) {
      G<int>(0x0607ab90) = G<int>(0x0607ab90) + 0x10;
    }
    G<int>(0x0607ab7c) = G<int>(0x0607ab7c) - 0x6666;
    if (G<int>(0x0607ab7c) < 0) {
      G<int>(0x0607ab7c) = 0;
    }
  }
  if (step == 1) {
    f_16071eac(1, 0, 0, 0);
    G<int>(0x0607ab7c) = 0;
    CodeRef{G<uint>(0x0600603c)}(8, 3);
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90),
             G<uint>(0x0607ab74), 0);
}

// 0x16073464: draw one frame of the screen: the box at (0xaa, 0x79) while the word 0x0607ab78 is below 0x2d0000 and its
// sprite (0x16072a7c on the object at 0x060778b4), then the bar (0x16073584), the scroll (0x16071320 with param_5), the
// two blocks (0x16071926, while the stage word 0x06006264 is below 5) and the corner records (0x160735ec)
void f_16073464(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4, undefined4 param_5,
                undefined4 param_6, undefined4 param_7)
{
  CodeRef{G<uint>(0x06006004)}();
  CodeRef{G<uint>(0x060d00d0)}();
  if (G<int>(0x0607ab78) < 0x2d0000) {
    f_16070c38(0xaa, 0x79, 0xb0, 0x2e, 0x10000);
    CodeRef{G<uint>(0x060d00d0)}();
    SatStack frame;
    const Ptr<uint> position = frame.alloc<uint>(3);
    position[0] = 0;
    position[1] = 0xffff8000;
    position[2] = (G<byte>(0x06004e35) == 1) ? G<uint>(0x0607ab78) + 0x20000 : G<uint>(0x0607ab78);
    CodeRef{G<uint>(0x060d00e0)}(position.addr);
    CodeRef{G<uint>(0x060d00e8)}(0x7333);
    G<uint>(0x06006778) = 1;
    f_16072a7c(0x060778b4);
    G<int>(0x060778d0) = G<int>(0x060778d0) + 0x28f;
  }
  CodeRef{G<uint>(0x060d0060)}(0);
  f_16073584(param_1, param_4, param_7);
  f_16071320(param_5);
  if (G<int>(0x06006264) < 5) {
    f_16071926(1, param_5, 0, 0);
  }
  f_160735ec();
}

// 0x16073584: draw a bar of the width (param_3 + 0x58) * 0xe0 / 0x180 at (0xa4, 0x54) with height 0x16 (0x16070c38), then
// the 0x16071f98 step on the block at 0x06006254 with param_2 and the word at 0x0607ab7c
void f_16073584(undefined4 param_1, int param_2, int param_3)
{
  const int width = f_1606e430(0x180, (param_3 + 0x58) * 0xe0);
  f_16070c38(0xa4, 0x54, 0x16, ushort(width), 0x10000);
  f_16071f98(0x06006254, uint(param_2), G<int>(0x0607ab7c));
}

// 0x160735ec: draw the 0x160 x 0xe0 block (0x16070c38) and set the corner records for the width in the word at 0x0607ab94
void f_160735ec()
{
  f_16070c38(0x160, 0xe0, 0, 0, 0x10000);
  f_160718b0(G<int>(0x0607ab94));
}

// 0x1607366c: one step of the name entry: the pad (0x06077404 masked by the right word 0x0607740e and left word
// 0x06077410) picks the letter (0x0607ab68, 0..0x1c; 0x1b is back, 0x1c is end), a 0x600 button enters it at the cursor
// 0x0607ab64 in the name at 0x06006274, the 0x06077408 button deletes; state 0x0607ab70: 0 entering, 1 on end, 2 done.
// Then the entry screen is drawn, and the timer at 0x0600626c or the end leaves the screen (0x06006264 + 1).
// The decompiler's hold-counter branches (0x0607ab80/0x0607ab84 below 0x1f) and the repeat delay restarts are dead in
// the SH-2 code (they test the same pad bits already known clear or set) and are left out.
void f_1607366c()
{
  const int mode = G<int>(0x06006260);
  const ushort pad = G<ushort>(0x06077404);
  const ushort left = G<ushort>(0x06077410) & pad;
  const ushort right = pad & G<ushort>(0x0607740e);
  const auto step_delay = [&] {
    if (right == 0 && left == 0) {
      G<int>(0x0607ab6c) = G<int>(0x0607ab6c) - 1;
    }
    else {
      G<int>(0x0607ab6c) = G<int>(0x0607ab6c) - 4;
    }
    if (G<int>(0x0607ab6c) < 0) {
      G<int>(0x0607ab6c) = 0;
    }
  };
  if (G<int>(0x0607ab70) == 0) {
    if (G<int>(0x0607ab6c) == 0) {
      if (right != 0) {
        G<int>(0x0607ab68) = G<int>(0x0607ab68) + 1;
        if (0x1c < G<int>(0x0607ab68)) {
          G<int>(0x0607ab68) = 0;
        }
        CodeRef{G<uint>(0x0600604c)}();
        G<int>(0x0607ab80) = G<int>(0x0607ab80) - 5;
      }
      else if (left != 0) {
        G<int>(0x0607ab68) = G<int>(0x0607ab68) - 1;
        if (G<int>(0x0607ab68) < 0) {
          G<int>(0x0607ab68) = 0x1c;
        }
        CodeRef{G<uint>(0x0600604c)}();
        G<int>(0x0607ab84) = G<int>(0x0607ab84) - 5;
      }
      else {
        G<int>(0x0607ab80) = 0;
        G<int>(0x0607ab84) = 0;
      }
      G<undefined1>(0x06006274 + uint(G<int>(0x0607ab64))) = undefined1(G<undefined1>(0x06076504 + uint(G<int>(0x0607ab68))));
    }
    else {
      step_delay();
    }
    if ((pad & 0x600) == 0) {
      if ((G<ushort>(0x06077408) & pad) != 0) {
        G<undefined1>(0x06006274 + uint(G<int>(0x0607ab64))) = 0x2e;
        G<int>(0x0607ab64) = G<int>(0x0607ab64) - 1;
        if (G<int>(0x0607ab64) < 0) {
          G<int>(0x0607ab64) = 0;
        }
        CodeRef{G<uint>(0x06006054)}();
      }
    }
    else {
      if (G<int>(0x0607ab68) == 0x1b) {
        G<undefined1>(0x06006274 + uint(G<int>(0x0607ab64))) = 0x2e;
        G<int>(0x0607ab64) = G<int>(0x0607ab64) - 1;
        if (G<int>(0x0607ab64) < 0) {
          G<int>(0x0607ab64) = 0;
        }
        CodeRef{G<uint>(0x06006054)}();
      }
      else {
        G<int>(0x0607ab64) = G<int>(0x0607ab64) + 1;
        CodeRef{G<uint>(0x06006050)}();
      }
      if (G<int>(0x0607ab68) == 0x1c) {
        G<int>(0x0607ab70) = 2;
      }
      else if (G<int>(0x06076524 + uint(mode) * 0x10) <= G<int>(0x0607ab64)) {
        G<int>(0x0607ab70) = 1;
        G<int>(0x0607ab68) = 0x1c;
      }
    }
  }
  else if (G<int>(0x0607ab70) == 1) {
    if (G<int>(0x0607ab6c) == 0) {
      if (right != 0) {
        G<int>(0x0607ab68) = 0x1c;
        CodeRef{G<uint>(0x0600604c)}();
        G<int>(0x0607ab80) = G<int>(0x0607ab80) - 5;
      }
      else if (left != 0) {
        G<int>(0x0607ab68) = 0x1b;
        CodeRef{G<uint>(0x0600604c)}();
        G<int>(0x0607ab84) = G<int>(0x0607ab84) - 5;
      }
      else {
        G<int>(0x0607ab80) = 0;
        G<int>(0x0607ab84) = 0;
      }
    }
    else {
      step_delay();
    }
    bool back = false;
    if ((pad & 0x600) == 0) {
      back = (G<ushort>(0x06077408) & pad) != 0;
    }
    else if (G<int>(0x0607ab68) == 0x1c) {
      G<int>(0x0607ab70) = 2;
    }
    else {
      back = true;
    }
    if (back) {
      G<int>(0x0607ab64) = G<int>(0x0607ab64) - 1;
      G<undefined1>(0x06006274 + uint(G<int>(0x0607ab64))) = 0x2e;
      CodeRef{G<uint>(0x06006054)}();
      G<int>(0x0607ab70) = 0;
    }
  }
  f_16073a9c();
  f_160732a8();
  f_160719d4();
  f_16073464(mode, G<undefined4>(0x0600625c), G<undefined4>(0x06006254), G<int>(0x0607ab64), G<undefined4>(0x0607ab90), 0,
             0);
  if (G<int>(0x06006268) == 0) {
    G<int>(0x0600626c) = G<int>(0x0600626c) - 1;
  }
  if (G<int>(0x0607ab70) == 2 || G<int>(0x0600626c) < 0 || (G<ushort>(0x06077404) & 0x800) != 0) {
    CodeRef{G<uint>(0x06006058)}();
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
}

// 0x16073a9c: load the colours (0x1607177a, bit 4 of the word at 0x060778b0), then show the digit of the word at
// 0x0600626c reduced to a seconds count: divided by 150 and taken modulo 120 when the word at 0x06006260 is below 2, else
// divided by 90 and taken modulo 60; the last decimal digit is drawn by 0x1607110e
void f_16073a9c()
{
  f_1607177a(int(G<uint>(0x060778b0) >> 4 & 1));
  const int value = G<int>(0x0600626c);
  int units;
  if (G<int>(0x06006260) < 2) {
    units = f_1606e46c(120, f_1606e430(150, value));
  }
  else {
    units = f_1606e46c(60, f_1606e430(90, value));
  }
  f_1607110e(f_1606e46c(10, units) & 0xf, 0, 0, 0);
}

// 0x16073b2c: look up the three (stage < 2: of five entries of 8 bytes at 0x060765b4) or seven (of thirteen entries at
// 0x060765dc) name bytes at 0x06006274 among the table's entries; when one matches, replace the bytes by the fixed
// replacement (0x06076644 or 0x0607664c). Then redraw (0x16073464), set the countdown 0x0600626c to 0x1e and advance
// the stage word 0x06006264
void f_16073b2c()
{
  const bool small = G<int>(0x06006260) < 2;
  const uint table = small ? 0x060765b4 : 0x060765dc;
  const uint replacement = small ? 0x06076644 : 0x0607664c;
  const int entries = small ? 5 : 0xd;
  const int length = small ? 3 : 7;
  for (int entry = 0; entry < entries; entry++) {
    bool differs = false;
    for (int i = 0; i < length; i++) {
      if (G<char>(table + entry * 8 + i) != G<char>(0x06006274 + i)) {
        differs = true;
        break;
      }
    }
    if (!differs) {
      for (int i = 0; i < length; i++) {
        G<byte>(0x06006274 + i) = G<byte>(replacement + i);
      }
      break;
    }
  }
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90), 0, 0);
  G<uint>(0x0600626c) = 0x1e;
  G<int>(0x06006264) = G<int>(0x06006264) + 1;
}

// 0x16073c3c: redraw with the box value -1 (0x16073464), count down 0x0600626c; at the end call 0x0600605c, restart the
// countdown at 0x1e, set 0x0607ab88 to 0x60, call 0x06006110 and advance the stage word 0x06006264
void f_16073c3c()
{
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 0xffffffff, G<uint>(0x0607ab90), 0, 0);
  G<int>(0x0600626c) = G<int>(0x0600626c) - 1;
  if (G<int>(0x0600626c) < 0) {
    CodeRef{G<uint>(0x0600605c)}();
    G<int>(0x0600626c) = 0x1e;
    G<uint>(0x0607ab88) = 0x60;
    CodeRef{G<uint>(0x06006110)}();
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
}

// 0x16073c9c: slide the word 0x0607ab90 by -8; below -0x5f clear the block 0x16071eac, clear two blocks of the screens 4
// and 0x20 (0x1607170e), wrap it to -0x60 and lower 0x0607ab94 by 0x400000 (not below 0). Lower 0x0607ab78 by 0x20000
// (not below 0x90000), redraw (0x16073464) and count down 0x0600626c; at the end clear 0x0607ab8c, restart the countdown
// at 0x1e and advance the stage word 0x06006264
void f_16073c9c()
{
  G<int>(0x0607ab90) = G<int>(0x0607ab90) - 8;
  if (G<int>(0x0607ab90) < -0x5f) {
    f_16071eac(0, 0, 0, 0);
    f_1607170e(4, 0, 0x1c, 0x58, 0x38);
    f_1607170e(0x20, 0, 0x1c, 0x58, 0x38);
    G<int>(0x0607ab90) = -0x60;
    G<int>(0x0607ab94) = G<int>(0x0607ab94) - 0x400000;
    if (G<int>(0x0607ab94) < 1) {
      G<int>(0x0607ab94) = 0;
    }
  }
  G<int>(0x0607ab78) = G<int>(0x0607ab78) - 0x20000;
  if (G<int>(0x0607ab78) < 0x90001) {
    G<int>(0x0607ab78) = 0x90000;
  }
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90),
             G<uint>(0x0607ab74), 0);
  G<int>(0x0600626c) = G<int>(0x0600626c) - 1;
  if (G<int>(0x0600626c) < 0) {
    G<uint>(0x0607ab8c) = 0;
    G<int>(0x0600626c) = 0x1e;
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
}

// 0x16073d98: draw the 9x9 block and entry of 0x16071ef8 (the byte of the table at 0x06076694 selected by the signed
// byte at 0x0607aba0, and the word 0x06006258), redraw (0x16073464) and advance the stage word 0x06006264
void f_16073d98()
{
  f_16071ef8(int(G<char>(0x06076694 + G<char>(0x0607aba0))), G<uint>(0x06006258));
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90),
             G<uint>(0x0607ab74), 0);
  G<int>(0x06006264) = G<int>(0x06006264) + 1;
}

// 0x16073dde: slide 0x0607ab8c by -4 (not below -0x28) and 0x0607ab78 by -0x20000 (not below 0x90000), grow 0x0607ab90
// by 0x10 when not 0, redraw (0x16073464), count down 0x0600626c; at the end snap the two words, restart the countdown
// at 0x3c and advance the stage word 0x06006264
void f_16073dde()
{
  G<int>(0x0607ab8c) = G<int>(0x0607ab8c) - 4;
  if (G<int>(0x0607ab8c) < -0x27) {
    G<int>(0x0607ab8c) = -0x28;
  }
  G<int>(0x0607ab78) = G<int>(0x0607ab78) - 0x20000;
  if (G<int>(0x0607ab78) < 0x90001) {
    G<int>(0x0607ab78) = 0x90000;
  }
  if (G<int>(0x0607ab90) != 0) {
    G<int>(0x0607ab90) = G<int>(0x0607ab90) + 0x10;
  }
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90),
             G<uint>(0x0607ab74), G<uint>(0x0607ab8c));
  G<int>(0x0600626c) = G<int>(0x0600626c) - 1;
  if (G<int>(0x0600626c) < 0) {
    G<int>(0x0607ab8c) = -0x28;
    G<int>(0x0607ab78) = 0x90000;
    G<int>(0x0600626c) = 0x3c;
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
}

// 0x16073e70: redraw (0x16073464), count down 0x0600626c; at the end call 0x06006018 (0) and 0x0600607c (2), set the
// overlay screens (0x16071a62), clear the byte 0x0600627b, set the word 0x06006270 to 2 and advance the stage word
void f_16073e70()
{
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90),
             G<uint>(0x0607ab74), G<uint>(0x0607ab8c));
  G<int>(0x0600626c) = G<int>(0x0600626c) - 1;
  if (G<int>(0x0600626c) < 0) {
    CodeRef{G<uint>(0x06006018)}(0);
    CodeRef{G<uint>(0x0600607c)}(2);
    f_16071a62(1);
    G<byte>(0x0600627b) = 0;
    G<uint>(0x06006270) = 2;
    G<int>(0x06006264) = G<int>(0x06006264) + 1;
  }
}

// 0x16073ed8: run 0x16073464 with the stage words (0x06006260, 0x0600625c, 0x06006254), 10 and the words at 0x0607ab90,
// 0x0607ab74 and 0x0607ab8c, then restart the stage counter (word 0x06006264)
void f_16073ed8()
{
  f_16073464(G<uint>(0x06006260), G<uint>(0x0600625c), G<uint>(0x06006254), 10, G<uint>(0x0607ab90), G<uint>(0x0607ab74),
             G<uint>(0x0607ab8c));
  G<uint>(0x06006264) = 0;
}

}  // namespace spe::game
