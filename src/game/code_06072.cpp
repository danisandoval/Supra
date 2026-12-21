// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06072000-0x06072FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06072050: for picture param_1 == 0xc blank picture 0x14's area at the position in param_2; else set up a
// pending picture draw and palette copy (state at 0x06076694: flag, count +2, source +4, destination +8,
// position +0xc, picture +0x10, size +0x14, data +0x18) for the entry of param_1 in the byte table at 0x060637d6.
void f_06072050(int param_1, Ptr<short> param_2)
{
  if (param_1 == 0xc) {
    Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 0x14);
    f_06069680((int)param_2[0], (int)param_2[1], 0x25e58000, 0, picture[0], picture[1]);
  } else {
    G<short>(0x06076694) = 0;
    uint entry = G<byte>(0x060637d6 + param_1);
    int source = f_06071cc6(0x0023ec00, entry - 0x14);
    G<short>(0x06076696) = 0x10;
    G<int>(0x06076698) = source + 4;
    G<uint>(0x0607669c) = 0x25f00e00;
    G<int>(0x060766a4) = f_06071cc6(0x00241000, entry);
    G<short>(0x060766a0) = param_2[0];
    G<short>(0x060766a2) = param_2[1];
    Ptr<uint> record = (Ptr<uint>)(uint)f_06071cc6(0x0024d000, entry - 0x14);
    G<uint>(0x060766ac) = (uint)(record + 1);
    G<int>(0x060766a8) = (int)(*record >> 6) + 1;
    G<short>(0x06076694) = 1;
  }
}

// 0x060720e8: 1 when the short at 0x06076694 is zero, else 0.
undefined4 f_060720e8()
{
  if (G<short>(0x06076694) == 0) {
    return 1;
  }
  return 0;
}

// 0x06072144: run the draw set up by f_06072050 when its flag at 0x06076694 is 1: draw the picture, copy the
// pending 32-byte blocks to their destination, call f_0607150e on 0x25e19000, and clear the flag.
void f_06072144()
{
  if (G<short>(0x06076694) == 1) {
    Ptr<ushort> picture = (Ptr<ushort>)G<uint>(0x060766a4);
    f_06069414((int)G<short>(0x060766a0), (int)G<short>(0x060766a2), 0x25e58000,
               (Ptr<short>)((uint)picture + 4), 0xc80, 7, picture[0], picture[1]);
    uint count = G<ushort>(0x06076696);
    Ptr<uint> dest = (Ptr<uint>)G<uint>(0x0607669c);
    Ptr<uint> source = (Ptr<uint>)G<uint>(0x06076698);
    for (; 0 < (int)count; count--) {
      for (int i = 0; i < 8; i++) {
        dest[i] = source[i];
      }
      dest = dest + 8;
      source = source + 8;
    }
    f_0607150e(P<uint>(0x25e19000), (Ptr<uint>)G<uint>(0x060766ac), G<int>(0x060766a8), 0x10);
    G<short>(0x06076694) = 0;
  }
}

// 0x060721ca: draw one 3-short-per-cell row of the table at param_1 (cell width *param_1, row param_2) at the
// position in param_3, then advance its x by 2.
void f_060721ca(Ptr<ushort> param_1, uint param_2, Ptr<short> param_3)
{
  f_06069414((int)*param_3, (int)param_3[1], 0x25e50000,
             (Ptr<short>)(uint)((uint)param_1 + (param_2 & 0xff) * (uint)*param_1 * 6 + 4), 2, 0xe,
             (uint)*param_1, 3);
  *param_3 = *param_3 + 2;
}

// 0x06072214: draw the four nibbles of the two bytes at param_2 with f_060721ca, all at the position in param_3.
void f_06072214(Ptr<ushort> param_1, Ptr<byte> param_2, Ptr<short> param_3)
{
  f_060721ca(param_1, *param_2 >> 4, param_3);
  f_060721ca(param_1, *param_2 & 0xf, param_3);
  f_060721ca(param_1, param_2[1] >> 4, param_3);
  f_060721ca(param_1, param_2[1] & 0xf, param_3);
}

