// Ported from the decompiled main program (docs/porting.md): functions at 0x0602C000-0x0602CFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0602c0c0: draw the whole result row block: the slot-0 time, the lap/car numbers, the six slots, the sprite number
// and bump the frame counter at 0x06006488
void f_0602c0c0()
{
  if (G<int>(0x060065c4) != 3) {
    f_0602c1ac(0x43, (int)G<char>(G<uint>(0x06046034) + G<uint>(0x06006410)), G<undefined4>(0x06006428), 0xd);
  }
  f_0602c450();
  if (G<int>(0x060065c4) == 0 && G<char>(0x06004e39) != 7 && G<char>(0x06004e39) != 4 &&
      G<char>(0x06004e39) != 6) {
    int v = G<int>(0x06006410);
    if (v == 7) {
      v = 4;
    }
    if (G<char>(0x06004e39) == 5) {
      f_0602db30(4, 1, 6, f_0601f6a2());
    }
    else {
      f_0602db30(4, 1, 6, v);
    }
  }
  if (G<int>(0x06006228) < 0xb) {
    f_0602db30(0x4a, 0x12, 7, G<int>(0x06006418));
  }
  f_0602c60c();
  if (G<int>(0x06006410) == 0) {
    f_0602c370(6, 5);
  }
  f_0602c9e8();
  G<int>(0x06006488) = G<int>(0x06006488) + 1;
}

// 0x0602c1ac: draw the BCD time param_3 (digits from bit 4 up, the tens of minutes only when nonzero, separators 10
// and 11) in font param_4 at (param_1, param_2) with 0x0602db30; returns the x after it
int f_0602c1ac(int param_1, undefined4 param_2, uint param_3, int param_4)
{
  const int w = G<sbyte>(G<uint>(0x06046044) + param_4 * 4);
  const int y = (int)param_2;
  if (((param_3 >> 4) & 0xf) != 0) {
    f_0602db30((undefined2)param_1, y, param_4, (int)((param_3 >> 4) & 0xf));
  }
  int x = param_1 + w;
  f_0602db30((undefined2)x, y, param_4, (int)((param_3 >> 8) & 0xf));
  x += w;
  f_0602db30((undefined2)x, y, param_4, 10);
  x += 2;
  f_0602db30((undefined2)x, y, param_4, (int)((param_3 >> 0xc) & 0xf));
  x += w;
  f_0602db30((undefined2)x, y, param_4, (int)((param_3 >> 0x10) & 0xf));
  x += w;
  f_0602db30((undefined2)x, y, param_4, 0xb);
  x += 2;
  f_0602db30((undefined2)x, y, param_4, (int)((param_3 >> 0x14) & 0xf));
  x += w;
  f_0602db30((undefined2)x, y, param_4, (int)((param_3 >> 0x18) & 0xf));
  x += w;
  f_0602db30((undefined2)x, y, param_4, (int)(param_3 >> 0x1c));
  return x + w;
}

// 0x0602c292: draw the BCD time param_3 in font param_4 at (param_1, param_2) with 0x0602db30, always showing the tens
// of minutes (the separator step is 1, unlike 0x0602c1ac); returns the x after it
int f_0602c292(int param_1, undefined4 param_2, uint param_3, int param_4)
{
  const int w = G<sbyte>(G<uint>(0x06046044) + param_4 * 4);
  const int y = (int)param_2;
  f_0602db30(param_1, y, param_4, (int)((param_3 >> 4) & 0xf));
  f_0602db30(param_1 + w, y, param_4, (int)((param_3 >> 8) & 0xf));
  int x = param_1 + w + w;
  f_0602db30(x, y, param_4, 10);
  x += 1;
  f_0602db30(x, y, param_4, (int)((param_3 >> 0xc) & 0xf));
  x += w;
  f_0602db30(x, y, param_4, (int)((param_3 >> 0x10) & 0xf));
  x += w;
  f_0602db30(x, y, param_4, 0xb);
  x += 1;
  f_0602db30(x, y, param_4, (int)((param_3 >> 0x14) & 0xf));
  x += w;
  f_0602db30(x, y, param_4, (int)((param_3 >> 0x18) & 0xf));
  x += w;
  f_0602db30(x, y, param_4, (int)(param_3 >> 0x1c));
  return x + w;
}

