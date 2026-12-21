// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606B000-0x0606BFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0606b07c: the records screen's panels: the menus and lists (0x0606B318..0x0606B9A4), the records table
// (0x0606BA34), then the best entry (0x0606B1C4) when the byte at 0x060752EE is 3, else the status panel (0x0606B29E).
void f_0606b07c()
{
  f_0606b318();
  f_0606b3bc();
  f_0606b480();
  f_0606b528();
  f_0606b5ce();
  f_0606b636();
  f_0606b704();
  f_0606b79e();
  f_0606b83e();
  f_0606b8d8();
  f_0606b9a4();
  f_0606ba34();
  if (G<signed char>(0x060752ee) == 3) {
    f_0606b1c4();
    return;
  }
  f_0606b29e();
}

// 0x0606b0c4: pulse two 16-colour palettes: copy the colours at +4 of blocks 0x54 and 0x82 of 0x00230000 into
// 0x06075720 / 0x06075740, scale each by a triangle of the counter at 0x06075290 (mod 14, folded at 7) through
// 0x06068FDA, and load them to colour RAM 0x760 / 0x770 with the service routine at 0x06006038.
void f_0606b0c4()
{
  const uint data = 0x00230000;
  for (int i = 0; i < 0x10; i++) {
    const uint colour = 0x06075720 + i * 2;
    G<ushort>(colour) = G<ushort>(f_06069392(data, 0x54) + 4 + i * 2);
    int phase = f_06063c38(0xe, G<int>(0x06075290));
    if (7 < phase) {
      phase = 0xe - phase;
    }
    G<ushort>(colour) = (ushort)f_06068fda(G<ushort>(colour), phase << 2);
  }
  CodeRef{G<uint>(0x06006038)}(0x760, 0x10, 0x06075720);
  for (int i = 0; i < 0x10; i++) {
    const uint colour = 0x06075740 + i * 2;
    G<ushort>(colour) = G<ushort>(f_06069392(data, 0x82) + 4 + i * 2);
    int phase = f_06063c38(0xe, G<int>(0x06075290));
    if (7 < phase) {
      phase = 0xe - phase;
    }
    G<ushort>(colour) = (ushort)f_06068fda(G<ushort>(colour), phase << 2);
  }
  CodeRef{G<uint>(0x06006038)}(0x770, 0x10, 0x06075740);
}

// 0x0606b1c4: the best-entry panel: the 0x17 x 0xf picture of block 0x51 of 0x00230000 at (0x3d, 0x27) of the map at
// 0x25E58000, the 0x15 x 0xc area at (0x3e, 0x29) of 0x25E48000 blanked, the 0xc x 2 picture of block 0x63 at
// (0x42, 0x29), then the best entry built at 0x060757C0: its 7-character name (0x060757C4) at (0x41, 0x2c), its time
// (through the hook at 0x060D01E4) at (0x41, 0x2f), its class (0x060757CF) and the byte at 0x060757CE below.
void f_0606b1c4()
{
  const uint data = 0x00230000;
  const uint map = 0x25e48000;
  f_06069414(0x3d, 0x27, 0x25e58000, P<short>(f_06069392(data, 0x51) + 4), 2, 6, 0x17, 0xf);
  f_06069680(0x3e, 0x29, map, 0, 0x15, 0xc);
  f_06069414(0x42, 0x29, map, P<short>(f_06069392(data, 99) + 4), 2, 0, 0xc, 2);
  SatStack frame;
  const Ptr<char> name = frame.alloc<char>(8);
  for (int k = 0; k < 7; k++) {
    name[k] = G<char>(0x060757c4 + k);
  }
  name[7] = '\0';
  name[0] = char(name[0] & 0x7f);
  f_0606c122(0x41, 0x2c, name, map, 1);
  const uint time = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x060757c0));
  f_0606c202(0x41, 0x2f, time, 0, map, 1);
  f_0606c098(0x40, 0x32, G<byte>(0x060757cf), map);
  f_0606c0e0(0x4d, 0x33, G<byte>(0x060757ce), map);
}

