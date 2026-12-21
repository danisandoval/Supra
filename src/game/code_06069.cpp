// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06069000-0x06069FFF, in address order. Data blocks in low work RAM (0x00230000, 0x00288000) start with a table
// of offsets (0x06069392); the VDP2 maps are 64x64 cells per page, two pages across (0x06069414 and its kin).
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// 1.BIN's hook table at 0x06006000: the routine at +off.
CodeRef hook(uint off)
{
  return CodeRef{G<uint>(0x06006000 + off)};
}

// The service table at *0x06002000: the routine at +off.
CodeRef service(uint off)
{
  return CodeRef{G<uint>(G<uint>(0x06002000) + off)};
}

}  // namespace

// 0x06069048: blend the 256 colours of blocks 1 and 2 of 0x00230000 by param_1 eighths (per component, the
// difference times the step divided by 8) into 0x060754E0 and load them to colour RAM (hook +0x38, 0x600).
void f_06069048(int param_1)
{
  const int step = (sbyte)param_1;
  uint a = (uint)f_06069392(0x00230000, 1) + 4;
  uint b = (uint)f_06069392(0x00230000, 2) + 4;
  uint dst = 0x060754e0;
  for (int n = 0x100; n != 0; n--) {
    const uint ca = G<ushort>(a);
    const uint cb = G<ushort>(b);
    int colour = (int)(ca & 0x1f) + f_06063b54(8, step * ((int)(cb & 0x1f) - (int)(ca & 0x1f)));
    const int ag = (int)((ca & 0x3e0) >> 5);
    const int bg = (int)((cb & 0x3e0) >> 5);
    colour |= (f_06063b54(8, step * (bg - ag)) + ag) << 5;
    const int ab = f_0606421e((int)(ca & 0x7c00)) & 0xffff;
    const int bb = f_0606421e((int)(cb & 0x7c00)) & 0xffff;
    colour |= (f_06063b54(8, step * (bb - ab)) + ab) << 10;
    G<ushort>(dst) = (ushort)colour;
    a += 2;
    b += 2;
    dst += 2;
  }
  hook(0x38)(0x600, 0x100, 0x060754e0);
}

// 0x06069142: clear the first 0x20 words of VDP2 VRAM at 0x25E00000, 0x25E20000 and 0x25E60000; param_2 1 loads
// SRCTDAT.MFD (service +0x1A4); then block 6 of 0x00230000 copied to 0x25E20040.
void f_06069142(undefined4 param_1, int param_2)
{
  (void)param_1;
  f_06068c84(P<undefined2>(0x25e00000), 0, 0x20);
  f_06068c84(P<undefined2>(0x25e20000), 0, 0x20);
  f_06068c84(P<undefined2>(0x25e60000), 0, 0x20);
  if (param_2 == 1) {
    service(0x1a4)(0x06073d00);
  }
  f_0606939e(0x25e20040, P<uint>(f_06069392(0x00230000, 6)));
}

// 0x060691c4: load the palettes of blocks 5, 9, 14 and 11 of 0x00230000 to colour RAM.
void f_060691c4()
{
  f_060693f2(5, 0, 0x100, f_06069392(0x00230000, 5) + 4);
  f_060693f2(7, 0xe0, 0x10, f_06069392(0x00230000, 9) + 4);
  f_060693f2(4, 0, 0x100, f_06069392(0x00230000, 0xe) + 4);
  f_060693f2(7, 0x80, 0x10, f_06069392(0x00230000, 0xb) + 4);
}

// 0x06069218: load TITLE.DCG (the name at 0x060631BC) to 0x25E60040 (hook +0xEC); on failure hang (0x060672FA);
// then its palette (0x06069234).
void f_06069218()
{
  const int result = (int)hook(0xec)(G<uint>(0x060631bc), 0x25e60040);
  if (result < 0) {
    f_060672fa();  // r4 = -1; it never returns
  }
  f_06069234();
}

// 0x06069234: load the palette of block 1 (0x06004E5B clear) or 2 of 0x00230000 to colour RAM bank 6.
void f_06069234()
{
  const int block = G<char>(0x06004e5b) == 0 ? 1 : 2;
  f_060693f2(6, 0, 0x100, f_06069392(0x00230000, block) + 4);
}