// 0x0602c370: draw the two time separators (glyph 10 at +0x14, glyph 11 at +0x2b) in font 11 with 0x0602dc00
void f_0602c370(int param_1, undefined4 param_2)
{
  f_0602dc00((undefined2)(param_1 + 0x14), (int)param_2, 0xb, 10);
  f_0602dc00((undefined2)(param_1 + 0x2b), (int)param_2, 0xb, 0xb);
}

// 0x0602c396: draw the BCD time param_3 digit by digit in font 11 with 0x0602dc00 (fixed offsets from param_1);
// returns the x after it
int f_0602c396(int param_1, undefined4 param_2, uint param_3)
{
  const int y = (int)param_2;
  f_0602dc00((undefined2)param_1, y, 0xb, (int)((param_3 >> 4) & 0xf));
  f_0602dc00((undefined2)(param_1 + 10), y, 0xb, (int)((param_3 >> 8) & 0xf));
  f_0602dc00((undefined2)(param_1 + 0x17), y, 0xb, (int)((param_3 >> 0xc) & 0xf));
  f_0602dc00((undefined2)(param_1 + 0x21), y, 0xb, (int)((param_3 >> 0x10) & 0xf));
  f_0602dc00((undefined2)(param_1 + 0x2f), y, 0xb, (int)((param_3 >> 0x14) & 0xf));
  f_0602dc00((undefined2)(param_1 + 0x39), y, 0xb, (int)((param_3 >> 0x18) & 0xf));
  f_0602dc00((undefined2)(param_1 + 0x43), y, 0xb, (int)(param_3 >> 0x1c));
  return param_1 + 0x4d;
}

// 0x0602c450: draw glyph 0 for each of the six slots i (0..5) at the position the current layout's table gives,
// when the table's flag byte for the slot is zero (tables differ for 2-player, mode 8, mode 5, scene 0 and the
// other cases); returns the last flag or draw result
int f_0602c450()
{
  int result = 0;
  for (int i = 0; i < 6; i++) {
    const int s3 = (sbyte)(i * 3);
    if (G<int>(0x06006948) == 1) {
      result = G<sbyte>(0x0603e876 + s3);
      if (result == 0) {
        result = f_0602db30(G<sbyte>(0x0603e874 + s3), G<sbyte>(0x0603e875 + s3), i, 0);
      }
    }
    else if (G<char>(0x06004e39) == 8) {
      result = G<sbyte>(0x0603e864 + s3);
      if (result == 0) {
        result = f_0602db30(G<sbyte>(0x0603e862 + s3), G<sbyte>(0x0603e863 + s3), i, 0);
      }
    }
    else if (G<char>(0x06004e39) == 5) {
      const int s12 = (sbyte)(i * 12);
      result = G<int>(0x0603e8c4 + s12);
      if (result == 0) {
        result = f_0602db30(G<int>(0x0603e8bc + s12), G<int>(0x0603e8c0 + s12), i, 0);
      }
    }
    else if (G<int>(0x06006410) == 0) {
      result = G<sbyte>(0x0603e89a + s3);
      if (result == 0) {
        result = f_0602db30(G<sbyte>(0x0603e898 + s3), G<sbyte>(0x0603e899 + s3), i, 0);
      }
    }
    else if (G<int>(0x060065c4) == 1) {
      result = G<sbyte>(0x0603e8ac + s3);
      if ((result == 0) && ((G<char>(0x060460b0) != 1 || (result = 1, i != 0)))) {
        result = f_0602db30(G<sbyte>(0x0603e8aa + s3), G<sbyte>(0x0603e8ab + s3), i, 0);
      }
    }
    else if (G<int>(0x060065c4) == 3) {
      result = G<sbyte>(0x0603e852 + s3);
      if (result == 0) {
        result = f_0602db30(G<sbyte>(0x0603e886 + s3), G<sbyte>(0x0603e887 + s3), i, 0);
      }
    }
    else {
      result = G<sbyte>(0x0603e888 + s3);
      if (result == 0) {
        result = f_0602db30(G<sbyte>(0x0603e886 + s3), G<sbyte>(0x0603e887 + s3), i, 0);
      }
    }
  }
  return result;
}

