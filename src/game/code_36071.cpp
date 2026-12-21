#include "game/functions.h"

namespace spe::game {

// 0x36071028: copy the 16 colours of entry param_2 of the table at 0x060ac000 to param_3, each moved by a step that
// follows the tick word at 0x06074048 (its remainder by 14, folded around 7, times 4; the compiler's helper 0x0606e314
// is the unsigned remainder), then hand them to the loader at 0x06006038 for slot param_1 (16 colours from 0x700)
void f_36071028(int param_1, undefined4 param_2, Ptr<undefined2> param_3)

{
  Ptr<undefined2> colour = param_3;

  for (int i = 0; i < 0x10; i++) {
    const int entry = f_360711b8(0x060ac000, param_2);
    *colour = G<undefined2>(entry + 4 + i * 2);
    int step = (int)(G<uint>(0x06074048) % 0xe);
    if (step > 7) {
      step = 0xe - step;
    }
    *colour = (undefined2)f_360710b2(*colour, step << 2);
    colour = colour + 1;
  }
  CodeRef{G<uint>(0x06006038)}(param_1 * 0x10 + 0x700, 0x10, param_3);
}

// 0x360710b2: add param_2 to each 5-bit colour channel of the 15-bit colour param_1, clamped to 0..31
uint f_360710b2(uint param_1, int param_2)

{
  int red;
  int green;
  int blue;

  red = (int)(param_1 & 0x1f) + param_2;
  green = (int)(param_1 >> 5 & 0x1f) + param_2;
  blue = (int)(param_1 >> 10 & 0x1f) + param_2;
  if (red > 0x1f) {
    red = 0x1f;
  }
  if (green > 0x1f) {
    green = 0x1f;
  }
  if (blue > 0x1f) {
    blue = 0x1f;
  }
  if (red < 0) {
    red = 0;
  }
  if (green < 0) {
    green = 0;
  }
  if (blue < 0) {
    blue = 0;
  }
  return (uint)(green << 5 | blue << 10 | red);
}

// 0x36071108: copy the 30x4 picture at entry 30 of the table at 0x060ae000 to the map at 0x25e58000 (cell 29, 40)
void f_36071108()

{
  int entry;

  entry = f_360711b8(0x060ae000, 0x1e);
  f_360711e6(0x1d, 0x28, 0x25e58000, as<Ptr<short>>(entry + 4), 2, 5, 0x1e, 4);
}

// 0x36071158: run the hook at 0x06006028 (4), then twice hand param_1 * 65536 (the compiler's soft-float int to double,
// multiply by 65536.0 and back to int, which wraps like a shift) to the hook at 0x06006030 (0, value), each time
// followed by 0x0600602c; the second round runs 0x06006028 with 0x20 first and ends as a tail call
void f_36071158(int param_1)

{
  CodeRef{G<uint>(0x06006028)}(4);
  const int scaled = (int)((uint)param_1 << 16);
  CodeRef{G<uint>(0x06006030)}(0, scaled);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, scaled);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x360711b8: address of entry param_2 of the offset table at param_1 (entry 0 holds the count; offsets are from param_1)
int f_360711b8(int param_1, int param_2)

{
  return G<int>(param_1 + (param_2 + 1) * 4) + param_1;
}

// 0x360711e6: copy a param_7 x param_8 block of halfwords from param_4 into a VDP2 map at param_3 (64x64 cells per page,
// 4 pages of 0x2000 bytes wide-wrapped at 128 cells), adding param_5 + (param_6 << 12) to each cell
void f_360711e6(int param_1, int param_2, int param_3, Ptr<short> param_4, int param_5, int param_6, int param_7,
                int param_8)

{
  int firstWidth;
  int secondWidth;
  int firstX = 0;
  int secondX = 0;
  int row;
  int col;
  Ptr<short> src;
  Ptr<short> dst;
  Ptr<short> srcRow;
  Ptr<short> dstRow;

  for (; 0x7f < param_1; param_1 = param_1 + -0x80) {
    param_3 = param_3 + 0x4000;
  }
  if (param_1 < 0x40) {
    firstX = param_1;
    if (param_1 + param_7 < 0x41) {
      secondWidth = 0;
      firstWidth = param_7;
    }
    else {
      secondX = 0;
      secondWidth = param_7 - (0x40 - param_1);
      firstWidth = 0x40 - param_1;
    }
  }
  else {
    secondX = param_1 + -0x40;
    secondWidth = param_7;
    firstWidth = 0;
  }
  if (firstWidth != 0) {
    dstRow = as<Ptr<short>>(firstX * 2 + param_2 * 0x80 + param_3);
    srcRow = param_4;
    for (row = 0; row < param_8; row = row + 1) {
      dst = dstRow;
      src = srcRow;
      for (col = 0; col < firstWidth; col = col + 1) {
        *dst = (short)(*src + param_5 + (param_6 << 12));
        dst = dst + 1;
        src = src + 1;
      }
      dstRow = dstRow + 0x40;
      srcRow = srcRow + param_7;
    }
  }
  if (secondWidth != 0) {
    dstRow = as<Ptr<short>>(secondX * 2 + param_2 * 0x80 + param_3 + 0x2000);
    srcRow = param_4 + firstWidth;
    for (row = 0; row < param_8; row = row + 1) {
      dst = dstRow;
      src = srcRow;
      for (col = 0; col < secondWidth; col = col + 1) {
        *dst = (short)(*src + param_5 + (param_6 << 12));
        dst = dst + 1;
        src = src + 1;
      }
      dstRow = dstRow + 0x40;
      srcRow = srcRow + param_7;
    }
  }
}

// 0x3607134a: fill a param_5 x param_6 block of cells at (param_1, param_2) of the VDP2 map at param_3 with param_4
void f_3607134a(int param_1, int param_2, int param_3, int param_4, int param_5, int param_6)

{
  int firstWidth;
  int secondWidth;
  int firstX = 0;
  int secondX = 0;
  int row;
  int col;
  Ptr<short> dst;
  Ptr<short> dstRow;

  for (; 0x7f < param_1; param_1 = param_1 + -0x80) {
    param_3 = param_3 + 0x4000;
  }
  if (param_1 < 0x40) {
    firstX = param_1;
    if (param_1 + param_5 < 0x41) {
      secondWidth = 0;
      firstWidth = param_5;
    }
    else {
      secondX = 0;
      secondWidth = param_5 - (0x40 - param_1);
      firstWidth = 0x40 - param_1;
    }
  }
  else {
    secondX = param_1 + -0x40;
    secondWidth = param_5;
    firstWidth = 0;
  }
  if (firstWidth != 0) {
    dstRow = as<Ptr<short>>(firstX * 2 + param_2 * 0x80 + param_3);
    for (row = 0; row < param_6; row = row + 1) {
      dst = dstRow;
      for (col = 0; col < firstWidth; col = col + 1) {
        *dst = (short)param_4;
        dst = dst + 1;
      }
      dstRow = dstRow + 0x40;
    }
  }
  if (secondWidth != 0) {
    dstRow = as<Ptr<short>>(secondX * 2 + param_2 * 0x80 + param_3 + 0x2000);
    for (row = 0; row < param_6; row = row + 1) {
      dst = dstRow;
      for (col = 0; col < secondWidth; col = col + 1) {
        *dst = (short)param_4;
        dst = dst + 1;
      }
      dstRow = dstRow + 0x40;
    }
  }
}

// 0x36071422: copy a 88x56 picture (rows of 0xb0 bytes) at param_2 into two map pages at param_1 (64 cells, then 24
// cells at +0x2000), adding param_3 + (param_4 << 12); cells of 0xffff become just the palette bits
void f_36071422(Ptr<short> param_1, Ptr<short> param_2, short param_3, uint param_4)

{
  const short palette = (short)(param_4 << 12);
  int row;
  int col;
  Ptr<short> dst;
  Ptr<short> src;
  Ptr<short> dstRow = param_1;
  Ptr<short> srcRow = param_2;

  for (row = 0; row < 0x38; row = row + 1) {
    dst = dstRow;
    src = srcRow;
    for (col = 0; col < 0x40; col = col + 1) {
      *dst = (*src == -1) ? palette : (short)(palette + *src + param_3);
      dst = dst + 1;
      src = src + 1;
    }
    dstRow = dstRow + 0x40;
    srcRow = srcRow + 0x58;
  }
  dstRow = param_1 + 0x1000;
  srcRow = param_2 + 0x40;
  for (row = 0; row < 0x38; row = row + 1) {
    dst = dstRow;
    src = srcRow;
    for (col = 0; col < 0x18; col = col + 1) {
      *dst = (*src == -1) ? palette : (short)(palette + *src + param_3);
      dst = dst + 1;
      src = src + 1;
    }
    dstRow = dstRow + 0x40;
    srcRow = srcRow + 0x58;
  }
}

// 0x36071516: fill a block of cells with 0 in the map of the layer param_1 (4, 8, 0x10, else the fourth) at
// (param_2, param_3), param_4 wide and param_5 high; rows from 64 on are in the second page
void f_36071516(int param_1, int param_2, int param_3, int param_4, int param_5)

{
  int map;

  if (param_1 == 4) {
    map = 0x25e40000;
  }
  else if (param_1 == 8) {
    map = 0x25e48000;
  }
  else if (param_1 == 0x10) {
    map = 0x25e50000;
  }
  else {
    map = 0x25e58000;
  }
  if (0x3f < param_3) {
    param_3 = param_3 + -0x40;
    map = map + 0x4000;
  }
  f_3607134a(param_2, param_3, map, 0, param_4, param_5);
}

// 0x360715c4: empty
void f_360715c4()

{
}

// 0x360715e8: set up the VDP2 layers with 0x36071668 (param_1), then for each of the layers 4, 8, 0x10 and 0x20 run
// the hook at 0x06006028 (layer), 0x06006030 (0, 0) and 0x06006064 (0x10000, 0x10000); ends with a tail call to
// 0x0600602c
void f_360715e8(int param_1)

{
  f_36071668(param_1);
  for (int layer = 4; layer <= 0x20; layer <<= 1) {
    CodeRef{G<uint>(0x06006028)}(layer);
    CodeRef{G<uint>(0x06006030)}(0, 0);
    CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  }
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x36071668: set up the VDP2 layers through the hooks at 0x0600603c-0x06006114 for the screen (param_1 == 0: the full
// set, otherwise the short one), then describe the map pages of two layers (0x20 and 0x10) on the stack
void f_36071668(int param_1)

{
  int mapA;
  int mapB;
  int mapC;
  int mapD;
  int layerByte;

  SatStack frame;
  Ptr<undefined1> info = frame.alloc<undefined1>(28);

  if (param_1 == 0) {
    f_0603b960(0, 0, 0, 0, 0, 0, 0, 0);  // the hook at 0x06006114 (0x0603b960, 8 arguments)
    CodeRef{G<uint>(0x06006020)}(8, 1);
    CodeRef{G<uint>(0x06006020)}(0x10, 1);
    layerByte = 3;
    mapB = 7;
    mapA = 6;
    mapC = 5;
    mapD = 2;
    CodeRef{G<uint>(0x06006108)}(0x0606e01a);
  }
  else {
    mapD = 6;
    layerByte = 0;
    mapB = 2;
    mapA = 5;
    mapC = 3;
  }
  CodeRef{G<uint>(0x0600606c)}(layerByte, 0, 3);
  CodeRef{G<uint>(0x06006070)}(4, 7, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, 0);
  CodeRef{G<uint>(0x06006070)}(0x10, 0);
  CodeRef{G<uint>(0x060060d8)}(0, 0x11c, 0, 0);  // the fifth argument (0) rides on the SH-2 stack
  CodeRef{G<uint>(0x0600603c)}(4, mapA);
  CodeRef{G<uint>(0x0600603c)}(8, mapB);
  CodeRef{G<uint>(0x0600603c)}(0x20, mapC);
  CodeRef{G<uint>(0x0600603c)}(0xff00, 4);
  CodeRef{G<uint>(0x0600603c)}(0x10, mapD);
  info[0] = 1;
  info[1] = 0;
  info[2] = 1;
  info[3] = 0;
  info[5] = 1;
  info[6] = 0;
  info[8] = 1;
  Ptr<ushort>(info + 10)[0] = 4;
  Ptr<uint>(info + 12)[0] = 0x25e58000;
  Ptr<uint>(info + 12)[1] = 0x25e5a000;
  Ptr<uint>(info + 12)[2] = 0x25e5c000;
  Ptr<uint>(info + 12)[3] = 0x25e5e000;
  CodeRef{G<uint>(0x06006068)}(0x20, info.addr);
  Ptr<ushort>(info + 10)[0] = 4;
  Ptr<uint>(info + 12)[0] = 0x25e50000;
  Ptr<uint>(info + 12)[1] = 0x25e52000;
  Ptr<uint>(info + 12)[2] = 0x25e54000;
  Ptr<uint>(info + 12)[3] = 0x25e56000;
  CodeRef{G<uint>(0x06006068)}(0x10, info.addr);
}

// 0x360717da: draw the screen: clear three VDP2 areas, load the palettes of the table at 0x060ac000 and the pictures of
// the table at 0x060ae000 through the loader at 0x06006038, then draw each player's panels (0x36070618, 0x36071a02,
// 0x36071a58, 0x36071ad4, 0x36071cfe, 0x36071d90) and the shared pieces
void f_360717da()

{
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e00000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e20000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e60000)), 0, 0x20);
  // copy 16 colours of entry `index` of the table at 0x060ac000 to `dest`
  const auto copy_palette = [](int index, uint dest) {
    const int entry = f_360711b8(0x060ac000, index);
    f_36072370(as<Ptr<undefined2>>(P<undefined1>(dest)), as<Ptr<undefined2>>(entry + 4), 0x10);
  };
  // hand 16 colours of entry `index` of the table at 0x060ac000 to the loader at colour slot `slot`
  const auto load_palette = [](int slot, int index) {
    const int entry = f_360711b8(0x060ac000, index);
    CodeRef{G<uint>(0x06006038)}(slot, 0x10, entry + 4);
  };
  copy_palette(0, 0x06076750);
  copy_palette(G<int>(0x06073fc4) == 1 ? 2 : 1, 0x06076770);
  copy_palette(0x3a, 0x06076790);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x30, 0x06076750);
  load_palette(0x740, 0x13);
  load_palette(0x780, 0x16);
  load_palette(0x7a0, 0x2a);
  load_palette(0x7b0, 0x2c);
  load_palette(0x7e0, 0x31);
  int entry = f_360711b8(0x060ae000, 1);
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, entry + 4);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
  entry = f_360711b8(0x060ae000, 0);
  f_360711e6(0, 0, 0x25e50000, as<Ptr<short>>(entry + 0x2c4), 2, 5, 0x58, 0x38);
  f_36070458(as<Ptr<ushort>>(P<undefined1>(0x25f00e40)), as<Ptr<ushort>>(P<undefined1>(0x25f00ea0)), 0x30);
  for (int i = 0; i < 2; i++) {
    f_36070618(i, 8, 1);
    f_36071a02(i);
  }
  f_36070aa0(0x1e, 0x16, 2, 0);
  entry = f_360711b8(0x060ae000, 0x1e);
  f_360711e6(0x1d, 0x15, 0x25e58000, as<Ptr<short>>(entry + 4), 2, 5, 0x1e, 4);
  f_36070ba4(0x26, 0x19, 2, G<char>(0x060732d8 + G<char>(0x06004e5d)));
  for (int i = 0; i < 2; i++) {
    f_36071a58(i);
    f_36071ad4(i);
    f_36071cfe(i);
    f_36071d90(i);
  }
}