// 0x06069278: draw the map of block 0 of 0x00230000 at 0x25E40000 (88x56 cells), the panel 0x06069818(0, 1), and
// copy blocks 12, 15, 17, 19, 13, 16, 18, 20 (0x680 words each) to VDP1 VRAM 0x25C56000-0x25C5E000.
void f_06069278(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_1;
  (void)param_2;
  (void)param_3;
  (void)param_4;
  f_06069414(0, 0, 0x25e40000, P<short>(f_06069392(0x00230000, 0) + 4), 2, 6, 0x58, 0x38);
  f_06069818(0, 1);
  f_06068c68(P<undefined2>(0x25c56000), P<undefined2>(f_06069392(0x00230000, 0xc) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c57000), P<undefined2>(f_06069392(0x00230000, 0xf) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c58000), P<undefined2>(f_06069392(0x00230000, 0x11) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c59000), P<undefined2>(f_06069392(0x00230000, 0x13) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c5b000), P<undefined2>(f_06069392(0x00230000, 0xd) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c5c000), P<undefined2>(f_06069392(0x00230000, 0x10) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c5d000), P<undefined2>(f_06069392(0x00230000, 0x12) + 4), 0x680);
  f_06068c68(P<undefined2>(0x25c5e000), P<undefined2>(f_06069392(0x00230000, 0x14) + 4), 0x680);
}

// 0x0606933a: draw the map of block 3 of 0x00230000 at 0x25E48000 (88x56 cells, palette 5); returns 0x06069414's r0.
undefined4 f_0606933a(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_1;
  (void)param_2;
  (void)param_3;
  (void)param_4;
  return (undefined4)f_06069414(0, 0, 0x25e48000, P<short>(f_06069392(0x00230000, 3) + 4), 2, 5, 0x58, 0x38);
}

// 0x06069366: draw the map of block 4 of 0x00230000 at 0x25E48000 (88x56 cells, palette 5); returns 0x06069414's r0.
undefined4 f_06069366(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_1;
  (void)param_2;
  (void)param_3;
  (void)param_4;
  return (undefined4)f_06069414(0, 0, 0x25e48000, P<short>(f_06069392(0x00230000, 4) + 4), 2, 5, 0x58, 0x38);
}

// 0x06069392: the address of block param_2 of the data at param_1 (its offset in the table after the first word).
int f_06069392(int param_1, int param_2)
{
  return G<int>((uint)(param_1 + (param_2 + 1) * 4)) + param_1;
}

// 0x0606939e: copy the block param_2 (a byte count, then the data) to param_1 in longs; returns the byte count.
uint f_0606939e(int param_1, Ptr<uint> param_2)
{
  for (uint i = 0; i < (param_2[0] >> 2); i++) {
    G<uint>((uint)param_1 + i * 4) = (uint)param_2[(int)i + 1];
  }
  return param_2[0];
}

// 0x060693f2: load param_3 colours from param_4 to colour RAM at bank param_1, entry param_2 (hook +0x34), unless
// they would pass entry 0x800.
void f_060693f2(int param_1, int param_2, int param_3, int param_4)
{
  const int entry = param_1 * 0x100 + param_2;
  if ((uint)(entry + param_3) <= 0x800) {
    hook(0x34)(0x100, entry, param_3, param_4);
  }
}

