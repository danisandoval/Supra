// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16071000-0x16071FFF, in address
// order (SH-2 addresses 0x06071000-0x06071FFF).
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x16071058: draw the 0x58 x 13 block of entry 3 (param_1 != 0) or 7 (param_1 == 0) of the table at 0x060ae000 on the
// 0x25e58000 map, at column 0, row 0x2b, palette 6
void f_16071058(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const int entry = f_16071380(0x060ae000, (param_1 == 0) ? 7 : 3);
  f_160713fa(0, 0x2b, 0x25e58000, Ptr<short>(entry + 4), 2, 6, 0x58, 13);
}

// 0x16071090: draw the 9x9 block of tiles at 0x060ac000 + entry 12 (table at its start) on the 0x25e40000 map, at column
// 6, row 0x20 (0x25 when param_1 is 1), tile offset 2, palette 8
void f_16071090(int param_1)
{
  const int row = (param_1 == 1) ? 0x25 : 0x20;
  const int entry = f_16071380(0x060ac000, 12);
  f_160713fa(6, row, 0x25e40000, Ptr<short>(entry + 4), 2, 8, 9, 9);
}

// 0x160710c6: draw the 4 x 0x2b block of entry param_2 + 5 of the table at 0x060ac000 at column 15, row 0x25 (0x2a when
// param_1 is 1), palette taken from the byte at 0x0606e080 + param_2
void f_160710c6(int param_1, int param_2, undefined4 param_3, undefined4 param_4)
{
  const int palette = G<char>(0x0606e080 + param_2);
  const int row = (param_1 == 1) ? 0x2a : 0x25;
  const int entry = f_16071380(0x060ac000, param_2 + 5);
  f_160713fa(0xf, row, 0x25e40000, Ptr<short>(entry + 4), 2, palette, 0x2b, 4);
}

// 0x1607110e: draw the 8 x 6 block number param_1 (0x60 bytes each) of entry 4 of the table at 0x060ac000 at column 0x3a,
// row 0x2f, palette 0
void f_1607110e(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const int entry = f_16071380(0x060ac000, 4);
  f_160713fa(0x3a, 0x2f, 0x25e40000, Ptr<short>(entry + param_1 * 0x60 + 4), 2, 0, 8, 6);
}

// 0x1607114e: when param_1 is 1 draw entry 0xd (param_2 == 0) or 0xe of the table at 0x060ac000 (0xd x 6 cells,
// palette 7) at column 6, row 0x14; otherwise clear that block
void f_1607114e(char param_1, char param_2, undefined4 param_3, undefined4 param_4)
{
  if (param_1 == 1) {
    const int entry = f_16071380(0x060ac000, (param_2 == 0) ? 0xd : 0xe);
    f_160713fa(6, 0x14, 0x25e40000, Ptr<short>(entry + 4), 2, 7, 0xd, 6);
  }
  else {
    f_1607154a(6, 0x14, 0x25e40000, 0, 0xd, 6);
  }
}

// 0x160711a8: draw the labels of the menu column at column 0x46, row 0x16 (table at 0x060ac000, palette 7, 0xd wide,
// map 0x25e40000). param_1 == 1: two entries (0x17/0x1a when param_2 is 0, else 0x18/0x19) one under the other;
// param_1 == 2: one entry for each of the four players that are active (bytes 0x060778a5 / 0x060778a9), entry 0xf + 2 i
// (3 high) for the selected one (byte 0x06006bac), 0x10 + 2 i (2 high) for the rest; otherwise clear the column
void f_160711a8(char param_1, char param_2, undefined4 param_3, undefined4 param_4)
{
  const uint map = 0x25e40000;
  if (param_1 == 1) {
    int entry1, entry2, height1, height2;
    if (param_2 == 0) {
      entry1 = 0x17;
      entry2 = 0x1a;
      height1 = 3;
      height2 = 2;
    }
    else {
      entry1 = 0x18;
      entry2 = 0x19;
      height1 = 2;
      height2 = 3;
    }
    int entry = f_16071380(0x060ac000, entry1);
    f_160713fa(0x46, 0x16, map, Ptr<short>(entry + 4), 2, 7, 0xd, height1);
    entry = f_16071380(0x060ac000, entry2);
    f_160713fa(0x46, height1 + 0x16, map, Ptr<short>(entry + 4), 2, 7, 0xd, height2);
  }
  else if (param_1 == 2) {
    int row = 0x16;
    for (int i = 0; i < 4; i++) {
      if (G<byte>(0x060778a5 + i) == 1 || G<byte>(0x060778a9 + i) == 1) {
        int index, height;
        if (i == G<char>(0x06006bac)) {
          index = i * 2 + 0xf;
          height = 3;
        }
        else {
          index = i * 2 + 0x10;
          height = 2;
        }
        const int entry = f_16071380(0x060ac000, index);
        f_160713fa(0x46, row, map, Ptr<short>(entry + 4), 2, 7, 0xd, height);
        row += height;
      }
    }
  }
  else {
    f_1607154a(0x46, 0x16, map, 0, 0xd, 0xc);
  }
}