// 0x36071a02: copy a picture from the table at 0x060ac000 (entry 20 or 21 by bit 0 of the word at 0x06006224 for
// slot param_1; slots 0x24 bytes apart) to the map at 0x25e40000, at cell 21 (slot 0) or 63 (slot 1), row 23
void f_36071a02(int param_1)

{
  int bit;
  int cellX;
  int entry;

  bit = (int)(G<uint>(0x06006224 + (int)(char)((char)param_1 * '$')) & 1);
  if (param_1 == 0) {
    cellX = 0;
  }
  else {
    cellX = 0x2a;
  }
  entry = f_360711b8(0x060ac000, bit + 0x14);
  f_360711e6(cellX + 0x15, 0x17, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 4, 6, 3);
}

// 0x36071a58: draw picture 0x2d (0x2b, with its colour 10 instead of 11, when the byte at 0x06006b01 equals 1 for
// param_1 == 0 or 2 for param_1 != 0) at (byte param_1 of the table at 0x060732dc, 29) of the map at 0x25e40000
void f_36071a58(int param_1)

{
  int picture = 0x2d;
  int palette = 0xb;
  const char mode = G<char>(0x06006b01);
  if (param_1 == 0 ? mode == 1 : mode == 2) {
    picture = 0x2b;
    palette = 10;
  }
  const int entry = f_360711b8(0x060ac000, picture);
  f_360711e6((int)G<char>(0x060732dc + param_1), 0x1d, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 0x1a, 5);
}

