// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606C000-0x0606CFFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0606c098: a block of the pack 0x00230000's map param_3 + 0x6E (13 x 3 cells, palette = the signed byte at
// 0x06073CF3 + param_3 plus 8) drawn at param_1, param_2 of the map at param_4.
undefined4 f_0606c098(undefined4 param_1, undefined4 param_2, int param_3, undefined4 param_4)
{
  const int palette = int(G<sbyte>(0x06073cf3 + param_3)) + 8;
  const int map = f_06069392(0x00230000, param_3 + 0x6e);
  return (undefined4)f_06069414(int(param_1), int(param_2), int(param_4), P<short>(uint(map + 4)), 2, palette, 13, 3);
}

// 0x0606c0e0: a block of the pack 0x00230000's map param_3 + 0x68 (4 x 2 cells, palette param_3 + 0xE) drawn at
// param_1, param_2 of the map at param_4.
undefined4 f_0606c0e0(undefined4 param_1, undefined4 param_2, int param_3, undefined4 param_4)
{
  const int map = f_06069392(0x00230000, param_3 + 0x68);
  return (undefined4)f_06069414(int(param_1), int(param_2), int(param_4), P<short>(uint(map + 4)), 2, param_3 + 0xe, 4, 2);
}

// 0x0606c122: the text param_3 drawn with the pack 0x00230000's map 0x65 glyphs (2 x 2 cells, 8 bytes each) from
// param_1, param_2 of the map at param_4, palette param_5, two cells per character: digits are glyphs 0-9 ('0' - 0x11 is
// 0x1F, so the glyph index is the character minus 0x11), letters 1-26, '.' 0x1C, ' ' 0; other characters index by
// their code.
void f_0606c122(int param_1, undefined4 param_2, Ptr<char> param_3, undefined4 param_4, undefined4 param_5)
{
  for (; *param_3 != '\0'; param_3 = param_3 + 1) {
    int glyph = (int)*param_3;
    if (glyph >= 0x30 && glyph <= 0x39) {
      glyph -= 0x11;
    } else if (glyph >= 0x41 && glyph <= 0x5a) {
      glyph -= 0x40;
    } else if (glyph == 0x2e) {
      glyph = 0x1c;
    } else if (glyph == 0x20) {
      glyph = 0;
    }
    const int map = f_06069392(0x00230000, 0x65);
    f_06069414(param_1, int(param_2), int(param_4), P<short>(uint(map + glyph * 8 + 4)), 2, int(param_5), 2, 2);
    param_1 += 2;
  }
}

// 0x0606c202: nine glyphs of the pack 0x00230000's map 0x65 at param_1, param_2 of the map param_5 (palette param_6):
// the third is glyph 0x2A and the sixth 0x29 (one cell wide, as separators), the others hex digits of param_3 read
// from bit 4 upwards, four bits a glyph (glyph 0x1F + digit, two cells wide). Returns the x after the last.
int f_0606c202(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4, undefined4 param_5,
               undefined4 param_6)
{
  int shift = 4;
  for (int i = 0; i < 9; i++) {
    int glyph;
    int step;
    if (i == 2) {
      glyph = 0x2a;
      step = 1;
    } else if (i == 5) {
      glyph = 0x29;
      step = 1;
    } else {
      glyph = int(f_06064088(param_3, uint(shift)) & 0xf) + 0x1f;
      shift += 4;
      step = 2;
    }
    const int map = f_06069392(0x00230000, 0x65);
    f_06069414(param_1, int(param_2), int(param_5), P<short>(uint(map + glyph * 8 + 4)), 2, int(param_6), 2, 2);
    param_1 += step;
  }
  return param_1;
}