// 0x160712d4: when param_1 is 1 draw entry 0x1b of the table at 0x060ac000 (0x1e x 3 cells, palette 9), at column 0x1e,
// row 0xd; otherwise clear that block
void f_160712d4(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  if (param_1 == 1) {
    const int entry = f_16071380(0x060ac000, 0x1b);
    f_160713fa(0x1e, 0xd, 0x25e40000, Ptr<short>(entry + 4), 2, 9, 0x1e, 3);
  }
  else {
    f_1607154a(0x1e, 0xd, 0x25e40000, 0, 0x1e, 3);
  }
}

// 0x16071320: set the scroll of the VDP2 screens 4 and 0x20 (0x06006028 selects, 0x06006030 scrolls, 0x0600602c
// applies) to x = 0, y = param_1 as 16.16 fixed point (the SH-2 code converts through soft-float: param_1 * 65536.0)
void f_16071320(undefined4 param_1)
{
  const uint fixed = param_1 << 16;
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006030)}(0, fixed);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, fixed);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x16071380: address of entry param_2 of the offset table at param_1 (entry n is at the word n + 1)
int f_16071380(int param_1, int param_2)
{
  return G<int>(param_1 + (param_2 + 1) * 4) + param_1;
}

// 0x160713fa: copy a width x height block of 16-bit cells from param_4 to a 64-cell-wide VDP2 map at column param_1,
// row param_2 (one page 0x2000 bytes; columns 64-127 are the next page, 128 and up the page pair 0x4000 further),
// adding param_5 to each cell and the palette number param_6 in the top four bits
void f_160713fa(int param_1, int param_2, int param_3, Ptr<short> param_4, int param_5, int param_6, int param_7,
                int param_8)
{
  while (param_1 > 0x7f) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  int firstColumn = 0;
  int secondColumn = 0;
  int firstCount;
  int secondCount;
  if (param_1 > 0x3f) {
    secondColumn = param_1 - 0x40;
    firstCount = 0;
    secondCount = param_7;
  }
  else if (param_1 + param_7 > 0x40) {
    firstColumn = param_1;
    firstCount = 0x40 - param_1;
    secondCount = param_7 - firstCount;
  }
  else {
    firstColumn = param_1;
    firstCount = param_7;
    secondCount = 0;
  }
  const int rowOffset = param_2 * 0x80;
  const short palette = (short)(param_6 << 12);
  if (firstCount != 0) {
    uint dst = uint(firstColumn * 2 + rowOffset + param_3);
    uint src = param_4.addr;
    for (int row = 0; row < param_8; row++) {
      for (int col = 0; col < firstCount; col++) {
        G<short>(dst + col * 2) = (short)(G<short>(src + col * 2) + param_5 + palette);
      }
      dst += 0x80;
      src += param_7 * 2;
    }
  }
  if (secondCount != 0) {
    uint dst = uint(secondColumn * 2 + rowOffset + param_3 + 0x2000);
    uint src = param_4.addr + firstCount * 2;
    const int paletteBits = param_6 << 12;
    for (int row = 0; row < param_8; row++) {
      for (int col = 0; col < secondCount; col++) {
        G<short>(dst + col * 2) = (short)(G<short>(src + col * 2) + param_5 + paletteBits);
      }
      dst += 0x80;
      src += param_7 * 2;
    }
  }
}