// 0x0607225c: draw the two nibbles of param_2 at the position in param_3; a zero high nibble is drawn blank
// (picture of 3 rows, advancing x by 2) before the low nibble when param_4 is 0, after it when param_4 is 1.
void f_0607225c(Ptr<ushort> param_1, byte param_2, Ptr<short> param_3, int param_4)
{
  byte high = param_2 >> 4;
  if (high == 0) {
    if (param_4 == 0) {
      f_06069680((int)*param_3, (int)param_3[1], 0x25e50000, 0, *param_1, 3);
      *param_3 = *param_3 + 2;
    }
  } else {
    f_060721ca(param_1, high, param_3);
  }
  f_060721ca(param_1, param_2 & 0xf, param_3);
  if (high == 0 && param_4 == 1) {
    f_06069680((int)*param_3, (int)param_3[1], 0x25e50000, 0, *param_1, 3);
    *param_3 = *param_3 + 2;
  }
}

// 0x0607230c: draw the record param_1's code and its three bytes (+8: two bytes as four digits, +10, +11, +12,
// +13) with picture 2 of the table at 0x00241000 from (0x2f, 0x2e); a blank pattern (cells 11 and 10) when the
// byte at +8 is 0.
void f_0607230c(int param_1)
{
  SatStack frame;
  Ptr<short> position = frame.alloc<short>(2);
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 2);
  position[0] = 0x2f;
  position[1] = 0x2e;
  if (*(Ptr<char>)(param_1 + 8) == '\0') {
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    position[0] = position[0] + 2;
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    position[0] = position[0] + 2;
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    position[0] = position[0] + 2;
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 10, position);
    f_060721ca(picture, 0xb, position);
    f_060721ca(picture, 0xb, position);
  } else {
    f_06072214(picture, (Ptr<byte>)(uint)(param_1 + 8), position);
    position[0] = position[0] + 2;
    f_0607225c(picture, *(Ptr<byte>)(param_1 + 10), position, 0);
    position[0] = position[0] + 2;
    f_0607225c(picture, *(Ptr<byte>)(param_1 + 0xb), position, 1);
    position[0] = position[0] + 2;
    f_0607225c(picture, *(Ptr<byte>)(param_1 + 0xc), position, 0);
    f_060721ca(picture, 10, position);
    f_0607225c(picture, *(Ptr<byte>)(param_1 + 0xd), position, 1);
  }
}

// 0x06072408: draw cell row param_1 of the picture 8 of the table at 0x00241000 at the position kept in the table
// at 0x060637e2 (4 bytes per entry); blank when param_2 < 1, else with param_2 columns of the picture.
void f_06072408(int param_1, int param_2)
{
  int entry = param_1 * 4;
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 8);
  uint width = *picture;
  if (param_2 < 1) {
    f_06069680((int)G<short>(0x060637e2 + entry), (int)G<short>(0x060637e4 + entry), 0x25e50000, 0, width, 2);
  } else {
    f_06069414((int)G<short>(0x060637e2 + entry), (int)G<short>(0x060637e4 + entry), 0x25e50000,
               (Ptr<short>)((uint)picture + (param_1 * width * 2 + 2) * 2), 2, param_2, width, 2);
  }
}

// 0x0607247a: draw the two halves of entry (byte param_1 of the table at 0x060637fa) of picture 9 of the table at
// 0x00241000 on row param_1 * 5 + 0x17: at x 0x29 and 0x4a for rows below 2, else 0x2b and 0x4a.
void f_0607247a(int param_1)
{
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 9);
  uint entry = G<byte>(0x060637fa + param_1);
  uint width = *picture;
  uint cells = (uint)picture + entry * width * 4 + 4;
  short x = (param_1 < 2) ? 0x29 : 0x2b;
  short y = (short)((short)param_1 * 5 + 0x17);
  f_06069414(x, y, 0x25e50000, (Ptr<short>)cells, 2, 0xb, width, 2);
  x = (short)(x + ((param_1 < 2) ? 0x21 : 0x1f));
  f_06069414(x, y, 0x25e50000, (Ptr<short>)(cells + width * 4), 2, 0xb, width, 2);
}

// 0x06072520: draw a 0x33 x 4 cell at row param_1 * 5 + 0x17, picture 0x29 for rows below 2, else 0x2b.
void f_06072520(int param_1)
{
  short picture = (param_1 < 2) ? 0x29 : 0x2b;
  f_06069680(picture, (int)(short)((short)param_1 * 5 + 0x17), 0x25e50000, 0, 0x33, 4);
}

