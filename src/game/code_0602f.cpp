// Ported from the decompiled main program (docs/porting.md): functions at 0x0602F000-0x0602FFFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0602f018: pulse the pause menu's 16 colours: each colour of 0x06076040 brightened by 0-7 steps (a triangle of
// the frame count 0x06046088 mod 14) into 0x060460b8, uploaded to colour RAM 0x7f0
void f_0602f018()
{
  uint p = 0x060460b8;
  int offset = 0;
  do {
    G<undefined2>(0x060460b8 + offset) = G<undefined2>(0x06076040 + offset);
    int step = f_06018e44(0xe, G<int>(0x06046088));
    if (7 < step) {
      step = 0xe - step;
    }
    G<ushort>(p) = (ushort)f_0602f090(G<ushort>(p), step << 2);
    p += 2;
    offset += 2;
  } while (p < 0x060460d8);
  f_0603aa30(0x7f0, 5, 0x060460b8);
}

// 0x0602f090: add param_2 to each 5-bit channel of the RGB555 colour param_1, clamped to 0-31
uint f_0602f090(uint param_1, int param_2)
{
  int r = (int)(param_1 & 0x1f) + param_2;
  int g = (int)((param_1 >> 5) & 0x1f) + param_2;
  int b = (int)((param_1 >> 10) & 0x1f) + param_2;
  if (0x1f < r) {
    r = 0x1f;
  }
  if (0x1f < g) {
    g = 0x1f;
  }
  if (0x1f < b) {
    b = 0x1f;
  }
  if (r < 0) {
    r = 0;
  }
  if (g < 0) {
    g = 0;
  }
  if (b < 0) {
    b = 0;
  }
  return (uint)(g << 5 | b << 10 | r);
}

// 0x0602f0fc: draw glyph param_3 of the font table at 0x06046044 at (param_1, param_2) on NBG2 (0x25e50000), in its
// next palette bank when param_4 is 1 (highlighted)
void f_0602f0fc(undefined2 param_1, undefined2 param_2, int param_3, int param_4)
{
  const uint font = G<uint>(0x06046044) + param_3 * 4;
  short bank = G<short>(font + 2);
  if (param_4 == 1) {
    bank = (short)(bank + 1);
  }
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  G<undefined2>(blit + 0) = param_1;
  G<undefined2>(blit + 2) = param_2;
  G<short>(blit + 4) = (short)G<sbyte>(font);
  G<short>(blit + 6) = (short)G<sbyte>(font + 1);
  G<uint>(blit + 8) = 0x25e50000;
  G<uint>(blit + 0xc) = 0x060c0004 + G<int>(0x060c0000 + (param_3 + 1) * 4);
  G<short>(blit + 0x10) = 2;
  G<short>(blit + 0x12) = bank;
  f_0602a55a(Ptr<short>(blit));
}

// 0x0602f16c: per-frame screen effects of the race: the 0x0606e000 cell block (0x0602cada) in its states, the
// vertical slide of NBG0/NBG3 (0x06046064), the result rows sliding in (0x06046024, phases at fixed positions) and
// the pause menu sliding on NBG2 (0x06046080)
void f_0602f16c()
{
  if (G<int>(0x06006204) == 5 && G<sbyte>(0x0604607e) == 1 &&
      (G<int>(0x06006488) == 2 || G<int>(0x06006488) == 7)) {
    f_0602cada();
  }
  if (G<int>(0x06006548) == 1 && G<sbyte>(0x0604607c) == 1) {
    if (G<int>(0x06046064) < 0) {
      G<int>(0x06046064) = G<int>(0x06046064) + 1;
    }
    f_0603a0f2(4);
    f_0603a140(0, (undefined4)(G<int>(0x06046064) << 0x10), 0);
    f_0603a0f2(0x20);
    f_0603a140(0, (undefined4)(G<int>(0x06046064) << 0x10), 0);
    f_0603a106();
  }
  if (G<int>(0x0600632c) == 1 && G<sbyte>(0x0604607d) != 0) {
    if ((G<sbyte>(0x0604607d) == 1 && G<int>(0x06046024) < 0) ||
        (G<sbyte>(0x0604607d) == 2 && G<int>(0x06046024) < 0x2a0)) {
      G<int>(0x06046024) = G<int>(0x06046024) + 8;
    }
    f_0602bc2e(G<int>(0x06046024));
    if (G<int>(0x06046024) == -0x1d0) {
      f_0602ba24(1);
    }
    else if (G<int>(0x06046024) == -0xe0) {
      f_0602ba24(2);
    }
    else if (G<int>(0x06046024) == -0xb0) {
      f_0602ba24(3);
    }
    else if (G<int>(0x06046024) == 0x160) {
      f_0602bca8(1);
    }
  }
  if (G<int>(0x06042630) != 1 && G<sbyte>(0x06006208) == 0) {
    return;
  }
  f_0603a0f2(0x10);
  if (G<sbyte>(0x06006208) == 1) {
    if (0 < G<int>(0x06046080)) {
      G<sbyte>(0x06046084) = 0;
      G<int>(0x06046080) = G<int>(0x06046080) - 0x20;
    }
  }
  else if (G<sbyte>(0x06046091) == 1) {
    G<int>(0x06046080) = 0x120;
    G<sbyte>(0x06046091) = 0;
  }
  f_0603a140((undefined4)(G<int>(0x06046080) << 0x10), 0, 0);
  f_0603a106();
}