// 0x1607154a: fill a width x height block of cells of a 64-cell-wide VDP2 map with one value (same page layout as
// 0x160713fa)
void f_1607154a(int param_1, int param_2, int param_3, int param_4, int param_5, int param_6)
{
  while (param_1 > 0x7f) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  int firstColumn = 0;
  int secondColumn = 0;
  int firstCount;
  int secondCount;
  if (param_1 > 0x3f) {
    secondColumn = param_1 - 0x40;
    firstCount = 0;
    secondCount = param_5;
  }
  else if (param_1 + param_5 > 0x40) {
    firstColumn = param_1;
    firstCount = 0x40 - param_1;
    secondCount = param_5 - firstCount;
  }
  else {
    firstColumn = param_1;
    firstCount = param_5;
    secondCount = 0;
  }
  const int rowOffset = param_2 * 0x80;
  if (firstCount != 0) {
    uint dst = uint(firstColumn * 2 + rowOffset + param_3);
    for (int row = 0; row < param_6; row++) {
      for (int col = 0; col < firstCount; col++) {
        G<short>(dst + col * 2) = (short)param_4;
      }
      dst += 0x80;
    }
  }
  if (secondCount != 0) {
    uint dst = uint(secondColumn * 2 + rowOffset + param_3 + 0x2000);
    for (int row = 0; row < param_6; row++) {
      for (int col = 0; col < secondCount; col++) {
        G<short>(dst + col * 2) = (short)param_4;
      }
      dst += 0x80;
    }
  }
}

// 0x16071622 (no Ghidra function): copy a 0x58 x 0x38 cell picture (rows 0xb0 bytes) into a VDP2 map: columns 0..0x3f
// to the page at param_1, 0x40..0x57 to the page 0x2000 further (rows 0x80 bytes); each cell is its pattern + param_3
// with the palette bank param_4 << 12, a blank cell (0xffff) the bank alone
void f_16071622(uint param_1, uint param_2, int param_3, int param_4)
{
  const ushort bank = ushort(param_4 << 12);
  auto copy = [&](uint dst, uint src, int columns) {
    for (int row = 0; row < 0x38; ++row, dst += 0x80, src += 0xb0)
      for (int col = 0; col < columns; ++col) {
        const ushort cell = G<ushort>(src + col * 2);
        G<ushort>(dst + col * 2) = cell == 0xffff ? bank : ushort(cell + param_3 + bank);
      }
  };
  copy(param_1, param_2, 0x40);
  copy(param_1 + 0x2000, param_2 + 0x80, 0x18);
}

// 0x1607170e: clear a param_4 x param_5 block of the map of the VDP2 screen param_1 (4: 0x25e40000, 8: 0x25e48000,
// 0x10: 0x25e50000, else 0x25e58000) at column param_2, row param_3 (rows 0x40 and up are the page 0x4000 further)
void f_1607170e(int param_1, undefined4 param_2, int param_3, undefined4 param_4, undefined4 param_5)
{
  uint map;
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
  if (param_3 > 0x3f) {
    param_3 -= 0x40;
    map += 0x4000;
  }
  f_1607154a(param_2, param_3, int(map), 0, param_4, param_5);
}

// 0x1607177a: load 0x100 colours from 0x06098200 (param_1 == 1) or 0x06098400 into colour RAM offset 0x600 (service
// routine 0x06006038, tail call)
void f_1607177a(int param_1)
{
  const uint colours = (param_1 == 1) ? 0x06098200 : 0x06098400;
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, colours);
}

