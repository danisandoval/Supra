// Ported from the decompiled main program (docs/porting.md): functions at 0x0602D000-0x0602DFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// Draw glyph param_4 of font param_3 (size and palette bank from the font table at 0x06046044, cells in the block
// table at 0x060c0000) at (param_1, param_2) on the 64x64 maps from `page` (rows from 64 on in the map 0x4000 on).
void draw_glyph(uint page, undefined2 param_1, int param_2, int param_3, int param_4)
{
  uint dest = page;
  if (0x3f < param_2) {
    dest = page + 0x4000;
    param_2 = param_2 - 0x40;
  }
  const uint font = G<uint>(0x06046044) + param_3 * 4;
  const int w = G<sbyte>(font);
  const int h = G<sbyte>(font + 1);
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  G<undefined2>(blit + 0) = param_1;
  G<short>(blit + 2) = (short)param_2;
  G<short>(blit + 4) = (short)w;
  G<short>(blit + 6) = (short)h;
  G<uint>(blit + 8) = dest;
  G<uint>(blit + 0xc) = 0x060c0004 + G<int>(0x060c0000 + (param_3 + 1) * 4) + w * h * param_4 * 2;
  G<short>(blit + 0x10) = 2;
  G<undefined2>(blit + 0x12) = G<undefined2>(font + 2);
  f_0602a55a(Ptr<short>(blit));
}

}  // namespace

// 0x0602d058: redraw the result list of the current mode: the heading when its value changed, the selected row's
// highlight (blink phase from 0x060425d4), the scroll marks and the list rows (0x0602c694 / 0x0602c6dc)
void f_0602d058()
{
  if (0x13 < G<int>(0x06006430)) {
    G<int>(0x06006430) = 0x13;
  }
  const int rows = G<int>(0x06006430);
  int last = rows;
  if (G<char>(0x060460b0) == 1) {
    last = G<int>(0x06046040);
  }
  if (G<int>(0x06046038) != G<int>(0x06006428) || G<int>(0x0604609c) != G<int>(0x06046094)) {
    f_0602d41c(0x43, G<char>(G<int>(0x06046034) + G<int>(0x06006410)), G<uint>(0x060460b4));
    G<int>(0x06046038) = G<int>(0x06006428);
    G<int>(0x0604609c) = G<int>(0x06046094);
    G<char>(0x060460a4) = (char)(G<int>(0x06006430) - 1);
    G<int>(0x0604603c) = last - 1;
  }
  if (G<int>(0x06006410) == 0) {
    f_0602c396(6, 5, G<uint>(0x06006438));
    return;
  }
  int count = G<int>(0x06006430);
  if (G<char>(0x060460b0) == 0 && G<int>(0x06006434) < G<int>(0x06006430)) {
    count = G<int>(0x06006434);
  }
  if (0x13 < count) {
    count = 0x13;
  }
  int first;
  if (G<char>(0x060460b0) == 1) {
    first = 0;
  } else {
    first = count;
    if (4 < count) {
      first = 4;
    }
  }
  f_0602c694(first, count);
  if (-1 < G<int>(0x0604603c)) {
    const int row = first - 1;
    if ((G<uint>(0x060425d4) & 0xf) < 8) {
      if (G<char>(0x060460b0) == 0) {
        f_0602a682(4, row * 2 + G<char>(0x060460b1), 0x25e40000, 0x16, 2);
      }
      f_0602a682(0x43, G<char>(G<int>(0x06046034) + G<int>(0x06006410)), 0x25e40000, 0x12, 2);
    } else {
      if (G<char>(0x060460b0) == 0) {
        f_0602c292(8, row * 2 + G<char>(0x060460b1), G<uint>(0x06006438 + G<int>(0x0604603c) * 4),
                   G<int>(0x06046058));
        f_0602c76c(G<int>(0x0604603c), row, 1);
      }
      f_0602d41c(0x43, G<char>(G<int>(0x06046034) + G<int>(0x06006410)), G<uint>(0x060460b4));
    }
    if (G<int>(0x0604603c) != last - 1) {
      G<int>(0x0604603c) = -1;
      f_0602d41c(0x43, G<char>(G<int>(0x06046034) + G<int>(0x06006410)), G<uint>(0x060460b4));
    }
  }
  if (G<char>(0x060460b0) == 0) {
    if (G<char>(0x06046030) != G<int>(0x06006430)) {
      f_0602c6dc(first, count);
    }
    G<char>(0x06046030) = (char)G<int>(0x06006430);
  }
}