// 0x0606c294: the records table rows 1..9 (1..4 when the bytes at 0x060752ED / 0x060752EE are 1 / 3) of the 16-byte
// rows at the pointer 0x0607576C, one row every 3 cells from y 0x29 of the map 0x25E50000: the place (two digits from
// the table at 0x06073CE8, a leading '0' as ' '; counted up when the row's time is above the one before, kept in
// 0x060757D0), the 7-character name, the time (through the hook at 0x060D01E4), the class (0x0606C098) and the byte at
// +0xE (0x0606C0E0). r0 at the rts is the last 0x0606C0E0 result.
int f_0606c294()
{
  const uint map = 0x25e50000;
  SatStack frame;
  const Ptr<char> text = frame.alloc<char>(8);
  const int rows = (G<signed char>(0x060752ed) == 1 && G<signed char>(0x060752ee) == 3) ? 5 : 10;
  int y = 0x29;
  int place = 1;
  int result = 0;
  for (int i = 1, offset = 0x10; i < rows; i++, offset += 0x10) {
    const uint row = G<uint>(0x0607576c) + offset;
    if (G<int>(0x060757d0) < G<int>(row)) {
      place++;
    }
    text[0] = G<char>(0x06073ce8 + f_06063b54(10, place));
    if (text[0] == '0') {
      text[0] = ' ';
    }
    text[1] = G<char>(0x06073ce8 + f_06063c38(10, place));
    text[2] = '\0';
    f_0606c122(4, y, text, map, 1);
    for (int k = 0; k < 7; k++) {
      text[k] = G<char>(row + 4 + k);
    }
    text[7] = '\0';
    text[0] = char(text[0] & 0x7f);
    f_0606c122(9, y, text, map, 1);
    const uint time = CodeRef{G<uint>(0x060d01e4)}(G<uint>(row));
    f_0606c202(0x18, y, time, 0, map, 1);
    G<int>(0x060757d0) = G<int>(row);
    f_0606c098(0x2a, y - 1, G<byte>(row + 0xf) & 0xf, map);
    result = int(f_0606c0e0(0x38, y, G<byte>(row + 0xe), map));
    y += 3;
  }
  return result;
}

// 0x0606c3d4: a screen's static art from the packs 0x060C0000 and 0x00230000: a picture of the pack 0x060C0000 (its map
// 0x2C4 bytes in, chosen by the language byte 0x060752FD being 2) and three cells strips (maps 0x52, 0x5F and 0x60 or
// 0x61: 0x60 when param_1 is set), drawn through 0x06069414; the result is that of its last call.
int f_0606c3d4(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const int variant = G<char>(0x060752fd) == 2 ? 1 : 0;
  int block = f_06069392(0x060c0000, variant);
  f_06069414(0, 0, 0x25e58000, P<short>(uint(block + 0x2c4)), 2, 6, 0x58, 0x38);
  block = f_06069392(0x00230000, 0x52);
  f_06069414(4, 0x1c, 0x25e58000, P<short>(uint(block + 4)), 2, 6, 0x50, 0x1a);
  block = f_06069392(0x00230000, 0x5f);
  f_06069414(0x41, 0x22, 0x25e48000, P<short>(uint(block + 4)), 2, 0, 0xf, 0xd);
  f_0606ba70();
  f_0606bed2(0xf, 1);
  if (param_1 == 0) {
    block = f_06069392(0x00230000, 0x61);
    return f_06069414(0xe, 0x22, 0x25e48000, P<short>(uint(block + 4)), 2, 0, 0x22, 0xd);
  }
  block = f_06069392(0x00230000, 0x60);
  return f_06069414(0xe, 0x1f, 0x25e48000, P<short>(uint(block + 4)), 2, 2, 0x20, 7);
}

// 0x0606c4fc: three 0x20 x 3 cell strips (maps at +0x1C4, +0x284, +0x344 of the pack 0x00230000's map 0x60) drawn at
// 0x14,0x28, 0x10,0x2C and 0x10,0x30 of 0x25E48000; all use palette 5 except the strip chosen by the byte 0x060752FE
// (0: the first, 1: the second, else the third), which uses palette 6.
void f_0606c4fc(undefined4, undefined4, undefined4, undefined4)
{
  int pal0 = 5;
  int pal1 = 5;
  int pal2 = 5;
  const sbyte choice = G<sbyte>(0x060752fe);
  if (choice == 0) {
    pal0 = 6;
  } else if (choice == 1) {
    pal1 = 6;
  } else {
    pal2 = 6;
  }
  int map = f_06069392(0x00230000, 0x60);
  f_06069414(0x14, 0x28, 0x25e48000, P<short>(uint(map + 0x1c4)), 2, pal0, 0x20, 3);
  map = f_06069392(0x00230000, 0x60);
  f_06069414(0x10, 0x2c, 0x25e48000, P<short>(uint(map + 0x284)), 2, pal1, 0x20, 3);
  map = f_06069392(0x00230000, 0x60);
  f_06069414(0x10, 0x30, 0x25e48000, P<short>(uint(map + 0x344)), 2, pal2, 0x20, 3);
}

