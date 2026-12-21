// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16072000-0x16072FFF, in address
// order (SH-2 addresses 0x06072000-0x06072FFF).
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x160721be: tail call of the function at the pointer 0x060060f8 with the address 0x06076064
void f_160721be()
{
  CodeRef{G<uint>(0x060060f8)}(0x06076064);
}

// 0x160721c8: set up the scene's screens: copy palettes from entries of the tables at 0x060ae000 and 0x060ac000 to colour
// RAM (0x06006038), run the hooks at 0x06006024 and 0x0600607c, draw the 0x58 x 0x38 block of entry 7 of the table at
// 0x060ae000, then the tab strip, the cursor and the row of blocks
void f_160721c8()
{
  const uint copyColours = G<uint>(0x06006038);
  CodeRef{copyColours}(0x500, 0x100, uint(f_16071380(0x060ae000, 6)) + 4);
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, uint(f_16071380(0x060ae000, 0)) + 4);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x10, uint(f_16071380(0x060ac000, 0)) + 4);
  CodeRef{G<uint>(0x06006038)}(0x710, 0x10, uint(f_16071380(0x060ac000, 6)) + 4);
  CodeRef{G<uint>(0x06006038)}(0x720, 0x10, uint(f_16071380(0x060ac000, 8)) + 4);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
  f_16072514(Ptr<ushort>(0x25f00e00), Ptr<ushort>(0x25f00e80), 0x40);
  f_16072514(Ptr<ushort>(0x25f00c00), Ptr<ushort>(0x25f00800), 0x100);
  const int entry = f_16071380(0x060ae000, 7);
  f_160713fa(0, 0, 0x25e48000, Ptr<short>(entry + 0x2c4), 2, 5, 0x58, 0x38);
  f_1607228c();
  f_160723ae();
  f_16072420(0, 0, 0, 0);
}

// 0x1607228c: draw the tab strip of the menu (9 x 5 tile blocks on the 0x25e40000 map, labels on the 0x25e58000 map): one
// entry per item (the selected one highlighted), then an empty slot after the last when fewer than 4 items
void f_1607228c()
{
  int i;
  for (i = 0; i < G<char>(0x0607789a); i++) {
    int highlight;
    int labelPalette;
    if (i == G<char>(0x06077898)) {
      highlight = 0;
      labelPalette = 6;
    }
    else {
      highlight = 4;
      labelPalette = 4;
    }
    const int column = G<char>(0x06075ff4 + i) + 2;
    int entry = f_16071380(0x060ac000, i + 1);
    f_160713fa(column, 0xd, 0x25e40000, Ptr<short>(entry + 4), 2, highlight, 0x11, 5);
    entry = f_16071380(0x060ae000, i + 1);
    f_160713fa(column, 0x14, 0x25e58000, Ptr<short>(entry + 4), 2, labelPalette, 0x11, 0x1b);
  }
  if (G<char>(0x0607789a) < 4) {
    const int column = G<char>(0x06075ff4 + i) + 2;
    int entry = f_16071380(0x060ac000, 5);
    f_160713fa(column, 0xd, 0x25e40000, Ptr<short>(entry + 4), 2, 4, 0x11, 5);
    entry = f_16071380(0x060ae000, 5);
    f_160713fa(column, 0x14, 0x25e58000, Ptr<short>(entry + 4), 2, 4, 0x11, 0x1b);
  }
}

// 0x160723ae: clear the 19 x 30 cursor block at the old column (byte 0x06077899) and draw it at the current column (byte
// 0x06077898) on the 0x25e40000 map, palette 1 or 5 by the byte at 0x06077896
void f_160723ae()
{
  f_1607154a(G<char>(0x06077899) * 0x13 + 6, 0x13, 0x25e40000, 0, 0x13, 0x1e);
  const int palette = (G<char>(0x06077896) == 0) ? 1 : 5;
  const int entry = f_16071380(0x060ac000, 7);
  f_160713fa(G<char>(0x06077898) * 0x13 + 6, 0x13, 0x25e40000, Ptr<short>(entry + 4), 2, palette, 0x13, 0x1d);
}