// 0x0602d272 (slot 3 of the table 0x0603e914 that 0x0602bebe runs; a table entry only, so the export has no function
// there; ported from the disassembly): the pit stop's HUD panel: 0x0602a682(0, 0, 0x25e40000, 88, 32) (the fifth
// argument on the stack), the text 0x0602db30(38, 5, 3, 0), then 0x0602ca94; advance the step at 0x06006488 and
// return what 0x0602ca94 left in r0
int f_0602d272()
{
  f_0602a682(0, 0, 0x25e40000, 88, 32);
  f_0602db30(38, 5, 3, 0);
  const int result = f_0602ca94();
  G<int>(0x06006488) = G<int>(0x06006488) + 1;
  return result;
}

// 0x0602d2a0: run the countdown draw (0x0602ce7e) and 0x0602ca94, then advance the step at 0x06006488 when
// 0x06006660 is 0; returns that value, or 0x288 when it was 0 (r0 at the rts)
int f_0602d2a0()
{
  f_0602ce7e();
  f_0602ca94();
  int result = G<int>(0x06006660);
  if (result == 0) {
    result = 0x288;
    G<int>(0x06006488) = G<int>(0x06006488) + 1;
  }
  return result;
}

// 0x0602d2c2: step the state at 0x06006488 back by 4
void f_0602d2c2()
{
  G<int>(0x06006488) = G<int>(0x06006488) - 4;
}

// 0x0602d2f4: draw the result screen's first page (time or value heading, name, rank), then advance the step
void f_0602d2f4()
{
  SatStack frame;
  const Ptr<int> out = frame.alloc<int>(4);
  f_0602848a(out, out + 1, Ptr<undefined4>(out.addr + 8), Ptr<undefined4>(out.addr + 12));
  const int a = G<int>(out.addr);
  const int b = G<int>(out.addr + 4);
  const uint c = G<uint>(out.addr + 8);
  const int d = G<int>(out.addr + 12);
  if (G<char>(0x06004e39) != 8 && G<char>(0x060460b0) == 0 && G<int>(0x060065c4) != 3) {
    const uint index = 0x060034b8 + (int)(short)((short)a * 0x4b0) + (int)(short)((short)b * 0xf0) +
                       (((c & 0xffff) * 0x78) & 0xff) + (int)(signed char)((short)d * 0x3c);
    const uint text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(index));
    f_0602c1ac(0x43, 7, text, 0x23);
  }
  f_0602db30(0x41, 1, 0xe, 0);
  f_0602d41c(0x43, G<char>(G<int>(0x06046034) + G<int>(0x06006410)), G<uint>(0x060460b4));
  if (G<char>(0x060460b0) == 0) {
    f_0602db30(2, 1, 0x10, 0);
    const uint text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006664));
    f_0602c292(7, 3, text, 0xd);
  }
  f_0602c450();
  if (G<int>(0x06006228) < 0xb) {
    f_0602db30(0x4a, 0x12, 7, G<int>(0x06006418));
  }
  f_0602c60c();
  f_0602d4f6();
  G<int>(0x06006488) = G<int>(0x06006488) + 1;
}