// 0x0602c60c: draw the rank rows 0..min(0x06006434, 4) (when 0x06006410 is nonzero) and then the bottom rows for the
// current entry count
void f_0602c60c()
{
  if (G<int>(0x06006410) != 0) {
    int last = G<int>(0x06006434);
    if (4 < last) {
      last = 4;
    }
    for (int i = 0; i <= last; i++) {
      f_0602c76c(i, i, 1);
    }
  }
  if (G<int>(0x06006410) != 0) {
    int n = G<int>(0x06006430);
    if (G<char>(0x060460b0) == 0 && G<int>(0x06006434) < G<int>(0x06006430)) {
      n = G<int>(0x06006434);
    }
    if (0x13 < n) {
      n = 0x13;
    }
    const int rows = (4 < n) ? 4 : n;
    f_0602c694(rows, n);
    f_0602c6dc(rows, n);
  }
}

// 0x0602c694: draw the highlighted row param_1 (entry param_2): its time (font by the frame counter bit) and number
void f_0602c694(int param_1, int param_2)
{
  const bool bVar1 = 7 < (G<uint>(0x060425d4) & 0xf);
  const undefined4 font = bVar1 ? G<undefined4>(0x06046058) : G<undefined4>(0x0604605c);
  f_0602c292(8, param_1 * 2 + (int)G<char>(0x060460b1), G<uint>(0x06006438 + (uint)param_2 * 4), (int)font);
  f_0602c76c(param_2, param_1, bVar1);
}

// 0x0602c6dc: draw the rows 0..param_1-1 above the highlighted one (entries shifted when param_2 is past 4)
void f_0602c6dc(int param_1, int param_2)
{
  for (int i = 0; i < param_1; i++) {
    int entry = i;
    if (4 < param_2) {
      entry = param_2 + i - 4;
    }
    f_0602c292(8, i * 2 + (int)G<char>(0x060460b1), G<uint>(0x06006438 + (uint)entry * 4), (int)G<undefined4>(0x06046058));
    f_0602c76c(entry, i, 1);
  }
}

// 0x0602c76c: draw the two digits of param_1 + 1 (tens, ones) and a blank at columns 2, 4, 6 of row param_2 * 2 (plus
// the row offset byte at 0x060460b1); param_3 picks the font, 0x060460b0 == 1 blanks both digits
void f_0602c76c(int param_1, int param_2, int param_3)
{
  const int tens = f_06018d60(10, param_1 + 1);
  const int ones = f_06018e44(10, param_1 + 1);
  int font = G<int>(0x06046058);
  if (param_3 == 0) {
    font = G<int>(0x0604605c);
  }
  const int tens_glyph = (param_1 < 9) ? 0xc : tens;
  const int y = param_2 * 2 + G<char>(0x060460b1);
  if (G<char>(0x060460b0) == 1) {
    f_0602db30(2, y, font, 0xc);
    f_0602db30(4, y, font, 0xc);
  }
  else {
    f_0602db30(2, y, font, tens_glyph);
    f_0602db30(4, y, G<int>(0x0604605c), ones);
  }
  f_0602db30(6, y, font, 0xc);
}

// 0x0602c818 (no Ghidra function: a handler 0x0602C954 stores at 0x06046028 when 0x06006948 is 1; from the
// disassembly): the text 0x0602DB30(0, 14, 89, 0), a jump.
undefined4 f_0602c818()
{
  return f_0602db30(0, 14, 89, 0);
}

// 0x0602c824: empty handler
void f_0602c824()
{
}

// 0x0602c848: draw the three decimal digits of the value from 0x0601f6e4 at x 0x24, 0x28, 0x2c in font 9
void f_0602c848()
{
  const int value = (int)f_0601f6e4();
  const int y = G<sbyte>(0x0603e838 + G<int>(0x06006410));
  const int hundreds = f_06018d60(100, value);
  const int rest = value - hundreds * 100;
  const int tens = f_06018d60(10, rest);
  f_0602db30(0x24, y, 9, hundreds);
  f_0602db30(0x28, y, 9, tens);
  f_0602db30(0x2c, y, 9, rest - tens * 10);
}