// 0x36071ad4: draw the lap-time box of player param_1: picture 0x2e at (byte param_1 of the table at 0x060732de, 35),
// then one row of three-line steps for each of the entries of the table at 0x060732d8 (indexed by the byte at
// 0x06004e5d): the stored time of the row (the words from 0x06006438, 0x80 a player) while the row is below the player's
// count at 0x060066a0, else a blank time
void f_36071ad4(int param_1)

{
  const int rows = G<char>(0x060732d8 + G<char>(0x06004e5d));
  const int column = G<char>(0x060732de + param_1);
  const int entry = f_360711b8(0x060ac000, 0x2e);
  f_360711e6(column, 0x23, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 2, 0x10, 3);
  for (int row = 0; row < rows; row++) {
    if (row < G<int>(0x060066a0 + param_1 * 4)) {
      f_36071bf8(column, row * 3 + 0x27, 2, G<uint>(0x06006438 + param_1 * 0x80 + row * 4));
    }
    else {
      f_36071b76(column, row * 3 + 0x27);
    }
  }
}

// 0x36071b76: draw nine pictures in a row from param_1 (digits of a time: 13, 13, 11, 13, 13, 10, 13, 13, 13 at
// offsets 0, 2, 4, 5, 7, 9, 10, 12, 14)
void f_36071b76(int param_1, undefined4 param_2)