// 0x06069414: write a param_7 x param_8 block of 1-word map cells from param_4 at cell (param_1, param_2) of the map
// at param_3 (64x64 pages, 0x2000 bytes; the right page at +0x2000, x >= 128 or y >= 64 at +0x4000), each cell plus
// param_5 and the palette param_6 << 12; returns r0 as the SH-2 code leaves it.
int f_06069414(int param_1, int param_2, int param_3, Ptr<short> param_4, int param_5, int param_6, int param_7,
               int param_8)
{
  int x = param_1;
  int y = param_2;
  int base = param_3;
  while (x > 127) {
    x -= 128;
    base += 0x4000;
  }
  int left_x = 0;
  int left_w;
  int right_x = 0;
  int right_w;
  if (x > 63) {
    left_w = 0;
    right_x = x - 64;
    right_w = param_7;
  }
  else if (x + param_7 > 64) {
    left_x = x;
    left_w = 64 - x;
    right_w = param_7 - left_w;
  }
  else {
    left_x = x;
    left_w = param_7;
    right_w = 0;
  }
  if (y > 63) {
    y -= 64;
    base += 0x4000;
  }
  int r0 = 0x44;
  if (left_w != 0) {
    uint dst = (uint)(left_x * 2 + y * 0x80 + base);
    Ptr<short> src = param_4;
    r0 = param_6 << 12;
    const short tag = (short)r0;
    for (int row = 0; row < param_8; row++) {
      for (int k = 0; k < left_w; k++) {
        r0 = tag + src[k] + param_5;
        G<short>(dst + (uint)k * 2) = (short)r0;
      }
      dst += 0x80;
      src += param_7;
    }
  }
  if (right_w != 0) {
    uint dst = (uint)(right_x * 2 + y * 0x80 + base + 0x2000);
    Ptr<short> src = param_4 + left_w;
    for (int row = 0; row < param_8; row++) {
      for (int k = 0; k < right_w; k++) {
        G<short>(dst + (uint)k * 2) = (short)(src[k] + param_5 + (param_6 << 12));
      }
      dst += 0x80;
      src += param_7;
    }
  }
  return r0;
}

// 0x0606956e: as 0x06069414 for 2-word map cells (64x64 pages of 0x4000 bytes, the right page at +0x4000, y >= 64 at
// +0x8000; x must be under 128): each long from param_4 plus (param_6 << 16) + param_5.
void f_0606956e(int param_1, int param_2, Ptr<undefined> param_3, Ptr<int> param_4, int param_5, int param_6,
                int param_7, int param_8)
{
  if (param_1 >= 0x80) {
    return;
  }
  int x = param_1;
  int y = param_2;
  uint base = param_3.addr;
  int left_x = 0;
  int left_w;
  int right_x = 0;
  int right_w;
  if (x > 63) {
    left_w = 0;
    right_x = x - 64;
    right_w = param_7;
  }
  else if (x + param_7 > 64) {
    left_x = x;
    left_w = 64 - x;
    right_w = param_7 - left_w;
  }
  else {
    left_x = x;
    left_w = param_7;
    right_w = 0;
  }
  if (y > 63) {
    y -= 64;
    base += 0x8000;
  }
  const int add = (param_6 << 16) + param_5;
  if (left_w != 0) {
    uint dst = base + (uint)(left_x * 4 + y * 0x100);
    Ptr<int> src = param_4;
    for (int row = 0; row < param_8; row++) {
      for (int k = 0; k < left_w; k++) {
        G<int>(dst + (uint)k * 4) = src[k] + add;
      }
      dst += 0x100;
      src += param_7;
    }
  }
  if (right_w != 0) {
    uint dst = base + (uint)(right_x * 4 + y * 0x100 + 0x4000);
    Ptr<int> src = param_4 + left_w;
    for (int row = 0; row < param_8; row++) {
      for (int k = 0; k < right_w; k++) {
        G<int>(dst + (uint)k * 4) = src[k] + add;
      }
      dst += 0x100;
      src += param_7;
    }
  }
}

// 0x06069680: fill a param_5 x param_6 block of 1-word map cells at cell (param_1, param_2) of the map at param_3
// with param_4 (pages as 0x06069414, without its y >= 64 step).
void f_06069680(int param_1, int param_2, int param_3, int param_4, int param_5, int param_6)
{
  int x = param_1;
  int base = param_3;
  while (x > 127) {
    x -= 128;
    base += 0x4000;
  }
  int left_x = 0;
  int left_w;
  int right_x = 0;
  int right_w;
  if (x > 63) {
    left_w = 0;
    right_x = x - 64;
    right_w = param_5;
  }
  else if (x + param_5 > 64) {
    left_x = x;
    left_w = 64 - x;
    right_w = param_5 - left_w;
  }
  else {
    left_x = x;
    left_w = param_5;
    right_w = 0;
  }
  if (left_w != 0) {
    uint dst = (uint)(left_x * 2 + param_2 * 0x80 + base);
    for (int row = 0; row < param_6; row++) {
      for (int k = 0; k < left_w; k++) {
        G<short>(dst + (uint)k * 2) = (short)param_4;
      }
      dst += 0x80;
    }
  }
  if (right_w != 0) {
    uint dst = (uint)(right_x * 2 + param_2 * 0x80 + base + 0x2000);
    for (int row = 0; row < param_6; row++) {
      for (int k = 0; k < right_w; k++) {
        G<short>(dst + (uint)k * 2) = (short)param_4;
      }
      dst += 0x80;
    }
  }
}