// 0x16071794: reset the four-corner records at 0x0607a9b8-0x0607aa1f (positions, 1.0 values, and the two command
// words at 0x0607aa18 / 0x0607aa1c with their mode byte 0x13 or 0x10)
void f_16071794(int param_1)
{
  G<uint>(0x0607a9e4) = 0x10000;
  G<uint>(0x0607a9d8) = 0x10000;
  G<uint>(0x0607a9cc) = 0x10000;
  G<uint>(0x0607a9c0) = 0x10000;
  G<uint>(0x0607aa14) = 0x10000;
  G<uint>(0x0607aa08) = 0x10000;
  G<uint>(0x0607a9fc) = 0x10000;
  G<uint>(0x0607a9f0) = 0x10000;
  G<uint>(0x0607a9b8) = 0xff680000;
  G<uint>(0x0607a9bc) = 0x600000;
  G<uint>(0x0607a9c4) = 0xff680000;
  G<uint>(0x0607a9c8) = 0x600000;
  G<uint>(0x0607a9d0) = 0xff680000;
  G<uint>(0x0607a9d4) = 0x400000;
  G<uint>(0x0607a9dc) = 0xff680000;
  G<uint>(0x0607a9e0) = 0x400000;
  G<uint>(0x0607a9f8) = 0x600000;
  G<uint>(0x0607a9ec) = 0x600000;
  G<uint>(0x0607aa10) = 0x400000;
  G<uint>(0x0607aa04) = 0x400000;
  G<ushort>(0x0607aa18) = 0xac01;
  G<ushort>(0x0607aa1c) = 0xaf01;
  if (param_1 == 0) {
    G<byte>(0x0607aa1a) = 0x13;
  }
  else {
    G<byte>(0x0607aa1a) = 0x10;
  }
  G<byte>(0x0607aa1e) = G<byte>(0x0607aa1a);
  G<byte>(0x0607aa1b) = 0x20;
  G<byte>(0x0607aa1f) = 0x20;
}

// 0x16071824: fill the 12-word rectangle record param_1 (four corners x, y, shared word) from the origin param_2 and
// the size param_3
void f_16071824(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  const int shared = param_2[2];
  param_1[0xb] = shared;
  param_1[8] = shared;
  param_1[5] = shared;
  param_1[2] = shared;
  param_1[0] = param_2[0];
  param_1[1] = param_2[1];
  param_1[3] = param_2[0] + param_3[0] - 1;
  param_1[4] = param_2[1];
  param_1[6] = param_2[0] + param_3[0] - 1;
  param_1[7] = (param_2[1] - param_3[1]) + 1;
  param_1[9] = param_2[0];
  param_1[10] = (param_2[1] - param_3[1]) + 1;
}

// 0x160718b0: set the corner records at 0x0607a9b8 for a width param_1 (x of the middle and far corners), then post the
// two command records at 0x0607aa18 / 0x0607aa1c through the routine at 0x060d0044 when the width is positive
void f_160718b0(int param_1)
{
  G<int>(0x0607a9c4) = (param_1 >> 1) + G<int>(0x0607a9b8);
  G<int>(0x0607a9d0) = G<int>(0x0607a9c4);
  G<int>(0x0607a9e8) = 0x10000 + G<int>(0x0607a9c4);
  G<int>(0x0607aa0c) = G<int>(0x0607a9e8);
  G<int>(0x0607a9f4) = G<int>(0x0607a9b8) + param_1;
  G<int>(0x0607aa00) = G<int>(0x0607a9f4);
  if (0 < param_1) {
    CodeRef{G<uint>(0x060d0044)}(0x0607aa18, 0x0607a9b8, 0, 0x500);
    CodeRef{G<uint>(0x060d0044)}(0x0607aa1c, 0x0607a9e8, 0, 0x500);
  }
}

// 0x16071910: reset the two position counters (0x0607aaf0, 0x0607aaf8) and their directions (0x0607aaf4, 0x0607aafc)
void f_16071910()
{
  G<int>(0x0607aaf0) = 0;
  G<int>(0x0607aaf8) = 0;
  G<int>(0x0607aaf4) = 1;
  G<int>(0x0607aafc) = 1;
}