// 0x16072420: draw the three tile blocks of the row at line 0x31 (palette 2 when the byte at 0x06077896 is 1, else 6):
// the fixed block 9 at column 15, the block of the table at 0x06075ff9 (three bytes per entry, indexed by the byte at
// 0x06004e67) at column 29, and a blank and the block of that entry's second and third bytes at column 54
void f_16072420(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const char index = G<char>(0x06004e67);
  const int palette = (G<char>(0x06077896) == 1) ? 2 : 6;
  int entry = f_16071380(0x060ac000, 9);
  f_160713fa(0xf, 0x31, 0x25e40000, Ptr<short>(entry + 4), 2, palette, 0xc, 4);
  const uint row = 0x06075ff9 + (char)(index * 3);
  entry = f_16071380(0x060ac000, G<char>(row));
  f_160713fa(0x1d, 0x31, 0x25e40000, Ptr<short>(entry + 4), 2, palette, 0x17, 4);
  f_1607154a(0x36, 0x31, 0x25e40000, 0, 0x1e, 4);
  entry = f_16071380(0x060ac000, G<char>(row + 1));
  f_160713fa(0x36, 0x31, 0x25e40000, Ptr<short>(entry + 4), 2, palette, G<char>(row + 2), 4);
}

// 0x16072514: convert param_3 RGB555 colours from param_1 to param_2, halving each of the three components
void f_16072514(Ptr<ushort> param_1, Ptr<ushort> param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    const uint colour = G<ushort>(param_1.addr + i * 2);
    const uint red = (colour & 0x1f) >> 1;
    const uint green = (((colour & 0x3e0) >> 5) >> 1) << 5;
    const uint blue = ((uint(f_1606e8d2(int(colour & 0x7c00))) & 0xffff) >> 1) << 10;
    G<ushort>(param_2.addr + i * 2) = ushort(red | green | blue);
  }
}

// 0x160725a0: fill param_3 halfwords at param_1 with param_2
void f_160725a0(Ptr<undefined2> param_1, undefined2 param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    G<undefined2>(param_1.addr + i * 2) = param_2;
  }
}

// 0x160725b6: copy param_3 words from param_2 to param_1
void f_160725b6(Ptr<undefined4> param_1, Ptr<undefined4> param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    G<uint>(param_1.addr + i * 4) = G<uint>(param_2.addr + i * 4);
  }
}

// 0x160725d4: copy 10 halfwords each from the two 10-entry tables at 0x060764a0 and 0x060764b4, starting at the rotating
// index at 0x0606e124 (wrapping at 10), to the buffers 0x0607ab08 and 0x0607ab24, post them (calls through 0x060060f0
// with 0x461 and 0x471, then 0x06006024) and advance the index
void f_160725d4()
{
  int index = G<int>(0x0606e124);
  for (int i = 0; i < 10; i++) {
    if (index > 9) {
      index = 0;
    }
    G<short>(0x0607ab08 + i * 2) = G<short>(0x060764a0 + index * 2);
    G<short>(0x0607ab24 + i * 2) = G<short>(0x060764b4 + index * 2);
    index++;
  }
  CodeRef{G<uint>(0x060060f0)}(0x461, 10, 0x0607ab08);
  CodeRef{G<uint>(0x060060f0)}(0x471, 10, 0x0607ab24);
  CodeRef{G<uint>(0x06006024)}();
  G<int>(0x0606e124) = G<int>(0x0606e124) + 1;
  if (G<int>(0x0606e124) > 9) {
    G<int>(0x0606e124) = 0;
  }
}