// 0x0602d41c: draw a number at (param_1, param_2): the text routine for most modes, glyph cells for the 0x7fff0000
// "no value" mark in mode 8
void f_0602d41c(int param_1, undefined4 param_2, undefined4 param_3)
{
  if (G<char>(0x06004e39) != 8) {
    f_0602c1ac(param_1, param_2, G<uint>(0x06006428), param_3);
    return;
  }
  const int value = G<int>(0x06046094);
  if (value == 0x7fff0000) {
    f_0602db30(param_1, param_2, param_3, 0xd);
    f_0602db30(param_1 + 2, param_2, param_3, 0xd);
    f_0602db30(param_1 + 4, param_2, param_3, 10);
    f_0602db30(param_1 + 6, param_2, param_3, 0xd);
    f_0602db30(param_1 + 8, param_2, param_3, 0xd);
    f_0602db30(param_1 + 10, param_2, param_3, 0xb);
    f_0602db30(param_1 + 0xc, param_2, param_3, 0xd);
    f_0602db30(param_1 + 0xe, param_2, param_3, 0xd);
    f_0602db30(param_1 + 0x10, param_2, param_3, 0xd);
    return;
  }
  const uint text = CodeRef{G<uint>(0x060d01e4)}(value);
  f_0602c1ac(param_1, param_2, text, param_3);
}

// 0x0602d4f6: redraw the whole result page: run the two page callbacks (0x0604602c, 0x06046028), the name text
// and the list
void f_0602d4f6()
{
  G<uint>(0x06006414) = G<uint>(0x06006414) & 7;
  G<undefined1>(0x0604607e) = 0;
  CodeRef{G<uint>(0x0604602c)}();
  CodeRef{G<uint>(0x06046028)}();
  f_0602cf5a();
  G<undefined1>(0x0604607e) = 1;
  if (G<char>(0x060460b0) == 0) {
    const uint text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006664));
    f_0602c292(7, 3, text, 0xd);
  }
  f_0602d058();
  f_0602ca94();
}

// 0x0602d546: draw the entry of slot param_1 (position from the table at 0x060414c8) on NBG0
void f_0602d546(int param_1)
{
  SatStack frame;
  const Ptr<undefined4> value_out = frame.alloc<undefined4>(1);
  const uint kind = f_0602a184(param_1, value_out);
  const int value = G<int>(value_out.addr);
  const int x = G<short>(0x060414c8 + param_1 * 4);
  const int y = G<short>(0x060414ca + param_1 * 4);
  if (kind != 0 && -1 < value) {
    if ((kind & 0xf) < 8 || kind == 1) {
      f_0602a682(x, y, 0x25e40000, 0x1c, 2);
      return;
    }
    f_0602db30(x, y, 0x10, 0xd);
    const uint text = CodeRef{G<uint>(0x060d01e4)}(value);
    f_0602c292(x + 3, y, text, 0x10);
  }
}

// 0x0602d608: run the step routine of slot param_1 (table at 0x0603e904, indexed by the slot's step & 3; an empty
// entry resets the step and returns 0x78), then set the flag at 0x0604607e; returns the routine's result
undefined4 f_0602d608(int param_1)
{
  const uint step = 0x06006488 + param_1 * 0x80;
  const uint routine = G<uint>(0x0603e904 + (G<uint>(step) & 3) * 4);
  undefined4 result;
  if (routine == 0) {
    result = 0x78;
    G<int>(step) = 0;
  } else {
    result = CodeRef{routine}(param_1);  // r4 still holds the slot at the jsr (Ghidra drops the argument)
  }
  G<undefined1>(0x0604607e) = 1;
  return result;
}

// 0x0602d650: start the slot param_1 display: font table 0x0603eaa0, "no value" marks, then advance its step
void f_0602d650(int param_1)
{
  G<uint>(0x06046044) = 0x0603eaa0;
  f_0602bfc0(param_1);
  G<int>(0x06046094 + param_1 * 4) = 0x7fff0000;
  G<int>(0x0604609c + param_1 * 4) = 0x7fff0000;
  G<undefined1>(0x060460a4 + param_1) = 0xff;
  G<int>(0x060460a8 + param_1 * 4) = 0;
  G<int>(0x06006488 + param_1 * 0x80) = G<int>(0x06006488 + param_1 * 0x80) + 1;
}