// 0x0606c5c6: a front-end screen's set-up: the scroll screens for layout 1 (0x0606A234), VDP2 VRAM 0x25E00000-3F and
// 0x25E68000-0x25E6FFFF cleared, NETEVT02.MFD loaded (1.BIN's hook at +0x1A4 of the table 0x06002000), palettes 1-3
// of the pack 0x00288000 to colour RAM bank 4 and palette 0 to bank 5 (0x060693F2), the hook 0x06006070(8, 4, 0),
// then the pack's map 4 (+0x584) drawn at 0,0 of 0x25E70000 (0x0606956E).
void f_0606c5c6()
{
  f_0606a234(1);
  for (uint a = 0x25e00000; a < 0x25e00040; a += 4) G<uint>(a) = 0;
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x06073d48);
  for (uint a = 0x25e68000; a < 0x25e70000; a += 4) G<uint>(a) = 0;
  f_060693f2(4, 0, 0x10, f_06069392(0x00288000, 1) + 4);
  f_060693f2(4, 0x10, 0x10, f_06069392(0x00288000, 2) + 4);
  f_060693f2(4, 0x20, 0x10, f_06069392(0x00288000, 3) + 4);
  CodeRef{G<uint>(0x06006070)}(8, 4, 0);
  f_060693f2(5, 0, 0x100, f_06069392(0x00288000, 0) + 4);
  const int map = f_06069392(0x00288000, 4);
  f_0606956e(0, 0, P<undefined>(0x25e70000), P<int>(map + 0x584), 2, 0x50, 0x58, 0x38);
}

// 0x0606c6d4: the pack's map param_1 + 7 (+0x584) drawn at 0,0 of 0x25E50000, a 0x3C x 4 cell block at 0x10,0x31 of
// 0x25E48000 cleared (0x06069756), and for param_1 = 0 the pack's map 0xE drawn at 0x22,0x2D of 0x25E48000.
void f_0606c6d4(int param_1)
{
  const int map = f_06069392(0x00288000, param_1 + 7);
  f_0606956e(0, 0, P<undefined>(0x25e50000), P<int>(map + 0x584), 2, 0x50, 0x58, 0x38);
  f_06069756(0x10, 0x31, 0x25e48000, 0, 0x3c, 4);
  if (param_1 == 0) {
    const int title = f_06069392(0x00288000, 0xe);
    f_0606956e(0x22, 0x2d, P<undefined>(0x25e48000), P<int>(title + 4), 2, 2, 0x14, 4);
  }
}

// 0x0606c74c: a front-end screen's set-up: the scroll screens for layout 0 (0x0606A234), NETEVT04.MFD loaded (hook
// +0x1A4 of 0x06002000), the backdrop and frame of 0x0606C6D4(0), palettes 1-6 of the pack 0x00288000 to colour RAM
// bank 4, the hook 0x06006070(8, 4, 0), palette 0 to bank 5.
void f_0606c74c()
{
  f_0606a234(0);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x06073d58);
  f_0606c6d4(0);
  for (int i = 1; i <= 6; i++) {
    f_060693f2(4, (i - 1) * 0x10, 0x10, f_06069392(0x00288000, i) + 4);
  }
  CodeRef{G<uint>(0x06006070)}(8, 4, 0);
  f_060693f2(5, 0, 0x100, f_06069392(0x00288000, 0) + 4);
}

// 0x0606c848: a moved cursor: when param_1 != param_2, colour RAM bank 5 entry 0xE8 + param_1 gets the colour at
// 0x06063410 and entry 0xE8 + param_2 the one at 0x06063412.
void f_0606c848(int param_1, int param_2)
{
  if (param_1 == param_2) return;
  f_060693f2(5, param_1 + 0xe8, 1, 0x06063410);
  f_060693f2(5, param_2 + 0xe8, 1, 0x06063412);
}

// 0x0606c884: glyph param_1 (3 x 5 cells, 0x3C bytes each) of the pack's map 5 drawn at param_2, param_3 - 4 of
// 0x25E68000.
void f_0606c884(int param_1, int param_2, int param_3)
{
  const int map = f_06069392(0x00288000, 5);
  f_0606956e(param_2, param_3 - 4, P<undefined>(0x25e68000), P<int>(map + param_1 * 0x3c + 4), 2, 0, 3, 5);
}

// 0x0606c8c8: the 0x30 x 3 cell strip at 0x14,0x33 of 0x25E68000: the pack's map 10 when param_1 != 0, else cleared.
void f_0606c8c8(int param_1)
{
  if (param_1 != 0) {
    const int map = f_06069392(0x00288000, 10);
    f_0606956e(0x14, 0x33, P<undefined>(0x25e68000), P<int>(map + 4), 2, 2, 0x30, 3);
  } else {
    f_06069756(0x14, 0x33, 0x25e68000, 0, 0x30, 3);
  }
}