{
  f_36071cc4(param_1, param_2, 0xd);
  f_36071cc4(param_1 + 2, param_2, 0xd);
  f_36071cc4(param_1 + 4, param_2, 0xb);
  f_36071cc4(param_1 + 5, param_2, 0xd);
  f_36071cc4(param_1 + 7, param_2, 0xd);
  f_36071cc4(param_1 + 9, param_2, 10);
  f_36071cc4(param_1 + 10, param_2, 0xd);
  f_36071cc4(param_1 + 0xc, param_2, 0xd);
  f_36071cc4(param_1 + 0xe, param_2, 0xd);
}

// 0x36071bf8: draw the digits of param_4 (nibbles 1 to 7) at param_1 in steps of param_3, with the pictures 11 and 10
// between them (after the second and the fourth digit); returns the position after the last one
int f_36071bf8(int param_1, undefined4 param_2, int param_3, uint param_4)

{
  int pos = param_1;
  f_36071cc4(pos, param_2, (param_4 >> 4) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, (param_4 >> 8) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, 0xb);
  pos = pos + 1;
  f_36071cc4(pos, param_2, (param_4 >> 0xc) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, (param_4 >> 0x10) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, 10);
  pos = pos + 1;
  f_36071cc4(pos, param_2, (param_4 >> 0x14) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, (param_4 >> 0x18) & 0xf);
  pos = pos + param_3;
  f_36071cc4(pos, param_2, param_4 >> 0x1c);
  return pos + param_3;
}