// 0x0602c8c8: draw a signed time difference from 0x0602a184: with a result below 8 (or 1) clear the area with
// 0x0602a682, else a sign glyph (14 for negative, 13 for positive) and the converted magnitude as a BCD time
undefined4 f_0602c8c8()
{
  SatStack frame;
  const Ptr<int> diff = frame.alloc<int>(1);
  const uint r = (uint)f_0602a184(0, as<Ptr<undefined4>>(diff));
  undefined4 result = 0;
  if (r != 0) {
    if (((r & 0xf) < 8) || (r == 1)) {
      f_0602a682(0x1e, 9, 0x25e40000, 0x1c, 2);
      return result;
    }
    int d = *diff;
    if (d < 0) {
      f_0602db30(0x1e, 9, 0x22, 0xe);
    }
    else if (0 < d) {
      f_0602db30(0x1e, 9, 0x22, 0xd);
    }
    if (d < 0) {
      d = -d;
    }
    const uint bcd = call(G<uint>(0x060d01e4), (uint)d);
    result = f_0602c1ac(0x21, 9, bcd, 0x22);
  }
  return result;
}

// 0x0602c954: choose the two draw routines for the current mode: the one at 0x06046028 (by mode 0x06004e39, split
// screen or 0x060065c4) and the one at 0x0604602c (0x0602cd1a before the last stage 0x06006228 reaches 0xb)
void f_0602c954()
{
  const uint mode = G<byte>(0x06004e39);
  if (G<int>(0x06006948) == 1) {
    G<uint>(0x06046028) = 0x0602c818;
  }
  else if (mode == 5) {
    G<uint>(0x06046028) = 0x0602c848;
  }
  else if (mode == 2 || mode == 8) {
    G<uint>(0x06046028) = 0x0602c8c8;
  }
  else if (G<int>(0x060065c4) == 1) {
    G<uint>(0x06046028) = 0x0602c824;
  }
  else {
    G<uint>(0x06046028) = 0x0602ce7e;
  }
  if (G<int>(0x06006228) < 0xb) {
    G<uint>(0x0604602c) = 0x0602cd1a;
  }
  else {
    G<uint>(0x0604602c) = 0x0602ce5c;
  }
}

// 0x0602c9e8: run the two chosen draw routines with the page number, the extra number and the follow-ups
void f_0602c9e8()
{
  G<uint>(0x06006414) = G<uint>(0x06006414) & 7;
  G<byte>(0x0604607e) = 0;
  CodeRef{G<uint>(0x0604602c)}();
  if (G<int>(0x06006410) != 0 && G<int>(0x06006948) == 0 && G<int>(0x060065c4) != 1) {
    f_0602db30(0x41, 1, 0xe, (int)G<uint>(0x06006414));
  }
  CodeRef{G<uint>(0x06046028)}();
  f_0602cf5a();
  G<byte>(0x0604607e) = 1;
  f_0602d058();
  f_0602ca94();
  if (G<int>(0x06006660) == 1) {
    G<int>(0x06006488) = G<int>(0x06006488) + 1;
  }
}

// 0x0602ca94: for the last stage (state 0x06006b58 low byte 2, or 0x06006228 = 0xb) draw glyph 0x59 / 0x5a at (0, 0x17):
// with 0x0602dc68 in the first half of the 16-field blink cycle, else with 0x0602db30; otherwise return 0x06006228
int f_0602ca94()
{
  const uint st = G<uint>(0x06006b58) & 0xff;
  if (st != 2 && G<int>(0x06006228) != 0xb) {
    return G<int>(0x06006228);
  }
  const int glyph = (st == 2) ? 0x59 : 0x5a;
  if ((G<uint>(0x060425d4) & 0xf) < 8) {
    return (int)f_0602dc68(0, 0x17, glyph);
  }
  return (int)f_0602db30(0, 0x17, glyph, 0);
}

// 0x0602cc1a: copy a w x h block of cells of the picture param_3 (frame param_4) to the map at (param_1, param_2),
// adding the palette bits and the 2-cell offset
void f_0602cc1a(int param_1, int param_2, int param_3, int param_4)
{
  const int stride = (G<int>(0x06006948) == 0) ? 0x1a : 0x13;
  uint dst = 0x0606e000u + (uint)(param_2 * stride * 2 + param_1 * 2);  // the map buffer itself, not its first word
  const uint info = G<uint>(0x06046044) + (uint)(param_3 * 4);
  const int w = G<sbyte>(info);
  const int h = G<sbyte>(info + 1);
  const short pal = G<short>(info + 2);
  // (the pictures' file at 0x060C0000: offsets from 0x060C0004)
  uint src = 0x060c0004u + (uint)G<int>(0x060c0000 + (param_3 + 1) * 4) + (uint)(param_4 * w * h * 2);
  for (int row = 0; row < h; row++) {
    uint d = dst;
    for (int col = 0; col < w; col++) {
      G<short>(d) = (short)(G<short>(src) + pal * 0x1000 + 2);
      d += 2;
      src += 2;
    }
    dst += (uint)(stride * 2);
  }
}