// 0x06072578: draw from the table at param_1 (4 bytes per cell, param_4 cells per row, row param_2) at the
// position in param_3.
void f_06072578(int param_1, ushort param_2, Ptr<short> param_3, int param_4)
{
  f_06069414((int)*param_3, (int)param_3[1], 0x25e50000,
             (Ptr<short>)(uint)(param_1 + (uint)param_2 * param_4 * 4), 2, 0xc, param_2, 2);
}

// 0x06072606: draw the 11 cells of picture 10 of the table at 0x00241000 on row param_1 * 5 + 0x17 from x 0x33,
// 2 apart: cell param_2 highlighted (column param_2 + 3), the first with column 1, the last with 2, others 0.
void f_06072606(int param_1, int param_2)
{
  SatStack frame;
  Ptr<short> position = frame.alloc<short>(2);
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 10);
  ushort width = picture[0];
  int cells = (int)((uint)picture + 4);
  position[0] = 0x33;
  position[1] = (short)((short)param_1 * 5 + 0x17);
  for (int cell = 0; cell < 0xb; cell++) {
    if (cell == param_2) {
      f_06072578(cells, width, position, param_2 + 3);
    } else if (cell == 0) {
      f_06072578(cells, width, position, 1);
    } else {
      f_06072578(cells, width, position, (cell == 10) ? 2 : 0);
    }
    position[0] = position[0] + 2;
  }
}

// 0x0607269c: draw the picture record param_1 (width, height, cells) at the position param_2: blank when
// param_3 is 0, else from its cells.
void f_0607269c(Ptr<ushort> param_1, Ptr<short> param_2, int param_3)
{
  if (param_3 == 0) {
    f_06069680((int)*param_2, (int)param_2[1], 0x25e50000, 0, *param_1, param_1[1]);
  } else {
    f_06069414((int)*param_2, (int)param_2[1], 0x25e50000, (Ptr<short>)((uint)param_1 + 4), 2, 0xd, *param_1,
               param_1[1]);
  }
}

// 0x060726fe: draw pictures 0x21 and 0x20 of the table at 0x00241000 at (0x28, 0x1a) and (0x4e, 0x1a).
void f_060726fe(int param_1)
{
  SatStack frame;
  Ptr<short> position = frame.alloc<short>(4);
  position[0] = 0x28;
  position[1] = 0x1a;
  f_0607269c((Ptr<ushort>)(uint)f_06071cc6(0x00241000, 0x21), position, param_1);
  position[0] = position[0] + 0x26;
  f_0607269c((Ptr<ushort>)(uint)f_06071cc6(0x00241000, 0x20), position, param_1);
}

// 0x06072750: draw picture 0x22 of the table at 0x00241000 at (6, 0x17) on plane 0x25e40000: from its cells when
// param_1 is 1, else blank.
void f_06072750(int param_1)
{
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 0x22);
  if (param_1 == 1) {
    f_06069414(6, 0x17, 0x25e40000, (Ptr<short>)((uint)picture + 4), 0x800, 4, *picture, picture[1]);
  } else {
    f_06069680(6, 0x17, 0x25e40000, 0, *picture, picture[1]);
  }
}

// 0x060727b6: with param_1 < 0 clear 0x4000 words at 0x25e30000; else set up a pending copy of 0x10 palette-size
// records (state at 0x06076678: flag +1, count +2, source +4, destination +8, size +0xc, data +0x10).
void f_060727b6(int param_1)
{
  if (param_1 < 0) {
    Ptr<uint> dest = P<uint>(0x25e30000);
    for (int count = 0x4000; 0 < count; count--) {
      *dest = 0;
      dest = dest + 1;
    }
  } else {
    G<byte>(0x06076679) = 0;
    Ptr<uint> record = (Ptr<uint>)(uint)f_06071cc6(0x0027d000, param_1);
    G<int>(0x06076684) = (*record >> 6) + 1;
    G<uint>(0x06076688) = (uint)(record + 1);
    int source = f_06071cc6(0x0023ec00, param_1 + 10);
    G<int>(0x0607667c) = source + 4;
    G<ushort>(0x0607667a) = 0x10;
    G<uint>(0x06076680) = 0x25f00800;
    G<byte>(0x06076679) = 1;
  }
}