// 0x36071cc4: copy picture param_3 of the table at 0x060ac000 (entry 48, 8 bytes each from there) to the map at
// 0x25e40000 at (param_1, param_2), 2x2 cells, palette 8
void f_36071cc4(int param_1, int param_2, int param_3)

{
  int entry;

  entry = f_360711b8(0x060ac000, 0x30);
  f_360711e6(param_1, param_2, 0x25e40000, as<Ptr<short>>(entry + param_3 * 8 + 4), 2, 8, 2, 2);
}

// 0x36071cfe: draw the best-time box of player param_1: picture 0x2f at (byte param_1 of the table at 0x060732e0, 35),
// then the time in the word of the table at 0x06006688 (fetched through the service at 0x060d01e4) when the byte at
// 0x06006b01 is 1 for player 0 or 2 for player 1, else a blank time, at line 39
void f_36071cfe(int param_1)

{
  const int column = G<char>(0x060732e0 + param_1);
  const int entry = f_360711b8(0x060ac000, 0x2f);
  f_360711e6(column, 0x23, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 2, 0x11, 3);
  const char mode = G<char>(0x06006b01);
  if ((param_1 == 0 && mode == 1) || (param_1 == 1 && mode == 2)) {
    const uint time = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006688 + param_1 * 4));
    f_36071bf8(column, 0x27, 2, time);
  }
  else {
    f_36071b76(column, 0x27);
  }
}