// 0x0606c912: one of two choices (param_1 0: at 0x30, 8 cells wide; 1: at 0x3E, 6 wide) drawn in 0x25E68000 from the
// pack's map param_1 * 2 + 6 + lit; param_2 != 0 asks for the lit one, which blinks (off for 9 of every 30 passes of
// the count 0x060757D4) and redraws the strip of 0x0606C8C8.
void f_0606c912(int param_1, int param_2)
{
  G<uint>(0x060757d4) = G<uint>(0x060757d4) + 1;
  if (param_2 != 0) {
    if (f_06063c74(30, G<uint>(0x060757d4)) > 20) param_2 = 0;
    f_0606c8c8(param_1 != 0 ? 1 : 0);
  }
  // The SH-2 code sets x and width for param_1 0 and 1 only (callers pass no other value).
  int x = 0x3e;
  int width = 6;
  if (param_1 == 0) {
    x = 0x30;
    width = 8;
  }
  const int map = f_06069392(0x00288000, param_1 * 2 + param_2 + 6);
  f_0606956e(x, 0x2d, P<undefined>(0x25e68000), P<int>(map + 4), 2, 1, width, 5);
}

// 0x0606c9cc: the 0x38 x 4 cell block at 0x10,0x31 of 0x25E48000 cleared, then the pack's map 0x3D drawn at 0x14,0x31.
void f_0606c9cc()
{
  f_06069756(0x10, 0x31, 0x25e48000, 0, 0x38, 4);
  const int map = f_06069392(0x00288000, 0x3d);
  f_0606956e(0x14, 0x31, P<undefined>(0x25e48000), P<int>(map + 4), 2, 3, 0x19, 4);
}

// 0x0606ca10: one of two choices (param_1 0: at 0x34, 7 cells wide; 1: at 0x3F, 5 wide) drawn in 0x25E48000 from the
// pack's map param_1 * 2 + 0x3E + dim, palette 4 + dim; param_2 != 0 lights it (dim = 0) except for 9 of every 30
// passes of the count 0x060757D8.
void f_0606ca10(int param_1, int param_2)
{
  G<uint>(0x060757d8) = G<uint>(0x060757d8) + 1;
  // The SH-2 code sets x and width for param_1 0 and 1 only (callers pass no other value).
  int x = 0x3f;
  int width = 5;
  if (param_1 == 0) {
    x = 0x34;
    width = 7;
  }
  int dim = 1;
  if (param_2 != 0 && f_06063c74(30, G<uint>(0x060757d8)) <= 20) dim = 0;
  const int map = f_06069392(0x00288000, param_1 * 2 + dim + 0x3e);
  f_0606956e(x, 0x31, P<undefined>(0x25e48000), P<int>(map + 4), 2, dim + 4, width, 4);
}

// 0x0606ca8e: two marks (the pack's maps 10/11 at 0x1D,0x2D and 12/13 at 0x36,0x2D of 0x25E48000) switching every
// 15 passes of the count 0x060757DC, and the pack's map 9 at 0x10,0x31 shown for 40 of every 60 passes, that
// 0x38 x 4 block cleared for the other 20.
void f_0606ca8e()
{
  const uint count = G<uint>(0x060757dc) + 1;
  G<uint>(0x060757dc) = count;
  const int phase = f_06063c74(30, count) >= 15 ? 1 : 0;
  f_0606956e(0x1d, 0x2d, P<undefined>(0x25e48000), P<int>(f_06069392(0x00288000, phase + 10) + 4), 2, 1, 5, 4);
  f_0606956e(0x36, 0x2d, P<undefined>(0x25e48000), P<int>(f_06069392(0x00288000, phase + 12) + 4), 2, 1, 5, 4);
  if (f_06063c74(60, G<uint>(0x060757dc)) < 40) {
    const int map = f_06069392(0x00288000, 9);
    f_0606956e(0x10, 0x31, P<undefined>(0x25e48000), P<int>(map + 4), 2, 0, 0x38, 4);
  } else {
    f_06069756(0x10, 0x31, 0x25e48000, 0, 0x38, 4);
  }
}