// 0x0602f344: screen set-up through the service table at 0x06006000 (0x0603b960, 0x0602a750, 0x06039174, 0x0603ad5c,
// 0x0603ba90), then 0x060397b2 for layer 0x20 with a block holding four page addresses 0x25e58000-0x25e5e000
void f_0602f344()
{
  f_0603b960(0, 0, 0, 0, 0, 0, 0, 0);
  f_0602a750(4, 1);
  f_0602a750(0x20, 1);
  f_06039174(0, 0, 3);
  f_0603ad5c(4, 7, 0);
  f_0603ad5c(0x20, 0, 0);
  f_0603ba90(0, 0x24, 0, 0, 0);
  SatStack frame;
  const uint cfg = frame.alloc<undefined1>(0x1c).addr;
  G<byte>(cfg + 0) = 1;
  G<byte>(cfg + 1) = 0;
  G<byte>(cfg + 2) = 1;
  G<byte>(cfg + 3) = 0;
  G<byte>(cfg + 5) = 1;
  G<byte>(cfg + 6) = 0;
  G<byte>(cfg + 8) = 1;
  G<undefined2>(cfg + 10) = 4;
  G<uint>(cfg + 12) = 0x25e58000;
  G<uint>(cfg + 16) = 0x25e5a000;
  G<uint>(cfg + 20) = 0x25e5c000;
  G<uint>(cfg + 24) = 0x25e5e000;
  f_060397b2(0x20, Ptr<byte>(cfg));
}