// 0x06069756: fill a param_5 x param_6 block of 2-word map cells at cell (param_1, param_2) of the map at param_3
// with param_4 (pages as 0x0606956E, without its y >= 64 step; x must be under 128).
void f_06069756(int param_1, int param_2, int param_3, undefined4 param_4, int param_5, int param_6)
{
  if (param_1 >= 0x80) {
    return;
  }
  const int x = param_1;
  int left_x = 0;
  int left_w;
  int right_x = 0;
  int right_w;
  if (x > 63) {
    left_w = 0;
    right_x = x - 64;
    right_w = param_5;
  }
  else if (x + param_5 > 64) {
    left_x = x;
    left_w = 64 - x;
    right_w = param_5 - left_w;
  }
  else {
    left_x = x;
    left_w = param_5;
    right_w = 0;
  }
  if (left_w != 0) {
    uint dst = (uint)(left_x * 4 + param_2 * 0x100 + param_3);
    for (int row = 0; row < param_6; row++) {
      for (int k = 0; k < left_w; k++) {
        G<undefined4>(dst + (uint)k * 4) = param_4;
      }
      dst += 0x100;
    }
  }
  if (right_w != 0) {
    uint dst = (uint)(right_x * 4 + param_2 * 0x100 + param_3 + 0x4000);
    for (int row = 0; row < param_6; row++) {
      for (int k = 0; k < right_w; k++) {
        G<undefined4>(dst + (uint)k * 4) = param_4;
      }
      dst += 0x100;
    }
  }
}

// 0x06069818: draw (param_2 1) or blank (else) a 33-cell-wide panel: param_1 1: block 8 of 0x00230000 at (27, 23)
// of 0x25E50000, 2 rows; 2: block 22 of 0x060C0000 at (6, 49) of 0x25E40000, 3 rows; else block 7 of 0x00230000 at
// (27, 47) of 0x25E50000, 3 rows (palette 14, cells + 2).
void f_06069818(int param_1, int param_2)
{
  int x;
  int y;
  int map;
  int src;
  int rows;
  if (param_1 == 1) {
    src = f_06069392(0x00230000, 8) + 4;
    map = 0x25e50000;
    x = 0x1b;
    y = 0x17;
    rows = 2;
  }
  else {
    if (param_1 == 2) {
      // block 22 of the data at 0x060C0000, read inline (0x06069392's sum)
      src = G<int>(0x060c005c) + 0x060c0000 + 4;
      x = 6;
      map = 0x25e40000;
      y = 0x31;
    }
    else {
      src = f_06069392(0x00230000, 7) + 4;
      map = 0x25e50000;
      x = 0x1b;
      y = 0x2f;
    }
    rows = 3;
  }
  if (param_2 == 1) {
    f_06069414(x, y, map, P<short>(src), 2, 0xe, 0x21, rows);
    return;
  }
  f_06069680(x, y, map, 0, 0x21, rows);
}

// 0x0606989a: clear a param_4 x param_5 block at cell (param_2, param_3) of the map of plane param_1 (4: 0x25E40000,
// 8: 0x25E48000, 0x10: 0x25E50000, else 0x25E58000).
void f_0606989a(int param_1, int param_2, int param_3, int param_4, int param_5)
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
  f_06069680(param_2, param_3, map, 0, param_4, param_5);
}