// 0x0602d696: draw the frame of the slot param_1 panel (second panel 14 rows lower), its value, then advance its step
void f_0602d696(int param_1)
{
  const int y = (param_1 == 0) ? 0 : 0xe;
  f_0602db30(4, y + 1, 2, 0);
  f_0602db30(0x49, y + 1, 7, 0);
  f_0602db30(0x4c, y + 6, 3, G<int>(0x06006418 + param_1 * 0x80));
  f_0602db30(4, y + 10, 0xf, 0);
  f_0602db30(8, y + 0xc, 0xe, G<char>(0x06004e5d));
  f_0602d758(param_1, y);
  f_0602d8b8(param_1, y);
  G<int>(0x06006488 + param_1 * 0x80) = G<int>(0x06006488 + param_1 * 0x80) + 1;
}

// 0x0602d758: draw the blinking value of slot param_1 at row param_2 + 2 (flag byte 0x060460a4 < 0: steady; else
// blink on the frame counter 0x060425d4 with a countdown at 0x060460a8) and latch a changed value
void f_0602d758(int param_1, int param_2)
{
  const uint slot = 0x06006430 + param_1 * 0x80;
  int count = G<int>(slot);
  if (G<int>(slot + 4) < count) {
    count = G<int>(slot + 4);
  }
  if (0x13 < count) {
    count = 0x13;
  }
  param_2 = param_2 + 2;
  const uint timer = 0x060460a8 + param_1 * 4;
  if (G<sbyte>(0x060460a4 + param_1) < 0) {
    f_0602c292(4, param_2, G<uint>(slot + 8 + count * 4), 0);
  } else {
    if ((G<uint>(0x060425d4) & 0xf) < 8) {
      f_0602a682(4, param_2, 0x25e40000, 0x16, 2);
      f_0602a682(0x46, param_2, 0x25e40000, 0x11, 2);
    } else {
      uint text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06046094 + param_1 * 4));
      f_0602c292(4, param_2, text, 0);
      text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06046094 + param_1 * 4));
      f_0602c292(0x46, param_2, text, 0);
    }
    if (G<int>(timer) < 1) {
      G<undefined1>(0x060460a4 + param_1) = 0xff;
      const uint text = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06046094 + param_1 * 4));
      f_0602c292(0x46, param_2, text, 0);
    }
    G<int>(timer) = G<int>(timer) - 1;
  }
  if (G<uint>(0x0604609c + param_1 * 4) != G<uint>(0x06046094 + param_1 * 4)) {
    G<uint>(0x0604609c + param_1 * 4) = G<uint>(0x06046094 + param_1 * 4);
    G<undefined1>(0x060460a4 + param_1) = (undefined1)(G<int>(slot) - 1);
    G<int>(timer) = 0x78;
  }
}

// 0x0602d8b8: draw the value of slot param_1 at row param_2 + 2, or the "no value" mark for 0x7fff0000
void f_0602d8b8(int param_1, int param_2)
{
  param_2 = param_2 + 2;
  const int value = G<int>(0x06046094 + param_1 * 4);
  if (value == 0x7fff0000) {
    f_0602db30(0x46, param_2, 0, 0xd);
    f_0602db30(0x48, param_2, 0, 0xd);
    f_0602db30(0x4a, param_2, 0, 10);
    f_0602db30(0x4b, param_2, 0, 0xd);
    f_0602db30(0x4d, param_2, 0, 0xd);
    f_0602db30(0x4f, param_2, 0, 0xb);
    f_0602db30(0x50, param_2, 0, 0xd);
    f_0602db30(0x52, param_2, 0, 0xd);
    f_0602db30(0x54, param_2, 0, 0xd);
    return;
  }
  const uint text = CodeRef{G<uint>(0x060d01e4)}(value);
  f_0602c292(0x46, param_2, text, 0);
}