// 0x0602f400: reset the scroll and scale of NBG0 (4) and NBG3 (0x20) through the service table at 0x06006000: select
// the layer (0x06006028), scroll (0x06006030) to (0, 0), scale (0x06006064) to 1.0 (0x10000) both ways, then the
// scroll update (0x0600602c)
void f_0602f400()
{
  f_0602f344();
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x00010000, 0x00010000);
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x00010000, 0x00010000);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x0602f44c: fill a width x height block of 16-bit cells with param_4 in a 64x64-cell VDP2 page set (0x80 bytes a
// row, 0x2000 bytes a page): column param_1, row param_2, from base address param_3; a block crossing column 64
// continues in the next page (+0x2000), columns past 128 move on by 0x4000
void f_0602f44c(int param_1, int param_2, int param_3, int param_4, int param_5, int param_6)
{
  int x2 = 0;
  int width1;
  int width2;
  while (0x7f < param_1) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  if (param_1 < 0x40) {
    if (param_1 + param_5 < 0x41) {
      width1 = param_5;
      width2 = 0;
    }
    else {
      width1 = 0x40 - param_1;
      width2 = param_5 - width1;
    }
  }
  else {
    x2 = param_1 - 0x40;
    width1 = 0;
    width2 = param_5;
  }
  if (width1 != 0) {
    uint row = (uint)(param_1 * 2 + param_2 * 0x80 + param_3);
    for (int y = 0; y < param_6; ++y) {
      for (int i = 0; i < width1; ++i) {
        G<undefined2>(row + i * 2) = (undefined2)param_4;
      }
      row += 0x80;
    }
  }
  if (width2 != 0) {
    uint row = (uint)(x2 * 2 + param_2 * 0x80 + param_3 + 0x2000);
    for (int y = 0; y < param_6; ++y) {
      for (int i = 0; i < width2; ++i) {
        G<undefined2>(row + i * 2) = (undefined2)param_4;
      }
      row += 0x80;
    }
  }
}

// 0x0602f53e: as 0x0602f44c, but copies a width (param_7) x height (param_8) block of 16-bit cells from param_4, adding
// param_5 and (param_6 << 12) (the palette) to each cell. r0 is left undefined at the rts: no return value
void f_0602f53e(int param_1, int param_2, int param_3, Ptr<short> param_4, int param_5, int param_6, int param_7, int param_8)
{
  int x2 = 0;
  int width1;
  int width2;
  while (0x7f < param_1) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  if (param_1 < 0x40) {
    if (param_1 + param_7 < 0x41) {
      width1 = param_7;
      width2 = 0;
    }
    else {
      width1 = 0x40 - param_1;
      width2 = param_7 - width1;
    }
  }
  else {
    x2 = param_1 - 0x40;
    width1 = 0;
    width2 = param_7;
  }
  const ushort add = (ushort)(param_5 + (param_6 << 12));
  if (width1 != 0) {
    uint row = (uint)(param_1 * 2 + param_2 * 0x80 + param_3);
    uint src = param_4.addr;
    for (int y = 0; y < param_8; ++y) {
      for (int i = 0; i < width1; ++i) {
        G<ushort>(row + i * 2) = (ushort)(G<ushort>(src + i * 2) + add);
      }
      row += 0x80;
      src += param_7 * 2;
    }
  }
  if (width2 != 0) {
    uint row = (uint)(x2 * 2 + param_2 * 0x80 + param_3 + 0x2000);
    uint src = param_4.addr + width1 * 2;
    for (int y = 0; y < param_8; ++y) {
      for (int i = 0; i < width2; ++i) {
        G<ushort>(row + i * 2) = (ushort)(G<ushort>(src + i * 2) + add);
      }
      row += 0x80;
      src += param_7 * 2;
    }
  }
}

// 0x0602f686: the VDP2 VRAM address (uncached) of the NBG plane whose bit is param_1: 4 -> 0x25e40000, 8 -> 0x25e48000,
// 0x10 -> 0x25e50000, anything else -> 0x25e58000
Ptr<undefined4> f_0602f686(int param_1)
{
  if (param_1 == 4) {
    return P<undefined4>(0x25e40000);
  }
  if (param_1 == 8) {
    return P<undefined4>(0x25e48000);
  }
  if (param_1 == 0x10) {
    return P<undefined4>(0x25e50000);
  }
  return P<undefined4>(0x25e58000);
}

// 0x0602f6c4: fill a block of param_5 rows with param_4 cells (0x0602f44c) in the plane param_1 (0x0602f686): the
// block starts at row param_3 and column param_2 and, when it crosses row 64, continues from row 0 of the plane at
// +0x4000
void f_0602f6c4(undefined4 param_1, undefined4 param_2, int param_3, undefined4 param_4, int param_5)
{
  const int base = (int)f_0602f686((int)param_1).addr;
  int row2;
  if (param_3 < 0x40) {
    int rest;
    if (param_3 + param_5 < 0x41) {
      rest = 0;
    }
    else {
      rest = param_3 + param_5 - 0x40;
      param_5 = 0x40 - param_3;
    }
    row2 = 0;
    f_0602f44c(param_2, param_3, base, 0, param_4, param_5);
    param_5 = rest;
  }
  else {
    row2 = param_3 - 0x40;
  }
  if (0 < param_5) {
    f_0602f44c(param_2, row2, base + 0x4000, 0, param_4, param_5);
  }
}

// 0x0602f742: as 0x0602f6c4, but copies the block of cells from the source param_2 (0x0602f53e, param_7 cells a row,
// param_8 rows); the part past row 64 reads on from the source after the rows already copied
void f_0602f742(undefined4 param_1, int param_2, undefined4 param_3, undefined4 param_4, undefined4 param_5,
                int param_6, int param_7, int param_8)
{
  const int base = (int)f_0602f686((int)param_1).addr;
  int src2 = param_2;
  int row2;
  if (param_6 < 0x40) {
    int rest;
    if (param_6 + param_8 < 0x41) {
      rest = 0;
    }
    else {
      rest = param_6 + param_8 - 0x40;
      src2 = param_7 * (0x40 - param_6) * 2 + param_2;
    }
    row2 = 0;
    f_0602f53e(param_5, param_6, base, Ptr<short>((uint)param_2), param_3, param_4, param_7, param_8);
    param_8 = rest;
  }
  else {
    row2 = param_6 - 0x40;
  }
  if (0 < param_8) {
    f_0602f53e(param_5, row2, base + 0x4000, Ptr<short>((uint)src2), param_3, param_4, param_7, param_8);
  }
}

// 0x0602f7e6: clear the 0x58 x 0x80 block at the origin of NBG0 (4) and NBG3 (0x20); r0 is left undefined at the rts
void f_0602f7e6()
{
  f_0602f6c4(4, 0, 0, 0x58, 0x80);
  f_0602f6c4(0x20, 0, 0, 0x58, 0x80);
}

// 0x0602f80c: set the scroll of NBG0 (4) and NBG3 (0x20) to (0, param_1) through the scroll service routines, each
// followed by the scroll update (0x0603a106, a tail call)
void f_0602f80c(undefined4 param_1)
{
  f_0603a0f2(4);
  f_0603a140(0, param_1, 0);
  f_0603a106();
  f_0603a0f2(0x20);
  f_0603a140(0, param_1, 0);
  f_0603a106();
}

// 0x0602f846: address of entry param_2 of the offset table at param_1 (entry n is at param_1 + (n + 1) * 4 and holds
// an offset from param_1)
int f_0602f846(int param_1, int param_2)
{
  return G<int>(param_1 + (param_2 + 1) * 4) + param_1;
}

// 0x0602f852: load the two palettes (service routine 0x06006038 with colour RAM offsets 0x700 and 0x780, counts 0x100
// and 0x10) from entry 0 of the offset tables at 0x060c0000 and 0x0023d800, run the service routine 0x06006024, then
// draw entry 1 of the table at 0x0023d800 into NBG0 (0x0602f742)
void f_0602f852()
{
  int palette = f_0602f846(0x060c0000, 0);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x100, palette + 4);
  palette = f_0602f846(0x0023d800, 0);
  CodeRef{G<uint>(0x06006038)}(0x780, 0x10, palette + 4);
  CodeRef{G<uint>(0x06006024)}();
  const int cells = f_0602f846(0x0023d800, 1);
  f_0602f742(4, cells + 4, 2, 8, 0, 0, 0x58, 0x80);
}