// 0x1607265c: classify the result of the function at 0x060d01e0 (0xb00000, 0x700000, param_1, 0x20000): -1 for a
// negative one, else 0 to 4 as it falls above 0x400000, 0x300000, 0x200000, 0x100000 or below
undefined4 f_1607265c(undefined4 param_1)
{
  const int size = int(CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, param_1, 0x20000));
  if (size < 0) {
    return 0xffffffff;
  }
  if (size > 0x400000) {
    return 0;
  }
  if (size > 0x300000) {
    return 1;
  }
  if (size > 0x200000) {
    return 2;
  }
  if (size > 0x100000) {
    return 3;
  }
  return 4;
}

// 0x160726ec: pick the direction frame of the object param_1 from a vector (0x060cd848..850) rotated by the matrix
// pushed at 0x060d00c8, using the quadrant table at 0x0606e0a4 (indexed by the signs of x and y), and draw the object's
// two sprites through 0x0607ab04 (param_2 selects the word at +4 or +0x84 for the first)
void f_160726ec(int param_1, int param_2)
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00f8)}();
  CodeRef{G<uint>(0x060d019c)}(6);
  CodeRef{G<uint>(0x060d0150)}(6, 6);
  int x = G<int>(0x060cd848);
  int y = G<int>(0x060cd84c);
  const int z = G<int>(0x060cd850);
  CodeRef{G<uint>(0x060d00cc)}();
  uint quadrant = 0;
  if (x < 0) {
    quadrant = 1;
    x = -x;
  }
  if (y < 0) {
    quadrant += 2;
    y = -y;
  }
  const uint table = G<uint>(0x0606e0a4 + quadrant * 4);
  int frame;
  if (y < 0x578d) {
    if (z >= -0xb504) {
      frame = (z > 0xb504) ? G<char>(table + 4) : G<char>(table + 3);
    }
    else if (x > 0x578d) {
      frame = G<char>(table + 2);
    }
    else if (x >= 0x2c71) {
      frame = G<char>(table + 1);
    }
    else {
      frame = G<char>(table);
    }
  }
  else if (z < -0xb504) {
    frame = G<char>(table + 5);
  }
  else {
    frame = (z > 0xb504) ? G<char>(table + 7) : G<char>(table + 6);
  }
  frame += 5;
  const uint first = (param_2 == 0) ? G<uint>(param_1 + 4) : G<uint>(param_1 + 0x84);
  wide::car_part_put(G<int>(0x060d93e8), first, wide::CarPart::Body);
  CodeRef{G<uint>(0x0607ab04)}(first, G<ushort>(0x0607ab40));
  wide::body_put(G<int>(0x060d93e8), uint(param_1), wide::CarScene::Selection);
  CodeRef{G<uint>(0x0607ab04)}(G<uint>(param_1 + frame * 4), G<ushort>(0x0607ab40));
}

// 0x16072820: draw the (up to four) wheel/part sprites of the object param_2 into param_1's
// two slots (+8 and +12): for each of the 4 values at +0x2c that lies in -0x8000..0x6666, push a matrix, rotate by
// the entry of the 48-byte table at 0x06076230 (byte +0x4c) and by the angles at +0x24 and the constants, and post the
// sprite through 0x0607ab04
void f_16072820(int param_1, int param_2)
{
  const int angle = G<int>(param_2 + 0x28);
  uint entry = 0x06076230 + short(G<uchar>(param_2 + 0x4c) * 0x30);
  for (uint i = 0; int(i) < 4; i++) {
    const int value = G<int>(param_2 + 0x2c + i * 4);
    if (value >= -0x8000 && value <= 0x6666) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d01e8)}(entry, value);
      if (int(i) < 2) {
        CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_2 + 0x24));
      }
      if ((i & 1) == 0) {
        CodeRef{G<uint>(0x060d00e8)}(-angle);
      }
      else {
        CodeRef{G<uint>(0x060d00ec)}(0x0003243f);
        CodeRef{G<uint>(0x060d00e8)}(angle);
      }
      const uint slot = param_1 + (((i & 2) != 0) ? 12 : 8);
      wide::car_part_put(G<int>(0x060d93e8), G<uint>(slot), wide::CarPart::Wheel);
      CodeRef{G<uint>(0x0607ab04)}(G<uint>(slot), G<ushort>(0x0607ab42));
      CodeRef{G<uint>(0x060d00cc)}();
    }
    entry += 12;
  }
}