// 0x060698fc: the planes' set-up: param_1 0 sets the plane priorities (hook +0x3C) and 0x0606A0FC(1) and a colour
// offset of -0xFF (hook +0xD8, 0x0603BA90), else offset 0; the colour offset enable (hook +0x6C), then the four
// planes' scroll and zoom reset (hooks +0x28, +0x30, +0x64) and committed (+0x2C).
void f_060698fc(int param_1)
{
  int enable;
  int level;
  if (param_1 == 0) {
    enable = 3;
    level = -0xff;
    hook(0x3c)(0x10, 7);
    hook(0x3c)(0x20, 6);
    hook(0x3c)(4, 3);
    hook(0x3c)(8, 2);
    f_0606a0fc(1);
  }
  else {
    enable = 0;
    level = 0;
  }
  // hook +0xD8 takes a fifth argument on the stack, past CodeRef's r4-r7: 1.BIN's 0x060205B4 stores 0x0603BA90 there.
  f_0603ba90(0, 0x11c, (undefined2)level, (undefined2)level, (undefined2)level);
  hook(0x6c)(enable, 0, 3);
  hook(0x28)(4);
  hook(0x30)(0, 0, 0);
  hook(0x64)(0x10000, 0x10000);
  hook(0x28)(8);
  hook(0x30)(0, 0, 0);
  hook(0x64)(0x10000, 0x10000);
  hook(0x28)(0x10);
  hook(0x30)(0, 0, 0);
  hook(0x64)(0x10000, 0x10000);
  hook(0x28)(0x20);
  hook(0x30)(0, 0, 0);
  hook(0x64)(0x10000, 0x10000);
  hook(0x2c)();
}

// 0x060699d0: load the title screen's pictures: the files named at 0x060631C0 and 0x060631C4 to VDP2 VRAM 0x25E00040
// and 0x25E60040 and the file at 0x06073D0C to 0x00230000 (hook +0xEC; on failure hang), then the palettes (banks 5
// and 7) and the maps of the picture blocks (block 1 when param_1 is 0, else 2).
void f_060699d0(char param_1)
{
  const uint data = 0x00230000;
  if ((int)hook(0xec)(G<uint>(0x060631c0), 0x25e00040) < 0) {
    f_060672fa();
  }
  if ((int)hook(0xec)(G<uint>(0x060631c4), 0x25e60040) < 0) {
    f_060672fa();
  }
  if ((int)hook(0xec)(0x06073d0c, data) < 0) {
    f_060672fa();
  }
  const int block = param_1 == 0 ? 1 : 2;
  f_060693f2(5, 0, 0x100, f_06069392(data, block) + 4);
  f_060693f2(7, 0x70, 0x10, f_06069392(data, 0xf) + 4);
  f_060693f2(7, 0x10, 0x10, f_06069392(data, 4) + 4);
  f_060693f2(7, 0x20, 0x10, f_06069392(data, 0xd) + 4);
  f_0606a804(P<ushort>(f_06069392(data, 0xd) + 4), P<ushort>(0x06075740), 0x10);
  f_060693f2(7, 0x30, 0x10, 0x06075740);
  f_06069414(0, 0, 0x25e48000, P<short>(f_06069392(data, 0) + 4), 2, 5, 0x58, 0x38);
  f_06069414(0, 0, 0x25e4c000, P<short>(f_06069392(data, 0) + 4), 2, 5, 0x58, 0x38);
  f_06069414(0x2e, 0x2e, 0x25e40000, P<short>(f_06069392(data, 0xe) + 4), 2, 7, 0x24, 9);
}

// 0x06069b24: draw a menu item picture: the entry param_1 (8 bytes: block, then two signed size bytes) of the table at
// 0x060631D8 (0x06063200 when 0x06004E5B is set) at (8, param_3 * 5 + 5) of the map at 0x25E40000, palette 1 when
// param_2 is 1, else 2 when param_4 is 0, else 3.
void f_06069b24(int param_1, int param_2, int param_3, int param_4)
{
  const uint table = G<char>(0x06004e5b) == 0 ? 0x060631d8 : 0x06063200;
  int palette;
  if (param_2 == 1) {
    palette = 1;
  }
  else if (param_4 == 0) {
    palette = 2;
  }
  else {
    palette = 3;
  }
  const uint entry = table + (uint)param_1 * 8;
  const int picture = f_06069392(0x00230000, G<int>(entry));
  f_06069414(8, param_3 * 5 + 5, 0x25e40000, P<short>(picture + 4), 2, palette, G<signed char>(entry + 4),
             G<signed char>(entry + 5));
}