// 0x06072816: when the flag at 0x06076679 is 1, copy the pending 32-byte blocks (count at 0x0607667a) from the
// source at 0x0607667c to the destination at 0x06076680, call f_0607150e on 0x25e30000, and clear the flag.
void f_06072816()
{
  if (G<byte>(0x06076679) == 1) {
    uint count = G<ushort>(0x0607667a);
    Ptr<uint> dest = (Ptr<uint>)G<uint>(0x06076680);
    Ptr<uint> source = (Ptr<uint>)G<uint>(0x0607667c);
    for (; 0 < (int)count; count--) {
      for (int i = 0; i < 8; i++) {
        dest[i] = source[i];
      }
      dest = dest + 8;
      source = source + 8;
    }
    f_0607150e(P<uint>(0x25e30000), (Ptr<uint>)G<uint>(0x06076688), G<int>(0x06076684), 0x10);
    G<byte>(0x06076679) = 0;
  }
}

// 0x0607289c: store param_3 at +10 of param_1 and copy the 16-byte record param_2 of the table at 0x06063810 to
// +0x0c..+0x18.
void f_0607289c(int param_1, int param_2, undefined2 param_3)
{
  uint record = 0x06063810 + (uint)param_2 * 16;
  *(Ptr<undefined2>)(param_1 + 10) = param_3;
  *(Ptr<uint>)(param_1 + 0xc) = G<uint>(record);
  *(Ptr<uint>)(param_1 + 0x10) = G<uint>(record + 4);
  *(Ptr<uint>)(param_1 + 0x14) = G<uint>(record + 8);
  *(Ptr<uint>)(param_1 + 0x18) = G<uint>(record + 12);
}

// 0x060728ba: for the screen mask param_1 call the library routines at 0x06006028 (param_1), 0x06006030
// (0, 0x200000, 0), then 0x06006064 (0x10000, 0x10000).
void f_060728ba(int param_1)
{
  CodeRef{G<uint>(0x06006028)}(param_1);
  CodeRef{G<uint>(0x06006030)}(0, 0x00200000, 0);
  CodeRef{G<uint>(0x06006064)}(0x00010000, 0x00010000);
}