// 0x0602f8ae: callback (no Ghidra function): count one more step in 0x060460d8
void f_0602f8ae()
{
  G<int>(0x060460d8) = G<int>(0x060460d8) + 1;
}

// 0x0602f8b8: set up the intro screen: the base screen (0x0602f400), layers 4 and 0x20 switched on through the
// service routine 0x06006020, the cleared block (0x0602f7e6), scroll 0, the string at 0x0603eea8 through 0x060060f8,
// the pictures (0x0602f852), the scroll / phase counters 0x060460d8-0x060460e4, and the callback 0x0602f8ae
// registered through 0x06006074 (a tail call)
void f_0602f8b8()
{
  f_0602f400();
  CodeRef{G<uint>(0x06006020)}(4, 1);
  CodeRef{G<uint>(0x06006020)}(0x20, 1);
  f_0602f7e6();
  f_0602f80c(0);
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x0603eea8));
  f_0602f852();
  G<undefined4>(0x060460d8) = 0xfffffec8;
  G<undefined4>(0x060460dc) = 0;
  G<undefined4>(0x060460e4) = 0;
  G<undefined4>(0x060460e0) = 1;
  CodeRef{G<uint>(0x06006074)}(0x0602f8ae);
}

// 0x0602f93c: per-field step of the intro scroll: the value at 0x060460d8 (a count, taken as 16.16 and scaled by
// 0x851e) gives the target; while the position 0x060460dc is below 0x9f9 the scroll follows it in steps of 8 and the
// two pictures are redrawn (0x0602f742) from the 128-wide frame sets of the position; after that a fade runs for 90
// calls (0x060460e4). Returns 0 once the fade is over, else 1
undefined4 f_0602f93c(undefined4 param_1)
{
  (void)param_1;
  SatStack frame;
  const Ptr<uint> value = frame.alloc<uint>(2);
  const Ptr<uint> scaled = frame.alloc<uint>(2);
  f_060193d0(G<int>(0x060460d8), value);
  f_060194c8(scaled, value[0], value[1], 0x40f00000, 0);  // times 65536.0
  const int target = (int)f_06018b08(f_06019344(scaled[0], scaled[1]), 0x851e);
  if (target < 0) {
    return 1;
  }
  if (G<int>(0x060460dc) < 0x9f9) {
    f_0602f80c(target);
    if (8 < (short)((uint)target >> 0x10) - G<int>(0x060460dc)) {
      const int phase = f_06018d60(8, f_06018e44(0x400, G<int>(0x060460dc)));
      int cells = f_0602f846(0x0023d800, 1);
      const int frame_row = f_06018d60(8, G<int>(0x060460dc) + 0x400);
      f_0602f742(4, cells + frame_row * 0xb0 + 4, 2, 8, 0, phase, 0x58, 1);
      const int local = G<int>(0x060460dc) - 0x2f8;
      if (0 <= local && local < 0x28) {
        cells = f_0602f846(0x060c0000, 1);
        const int row = f_06018d60(8, local);
        f_0602f742(0x20, cells + row * 0x5a + 4, 2, 7, 7, phase, 0x2d, 1);
      }
      if (0x7ed < G<int>(0x060460dc) && G<int>(0x060460e0) == 1) {
        CodeRef{G<uint>(0x06006020)}(0x20, 0);
        G<int>(0x060460e0) = 0;
      }
      G<int>(0x060460dc) = G<int>(0x060460dc) + 8;
    }
  }
  else {
    if (0x59 < G<int>(0x060460e4)) {
      return 0;
    }
    if (G<int>(0x060460e4) == 0) {
      f_060254ba(0x21, 0x20);
      CodeRef{G<uint>(0x060060d8)}(0, 0x13c, 0, 0);  // the fifth argument (0) rides on the SH-2 stack
      const uint colours = frame.alloc<undefined1>(0x20).addr;
      for (int i = 0; i < 3; ++i) {
        G<short>(colours + 0xc + i * 2) = 0;
        G<short>(colours + 4 + i * 2) = 0xff;
      }
      f_0603b094(0, 1, 0x5a, Ptr<short>(colours + 0xc), Ptr<short>(colours + 4));
    }
    G<int>(0x060460e4) = G<int>(0x060460e4) + 1;
  }
  return 1;
}