// 0x06069bb2: load the file named by the pointer 0x060631D0 + 4 * (byte at 0x06004E5B) to 0x25E20040 (hook +0xEC);
// on failure hang (0x060672FA); returns the load's result.
int f_06069bb2()
{
  const int result = (int)hook(0xec)(G<uint>(0x060631d0 + (uint)(int)G<signed char>(0x06004e5b) * 4), 0x25e20040);
  if (result < 0) {
    f_060672fa();
  }
  return result;
}

// 0x06069bd8: the picture set of the next screen: palettes of blocks 0x14, 0x15, 0x2b, 0x2c to bank 7 (entries 0, 0x10,
// 0x20, 0x30), the palette of block 0x11 / 0x13 (0x06004E5B clear / set) to bank 6, the map of block 0x10 / 0x12 (+0x2C4)
// at 0x25E50000 (88x56), then the item picture 0x06069D82(0).
void f_06069bd8()
{
  const uint data = 0x00230000;
  int map_block;
  int palette_block;
  if (G<char>(0x06004e5b) == 0) {
    palette_block = 0x11;
    map_block = 0x10;
  }
  else {
    palette_block = 0x13;
    map_block = 0x12;
  }
  f_060693f2(7, 0, 0x10, f_06069392(data, 0x14) + 4);
  f_060693f2(7, 0x10, 0x10, f_06069392(data, 0x15) + 4);
  f_060693f2(7, 0x20, 0x10, f_06069392(data, 0x2b) + 4);
  f_060693f2(7, 0x30, 0x10, f_06069392(data, 0x2c) + 4);
  f_060693f2(6, 0, 0x100, f_06069392(data, palette_block) + 4);
  f_06069414(0, 0, 0x25e50000, P<short>(f_06069392(data, map_block) + 0x2c4), 2, 6, 0x58, 0x38);
  f_06069d82(0);
}

// 0x06069c7e: draw the option picture param_1 (12-byte entries of the table at 0x06063288, 0x0606332c when 0x06004E5B
// is set; a block, two signed size bytes, a word, and a sub-table) at row param_3 * 4 + 0x14 (0xe) of the map at
// 0x25E40000, then its word's picture (0x06069680) and the item param_4 of its sub-table (8-byte entries: block, three
// signed bytes) at x 0x2e. Palette 0 when param_2 is 1, else 1.
void f_06069c7e(int param_1, int param_2, int param_3, short param_4)
{
  uint table;
  int row_base;
  if (G<char>(0x06004e5b) == 0) {
    table = 0x06063288;
    row_base = 0x14;
  }
  else {
    table = 0x0606332c;
    row_base = 0xe;
  }
  const uint entry = table + (uint)param_1 * 12;
  const uint sub_table = G<uint>(entry + 8);
  const int palette = param_2 != 1;
  const uint data = 0x00230000;
  const int row = param_3 * 4 + row_base;
  const int width = G<signed char>(entry + 4);
  f_06069414(0x26 - width, row, 0x25e40000, P<short>(f_06069392(data, G<int>(entry)) + 4), 2, palette, width,
             G<signed char>(entry + 5));
  f_06069680(0x2e, row, 0x25e40000, 0, (int)G<short>(entry + 6), 3);
  const uint item = sub_table + (uint)(int)param_4 * 8;
  const int cell_w = G<signed char>(item + 4);
  const int cell_h = G<signed char>(item + 5);
  const int cell_n = G<signed char>(item + 6);
  const int picture = f_06069392(data, G<int>(item));
  f_06069414(0x2e, row, 0x25e40000, P<short>(picture + (cell_n * cell_w * cell_h) * 2 + 4), 2, palette, cell_w,
             cell_h);
}