// 0x16071926: draw the two 10 x 7 blocks of the table at 0x060ae000 on the 0x25e58000 map: entry 8 (param_1 == 0) or 4
// frame number G(0x0607aaf0) (0x8c bytes each) at column 6, row 0x2f; entry 9 or 5 frame number G(0x0607aaf8) at
// column 0x29, row 0x2d; palette 6
void f_16071926(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const int first = (param_1 == 0) ? 8 : 4;
  const int second = (param_1 == 0) ? 9 : 5;
  int entry = f_16071380(0x060ae000, first);
  f_160713fa(6, 0x2f, 0x25e58000, Ptr<short>(entry + G<int>(0x0607aaf0) * 0x8c + 4), 2, 6, 10, 7);
  entry = f_16071380(0x060ae000, second);
  f_160713fa(0x29, 0x2d, 0x25e58000, Ptr<short>(entry + G<int>(0x0607aaf8) * 0x8c + 4), 2, 6, 10, 7);
}

// 0x160719d4: step the two bouncing counters: 0x0607aaf0 within 1..14 and 0x0607aaf8 within 1..8, each reversing its
// direction word when it leaves the range
void f_160719d4()
{
  if (!rate::full()) return;  // (animation frames, one a tick at 60: game/rate.h)
  G<int>(0x0607aaf0) = G<int>(0x0607aaf0) + G<int>(0x0607aaf4);
  if (G<int>(0x0607aaf0) < 1 || 0xe < G<int>(0x0607aaf0)) {
    G<int>(0x0607aaf4) = -G<int>(0x0607aaf4);
  }
  G<int>(0x0607aaf8) = G<int>(0x0607aaf8) + G<int>(0x0607aafc);
  if (G<int>(0x0607aaf8) < 1 || 8 < G<int>(0x0607aaf8)) {
    G<int>(0x0607aafc) = -G<int>(0x0607aafc);
  }
}

// 0x16071a18: when param_1 is 1 and param_2 is not, and the word at 0x06006228 is 0 or 3, load the colours of entry
// 13 (word 0) or 12 of the table at 0x060ae000 through the routine at 0x06006038 (0x80 colours from offset 0x80); then
// run the service routine 0x06006024 (tail call)
void f_16071a18(char param_1, char param_2)
{
  if (param_2 != 1 && param_1 == 1) {
    const int mode = G<int>(0x06006228);
    if (mode == 0 || mode == 3) {
      const int entry = f_16071380(0x060ae000, (mode == 0) ? 0xd : 0xc);
      CodeRef{G<uint>(0x06006038)}(0x80, 0x80, entry);
    }
  }
  CodeRef{G<uint>(0x06006024)}();
}