// 0x0602fb24: param_1 (x, z) = param_2 (x, z) + the two results of the 0x060d00a8 / 0x060d00a4 service routines
// applied to param_3 and the matching entries (x, z) of param_4
void f_0602fb24(Ptr<int> param_1, Ptr<int> param_2, undefined4 param_3, Ptr<undefined4> param_4)
{
  const int x = param_2[0];
  param_1[0] = x + (int)CodeRef{G<uint>(0x060d00a8)}(param_3, param_4[0]);
  const int z = param_2[2];
  param_1[2] = z + (int)CodeRef{G<uint>(0x060d00a4)}(param_3, param_4[1]);
}

// 0x0602fb6c: point the two work pointers at 0x06006790 and 0x06006794 at the blocks 0x06046150 and 0x0604615c
void f_0602fb6c()
{
  G<uint>(0x06006790) = 0x06046150;
  G<uint>(0x06006794) = 0x0604615c;
}

// 0x0602fb7c: translate by (param_1 - the block at 0x06006790) (0x060d00fc), then set the matrix to that block's
// position (0x060d011c, a tail call)
void f_0602fb7c(Ptr<int> param_1)
{
  const uint origin = G<uint>(0x06006790);
  CodeRef{G<uint>(0x060d00fc)}(param_1[0] - G<int>(origin), param_1[1] - G<int>(origin + 4),
                               param_1[2] - G<int>(origin + 8));
  CodeRef{G<uint>(0x060d011c)}(G<uint>(0x06006790));
}

// 0x0602fbb0: when param_1 is 1 or the flag 0x06046168 is 1, set two words of the block at 0x060460ec to 0x03e80000;
// returns 1 for param_1 == 1, else the flag
int f_0602fbb0(int param_1)
{
  int result = 1;
  if (param_1 == 1 || (result = G<int>(0x06046168), result == 1)) {
    G<uint>(0x0604611c) = 0x03e80000;
    G<uint>(0x06046124) = 0x03e80000;
  }
  return result;
}