// 0x16072934: set up the camera-like vector at 0x060cd830 (half the differences of the four values at +0x3c..+0x48 of
// param_2 and the word at +0x1c), the two scaled angles at 0x0606e128/0x0606e130 (copied with 0x0606e12c to
// 0x060cd83c), scale by the mean of the four values and draw the sprite *param_1 through 0x0607ab04
void f_16072934(Ptr<undefined4> param_1, int param_2)
{
  const int v0 = G<int>(param_2 + 0x3c);
  const int v1 = G<int>(param_2 + 0x40);
  const int v2 = G<int>(param_2 + 0x44);
  const int v3 = G<int>(param_2 + 0x48);
  CodeRef{G<uint>(0x060d00c8)}();
  G<int>(0x060cd830) = ((v0 + v1) - v2 - v3) >> 1;
  G<uint>(0x060cd834) = G<uint>(param_2 + 0x1c);
  G<int>(0x060cd838) = ((v0 + v2) - v1 - v3) >> 1;
  G<uint>(0x0606e128) = CodeRef{G<uint>(0x060d00a8)}(G<uint>(param_2 + 0x18), 0x29999);
  G<uint>(0x0606e130) = CodeRef{G<uint>(0x060d00a8)}(G<uint>(param_2 + 0x20), 0x16666);
  G<uint>(0x060cd83c) = G<uint>(0x0606e128);
  G<uint>(0x060cd840) = G<uint>(0x0606e12c);
  G<uint>(0x060cd844) = G<uint>(0x0606e130);
  CodeRef{G<uint>(0x060d0168)}(4, 4, 5);
  CodeRef{G<uint>(0x060d01e8)}(0x060764c8, (v0 + v1 + v2 + v3) >> 2);
  CodeRef{G<uint>(0x060d0194)}(4);
  CodeRef{G<uint>(0x0607ab04)}(G<uint>(param_1.addr), G<ushort>(0x0607ab40));
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x16072a7c: draw one object (param_1, its sprite set chosen by the byte at +0x53 from the table at 0x06076204): classify
// its size (0x1607265c), pick the frame size from the table at 0x0606e0b4 (by the byte at +0x4c), draw the sprite, its
// shadow and direction frames and the extra effects; returns a negative value when the size classification fails (or the
// toggle state of the counters at 0x0606e098/0x0606e09c for the type 8 object of a 2-player game)
int f_16072a7c(int param_1)
{
  const uint sprites = G<uint>(0x06076204 + G<byte>(param_1 + 0x53) * 4);
  CodeRef{G<uint>(0x060d0060)}(0);
  if (G<int>(0x06006b80) == 0) {
    if (G<byte>(0x06004e39) == 2 && G<byte>(param_1 + 0x4f) == 1 && G<byte>(param_1 + 0x4c) != 8) {
      if (rate::full()) G<int>(0x0606e098) = G<int>(0x0606e098) + 1;  // (counts per tick at 60, game/rate.h)
      if (G<int>(0x0606e09c) == 0) {
        if (G<int>(0x0606e098) < 1) {
          return 0;
        }
        G<int>(0x0606e098) = 0;
        G<int>(0x0606e09c) = 1;
      }
      else if (G<int>(0x0606e098) > 2) {
        const int previous = G<int>(0x0606e09c);
        G<int>(0x0606e098) = 0;
        G<int>(0x0606e09c) = 0;
        return previous;
      }
      G<uint>(0x0607ab04) = G<uint>(0x060d01fc);
    }
    else {
      G<uint>(0x0607ab04) = G<uint>(0x060d0078);
    }
  }
  else {
    G<uint>(0x0607ab04) = G<uint>(0x060d01f8);
  }
  const int size = int(f_1607265c(param_1));
  if (size < 0) {
    return size;
  }
  CodeRef{G<uint>(0x060d0074)}();
  uint frame;
  if (G<byte>(0x06004e39) == 8 && G<byte>(param_1 + 0x4c) >= 0xb && G<byte>(param_1 + 0x53) == 9) {
    frame = 0x0606e0e8;
  }
  else {
    frame = 0x0606e0b4 + G<byte>(param_1 + 0x4c) * 4u;
  }
  G<ushort>(0x0607ab40) = G<ushort>(frame);
  G<ushort>(0x0607ab42) = G<ushort>(frame + 2);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d01e8)}(param_1, 0x1999);
  wide::car_placed(uint(param_1));
  const bool sized = size <= 2;
  if (sized && G<int>(0x06006778) != 0) {
    f_16072934(Ptr<undefined4>(sprites), param_1);
  }
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x1c));
  CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x18));
  CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x20));
  uint image;
  if (sized && G<int>(0x06006778) != 0) {
    f_160726ec(int(sprites), G<byte>(param_1 + 0x4d));
    f_16072820(int(sprites), param_1);
    if (G<byte>(param_1 + 0x4c) == 8) {
      if (rate::full()) G<int>(0x0606e0a0) = G<int>(0x0606e0a0) + 3;  // (a frame a tick at 60, game/rate.h)
      if (G<int>(0x0606e0a0) >= 14 || G<int>(0x0606e0a0) < 0) {
        G<int>(0x0606e0a0) = 0;
      }
      CodeRef{G<uint>(0x0607ab04)}(G<uint>(G<uint>(0x0606e0ec + G<int>(0x0606e0a0) * 4)), G<ushort>(0x0607ab40));
    }
  }
  else {
    if (size == 0 || size == 1 || size == 2 || size == 3) {
      image = G<uint>(sprites + 0x10);
    }
    else {
      image = G<uint>(sprites + 0x7c);
    }
    wide::car_put(uint(param_1), G<int>(0x060d93e8), wide::CarScene::Selection);
    CodeRef{G<uint>(0x0607ab04)}(image, G<ushort>(0x0607ab40));
  }
  if (G<byte>(param_1 + 0x4c) == 8) {
    f_160725d4();
  }
  CodeRef{G<uint>(0x060d00cc)}();
  return int(CodeRef{G<uint>(0x060d007c)}());  // the two empty functions below leave r0 as the hook returned it
}