// 0x0606b29e: the status panel: the 0x17 x 0xf picture of block 0x50 of 0x00230000 at (0x3d, 0x27) of the map at
// 0x25E58000, blank the 0x15 x 0xe area at (0x3e, 0x27) of 0x25E48000 (0x06069680), then the 0x15 x 0xb picture of
// block 0x5d at (0x3e, 0x2a), palette 3 when the signed byte at 0x060752FD is not positive, else 0.
void f_0606b29e()
{
  const uint data = 0x00230000;
  f_06069414(0x3d, 0x27, 0x25e58000, P<short>(f_06069392(data, 0x50) + 4), 2, 6, 0x17, 0xf);
  f_06069680(0x3e, 0x27, 0x25e48000, 0, 0x15, 0xe);
  const int palette = G<signed char>(0x060752fd) > 0 ? 0 : 3;
  f_06069414(0x3e, 0x2a, 0x25e48000, P<short>(f_06069392(data, 0x5d) + 4), 2, palette, 0x15, 0xb);
}

// 0x0606b318: the two 0x1a x 2 arrows of block 0x5e of 0x00230000 at (6, 0x25) and (6, 0x34) of the map at
// 0x25E48000: the upper one blanked when the byte at 0x060752F6 is 0, the lower one when it is 5, both when the byte
// at 0x060752EE is 3.
void f_0606b318()
{
  const uint data = 0x00230000;
  if (G<signed char>(0x060752f6) == 0 || G<signed char>(0x060752ee) == 3) {
    f_06069680(6, 0x25, 0x25e48000, 0, 0x1a, 2);
  } else {
    f_06069414(6, 0x25, 0x25e48000, P<short>(f_06069392(data, 0x5e) + 4), 2, 0, 0x1a, 2);
  }
  if (G<signed char>(0x060752f6) == 5 || G<signed char>(0x060752ee) == 3) {
    f_06069680(6, 0x34, 0x25e48000, 0, 0x1a, 2);
  } else {
    f_06069414(6, 0x34, 0x25e48000, P<short>(f_06069392(data, 0x5e) + 0x6c), 2, 0, 0x1a, 2);
  }
}

// 0x0606b3bc: the two 0x11 x 2 entries of block 0x55 of 0x00230000 at (4, 0xc + 3 * i) of the map at 0x25E40000:
// palette 3 unless the entry is the selected one (byte at 0x060752ED), then 6 when the cursor byte at 0x060752EC is
// 0, else 0.
void f_0606b3bc()
{
  int y = 0xc;
  for (int i = 0; i < 2; i++, y += 3) {
    int palette;
    if (i == G<signed char>(0x060752ed)) {
      palette = G<signed char>(0x060752ec) == 0 ? 6 : 0;
    } else {
      palette = 3;
    }
    f_06069414(4, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x55) + i * 0x44 + 4), 2, palette, 0x11, 2);
  }
}

// 0x0606b480: clear the 0x58 x 0x12 area at (0x17, 0xc) of the map at 0x25E40000, then list the 0x13 x 2 entries of
// block 0x56 of 0x00230000 enabled in the 6 bytes at 0x0606314F, selection byte 0x060752EE, cursor 1.
void f_0606b480()
{
  f_06069680(0x17, 0xc, 0x25e40000, 0, 0x58, 0x12);
  int y = 0xc;
  for (int i = 0; i < 6; i++) {
    int palette;
    if (i == G<signed char>(0x060752ee)) {
      palette = G<signed char>(0x060752ec) == 1 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x0606314f + i) == 1) {
      f_06069414(0x17, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x56) + i * 0x4c + 4), 2, palette, 0x13, 2);
      y += 3;
    }
  }
}

// 0x0606b528: unless the byte at 0x060752EE is 3, 4 or 5: list the 8 x 2 entries of block 0x57 of 0x00230000 at
// x 0x2c enabled in the 3 bytes at 0x06063155, selection byte 0x060752EF, cursor 2.
void f_0606b528()
{
  const signed char mode = G<signed char>(0x060752ee);
  if (mode == 3 || mode == 4 || mode == 5) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 3; i++) {
    int palette;
    if (i == G<signed char>(0x060752ef)) {
      palette = G<signed char>(0x060752ec) == 2 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x06063155 + i) == 1) {
      f_06069414(0x2c, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x57) + i * 0x20 + 4), 2, palette, 8, 2);
      y += 3;
    }
  }
}