// 0x0602fbca: set up the per-car view tables: car slot 0x060461ac from 0x06026a42, index 0x060461b0 (signed byte of
// the table at 0x0603eeb8), the counter 0x0604618c = (0x06019638's result mod 10) + 15 and the pointers
// 0x060461b8-0x060461c8 into the per-index tables (param_1 is not used)
void f_0602fbca(int param_1)
{
  (void)param_1;
  G<int>(0x060461ac) = f_06026a42();
  const int index = (int)G<sbyte>(0x0603eeb8 + G<int>(0x060461ac));
  G<int>(0x060461b0) = index;
  G<int>(0x0604618c) = f_06018e44(10, (int)f_06019638()) + 0xf;
  G<int>(0x06046168) = 0;
  G<uint>(0x060461b8) = 0x0603ef78 + (short)(index * 0x60);
  G<uint>(0x060461bc) = 0x0603ef0c + index * 4;
  const int offset = (sbyte)(index * 12);
  G<uint>(0x060461c0) = 0x0603eee8 + offset;
  G<uint>(0x060461c4) = 0x0603eec4 + offset;
  G<uint>(0x060461c8) = 0x0603f098 + index * 8;
}

// 0x0602fcc0: run the routine in slot (0x06046168 & 7) of the table at 0x0603f0b0, if it has one, and count the step
// in 0x06046184; returns the flag 0x060460e8 after it, else 0
undefined4 f_0602fcc0()
{
  const uint routine = G<uint>(0x0603f0b0 + (G<uint>(0x06046168) & 7) * 4);
  if (routine == 0) {
    return 0;
  }
  CodeRef{routine}();
  if (rate::last_field()) G<int>(0x06046184) = G<int>(0x06046184) + 1;
  return G<undefined4>(0x060460e8);
}

// 0x0602fcf4: advance the six animated values at 0x0604616c (shorts, one step each from 0x0604617c): each one is
// moved by its step directly or eased by the matrix/curve routines 0x060324bc, 0x0603230a, 0x06032a6e (using the
// view block at 0x060461b8 and the curve table at 0x060461b4), depending on the view index 0x060461b0 and the frame
// counter 0x06046184; the fourth and fifth jump to 0x142 when they reach 0x5a
void f_0602fcf4(undefined4 param_1)
{
  const uint view = G<uint>(0x060461b8);
  const uint curves = G<uint>(0x060461b4);
  const uint limits = G<uint>(0x060461c8);
  CodeRef{G<uint>(0x060d0074)}();
  // the matrix push / load / pop around each curve call (0x060d00c8, 0x060d00e0, 0x060d00ec, 0x060d00cc)
  auto begin = [&](uint block) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(block);
    CodeRef{G<uint>(0x060d00ec)}(G<uint>(block + 0xc));
  };
  auto end = []() { CodeRef{G<uint>(0x060d00cc)}(); };
  const bool first_view = G<int>(0x060461b0) == 1;
  // (60 Hz, game/rate.h: both passes draw, the odd one half way to the next pose (code_06032.cpp actor_pose); the
  // values not drawn move here, and all of them step once a tick)
  auto step = [](uint addr) { return rate::last_field() ? (int)G<sbyte>(addr) : 0; };

  if (first_view && G<int>(0x06046184) < 0xaf) {
    G<short>(0x0604616c) = (short)(G<short>(0x0604616c) + step(0x0604617c));
  }
  else {
    begin(view);
    G<short>(0x0604616c) = (short)f_060324bc(G<uint>(curves), (int)G<short>(0x0604616c), (int)G<sbyte>(0x0604617c),
                                             (int)G<sbyte>(limits));
    end();
  }
  if (G<int>(0x06046184) < 0x97) {
    begin(view + 0x10);
    G<short>(0x0604616e) = (short)f_0603230a(G<uint>(curves), (int)G<short>(0x0604616e), (int)G<sbyte>(0x0604617d),
                                             (int)G<sbyte>(limits + 1));
    end();
  }
  else {
    G<short>(0x0604616e) = (short)(G<short>(0x0604616e) + step(0x0604617d));
  }
  if (0x14 < G<int>(0x06046184)) {
    if (first_view && G<int>(0x06046184) < 0xaf) {
      G<short>(0x06046170) = (short)(G<short>(0x06046170) + step(0x0604617e));
    }
    else {
      begin(view + 0x20);
      G<short>(0x06046170) = (short)f_06032a6e(G<uint>(curves + 8), (int)G<short>(0x06046170),
                                               (int)G<sbyte>(0x0604617e), param_1);
      end();
    }
  }
  begin(view + 0x30);
  if (0x14 < G<int>(0x06046184)) {
    if (first_view && 0x70 < G<int>(0x06046184) && G<short>(0x06046172) < 0x142) {
      G<short>(0x06046172) = (short)(G<short>(0x06046172) + step(0x0604617f));
      f_06032a6e(G<uint>(curves + 12), 0x142, 0, param_1);
      if (G<short>(0x06046172) == 0x5a) {
        G<short>(0x06046172) = 0x142;
      }
    }
    else {
      G<short>(0x06046172) = (short)f_06032a6e(G<uint>(curves + 12), (int)G<short>(0x06046172),
                                               (int)G<sbyte>(0x0604617f), param_1);
    }
  }
  end();
  if (first_view && 0xad < G<int>(0x06046184)) {
    G<short>(0x06046174) = (short)(G<short>(0x06046174) + step(0x06046180));
    if (G<short>(0x06046174) == 0x5a) {
      G<short>(0x06046174) = 0x142;
    }
  }
  else {
    begin(view + 0x40);
    G<short>(0x06046174) = (short)f_06032a6e(G<uint>(curves), (int)G<short>(0x06046174), (int)G<sbyte>(0x06046180),
                                             param_1);
    end();
  }
  begin(view + 0x50);
  G<short>(0x06046176) = (short)f_06032a6e(G<uint>(curves + 4), (int)G<short>(0x06046176),
                                           (int)G<sbyte>(0x06046181), param_1);
  end();
  CodeRef{G<uint>(0x060d007c)}();
}