// 0x16071a62: set the overlay's VDP2 screens (0x16071b0c with param_1), then for each of the screens 4, 8, 0x10 and
// 0x20 select it (0x06006028), scroll it to (0, 0) (0x06006030) and scale it to 1.0 (0x06006064); then the scroll
// update (0x0600602c, tail call)
void f_16071a62(int param_1)
{
  f_16071b0c(param_1);
  const int layers[4] = {4, 8, 0x10, 0x20};
  for (const int layer : layers) {
    CodeRef{G<uint>(0x06006028)}(layer);
    CodeRef{G<uint>(0x06006030)}(0, 0);
    CodeRef{G<uint>(0x06006064)}(0x00010000, 0x00010000);
  }
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x16071b0c: set up the VDP2 screens of the overlay's scene: scroll screens' priorities and colour settings (the
// values depend on param_1 and, when it is not 0, on the word at 0x06006948), and the plane addresses of the three
// scroll screens 0x20, 0x10 and 0x04 (service routine 0x06006068)
void f_16071b0c(int param_1)
{
  int mode;      // first argument of the routine at 0x0600606c
  int priorityA; // 0x0600603c screen 4
  int priorityB; // 0x0600603c screen 8
  int priorityC; // 0x0600603c screen 0x20
  int priorityD; // 0x0600603c screen 0xff00
  int priorityE; // 0x0600603c screen 0x10
  if (param_1 == 0) {
    f_0603b960(0, 0, 0, 0, 0, 0, 0, 0);  // the hook at 0x06006114 (eight arguments)
    CodeRef{G<uint>(0x06006020)}(8, 1);
    CodeRef{G<uint>(0x06006020)}(0x10, 1);
    CodeRef{G<uint>(0x06006108)}(0x0606e088);
    mode = 3;
    priorityA = 6;
    priorityB = 7;
    priorityC = 5;
    priorityD = 4;
    priorityE = 2;
  }
  else {
    mode = 0;
    priorityA = 6;
    priorityB = 2;
    priorityD = 4;
    if (G<int>(0x06006948) == 1) {
      priorityC = 3;
      priorityE = 5;
    }
    else {
      priorityC = 5;
      priorityE = 7;
    }
  }
  CodeRef{G<uint>(0x0600606c)}(mode, 0, 3);
  CodeRef{G<uint>(0x06006070)}(4, 7, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, 0, 0);
  CodeRef{G<uint>(0x06006070)}(0x10, 0, 0);
  CodeRef{G<uint>(0x060060d8)}(0, 0x11c, 0, 0);  // the fifth argument (0) rides on the SH-2 stack
  CodeRef{G<uint>(0x0600603c)}(4, priorityA);
  CodeRef{G<uint>(0x0600603c)}(8, priorityB);
  CodeRef{G<uint>(0x0600603c)}(0x20, priorityC);
  CodeRef{G<uint>(0x0600603c)}(0xff00, priorityD);
  CodeRef{G<uint>(0x0600603c)}(0x10, priorityE);

  // The plane record: bytes 0-8 flags, word 10 the plane size, words 12-24 the four plane addresses.
  SatStack frame;
  const uint rec = frame.alloc<undefined1>(0x1c).addr;
  G<byte>(rec + 0) = 1;
  G<byte>(rec + 1) = 0;
  G<byte>(rec + 2) = 1;
  G<byte>(rec + 3) = 0;
  G<byte>(rec + 5) = 1;
  G<byte>(rec + 6) = 0;
  G<byte>(rec + 8) = 1;
  G<short>(rec + 10) = 4;
  G<uint>(rec + 12) = 0x25e58000;
  G<uint>(rec + 16) = 0x25e5a000;
  G<uint>(rec + 20) = 0x25e5c000;
  G<uint>(rec + 24) = 0x25e5e000;
  CodeRef{G<uint>(0x06006068)}(0x20, rec);
  G<short>(rec + 10) = 4;
  G<uint>(rec + 12) = 0x25e50000;
  G<uint>(rec + 16) = 0x25e52000;
  G<uint>(rec + 20) = 0x25e54000;
  G<uint>(rec + 24) = 0x25e56000;
  CodeRef{G<uint>(0x06006068)}(0x10, rec);
  G<byte>(rec + 5) = 0;
  G<short>(rec + 10) = 0xc;
  G<uint>(rec + 12) = 0x25e40000;
  G<uint>(rec + 16) = 0x25e42000;
  G<uint>(rec + 20) = 0x25e44000;
  G<uint>(rec + 24) = 0x25e46000;
  CodeRef{G<uint>(0x06006068)}(4, rec);
}

// 0x16071cec: set up the selection screen for the item param_1: clear three VDP2 areas, run the routine at 0x060060f8 with
// the string at 0x06076054, draw the 0x58 x 0x38 block of entry 0 of the table at 0x060ae000 on the 0x25e50000 map and
// the 0x16071058 block, copy colours (0x06006038), load the picture named by the table at 0x0606e010 (indexed by the
// byte at 0x0607601d + param_1) to 0x25c5a000 through the routine at 0x060060ec (a failure stops in 0x1607090a), then
// tail-call 0x06006038 (0x500, 0x100, 0x06098600)
void f_16071cec(int param_1)
{
  f_160725a0(Ptr<undefined2>(0x25e00000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e20000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e60000), 0, 0x20);
  CodeRef{G<uint>(0x060060f8)}(0x06076054);
  const int entry = f_16071380(0x060ae000, 0);
  f_160713fa(0, 0, 0x25e50000, Ptr<short>(entry + 4), 2, 6, 0x58, 0x38);
  f_16071058(1, 0, 0, 0);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x90, 0x06098000);
  const int index = G<char>(0x0607601d + param_1);
  const int result = int(CodeRef{G<uint>(0x060060ec)}(G<uint>(0x0606e010 + index * 4), 0x25c5a000));
  if (result == -1) {
    f_1607090a();
  }
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, 0x06098600);
}