// 0x0606b5ce: when the byte at 0x060752EE is 1: draw the 0x19 x 2 picture at +0x194 of block 0x58 of 0x00230000 at
// (0x36, 0xc) of the map at 0x25E40000, palette 6 when the byte at 0x060752EC is 3, else 0.
void f_0606b5ce()
{
  if (G<signed char>(0x060752ee) == 1) {
    const int palette = G<signed char>(0x060752ec) == 3 ? 6 : 0;
    f_06069414(0x36, 0xc, 0x25e40000, P<short>(f_06069392(0x00230000, 0x58) + 0x194), 2, palette, 0x19, 2);
  }
}

// 0x0606b636: unless the byte at 0x060752EE is 0, 1, 2 or 5: list the 0x19 x 2 entries of block 0x58 of 0x00230000
// at x 0x2c enabled in the 5 bytes at 0x06063161, selection byte 0x060752F1, cursor 4.
void f_0606b636()
{
  const signed char mode = G<signed char>(0x060752ee);
  if (mode == 0 || mode == 2 || mode == 1 || mode == 5) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 5; i++) {
    int palette;
    if (i == G<signed char>(0x060752f1)) {
      palette = G<signed char>(0x060752ec) == 4 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x06063161 + i) == 1) {
      f_06069414(0x2c, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x58) + i * 100 + 4), 2, palette, 0x19, 2);
      y += 3;
    }
  }
}

// 0x0606b704: when the byte at 0x060752EE is 3: list the 0xf x 2 entries of block 0x5a of 0x00230000 at x 0x47
// enabled in the 6 bytes at 0x06063167, selection byte 0x060752F2, cursor 5.
void f_0606b704()
{
  if (G<signed char>(0x060752ee) != 3) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 6; i++) {
    int palette;
    if (i == G<signed char>(0x060752f2)) {
      palette = G<signed char>(0x060752ec) == 5 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x06063167 + i) == 1) {
      f_06069414(0x47, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x5a) + i * 0x3c + 4), 2, palette, 0xf, 2);
      y += 3;
    }
  }
}

// 0x0606b79e: when the byte at 0x060752EE is 3: list the 5 x 2 entries of block 0x5b of 0x00230000 at x 0x58
// enabled in the 3 bytes at 0x0606316D, selection byte 0x060752F3, cursor 6.
void f_0606b79e()
{
  if (G<signed char>(0x060752ee) != 3) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 3; i++) {
    int palette;
    if (i == G<signed char>(0x060752f3)) {
      palette = G<signed char>(0x060752ec) == 6 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x0606316d + i) == 1) {
      f_06069414(0x58, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x5b) + i * 0x14 + 4), 2, palette, 5, 2);
      y += 3;
    }
  }
}

// 0x0606b83e: when the byte at 0x060752EE is 3: list the 0xe x 2 entries of block 0x5c of 0x00230000 at x 0x5f
// enabled in the 3 bytes at 0x06063173, selection byte 0x060752F4, cursor 7.
void f_0606b83e()
{
  if (G<signed char>(0x060752ee) != 3) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 3; i++) {
    int palette;
    if (i == G<signed char>(0x060752f4)) {
      palette = G<signed char>(0x060752ec) == 7 ? 6 : 0;
    } else {
      palette = 3;
    }
    if (G<signed char>(0x06063173 + i) == 1) {
      f_06069414(0x5f, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x5c) + i * 0x38 + 4), 2, palette, 0xe, 2);
      y += 3;
    }
  }
}

// 0x0606b8d8: when the byte at 0x060752EE is 5: list the 8 x 2 entries of block 0x7d of 0x00230000 at x 0x2c enabled
// in the 3 bytes at 0x06063179, selection byte 0x060752F5, cursor 8; each entry's variant (row of 3) comes from the
// routine at 0x06006174 applied to the signed byte at 0x060633EC + i.
void f_0606b8d8()
{
  if (G<signed char>(0x060752ee) != 5) {
    return;
  }
  int y = 0xc;
  for (int i = 0; i < 3; i++) {
    int palette;
    if (i == G<signed char>(0x060752f5)) {
      palette = G<signed char>(0x060752ec) == 8 ? 6 : 0;
    } else {
      palette = 3;
    }
    const int variant = (int)CodeRef{G<uint>(0x06006174)}((int)G<signed char>(0x060633ec + i));
    if (G<signed char>(0x06063179 + i) == 1) {
      f_06069414(0x2c, y, 0x25e40000, P<short>(f_06069392(0x00230000, 0x7d) + (variant * 3 + i) * 0x20 + 4), 2,
                 palette, 8, 2);
      y += 3;
    }
  }
}