// 0x16072f7c: one field of the scene step: reset the pad words (first field) or derive them, run the scene routine chosen
// by the index at 0x06006264 (table at 0x06076654; a null entry restarts the index), then tail-call the hook at 0x06006024
void f_16072f7c()
{
  if (G<uint>(0x06006264) == 0) {
    f_1606edc2();
    G<int>(0x060778b0) = 0;
  } else {
    f_1606ee06();
    G<int>(0x060778b0) = G<int>(0x060778b0) + 2;
  }
  uint routine = G<uint>(0x06076654 + (G<uint>(0x06006264) & 0xf) * 4);
  if (routine == 0) {
    G<uint>(0x06006264) = 0;
  } else {
    CodeRef{routine}();
  }
  CodeRef{G<uint>(0x06006024)}();
}

// 0x16072fd4: reset the scene's VDP2 screens and counters: run the hooks at 0x06006018 and 0x060060f4, set up the screens
// (0x16071a62), draw the blocks, reset the scroll state and the stage counters, run the hook at 0x06006060 and advance
// the stage (word 0x06006264)
void f_16072fd4()
{
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x060060f4)}(0x20);
  f_16071a62(0);
  f_16073036();
  CodeRef{G<uint>(0x06006018)}(1);
  f_1607303e();
  f_16070ce0(1);
  f_16070d32();
  G<uint>(0x0607ab74) = 0xfffffe01;
  G<uint>(0x06006270) = 0;
  G<uint>(0x06006268) = 0;
  CodeRef{G<uint>(0x06006060)}();
  G<int>(0x06006264) = G<int>(0x06006264) + 1;
}

}  // namespace spe::game