// 0x16071d80: when param_1 is 1 draw entry 3 (param_3 == 1) or 2 of the table at 0x060ac000 (4 x 4 cells, palette 1) at
// column param_2 + 5, row 0x20; otherwise clear that block
void f_16071d80(int param_1, int param_2, int param_3, undefined4 param_4)
{
  if (param_1 == 1) {
    const int entry = f_16071380(0x060ac000, (param_3 == 1) ? 3 : 2);
    f_160713fa(param_2 + 5, 0x20, 0x25e40000, Ptr<short>(entry + 4), 2, 1, 4, 4);
  }
  else {
    f_1607154a(param_2 + 5, 0x20, 0x25e40000, 0, 4, 4);
  }
}

// 0x16071ddc: when param_1 is 1 draw entry param_3 == 1 of the table at 0x060ac000 (4 x 4 cells, or 3 x 3) at column
// param_2 + 5, row 0x24, picking the sub-image by param_4; otherwise clear that block
void f_16071ddc(int param_1, int param_2, int param_3, int param_4)
{
  const int width = (param_3 == 1) ? 4 : 3;
  const int palette = (param_3 == 1) ? 3 : 2;
  if (param_1 == 1) {
    const int entry = f_16071380(0x060ac000, (param_3 == 1) ? 1 : 0);
    f_160713fa(param_2 + 5, 0x24, 0x25e40000, Ptr<short>(entry + param_4 * width * 8 + 4), 2, palette, width, 4);
  }
  else {
    f_1607154a(param_2 + 5, 0x24, 0x25e40000, 0, width, 4);
  }
}

// 0x16071eac: when param_1 is 1 draw entry 1 of the table at 0x060a8000 (0x2a x 0x12 cells, palette 6) on the
// 0x25e48000 map at column 0x2c, row 0xe; otherwise clear that block
void f_16071eac(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  if (param_1 == 1) {
    const int entry = f_16071380(0x060a8000, 1);
    f_160713fa(0x2c, 0xe, 0x25e48000, Ptr<short>(entry + 4), 2, 6, 0x2a, 0x12);
  }
  else {
    f_1607154a(0x2c, 0xe, 0x25e48000, 0, 0x2a, 0x12);
  }
}

// 0x16071ef8: draw the 9x9 block (0x16071090), the entry param_1 (0x160710c6) and the entry at 0x16070f44, all for the
// second set (1)
void f_16071ef8(undefined4 param_1, undefined4 param_2)
{
  f_16071090(1);
  f_160710c6(1, param_1, 0, 0);
  f_16070f44(1, 0, param_2, 0);
}

// 0x16071f18: fill the four rectangle records at 0x0607aa24, 0x0607aa58, 0x0607aa8c and 0x0607aac0 (0x16071824, from
// the origin/size pairs at 0x06075f98/0x06075f90, 0x06075fac/0x06075fa4, 0x06075fc0/0x06075fb8 and, by param_1 < 2 or
// not, 0x06075fdc/0x06075fcc or 0x06075fe8/0x06075fd4) and set the command words in front of each
void f_16071f18(int param_1)
{
  f_16071824(Ptr<int>(0x0607aa24), Ptr<int>(0x06075f98), Ptr<int>(0x06075f90));
  G<ushort>(0x0607aa20) = 0xb201;
  G<byte>(0x0607aa22) = 7;
  G<byte>(0x0607aa23) = 0x30;
  f_16071824(Ptr<int>(0x0607aa58), Ptr<int>(0x06075fac), Ptr<int>(0x06075fa4));
  G<ushort>(0x0607aa54) = 0xb701;
  G<byte>(0x0607aa56) = 10;
  G<byte>(0x0607aa57) = 0x30;
  f_16071824(Ptr<int>(0x0607aa8c), Ptr<int>(0x06075fc0), Ptr<int>(0x06075fb8));
  G<ushort>(0x0607aa88) = 0xb401;
  G<byte>(0x0607aa8a) = 0x11;
  G<byte>(0x0607aa8b) = 0x20;
  const bool first = param_1 < 2;
  f_16071824(Ptr<int>(0x0607aac0), Ptr<int>(first ? 0x06075fdc : 0x06075fe8), Ptr<int>(first ? 0x06075fcc : 0x06075fd4));
  G<ushort>(0x0607aabc) = 0xcb01;
  G<byte>(0x0607aabe) = 2;
  G<byte>(0x0607aabf) = 0x12;
}