// 0x0606b9a4: blank the 4 x 3 areas at (4, 0x12) and (0x50, 0x12) of the map at 0x25E48000; when the byte at
// 0x060752EE is 3, draw the arrow of block 0x83 at x 0x50 while the cursor byte at 0x060752EC is below 5, else the
// arrow of block 0x84 at x 4 (palette 7).
void f_0606b9a4()
{
  f_06069680(4, 0x12, 0x25e48000, 0, 4, 3);
  f_06069680(0x50, 0x12, 0x25e48000, 0, 4, 3);
  if (G<signed char>(0x060752ee) != 3) {
    return;
  }
  int x;
  int block;
  if (G<signed char>(0x060752ec) < 5) {
    block = f_06069392(0x00230000, 0x83);
    x = 0x50;
  } else {
    block = f_06069392(0x00230000, 0x84);
    x = 4;
  }
  f_06069414(x, 0x12, 0x25e48000, P<short>(block + 4), 2, 7, 4, 3);
}

// 0x0606ba34: the records table: the record pointer chosen (0x0606BA70), the first row at y 0x1e (0x0606BED2), then
// the rest (0x0606C294).
void f_0606ba34()
{
  f_0606ba70();
  f_0606bed2(0x1e, 0);
  f_0606c294();
}

// 0x0606ba70: point the record table pointer at 0x0607576C for the current selection: the built top-5 table
// (0x0606BB32) for 1 / 3, else a 0xa0-byte row of the records at 0x06002400 (+0xc58, +0xed8, +0x2828) or at
// 0x06002AB8 (0x1e0 bytes per 0x0606BEA8 group).
void f_0606ba70()
{
  const signed char player = G<signed char>(0x060752ed);
  const signed char mode = G<signed char>(0x060752ee);
  if (player == 1 && mode == 3) {
    f_0606bb32();
    G<uint>(0x0607576c) = 0x06075770;
    return;
  }
  int base;
  int row;
  if (player == 0 && mode == 4) {
    base = 0xc58;
    row = (short)(G<signed char>(0x060752f1) * 0xa0);
  } else if (player == 1 && mode == 1) {
    base = 0xed8;
    row = (short)(G<signed char>(0x060752ef) * 0xa0);
  } else if (player == 1 && mode == 5) {
    base = 0x2828;
    row = (short)(G<signed char>(0x060752f5) * 0xa0);
  } else {
    const short group = (short)f_0606bea8();
    G<uint>(0x0607576c) = (uint)((short)(group * 0x1e0) + 0x06002ab8 + (int)(short)(G<signed char>(0x060752ef) * 0xa0));
    return;
  }
  G<uint>(0x0607576c) = (uint)(0x06002400 + row + base);
}