// 0x060728de: set up screen mode param_1: the library routines at 0x06006108 (record param_1 of the table at
// 0x06063730), 0x06006070 (masks 4/8/0x10/0x20 with the bytes of entry param_1 at 0x06063800), 0x06006068 (one
// scroll record per mask, made with f_0607289c), 0x0600603c (12 pairs from 0x06063670), f_060728ba per mask,
// then 0x0600602c.
void f_060728de(int param_1)
{
  SatStack frame;
  Ptr<byte> scroll = frame.alloc<byte>(0x4c);
  f_06071564();
  CodeRef{G<uint>(0x06006108)}(0x06063730 + param_1 * 0x10);
  uint modes = 0x06063800 + param_1 * 4;
  CodeRef{G<uint>(0x06006070)}(4, (uint)G<byte>(modes), 0);
  CodeRef{G<uint>(0x06006070)}(8, (uint)G<byte>(modes + 1), 0);
  CodeRef{G<uint>(0x06006070)}(0x10, (uint)G<byte>(modes + 2), 0);
  CodeRef{G<uint>(0x06006070)}(0x20, (uint)G<byte>(modes + 3), 0);
  scroll[0] = 1;
  scroll[2] = 1;
  scroll[1] = 0;
  scroll[6] = 0;
  scroll[8] = 1;
  scroll[5] = 1;
  scroll[3] = 0;
  int record = (int)(uint)scroll;
  f_0607289c(record, 0, 4);
  CodeRef{G<uint>(0x06006068)}(4, (uint)record);
  f_0607289c(record, 1, 0);
  CodeRef{G<uint>(0x06006068)}(8, (uint)record);
  f_0607289c(record, 3, 0);
  CodeRef{G<uint>(0x06006068)}(0x20, (uint)record);
  scroll[5] = G<byte>(0x0606380b + param_1 * 4);
  f_0607289c(record, 2, 4);
  CodeRef{G<uint>(0x06006068)}(0x10, (uint)record);
  uint pairs = 0x06063670 + ((uint)(param_1 * 0x60) & 0xff);
  for (int count = 0xc; count != 0; count--) {
    CodeRef{G<uint>(0x0600603c)}(G<uint>(pairs), G<uint>(pairs + 4));
    pairs = pairs + 8;
  }
  f_060728ba(4);
  f_060728ba(8);
  f_060728ba(0x10);
  f_060728ba(0x20);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x06072a2c: call 0x0606989A for the four masks 4, 8, 0x10, 0x20 with the same arguments.
void f_06072a2c()
{
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_0606989a(0x20, 0, 0, 0x58, 0x40);
}

// 0x06072a70: rotate the 16 shorts at 0x0023e9e0 by (word at +0x10 of param_1 & 0xf) into 0x0023da00, then
// tail-call the routine at 0x06006038 with (0x6f0, 0x10, 0x0023da00): the 16 colours queued from that buffer to colour
// RAM 0x6f0. (r6 still holds the buffer at the `jmp` (0x06072ACC); Ghidra dropped it and the port passed 0, so the
// queue copied from address 0: found by export_args.py's hook check, 2026-12-17.)
void f_06072a70(int param_1)
{
  uint start = *(Ptr<uint>)(param_1 + 0x10) & 0xf;
  Ptr<ushort> dest = P<ushort>(0x0023da00);
  Ptr<ushort> source = P<ushort>(0x0023e9e0);
  for (int i = 0; i < 16; i++) {
    dest[i] = source[(start + i) & 0xf];
  }
  CodeRef{G<uint>(0x06006038)}(0x6f0, 0x10, dest.addr);
}

// 0x06072ad0: copy param_3 shorts from param_2 to param_1.
void f_06072ad0(Ptr<undefined2> param_1, Ptr<undefined2> param_2, int param_3)
{
  for (; 0 < param_3; param_3 = param_3 - 1) {
    *param_1 = *param_2;
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x06072ae6: draw the two option pictures of the table at 0x00241000 at (7, 0x11) and (7, 0x27): pictures 1
// and 4 (palettes 6, 7) when the short at +0xc of param_1 is 0, else 2 and 3 (palettes 7, 6).
void f_06072ae6(int param_1)
{
  int first, second, first_palette, second_palette;
  if (*(Ptr<short>)(param_1 + 0xc) == 0) {
    first = 1;
    second = 4;
    first_palette = 6;
    second_palette = 7;
  } else {
    first = 2;
    second = 3;
    first_palette = 7;
    second_palette = 6;
  }
  Ptr<ushort> top = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, first);
  Ptr<ushort> bottom = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, second);
  f_06069414(7, 0x11, 0x25e58000, (Ptr<short>)((uint)top + 4), 2, first_palette, top[0], top[1]);
  f_06069414(7, 0x27, 0x25e48000, (Ptr<short>)((uint)bottom + 4), 2, second_palette, bottom[0], bottom[1]);
}

// 0x06072b9c: draw picture 0 of the table at 0x00241000 at (0, 0) on plane 0x25e50000, then run f_06072ae6.
void f_06072b9c(int param_1)
{
  Ptr<ushort> picture = (Ptr<ushort>)(uint)f_06071cc6(0x00241000, 0);
  f_06069414(0, 0, 0x25e50000, (Ptr<short>)((uint)picture + 4), 2, 5, *picture, picture[1]);
  f_06072ae6(param_1);
}

// 0x06072bda: call the routine at 0x06006078 with param_2, store param_3 at +0x14 of param_1, and return what
// the routine returned.
undefined4 f_06072bda(int param_1, undefined4 param_2, undefined4 param_3)
{
  undefined4 result = CodeRef{G<uint>(0x06006078)}(param_2);
  *(Ptr<undefined4>)(param_1 + 0x14) = param_3;
  return result;
}

// 0x06072bfc: step the save/load screen record param_1: when the choice (+6) changed, take it (+0xc), redraw and
// wait 1; else on action 1 (+8) save (choice 1: library 0x06006124 then 0x06006138 into 0x0600694c) or load
// (library 0x06006120; on success copy 0xc20 bytes from 0x06049000 to 0x06004f04 and run f_060672e0), on
// action 2 call library 0x06006018 (0). 0 when an action ran, else 1.
undefined4 f_06072bfc(int param_1)
{
  if (*(Ptr<short>)(param_1 + 0xc) != *(Ptr<short>)(param_1 + 6)) {
    *(Ptr<short>)(param_1 + 0xc) = *(Ptr<short>)(param_1 + 6);
    f_06072ae6(param_1);
    f_06072bda(param_1, 0x79, 1);
    return 1;
  }
  byte action = *(Ptr<byte>)(param_1 + 8);
  if (action == 1) {
    f_06072bda(param_1, 100, 0x1e);
    if (*(Ptr<short>)(param_1 + 0xc) == 1) {
      CodeRef{G<uint>(0x06006124)}(1, 0x06004f04, 0x0604a000);
      G<uint>(0x0600694c) = CodeRef{G<uint>(0x06006138)}(1, 0x0604a000);
    } else {
      int status = (int)CodeRef{G<uint>(0x06006120)}(1, 0x06049000, 0x0604a000);
      if (status == 0) {
        f_06064274(P<undefined1>(0x06004f04), P<undefined1>(0x06049000), 0xc20);
        f_060672e0();
      }
    }
  } else if (action == 2) {
    f_06072bda(param_1, 0x62, 0x1e);
    CodeRef{G<uint>(0x06006018)}(0);
  } else {
    return 1;
  }
  return 0;
}

// 0x06072ce0: count down the int at +0x14 of param_1; 1 once it is negative, else 0.
undefined4 f_06072ce0(int param_1)
{
  int value = *(Ptr<int>)(param_1 + 0x14) - 1;
  *(Ptr<int>)(param_1 + 0x14) = value;
  if (value < 0) {
    return 1;
  }
  return 0;
}

// 0x06072cf6: set up the screen block at 0x060766d0: the routine at +0x1c4 of the table at 0x06002000 (0x1e), the
// routine at 0x06006138 (1, 0x0604a000); a result of -3 or -2 (-2: also the routine at 0x0600616c with 7) goes
// straight to state 9. Otherwise draw the screen (f_06072a2c, string 0x06075188, f_060728de(1), 0x300 shorts from
// 0x0023e600 to 0x25f00a00), clear the block (flags +2/+6 set when the result is -1), draw it with f_06072b9c, call
// 0x06006018 (1) and step the state at 0x060630bc.
void f_06072cf6()
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(0x1e);
  const int result = (int)CodeRef{G<uint>(0x06006138)}(1, 0x0604a000);
  if (result == -3 || result == -2) {
    if (result == -2) {
      CodeRef{G<uint>(0x0600616c)}(7);
    }
    G<int>(0x060630bc) = 9;
  } else {
    f_06072a2c();
    CodeRef{G<uint>(0x060060f8)}(0x06075188);
    f_060728de(1);
    f_06072ad0(P<undefined2>(0x25f00a00), P<undefined2>(0x0023e600), 0x300);
    const ushort failed = (ushort)(result == -1);
    G<short>(0x060766dc) = 0;
    G<int>(0x060766e0) = 0;
    G<short>(0x060766de) = 0;
    G<int>(0x060766e4) = -1;
    G<short>(0x060766d0) = 0;
    G<ushort>(0x060766d6) = failed;
    G<byte>(0x060766d8) = 0;
    G<ushort>(0x060766d2) = failed;
    G<short>(0x060766d4) = 1;
    f_06072b9c(0x060766d0);
    CodeRef{G<uint>(0x06006018)}(1);
    G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
  }
}