// 0x16071f98: draw the text of the block param_1 (a 0x20-byte header, then the zero-terminated letters at +0x20; word at
// +0xc is the layout) as sprites. Sets the shared word of the four sprite records (0x0607aa20, 0x0607aa54, 0x0607aa88
// and the letter record at 0x0607aabc) to 0x10000 + param_3, posts the three fixed records, then draws one letter
// record per character, advancing by its width. Letters are drawn when bit 3 of 0x060778b0 is set or when the index is
// not param_2 (-1: all). The SH-2 code leaves a stale r0 at its end; no caller uses it.
void f_16071f98(int param_1, uint param_2, int param_3)
{
  const uint shared = 0x10000 + uint(param_3);
  G<uint>(0x0607aa2c) = shared;
  G<uint>(0x0607aa38) = shared;
  G<uint>(0x0607aa44) = shared;
  G<uint>(0x0607aa50) = shared;
  G<uint>(0x0607aa60) = shared;
  G<uint>(0x0607aa6c) = shared;
  G<uint>(0x0607aa78) = shared;
  G<uint>(0x0607aa84) = shared;
  G<uint>(0x0607aa94) = shared;
  G<uint>(0x0607aaa0) = shared;
  G<uint>(0x0607aaac) = shared;
  G<uint>(0x0607aab8) = shared;
  const uint palette = (param_2 == 0xffffffff && (G<uint>(0x060778b0) & 8) != 0) ? 0x06098800 : 0x06098600;
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, palette);
  CodeRef{G<uint>(0x060d0044)}(0x0607aa20, 0x0607aa24, 0, 0x500);
  CodeRef{G<uint>(0x060d0044)}(0x0607aa54, 0x0607aa58, 0, 0x500);
  CodeRef{G<uint>(0x060d0044)}(0x0607aa88, 0x0607aa8c, 0, 0x500);

  // The letters (tail of the SH-2 routine at 0x060720a4, entered with the same r4-r6).
  SatStack frame;
  const Ptr<int> local = frame.alloc<int>(6);
  const Ptr<int> origin = Ptr<int>(local.addr + 4);  // x, y, z of the letter's record origin
  const Ptr<int> size = Ptr<int>(local.addr + 16);   // width, height of one letter
  uint spacing;
  if (G<int>(param_1 + 0xc) < 2) {
    f_1606e56c(Ptr<undefined4>(origin.addr), Ptr<undefined4>(0x06075fdc), 12);
    size[0] = G<int>(0x06075fcc);
    size[1] = G<int>(0x06075fd0);
    spacing = 0x80000;
  }
  else {
    f_1606e56c(Ptr<undefined4>(origin.addr), Ptr<undefined4>(0x06075fe8), 12);
    size[0] = G<int>(0x06075fd4);
    size[1] = G<int>(0x06075fd8);
    spacing = 0x20000;
  }
  origin[2] = param_3 + G<int>(0x06075fdc + 8);
  const uint showAll = G<uint>(0x060778b0) >> 3 & 1;
  uint index = 0;
  for (uint text = uint(param_1) + 0x20; G<char>(text) != '\0'; text++, index++) {
    if (showAll == 1 || (param_2 != index && param_2 != 0xffffffff)) {
      const int ch = G<char>(text);
      const int letter = (ch == '.') ? 26 : ch - 0x41;
      f_16071824(Ptr<int>(0x0607aac0), origin, size);
      G<ushort>(0x0607aabc) = ushort(letter * 0x24 + 0xcb01);
      CodeRef{G<uint>(0x060d0044)}(0x0607aabc, 0x0607aac0, 0, 0x500);
    }
    origin[0] = origin[0] + size[0] + int(spacing);
  }
}

}  // namespace spe::game