// 0x0606bb32: build the top-5 table at 0x06075770 (16-byte rows) and the best entry at 0x060757C0 from the records at
// 0x060034B8 / 0x06002478 for the selection in the bytes at 0x060752F1..0x060752F4 (0 = all), then add 6 to the
// class byte (+0xf) of each marked row below 3.
void f_0606bb32()
{
  const signed char course = G<signed char>(0x060752f1);
  int groupEnd;
  int group;
  if (G<signed char>(0x060752f2) == 0) {
    groupEnd = 5;
    group = 0;
    if (G<signed char>(0x0606316c) == 0) {
      groupEnd = 4;
    }
  } else {
    groupEnd = G<signed char>(0x060752f2);
    group = groupEnd - 1;
  }
  int rowEnd;
  uint rowStart;
  if (G<signed char>(0x060752f3) == 0) {
    rowStart = 0;
    rowEnd = 2;
  } else {
    rowEnd = G<signed char>(0x060752f3);
    rowStart = rowEnd - 1;
  }
  int colStart;
  int colEnd;
  if (G<signed char>(0x060752f4) == 0) {
    colStart = 0;
    colEnd = 2;
  } else {
    colEnd = G<signed char>(0x060752f4);
    colStart = colEnd - 1;
  }

  // Clear the table: time 0x7FFF0000, name ".......", terminator.
  for (int i = 0; i < 5; i++) {
    P<undefined4>(0x06075770)[i * 4] = 0x7fff0000;
    for (int k = 0; k < 7; k++) {
      P<undefined1>(0x06075774)[k + i * 0x10] = 0x2e;
    }
    P<undefined1>(0x0607577b)[i * 0x10] = 0;
  }
  G<undefined4>(0x060757c0) = 0x7fff0000;

  const int courseBest = (short)(course * 0xf0);
  for (;; group++) {
    if (groupEnd <= group) {
      for (Ptr<undefined4> row = P<undefined4>(0x06075770); row < P<undefined4>(0x060757c0); row = row + 4) {
        if (((int)*(Ptr<signed char>)(row + 1) & 0x80) != 0 && *(Ptr<byte>)((int)row + 0xf) < 3) {
          *(Ptr<signed char>)((int)row + 0xf) = *(Ptr<signed char>)((int)row + 0xf) + 6;
        }
      }
      if (((int)G<undefined1>(0x060757c4) & 0x80) != 0 && G<byte>(0x060757cf) < 3) {
        G<byte>(0x060757cf) = G<byte>(0x060757cf) + 6;
      }
      return;
    }
    const uint groupBest = group * 0x30 & 0xff;
    for (uint r = rowStart; (int)r < rowEnd; r++) {
      const signed char rowByte = (signed char)r;
      const int rowBest = (signed char)(rowByte * 0x18);
      for (int c = colStart; c < colEnd; c++) {
        signed char recOff = 0;
        for (int n = 0; n < 5; n++, recOff = (signed char)(recOff + 0xc)) {
          const Ptr<int> rec = (Ptr<int>)((short)(course * 0x4b0) + 0x060034b8 + (int)(short)((short)group * 0xf0) +
                                          ((r & 0xffff) * 0x78 & 0xff) + (int)(signed char)((signed char)c * 60) +
                                          (int)recOff);
          int slot = 0;
          while (slot <= 4 && (int)P<undefined4>(0x06075770)[slot * 4] < *rec) {
            slot++;
          }
          if (slot > 4) {
            continue;
          }
          for (int j = 4; slot < j; j--) {
            const int dst = j * 0x10;
            const int src = (j - 1) * 0x10;
            P<undefined4>(0x06075770)[j * 4] = P<undefined4>(0x06075770)[(j - 1) * 4];
            P<undefined1>(0x0607577e)[dst] = P<undefined1>(0x0607577e)[src];
            P<undefined1>(0x0607577d)[dst] = P<undefined1>(0x0607577d)[src];
            P<undefined1>(0x0607577f)[dst] = P<undefined1>(0x0607577f)[src];
            for (int k = 0; k < 7; k++) {
              P<undefined1>(0x06075774)[k + dst] = P<undefined1>(0x06075774)[k + src];
            }
          }
          P<undefined4>(0x06075770)[slot * 4] = *rec;
          for (int k = 0; k < 7; k++) {
            P<undefined1>(0x06075774)[k + slot * 0x10] = *(Ptr<undefined1>)((int)rec + k + 4);
          }
          P<undefined1>(0x0607577c)[slot * 0x10] = 0;
          P<undefined1>(0x0607577d)[slot * 0x10] = 0;
          P<undefined1>(0x0607577e)[slot * 0x10] = rowByte;
          P<undefined1>(0x0607577f)[slot * 0x10] = group == 4 ? 10 : (byte)group;
        }
        const int colBest = (signed char)((signed char)c * 0xc);
        const int best = courseBest + 0x06002478 + groupBest + rowBest + colBest;
        if (*(Ptr<int>)best <= (int)G<undefined4>(0x060757c0)) {
          G<undefined4>(0x060757c0) = *(Ptr<int>)best;
          for (int k = 0; k < 8; k++) {
            P<undefined1>(0x060757c4)[k] = *(Ptr<undefined1>)(best + 4 + k);
          }
          G<signed char>(0x060757ce) = rowByte;
          G<byte>(0x060757cf) = group == 4 ? 10 : (byte)group;
        }
      }
    }
  }
}