// 0x0606cb64: when the choice moved (param_1 != param_2) to one below 0x2E, the pack's map param_2 + 0xF drawn at
// 0x22,0x2D of 0x25E48000.
void f_0606cb64(int param_1, int param_2)
{
  if (param_1 == param_2 || param_2 >= 0x2e) return;
  const int map = f_06069392(0x00288000, param_2 + 0xf);
  f_0606956e(0x22, 0x2d, P<undefined>(0x25e48000), P<int>(map + 4), 2, 2, 0x14, 4);
}

// 0x0606cba2: a screen's set-up for the level param_1 (0-6; others do nothing) from the signed byte 0x06004E68
// (level): level - 8 (cases 0, 4), level - 0x14 (1, 5) or level - 0xB (2, 6) picks a picture row (0-4) and, when
// negative, 24 is added to the value shown; case 2/6 then goes on with param_1 + 1. The scroll screens for layout 0
// (0x0606A234), the hook +0x1A4 of 0x06002000 with 0x06063414 + param_1 * 12, palettes 0, 2 and 4 of the pack 0x00288000,
// the hook 0x06006070(8, 4, 0), the pack's map 1 (+0x584) at 0,0 of 0x25E50000, the row of map 3 at 0x1A,0x2D of
// 0x25E48000 and the two digits (tens, ones) of the value from map 5 at 0x2F and 0x32.
void f_0606cba2(uint param_1)
{
  if (param_1 >= 7) return;
  int value = G<sbyte>(0x06004e68);
  int row;
  switch (param_1) {
  case 0:
  case 4:
    value -= 8;
    if (value < 0) {
      value += 24;
      row = 1;
    } else {
      row = 2;
    }
    break;
  case 1:
  case 5:
    value -= 0x14;
    if (value < 0) {
      value += 24;
      row = 0;
    } else {
      row = 1;
    }
    break;
  case 2:
  case 6:
    value -= 0xb;
    if (value < 0) {
      param_1++;
      value += 24;
      row = 3;
    } else {
      row = 4;
    }
    break;
  default:
    return;
  }
  f_0606a234(0);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(uint(0x06063414 + int(int8_t(param_1 * 12))));
  f_060693f2(5, 0, 0x100, f_06069392(0x00288000, 0) + 4);
  CodeRef{G<uint>(0x06006070)}(8, 4, 0);
  f_060693f2(4, 0, 0x10, f_06069392(0x00288000, 2) + 4);
  f_060693f2(4, 0x10, 0x10, f_06069392(0x00288000, 4) + 4);
  f_0606956e(0, 0, P<undefined>(0x25e50000), P<int>(f_06069392(0x00288000, 1) + 0x584), 2, 0x50, 0x58, 0x38);
  f_0606956e(0x1a, 0x2d, P<undefined>(0x25e48000), P<int>(f_06069392(0x00288000, 3) + row * 0x80 + 4), 2, 0, 8, 4);
  int map = f_06069392(0x00288000, 5);
  f_0606956e(0x2f, 0x2d, P<undefined>(0x25e48000), P<int>(map + f_06063b54(10, value) * 0x30 + 4), 2, 1, 3, 4);
  map = f_06069392(0x00288000, 5);
  f_0606956e(0x32, 0x2d, P<undefined>(0x25e48000), P<int>(map + f_06063c38(10, value) * 0x30 + 4), 2, 1, 3, 4);
}

// 0x0606cdc0 (from the disassembly): nothing (rts).
void f_0606cdc0() {}

// 0x0606cdc4 (from the disassembly): returns 1.
undefined4 f_0606cdc4()
{
  return 1;
}

// 0x0606cdc8: the front end's state: the handler the entry calls every pass (0x06075804).
void f_0606cdc8(undefined4 param_1)
{
  G<undefined4>(0x06075804) = param_1;
}