// 0x06072dae: one step of the block at 0x060766d0: when f_06072ce0 says its counter ran out, run f_060713e8 and
// f_06072bfc (state 0x060630bc is stepped unless that returns 1); then f_06072a70 and step the counter at +0x10.
void f_06072dae()
{
  if (f_06072ce0(0x060766d0) == 1) {
    f_060713e8(P<ushort>(0x060766d0));
    if (f_06072bfc(0x060766d0) != 1) {
      G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
    }
  }
  f_06072a70(0x060766d0);
  G<int>(0x060766e0) = G<int>(0x060766e0) + 1;
}

// 0x06072e18: one step of the block at 0x060766d0: 0x06072A70 (rotate the palette), the counter at +0x10 stepped,
// 0x06072CE0; when that returns 1: 0x06006018(0), 0x06072A2C and the state at 0x060630BC = 9. Returns 0x06072CE0's
// result (r0 is left over after the 1 case).
int f_06072e18()
{
  f_06072a70(0x060766d0);
  G<int>(0x060766e0) = G<int>(0x060766e0) + 1;
  const int result = (int)f_06072ce0(0x060766d0);
  if (result == 1) {
    CodeRef{G<uint>(0x06006018)}(0);
    f_06072a2c();
    G<int>(0x060630bc) = 9;
  }
  return result;
}