// 0x0602d94c: draw slot param_1's panel (second panel 14 rows lower): value, rank/sign cells, count and entry
void f_0602d94c(int param_1)
{
  const int y = (param_1 == 0) ? 0 : 0xe;
  f_0602d758(param_1, y);
  G<undefined1>(0x0604607e) = 0;
  f_0602d9b4(param_1);
  f_0602db1e(param_1);
  G<undefined1>(0x0604607e) = 1;
  int count = G<int>(0x06006430 + param_1 * 0x80);
  if (G<int>(0x06006434 + param_1 * 0x80) < count) {
    count = G<int>(0x06006434 + param_1 * 0x80);
  }
  f_0602db30(4, y + 0xb, 0xd, count);
  f_0602d546(param_1);
}

// 0x0602d9b4: draw the gauge of slot param_1 (second one lower): the quotient of its value by 100 (0..119) selects
// the cells from the table at 0x0603e7c0, then the lap digit and the mark
void f_0602d9b4(int param_1)
{
  int y;
  int y2;
  if (param_1 == 0) {
    y2 = 0;
    y = 0;
  } else {
    y2 = 0xe;
    y = 5;
  }
  int index = f_06018d60(100, G<int>(0x06006410 + param_1 * 0x80 + 0x1c));
  if (index < 0) {
    index = 0;
  }
  if (0x77 < index) {
    index = 0x77;
  }
  f_0602cc1a(0, y, 0x2a, 0);
  const uint cell = 0x0603e7c0 + index;
  const int y_a = y + 2;
  const int y_b = y + 1;
  const int level = G<sbyte>(cell);
  if (level < 0x1b) {
    if (level < 0x17) {
      if (level < 0x10) {
        if (0 < level) {
          f_0602cc1a(1, y_a, level + 0x2a, 0);
        }
        f_0602cc1a(0xc, y + 4, 10, G<int>(0x0600648c + param_1 * 0x80));
        f_0602db30(0x50, y2 + 6, 3, ((G<int>(0x0600641c + param_1 * 0x80) + 1) & 7) + 1);
        f_0602cc1a(10, y + 3, 9, 0);
        return;
      }
      f_0602cc1a(1, y_a, 0x39, 0);
      f_0602cc1a(4, y_b, G<sbyte>(cell) + 0x2a, 0);
    } else {
      f_0602cc1a(1, y_a, 0x39, 0);
      f_0602cc1a(4, y_b, 0x40, 0);
      f_0602cc1a(8, y_b, G<sbyte>(cell) + 0x2a, 0);
    }
  } else {
    f_0602cc1a(1, y_a, 0x39, 0);
    f_0602cc1a(4, y_b, 0x40, 0);
    f_0602cc1a(8, y_b, 0x44, 0);
    f_0602cc1a(10, y_b, G<sbyte>(cell) + 0x2a, 0);
  }
  f_0602cc1a(0xc, y + 4, 10, G<int>(0x0600648c + param_1 * 0x80));
  f_0602db30(0x50, y2 + 6, 3, ((G<int>(0x0600641c + param_1 * 0x80) + 1) & 7) + 1);
  f_0602cc1a(10, y + 3, 9, 0);
}

// 0x0602db1e: draw cell 0xb of the entry of slot param_1 (0x0602cf60)
void f_0602db1e(undefined4 param_1)
{
  f_0602cf60(param_1, 0xb);
}

// 0x0602db30: draw glyph param_4 of font param_3 at (param_1, param_2) on NBG0 (maps at 0x25e40000); returns 0
undefined4 f_0602db30(int param_1, int param_2, int param_3, int param_4)
{
  draw_glyph(0x25e40000, (undefined2)param_1, param_2, param_3, param_4);
  return 0;
}