// 0x0606cdce: TITLEUSA's entry (the word at 0x06063000; 1.BIN's scene 0 step 1 jumps to it every pass; from the
// disassembly). The first time (0x06063474 clear) the front end's state starts at 0x0606CF72. Every pass: the pass
// count 0x06075290 counted, 0x06006778 set, and the state handler (0x06075804) called; with no state left, the scene
// word goes on and the step and the first-time flag are cleared. Then the mode word 0x060757E4:
// 0: unless the first-run screens run (0x060757EC = 1), the Start button (0x0606CF2A) takes the front end to mode 1
//    through 1.BIN's hooks 0x06006074(0) and 0x06069818(1, 0) (0x06006618 = 1);
// 1: the demo's set-up (0x0600672A = 4, 0x06006654 = 0x06006734 = 0x257, 0x06006738 = 0, hooks 0x06006084 and
//    0x06006078(0x43)), the screen table's state 0x060630BC = 0, the state 0x0606D502, mode 2;
// 2: the first-run screens (0x06064694) until they end: mode 0, 0x06006648 and 0x06006618 cleared, the title state
//    (0x0606D06C), and back without 0x0606CF4E.
// Except that last case, it ends with 0x0606CF4E.
void f_0606cdce()
{
  if (G<int>(0x06063474) == 0) {
    f_060646fa();
    G<uint>(0x06075804) = 0x0606cf72;
    G<int>(0x06063474) = G<int>(0x06063474) + 1;
  }
  if (rate::full()) G<int>(0x06075290) = G<int>(0x06075290) + 1;  // (the pulse counts per tick, game/rate.h)
  G<int>(0x06006778) = 1;
  const uint state = G<uint>(0x06075804);
  if (state != 0) {
    call(state);
  } else {
    G<int>(0x06006200) = G<int>(0x06006200) + 1;
    G<int>(0x06006204) = 0;
    G<int>(0x06063474) = 0;
  }
  switch (G<int>(0x060757e4)) {
  case 0:
    if (G<int>(0x060757ec) == 1) break;
    if (f_0606cf2a() == 0) break;
    CodeRef{G<uint>(0x06006074)}(0);
    f_06069818(1, 0);
    G<int>(0x060757e4) = 1;
    G<int>(0x06006618) = 1;
    break;
  case 1:
    G<byte>(0x0600672a) = 4;
    G<int>(0x06006654) = 0x257;
    G<int>(0x06006734) = G<int>(0x06006654);
    G<int>(0x06006738) = 0;
    CodeRef{G<uint>(0x06006084)}();
    CodeRef{G<uint>(0x06006078)}(0x43);
    f_0606cdc0();
    G<int>(0x060757e4) = G<int>(0x060757e4) + 1;
    G<int>(0x060630bc) = 0;
    f_0606cdc8(0x0606d502);
    break;
  case 2:
    if (f_06064694() == 0) return;
    G<int>(0x060757e4) = 0;
    G<int>(0x06006648) = 0;
    G<int>(0x06006618) = 0;
    f_0606cdc8(0x0606d06c);
    return;
  default:
    break;
  }
  f_0606cf4e();
}

// 0x0606cf16 (from the disassembly): 1 when the byte 0x0600672B equals param_1.
undefined4 f_0606cf16(uint param_1)
{
  return G<byte>(0x0600672b) == (param_1 & 0xff) ? 1 : 0;
}

// 0x0606cf2a (from the disassembly): Start (0x0800) in player 1's new presses (0x06006614): mode 1 (0x060757E4) and
// 1, else 0.
undefined4 f_0606cf2a()
{
  if ((G<ushort>(0x06006614) & 0x800) != 0) {
    G<int>(0x060757e4) = 1;
    return 1;
  }
  return 0;
}

// 0x0606cf46: 0x060757E8 cleared.
void f_0606cf46()
{
  G<int>(0x060757e8) = 0;
}

// 0x0606cf4e (from the disassembly): while 0x060757E8 is set, 0x060757FC follows bit 0 of 0x060757F8.
void f_0606cf4e()
{
  if (G<int>(0x060757e8) != 0) G<int>(0x060757fc) = G<int>(0x060757f8) & 1;
}

// 0x0606cf72 (state; from the disassembly): the front end's first state: 0x06006618 and 0x0600672C cleared,
// 0x0600672A = 2, 1.BIN's hooks 0x06006000 and 0x06006084, 0x060757E8 set then cleared (0x0606CF46) around them,
// the task lists reset (hook 0x06006088), the front end's words 0x060757E4-0x060757FC and 0x06006658 cleared; then
// the set-up state 0x0606D01C.
void f_0606cf72()
{
  G<int>(0x06006618) = 0;
  G<byte>(0x0600672a) = 2;
  G<int>(0x0600672c) = 0;
  G<int>(0x060757e8) = 1;
  CodeRef{G<uint>(0x06006000)}();
  CodeRef{G<uint>(0x06006084)}();
  f_0606cf46();
  CodeRef{G<uint>(0x06006088)}();
  G<int>(0x060757e4) = 0;
  G<int>(0x060757f8) = 0;
  G<int>(0x060757fc) = 0;
  G<int>(0x060757f0) = 0;
  G<int>(0x060757f4) = 0;
  G<int>(0x060757ec) = 0;
  G<int>(0x06006658) = 0;
  f_0606cdc8(0x0606d01c);
}

}  // namespace spe::game