// 0x0602ccae: clear a w x h block of cells at (param_1, param_2) of the map, size from picture param_3
void f_0602ccae(int param_1, int param_2, int param_3)
{
  const int stride = (G<int>(0x06006948) == 0) ? 0x1a : 0x13;
  uint dst = 0x0606e000u + (uint)(param_2 * stride * 2 + param_1 * 2);  // the map buffer itself, not its first word
  const uint info = G<uint>(0x06046044) + (uint)(param_3 * 4);
  const int w = G<sbyte>(info);
  const int h = G<sbyte>(info + 1);
  for (int row = 0; row < h; row++) {
    for (int col = 0; col < w; col++) {
      G<short>(dst + (uint)(col * 2)) = 0;
    }
    dst += (uint)(stride * 2);
  }
}

// 0x0602cada: copy the cell block at 0x0606e000 into the NBG0 map, once (one screen) or twice (2-player, 0x06006948)
// with each layout's position and size
void f_0602cada()
{
  int count;
  int x_left;   // first-half column
  int row;
  int stride;   // source width in cells
  int rows;
  int width_right;
  int x_right;  // second-half column
  int src_skip;
  if (G<int>(0x06006948) == 0) {
    count = 1;
    x_left = 0x3d;
    row = 0x15;
    stride = 0x1a;
    rows = 6;
    width_right = 0x17;
    x_right = 0;
    src_skip = 3;
  }
  else {
    count = 2;
    x_left = 0x43;
    row = 8;
    stride = 0x13;
    rows = 5;
    width_right = 0x13;
    x_right = 3;
    src_skip = 0;
  }
  uint src = 0x0606e000;
  uint dst_right = 0x25e40000 + x_right * 2 + row * 0x80 + 0x2000;
  uint dst_left = 0x25e40000 + x_left * 2 + row * 0x80;
  for (int n = 0; n < count; n++) {
    if (G<int>(0x06006948) == 0) {
      uint s_row = src;
      uint d_row = dst_left;
      for (int r = 0; r < rows; r++) {
        if (0 < 0x40 - x_left) {
          uint s = s_row;
          uint d = d_row;
          int i = 0;
          do {
            i++;
            G<undefined2>(d) = G<undefined2>(s);
            s += 2;
            d += 2;
          } while (i < 0x40 - x_left);
        }
        d_row += 0x80;
        s_row += stride * 2;
      }
    }
    uint s_row = src + src_skip * 2;
    uint d_row = dst_right;
    for (int r = 0; r < rows; r++) {
      if (width_right != 0) {
        uint s = s_row;
        uint d = d_row;
        int i = 0;
        do {
          i++;
          G<undefined2>(d) = G<undefined2>(s);
          s += 2;
          d += 2;
        } while (i < width_right);
      }
      d_row += 0x80;
      s_row += stride * 2;
    }
    src += stride * rows * 2;
    dst_right += 0x700;
    dst_left += 0x700;
  }
}

// 0x0602cd1a: draw the frame for the stage: the 0x2a block, the star/rank cells for the count at 0x0603e7c0 (indexed by
// 0x0600642c / 100, 0..0x77), picture 8, the number and the marker
void f_0602cd1a()
{
  int idx = f_06018d60(100, G<int>(0x0600642c));
  if (idx < 0) {
    idx = 0;
  }
  if (0x77 < idx) {
    idx = 0x77;
  }
  f_0602cc1a(0, 0, 0x2a, 0);
  const int v = G<sbyte>(0x0603e7c0 + (uint)idx);
  if (v >= 0x1b) {
    f_0602cc1a(2, 2, 0x39, 0);
    f_0602cc1a(6, 1, 0x40, 0);
    f_0602cc1a(0xb, 1, 0x44, 0);
    f_0602cc1a(0xf, 1, v + 0x2a, 0);
  }
  else if (v >= 0x17) {
    f_0602cc1a(2, 2, 0x39, 0);
    f_0602cc1a(6, 1, 0x40, 0);
    f_0602cc1a(0xb, 1, v + 0x2a, 0);
  }
  else if (v >= 0x10) {
    f_0602cc1a(2, 2, 0x39, 0);
    f_0602cc1a(6, 1, v + 0x2a, 0);
  }
  else if (0 < v) {
    f_0602cc1a(2, 2, v + 0x2a, 0);
  }
  f_0602cc1a(0x12, 4, 8, G<int>(0x0600648c));
  f_0602db30(0x4f, 0x12, 7, (int)((G<uint>(0x0600641c) + 1 & 7) + 1));
  f_0602cc1a(G<char>(0x0603e895) - 0x3d, G<char>(0x0603e896) - 0x15, 5, 0);
}