// 0x0602dc00: draw glyph param_4 of font param_3 at (param_1, param_2) on NBG3 (maps at 0x25e58000); returns 0
undefined4 f_0602dc00(undefined2 param_1, int param_2, int param_3, int param_4)
{
  draw_glyph(0x25e58000, param_1, param_2, param_3, param_4);
  return 0;
}

// 0x0602db98: draw glyph param_4 of font param_3 at (param_1, param_2) on NBG1 (maps at 0x25e50000); returns 0
undefined4 f_0602db98(undefined2 param_1, int param_2, int param_3, int param_4)
{
  draw_glyph(0x25e50000, param_1, param_2, param_3, param_4);
  return 0;
}

// 0x0602dc68: blit the cell of font param_3 (its size from the font table) to NBG0 at (param_1, param_2); returns 0
undefined4 f_0602dc68(undefined4 param_1, undefined4 param_2, int param_3)
{
  const uint font = G<uint>(0x06046044) + param_3 * 4;
  f_0602a682(param_1, param_2, 0x25e40000, G<sbyte>(font), G<sbyte>(font + 1));
  return 0;
}

// 0x0602dc92: as 0x0602dc68 on NBG3 (maps at 0x25e58000); returns 0
undefined4 f_0602dc92(undefined4 param_1, undefined4 param_2, int param_3)
{
  const uint font = G<uint>(0x06046044) + param_3 * 4;
  f_0602a682(param_1, param_2, 0x25e58000, G<sbyte>(font), G<sbyte>(font + 1));
  return 0;
}

// 0x0602dce4: run the step routine at 0x0603edf0[step & 15] (an empty entry resets the step), then queue the
// 0x7c0-byte transfer from 0x06076000 through 0x0603aa30; nothing while 0x06006948 is set
void f_0602dce4()
{
  if (G<int>(0x06006948) != 0) {
    return;
  }
  const uint routine = G<uint>(0x0603edf0 + (G<uint>(0x06006540) & 0xf) * 4);
  if (routine == 0) {
    G<uint>(0x06006540) = 0;
  } else {
    CodeRef{routine}();
  }
  f_0603aa30(0x7c0, 0x20, 0x06076000);
}

// 0x0602dd26: clear the two flag bytes, run 0x0602b430, clear 0x06006548 and advance the step at 0x06006540
void f_0602dd26()
{
  G<undefined1>(0x0604607e) = 0;
  G<undefined1>(0x0604607c) = 0;
  f_0602b430();
  G<undefined4>(0x06006548) = 0;
  G<int>(0x06006540) = G<int>(0x06006540) + 1;
}

// 0x0602dd4c: run 0x0602b45a and advance the step at 0x06006540
void f_0602dd4c()
{
  f_0602b45a();
  G<int>(0x06006540) = G<int>(0x06006540) + 1;
}

// 0x0602dd60: set up the result-list rows (first row, last row, mode) from the settings, then advance the step
void f_0602dd60()
{
  G<undefined4>(0x06006544) = 0;
  G<uint>(0x06006510) = G<uint>(0x06006510) & 7;
  if (7 < G<int>(0x06006514)) {
    G<int>(0x06006514) = 7;
  }
  if (7 < G<int>(0x06006518)) {
    G<int>(0x06006518) = 7;
  }
  bool done = false;
  if (G<int>(0x06006514) != 2) {
    if (G<int>(0x06006514) == 5) {
      G<int>(0x06046050) = 2;
      G<int>(0x0604604c) = G<int>(0x06006518) + -3;
      G<undefined4>(0x06046054) = 1;
      done = true;
    } else if (G<int>(0x06006514) == 6) {
      G<int>(0x06046050) = 0;
      G<int>(0x0604604c) = -1;
      G<undefined4>(0x06046054) = 2;
      done = true;
    }
  }
  if (!done) {
    G<int>(0x06046050) = 2;
    G<int>(0x0604604c) = G<int>(0x06006518);
    G<undefined4>(0x06046054) = 0;
  }
  if (G<int>(0x060065c4) != 0 || G<char>(0x06004e39) == 7 || G<char>(0x06004e39) == 4 ||
      G<char>(0x06004e39) == 6) {
    G<int>(0x06046050) = 0;
    G<int>(0x0604604c) = -1;
    G<undefined4>(0x06046054) = 2;
  }
  if (G<int>(0x0604604c) == G<int>(0x06046050)) {
    G<int>(0x06046064) = G<int>(0x06046064) + -0x20;
  } else {
    G<int>(0x06046064) = G<int>(0x06046064) + -0x18;
  }
  G<int>(0x06006540) = G<int>(0x06006540) + 1;
}