// 0x36071d90: draw the count of player param_1 (the halfword at 0x06006200 + 0x902, or + 0x9fc unless the byte at
// 0x06004e39 is 1, + 2 a player) as pictures from line 42: 0x33 (3 cells wide) for each ten, then 0x32 (2 wide) for each
// one, in a row that wraps to the next 3 lines after the player's column + 16
void f_36071d90(int param_1)

{
  const uint column_address = 0x060732e0 + param_1;
  int column = G<char>(column_address);
  int line = 0x2a;
  const int offset = G<byte>(0x06004e39) == 1 ? 0x902 : 0x9fc;
  int remaining = G<short>(0x06006200 + param_1 * 2 + offset);

  while (remaining > 0) {
    int picture;
    int width;
    if (remaining < 10) {
      picture = 0x32;
      width = 2;
      remaining = remaining - 1;
    }
    else {
      picture = 0x33;
      width = 3;
      remaining = remaining - 10;
    }
    const int entry = f_360711b8(0x060ac000, picture);
    f_360711e6(column, line, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 0xe, width, 2);
    column = column + width;
    if (G<char>(column_address) + 0x10 < column) {
      line = line + 3;
      column = G<char>(column_address);
    }
  }
}

// 0x36071e30: tail-call the service at 0x1a4 of the table at 0x06002000 with the string at 0x0607332c
void f_36071e30()

{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x0607332c);
}

// 0x36071e60: set up the screen: clear three VDP2 areas, copy the palettes of the table at 0x060ac000 into 0x06076750
// and on (one of them halved by 0x36070458 into 0x060767f0, another into 0x06076770), hand the blocks to the loader at
// 0x06006038, draw the picture at 0x25e50000, then the box of player 0 with 0x36070526 and the rest with 0x36072020
void f_36071e60()

{
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e00000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e20000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e60000)), 0, 0x20);
  // copy 16 colours of entry `index` of the table at 0x060ac000 to `dest`
  const auto copy_palette = [](int index, uint dest) {
    const int entry = f_360711b8(0x060ac000, index);
    f_36072370(as<Ptr<undefined2>>(P<undefined1>(dest)), as<Ptr<undefined2>>(entry + 4), 0x10);
  };
  copy_palette(0, 0x06076750);
  copy_palette(0x3a, 0x06076790);
  copy_palette(0xf, 0x060767b0);
  copy_palette(0x13, 0x060767d0);
  copy_palette(0x16, 0x06076850);
  copy_palette(0x26, 0x06076890);
  copy_palette(0x28, 0x060768b0);
  copy_palette(0x3c, 0x06076910);
  copy_palette(0x3b, 0x06076930);
  f_36070458(as<Ptr<ushort>>(P<undefined1>(0x06076790)), as<Ptr<ushort>>(P<undefined1>(0x060767f0)), 0x30);
  int entry = f_360711b8(0x060ac000, 0x16);
  f_36070458(as<Ptr<ushort>>(entry + 4), as<Ptr<ushort>>(P<undefined1>(0x06076770)), 0x10);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x100, 0x06076750);
  entry = f_360711b8(0x060ae000, 1);
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, entry + 4);
  entry = f_360711b8(0x060ae000, G<char>(0x06004e60) + 0x14);
  CodeRef{G<uint>(0x06006038)}(0x200, 0x100, entry + 4);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
  entry = f_360711b8(0x060ae000, 0);
  f_360711e6(0, 0, 0x25e50000, as<Ptr<short>>(entry + 0x2c4), 2, 5, 0x58, 0x38);
  f_36070526(0, 0x10);
  f_36072020();
}


}  // namespace spe::game