// 0x0606bea8: 2 when the bytes at 0x060752ED / 0x060752EE are 1 / 0, 1 when they are 0 / 2, else 0.
undefined4 f_0606bea8()
{
  const signed char first = G<signed char>(0x060752ed);
  const signed char second = G<signed char>(0x060752ee);
  if (first == 1 && second == 0) {
    return 2;
  }
  if (first == 0 && second == 2) {
    return 1;
  }
  return 0;
}

// 0x0606bed2: the records table's first row at y: a 0x50-wide header of 0x00230000 at (4, y) of the map at 0x25E58000
// (block 0x53, 10 high, when `second` is set; else 9 high, block 0x4e when the signed byte at 0x060752FC is positive,
// 0x4f otherwise), then from the row at the pointer 0x0607576C on 0x25E48000 at y + 2: the place (the first two
// characters of the table at 0x06073CE8, a leading '0' as ' '), the 7-character name, the time (through the hook at
// 0x060D01E4; kept in 0x060757D0), the class and the byte at +0xE. When 0x060752FC is positive, the 0xe x 2 picture of
// block 0x7a at (0x20, y + 6), the row copied to a 16-byte record handed to 0x06070026 with 0x06066F2C's result, and
// the text at 0x06007F80 at (0x32, y + 6); else the 0x38 x 2 area at (0x20, y + 6) blanked.
void f_0606bed2(int y, int second)
{
  const uint data = 0x00230000;
  const uint map = 0x25e48000;
  int block;
  int height;
  if (second == 0) {
    block = G<signed char>(0x060752fc) > 0 ? 0x4e : 0x4f;
    height = 9;
  } else {
    block = 0x53;
    height = 10;
  }
  f_06069414(4, y, 0x25e58000, P<short>(f_06069392(data, block) + 4), 2, 6, 0x50, height);

  const uint row = G<uint>(0x0607576c);
  SatStack frame;
  const Ptr<int> record = frame.alloc<int>(4);
  const Ptr<char> text = frame.alloc<char>(8);
  const int line = y + 2;
  text[0] = G<char>(0x06073ce8);
  if (text[0] == '0') {
    text[0] = ' ';
  }
  text[1] = G<char>(0x06073ce9);
  text[2] = '\0';
  f_0606c122(10, line, text, map, 1);
  for (int k = 0; k < 7; k++) {
    text[k] = G<char>(row + 4 + k);
  }
  text[7] = '\0';
  text[0] = char(text[0] & 0x7f);
  f_0606c122(0x12, line, text, map, 1);
  const uint time = CodeRef{G<uint>(0x060d01e4)}(G<uint>(row));
  f_0606c202(0x22, line, time, 0, map, 1);
  G<int>(0x060757d0) = G<int>(row);
  f_0606c098(0x36, y + 1, G<byte>(row + 0xf) & 0xf, map);
  f_0606c0e0(0x46, line, G<byte>(row + 0xe), map);

  if (G<signed char>(0x060752fc) > 0) {
    f_06069414(0x20, y + 6, map, P<short>(f_06069392(data, 0x7a) + 4), 2, 0, 0xe, 2);
    const Ptr<byte> bytes = Ptr<byte>(record.addr);
    record[0] = G<int>(row);
    for (int k = 0; k < 7; k++) {
      bytes[4 + k] = G<byte>(row + 4 + k);
    }
    bytes[0xc] = G<byte>(row + 0xc);
    bytes[0xd] = G<byte>(row + 0xd);
    bytes[0xe] = G<byte>(row + 0xe);
    bytes[0xf] = G<byte>(row + 0xf) & 0xf;
    f_06070026(record, char(f_06066f2c()));
    f_0606c122(0x32, y + 6, P<char>(0x06007f80), map, 1);
  } else {
    f_06069680(0x20, y + 6, map, 0, 0x38, 2);
  }
}

}  // namespace spe::game