// 0x0602ce44: clear the 0x2a-sized block at (0, 0) and draw picture 8 at (0x12, 4) for the frame in 0x0600648c
void f_0602ce44()
{
  f_0602ccae(0, 0, 0x2a);
  f_0602cc1a(0x12, 4, 8, G<int>(0x0600648c));
}

// 0x0602ce5c: draw the picture-8 frame and the marker cell (offset 0x42 rather than 0x3d)
void f_0602ce5c()
{
  f_0602ce44();
  f_0602cc1a(G<char>(0x0603e895) - 0x42, G<char>(0x0603e896) - 0x15, 5, 0);
}

// 0x0602ce7e: draw the countdown at 0x06006420 as two digits (tens of the value / 30, ones; 0 when not positive, 9 9
// from 3000 on) at x 0x28 and 0x2c, and the sprite set for it (0x060414f0 until 0xb4, else 0x060414d0); a sound cue
// (0x0602580e) at 59, 89, 119, 149 and 179
void f_0602ce7e()
{
  const int count = G<int>(0x06006420);
  uint tens;
  uint ones;
  if (count < 1) {
    tens = 0;
    ones = 0;
  }
  else if (count < 3000) {
    const int seconds = f_06018d60(30, count);
    tens = (uint)f_06018d60(10, seconds) & 0xf;
    ones = (uint)f_06018e44(10, seconds) & 0xf;
  }
  else {
    tens = 9;
    ones = 9;
  }
  uint sprites;
  if (count < 0xb4) {
    sprites = 0x060414f0;
    if (count == 0x3b || count == 0x59 || count == 0x77 || count == 0x95 || count == 0xb3) {
      f_0602580e();
    }
  }
  else {
    sprites = 0x060414d0;
  }
  f_0603aa30(0x7a0, 0x10, sprites);
  const int y = G<sbyte>(0x0603e838 + G<int>(0x06006410));
  f_0602db30(0x28, y, 9, (int)tens);
  f_0602db30(0x2c, y, 9, (int)ones);
}

// 0x0602cf5a: call 0x0602cf60 with (0, 10)
void f_0602cf5a()
{
  f_0602cf60(0, 10);
}

// 0x0602cf60: draw the three decimal digits (hundreds, tens, ones; 0 0 0 below 1, 9 9 9 from 999) of the value of
// entry param_1 at 0x06006424 as picture param_2, at row 4 (entry 0) or 9 (others)
void f_0602cf60(int param_1, undefined4 param_2)
{
  const int row = ((param_1 == 0) ? 0 : 5) + 4;
  int x;
  int step;
  if (G<int>(0x06006948) == 0) {
    x = 9;
    step = 3;
  }
  else {
    x = 6;
    step = 2;
  }
  const int value = G<int>(0x06006424 + (uint)(param_1 * 0x80));
  uint hundreds;
  uint tens;
  uint ones;
  if (value < 1) {
    hundreds = tens = ones = 0;
  }
  else if (value < 999) {
    hundreds = (uint)f_06018d60(100, value) & 0xf;
    const int rest = f_06018e44(100, value);
    tens = (uint)f_06018d60(10, rest) & 0xf;
    ones = (uint)f_06018e44(10, rest) & 0xf;
  }
  else {
    hundreds = tens = ones = 9;
  }
  f_0602cc1a(x, row, (int)param_2, (int)hundreds);
  f_0602cc1a(x + step, row, (int)param_2, (int)tens);
  f_0602cc1a(x + step + step, row, (int)param_2, (int)ones);
}

}  // namespace spe::game