// 0x0602ff7c: step the intro camera script (state 0x06046190, timer 0x06046184): two scripts chosen by 0x060461b0,
// each turning the camera angle (*0x06006794 + 4) and moving its position (*0x06006790) towards the car at
// 0x060460ec through 0x0602fb24 / 0x0602fb7c; r0 is not used by the caller
void f_0602ff7c()
{
  SatStack frame;
  Ptr<int> from = frame.alloc<int>(3);
  Ptr<int> mark = frame.alloc<int>(3);
  uint pos = G<uint>(0x06006790);
  uint ang = G<uint>(0x06006794);
  // (60 Hz, game/rate.h: the camera turns and moves half a step on each pass; its shots change at the end of a tick)
  auto turn = [&](int delta) { G<uint>(ang + 4) = CodeRef{G<uint>(0x060d00b0)}(G<int>(ang + 4) + rate::half(delta)); };
  const bool last = rate::last_field();
  const int sub = rate::sub() << 15;
  auto car = [&](Ptr<int> v, int dx, int dz) {
    v[0] = G<int>(0x060460ec) + dx;
    v[1] = G<int>(0x060460f0) + 0x10000;
    v[2] = G<int>(0x060460f4) + dz;
  };
  auto move = [&](uint push) { f_0602fb24(Ptr<int>(G<uint>(0x06006790)), from, G<uint>(G<uint>(0x06006794) + 4), Ptr<undefined4>(push)); };

  G<uint>(0x06067800) = 0xffe74c09;
  G<uint>(0x06067804) = 0x978d;
  G<uint>(0x06067808) = 0xfffe00c5;
  int state = G<int>(0x06046190);
  if (G<int>(0x060461b0) == 1) {
    if (state == 0) {
      G<int>(pos + 4) = G<char>(0x06004e35) == 0 ? 0x4978d : 0x44ac0;
      G<int>(ang + 4) = 0xc90f;
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
    else if (state == 2) {
      turn(-0x2e9);
      G<int>(pos + 4) = G<int>(pos + 4) + rate::half(0x13c);
      int dx = (int)f_06018b08(0x5e, (G<int>(0x06046184) - 0x6b) * 0x10000 + sub);
      car(from, -dx - 0x14ccc, 0);
      car(mark, 0, 0);
      move(0x0603f160);
      f_0602fb7c(mark);
      if (last && G<int>(0x06046184) == 0x13a) {
        G<int>(0x06046190) = G<int>(0x06046190) + 1;
      }
      return;
    }
    else if (state == 3) {
      turn(-0x12a);
      G<int>(pos + 4) = G<int>(pos + 4) + rate::half(0x1da);
      int dx = (int)f_06018b08(0x5e, (G<int>(0x06046184) - 0x13a) * 0x10000 + sub);
      car(from, dx - 0x19999, 0);
      car(mark, 0, 0);
      move(0x0603f160);
      f_0602fb7c(mark);
      if (last && G<int>(0x06046184) == 0x209) {
        G<int>(0x06046190) = G<int>(0x06046190) + 1;
      }
      return;
    }
    else if (state == 4) {
      if (rate::full()) {
        G<uint>(ang + 4) = CodeRef{G<uint>(0x060d00b0)}(f_06018b94(G<int>(ang + 4) - 0x3243f, 0xcf0000));
      }
      car(from, -0x14ccc, 0);
      car(mark, 0, 0);
      move(0x0603f160);
      f_0602fb7c(mark);
      return;
    }
    else if (state != 1) {
      G<uint>(0x06067800) = 0xffe74c09;
      G<uint>(0x06067808) = 0xfffe00c5;
      return;
    }
    // states 0 and 1
    G<int>(pos + 4) = G<int>(pos + 4) - rate::half(0x4c8);
    car(from, -0x14ccc, 0);
    car(mark, 0, 0);
    move(0x0603f160);
    f_0602fb7c(mark);
    if (last && G<int>(0x06046184) == 0x6b) {
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
  }
  else {
    if (state == 0) {
      G<int>(pos + 4) = 0x2c5a1;
      G<int>(ang + 4) = 0x25b2f;
      G<int>(ang) = 0;
      G<int>(ang + 8) = 0;
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
    else if (state == 2) {
      turn(-0x447);
      car(from, -0x18000, 0x20000);
      car(mark, 0x219, 0);
      move(0x0603f168);
      f_0602fb7c(mark);
      if (last && G<int>(0x06046184) == 0xc9) {
        G<int>(ang + 4) = -G<int>(ang + 4);
        G<int>(0x06046190) = G<int>(0x06046190) + 1;
      }
      return;
    }
    else if (state == 3) {
      car(from, -0x18000, 0);
      car(mark, -0x219, 0);
      turn(0x606);
      move(0x0603f168);
      f_0602fb7c(mark);
      if (last && G<int>(0x06046198) == 0x13b) {
        G<int>(0x06046190) = G<int>(0x06046190) + 1;
        int c = (int)CodeRef{G<uint>(0x060d00a8)}(G<int>(ang + 4), 0x30000);
        int cc = (int)f_06018b08(c, c);
        int s = (int)CodeRef{G<uint>(0x060d009c)}(G<int>(ang + 4));
        int ss = (int)f_06018b08(s, s);
        int len = (int)CodeRef{G<uint>(0x060d0094)}(cc + ss);
        G<int>(0x060461a8) = f_06018b5c(len, 0x2182a, 0x590000);
      }
      return;
    }
    else if (state == 4) {
      if (G<int>(0x06046194) != 0) {
        G<int>(0x060461a8) = G<int>(0x060461a8) + rate::half(0x164);
        G<int>(pos) = G<int>(pos) + rate::half(G<int>(0x060461a8));
        G<int>(pos + 8) = G<int>(pos + 8) + rate::half(G<int>(0x06046100) - 0x1da12);
        car(mark, 0, 0);
        f_0602fb7c(mark);
        return;
      }
      uint target = G<uint>(0x060461c4);
      G<int>(pos) = G<int>(target) + 0x30000;
      G<int>(pos + 4) = G<int>(target + 4) + 0x1ae14;
      G<int>(pos + 8) = G<int>(target + 8) + 0x10000;
      f_0602fb7c(Ptr<int>(0x060460ec));
      return;
    }
    else if (state != 1) {
      G<uint>(0x06067800) = 0xffe74c09;
      G<uint>(0x06067808) = 0xfffe00c5;
      return;
    }
    // states 0 and 1
    turn(-0x5a3);
    G<int>(pos + 4) = G<int>(pos + 4) - rate::half(0x132);
    car(from, -0x18000, 0x20000);
    car(mark, 0, 0);
    move(0x0603f168);
    f_0602fb7c(mark);
    if (last && G<int>(0x06046184) == 0x6b) {
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
  }
}

}  // namespace spe::game