// 0x0602de6a: draw the heading of the result list for the current mode, then advance the step
void f_0602de6a()
{
  if (G<char>(0x06004e39) == 5) {
    f_0602db30(0x13, 5, 0xf, 0);
  } else if (G<int>(0x0604604c) == G<int>(0x06046050)) {
    if (G<int>(0x06006510) == 0) {
      f_0602db30(9, 4, 0x10, 0);
      f_0602db30(0x13, 1, 0xf, 0);
    } else {
      f_0602db30(0x1b, 1, 0x11, 0);
      f_0602dc00(0x1c, 3, 0x12, G<int>(0x06006510) + -1);
    }
  } else {
    const int row = G<int>(0x06046054) == 2 ? 0xc : 6;
    f_0602dc00(0x14, row, 0x13, 0);
  }
  G<undefined1>(0x0604607c) = 1;
  G<undefined4>(0x06006548) = 1;
  G<int>(0x06006540) = G<int>(0x06006540) + 1;
}

// 0x0602df24: once the scroll at 0x06046064 reaches 0, draw the trailing caption and advance the step
void f_0602df24()
{
  if (G<int>(0x06046064) == 0) {
    if (G<int>(0x0604604c) == -2) {
      f_0602db30(0x18, 0x10, 0x14, 0);
    } else if (G<int>(0x06046054) != 2) {
      f_0602db30(0xf, 0xb, 0x16, 0);
    }
    G<undefined1>(0x0604607c) = 0;
    G<undefined4>(0x06006544) = 0x1e;
    G<undefined4>(0x06046048) = 0;
    G<int>(0x06006540) = G<int>(0x06006540) + 1;
  }
}

// 0x0602df76: every other tick draw the next result row (caption, rank mark or text), then advance the step once
// all rows are drawn
void f_0602df76()
{
  G<int>(0x06006544) = G<int>(0x06006544) + -2;
  if (G<int>(0x06006544) < 0) {
    const int row = G<int>(0x06046048);
    if (G<int>(0x0604604c) != -2) {
      if (G<int>(0x06046054) != 2) {
        f_0602db30(0xf, row * 3 + 0xf, 0x17, row);
      }
      if (G<int>(0x0604604c) < row) {
        if (row == G<int>(0x0604604c) + 1) {
          if (G<int>(0x06046054) != 2) {
            f_0602db30(0x32, row * 3 + 0xf, 0x19, 0);
          }
        } else {
          f_0602e064();
        }
      } else {
        f_0602c292(0x32, row * 3 + 0xf, G<uint>(0x0600651c + (G<int>(0x06046054) * 3 + row + 1) * 4), 0x18);
      }
    }
    G<int>(0x06006544) = 0x1e;
    G<int>(0x06046048) = G<int>(0x06046048) + 1;
  }
  if (G<int>(0x06046050) < G<int>(0x06046048)) {
    G<int>(0x06006540) = G<int>(0x06006540) + 1;
  }
}

}  // namespace spe::game