// 0x06069d82: draw the 20x3 picture of block 0x2d of 0x00230000 at (0x22, 0x33) of the map at 0x25E40000, palette 2
// when param_1 is 1, else 3.
void f_06069d82(int param_1)
{
  const int palette = param_1 == 1 ? 2 : 3;
  f_06069414(0x22, 0x33, 0x25e40000, P<short>(f_06069392(0x00230000, 0x2d) + 4), 2, palette, 0x14, 3);
}

// 0x06069dc8: unless param_1 is 3: load TTLTES.MFD (service +0x1A4), restart the tile animation (0x06075764-68
// cleared, six steps of 0x06069F74), reset plane 0x20's scroll, draw the map of block param_1 != 1 of 0x00288000 at
// 0x25E40000 (88x28) and then either blank (param_1 1) or draw block 2 twice at (40, 10) and (112, 10); always load
// the palette of block 9 of 0x00230000.
void f_06069dc8(int param_1)
{
  if (param_1 != 3) {
    service(0x1a4)(0x06073d18);
    G<char>(0x06075767) = 0;
    G<char>(0x06075768) = 0;
    G<char>(0x06075764) = 0;
    G<char>(0x06075765) = 0;
    G<char>(0x06075766) = 0;
    f_06069f74();
    f_06069f74();
    f_06069f74();
    f_06069f74();
    f_06069f74();
    f_06069f74();
    hook(0x28)(0x20);
    hook(0x30)(0, 0, 0);
    hook(0x2c)();
    f_06069414(0, 0, 0x25e40000, P<short>(f_06069392(0x00288000, param_1 != 1 ? 1 : 0) + 4), 2, 7, 0x58, 0x1c);
    if (param_1 == 1) {
      f_06069680(0x28, 10, 0x25e40000, 0, 0x58, 9);
    }
    else {
      f_06069414(0x28, 10, 0x25e40000, P<short>(f_06069392(0x00288000, 2) + 4), 2, 7, 0x49, 9);
      f_06069414(0x70, 10, 0x25e40000, P<short>(f_06069392(0x00288000, 2) + 4), 2, 7, 0x10, 9);
    }
  }
  f_060693f2(7, 0xe0, 0x10, f_06069392(0x00230000, 9) + 4);
}

// 0x06069f0c: draw nine 0x30-wide rows (map rows 10..18) of the picture block 0x06069392(0x288000, param_1 != 1) at
// column 0x28 into NBG0's map, the source advancing by 0xb0 bytes a row from offset 0x734.
void f_06069f0c(int param_1)
{
  const int block_index = param_1 != 1 ? 1 : 0;
  int offset = 0x730;
  for (int row = 10; row < 0x13; row++) {
    const int block = f_06069392(0x00288000, block_index);
    f_06069414(0x28, row, 0x25e40000, P<short>(block + offset + 4), 2, 7, 0x30, 1);
    offset += 0xb0;
  }
}

// 0x06069f74: one step of the tile animation: 0x0606A024 with column 0x06075765 * 16, row 0x06075764 / 2 and a
// source by phase 0x06075766 (0, 0x400, 0x200; +0x10 on odd rows); the column wraps at 8, the row at 40 (then the
// phase steps; after phase 2 the row stays at 40).
void f_06069f74()
{
  Ref<sbyte> row = G<sbyte>(0x06075764);
  Ref<sbyte> column = G<sbyte>(0x06075765);
  Ref<sbyte> phase = G<sbyte>(0x06075766);
  int source;
  if (phase == 0) {
    source = 0;
  }
  else if (phase == 1) {
    source = 0x400;
  }
  else {
    source = 0x200;
  }
  if ((row & 1) != 0) {
    source += 0x10;
  }
  f_0606a024((undefined4)(column << 4), row >> 1, source);
  column = (sbyte)(column + 1);
  if (column > 7) {
    column = 0;
  }
  if (row < 40) {
    row = (sbyte)(row + 1);
    if (row > 39) {
      row = 0;
      phase = (sbyte)(phase + 1);
      if (phase > 2) {
        row = 40;
        phase = 0;
      }
    }
  }
}

}  // namespace spe::game