// 0x06072e54: set (int at +0x1c of param_1 nonzero) or clear bit 9 of the word at +4 of the record returned by
// the routine at +0x1d8 of the table at 0x06002000, and pass the result to the routine at +0x1dc.
void f_06072e54(int param_1)
{
  uint table = G<uint>(0x06002000);
  uint record = CodeRef{G<uint>(table + 0x1d8)}();
  uint value;
  if (*(Ptr<int>)(param_1 + 0x1c) == 0) {
    value = G<uint>(record + 4) & 0xfffffdff;
  } else {
    value = G<uint>(record + 4) | 0x200;
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1dc)}(value);
}

// 0x06072e8a: in the 64-byte records from param_1 (ended by a first short of -2), the param_2-th one whose first
// short equals param_3; null if none.
Ptr<short> f_06072e8a(Ptr<short> param_1, int param_2, int param_3)
{
  int found = 0;
  while (*param_1 != -2) {
    if (param_3 == *param_1) {
      if (found == param_2) {
        return param_1;
      }
      found++;
    }
    param_1 = param_1 + 0x20;
  }
  return (Ptr<short>)0x0;
}

// 0x06072eac: draw the character param_3 (3 x 4 cells of picture 1 of the table at 0x00241000, from '!') with
// palette param_2 at the position in param_1; a space is drawn blank.
void f_06072eac(Ptr<short> param_1, undefined2 param_2, char param_3)
{
  if (param_3 == ' ') {
    f_06069680((int)param_1[0], (int)param_1[1], 0x25e50000, 0, 3, 4);
  } else {
    int font = f_06071cc6(0x00241000, 1);
    f_06069414((int)param_1[0], (int)param_1[1], 0x25e50000, (Ptr<short>)(uint)((param_3 - 0x21) * 0x18 + font + 4),
               2, (ushort)param_2, 3, 4);
  }
}

// 0x06072f22: draw the characters of the string param_3 with f_06072eac (3 units apart) from the position
// in param_1.
void f_06072f22(Ptr<short> param_1, short param_2, Ptr<char> param_3)
{
  SatStack frame;
  Ptr<short> position = frame.alloc<short>(2);
  position[0] = param_1[0];
  position[1] = param_1[1];
  for (; *param_3 != '\0'; param_3 = param_3 + 1) {
    f_06072eac(position, param_2, *param_3);
    position[0] = position[0] + 3;
  }
}

// 0x06072f78: draw the string at 0x06075194 (param_1 == 1) or 0x060751a4 at the position in the table at
// 0x06063874 plus (0xf, 4).
void f_06072f78(int param_1)
{
  SatStack frame;
  Ptr<short> position = frame.alloc<short>(2);
  position[0] = G<short>(0x06063874) + 0xf;
  position[1] = G<short>(0x06063876) + 4;
  f_06072f22(position, 0, P<char>((param_1 == 1) ? 0x06075194 : 0x060751a4));
}

// 0x06072fa8: load the 16 colours at 0x0023e660 into colour RAM at 0x530 (param_1 == 2), else the blend of
// 0x0023e660 and 0x0023e680 at the level in the byte at 0x060766c1 (through 0x0023da60); both through the
// library routine at 0x06006038.
void f_06072fa8(int param_1)
{
  if (param_1 == 2) {
    CodeRef{G<uint>(0x06006038)}(0x530, 0x10, 0x0023e660);
    return;
  }
  for (int i = 0; i < 0x10; i++) {
    G<ushort>(0x0023da60 + i * 2) =
        (ushort)f_0607161c(G<ushort>(0x0023e660 + i * 2), G<ushort>(0x0023e680 + i * 2), 0xf,
                           (int)G<char>(0x060766c1));
  }
  CodeRef{G<uint>(0x06006038)}(0x530, 0x10, 0x0023da60);
}

}  // namespace spe::game
