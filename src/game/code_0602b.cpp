// Ported from the decompiled main program (docs/porting.md): functions at 0x0602B000-0x0602BFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The cell-copy request 0x0602a55a reads (see code_0602a.cpp).
void set_blit(uint d, int x, int y, int w, int h, uint dest, uint src, int add, int bank)
{
  G<short>(d + 0) = (short)x;
  G<short>(d + 2) = (short)y;
  G<short>(d + 4) = (short)w;
  G<short>(d + 6) = (short)h;
  G<uint>(d + 8) = dest;
  G<uint>(d + 0xc) = src;
  G<short>(d + 0x10) = (short)add;
  G<short>(d + 0x12) = (short)bank;
}

// The 2-player split screen (0x06006948 and 0x06006618 both 1).
bool split_screen()
{
  return G<int>(0x06006948) == 1 && G<int>(0x06006618) == 1;
}

}  // namespace

// 0x0602b00c: the championship badge of mode param_1 for the progress byte at 0x06004e68: mode 4 from 8 on: 2;
// mode 5 below 20, mode 6 below 11: 1; else 0
undefined4 f_0602b00c(char param_1)
{
  const sbyte progress = G<sbyte>(0x06004e68);
  const uint mode = (uchar)param_1;
  if (mode == 4) {
    if (progress < 8) {
      return 0;
    }
    return 2;
  }
  if (mode == 5) {
    if (0x13 < progress) {
      return 0;
    }
  }
  else {
    if (mode != 6) {
      return 0;
    }
    if (10 < progress) {
      return 0;
    }
  }
  return 1;
}

// 0x0602b084: set up the race screens for course param_1: screens on, priorities (when 0x06006200 is set), the
// sprite window, scroll positions, the sky (SKY*.MFD) on NBG1/NBG2 (and NBG3 split), the horizon and the info panel
// (INFO*.MFD) for player 1
int f_0602b084(int param_1)
{
  if (G<int>(0x06006618) == 1) {
    if (G<int>(0x06006ba8) == 0) {
      f_0602a49a(0);
      CodeRef{G<uint>(0x0600607c)}(2);
      f_0602a750(4, 1);
      f_0602a750(8, 1);
      f_0602a750(0x10, 1);
      f_0602a750(0x20, 1);
      f_0602a544();
    }
    else {
      f_0602a750(4, 0);
      f_0602a750(8, 1);
      f_0602a750(0x10, 0);
      f_0602a750(0x20, 0);
    }
  }
  if (G<int>(0x06006200) != 0) {
    const uint nbg3 = (G<int>(0x06006948) == 1) ? 3 : 5;
    CodeRef{G<uint>(0x0600603c)}(4, 6);
    CodeRef{G<uint>(0x0600603c)}(8, 2);
    CodeRef{G<uint>(0x0600603c)}(0x20, nbg3);
    CodeRef{G<uint>(0x0600603c)}(0xff00, 4);
    CodeRef{G<uint>(0x0600603c)}(0x10, 7);
  }
  if (split_screen()) {
    // The hook at 0x06006114 takes 8 arguments; 0x060205b4 sets it to 0x0603b960.
    f_0603b960(0, 0, 0x20, 0x20, 0, 0x70, 0x2bf, 0xe0);
  }
  else {
    f_0603b960(0, 0, 0, 0, 0, 0x70, 0x2bf, 0x70);
  }
  f_0603a0f2(4);
  f_0603a140(0, 0, 0);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  f_0603a0f2(8);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  if (G<int>(0x06006618) == 1) {
    f_0603a0f2(0x10);
    f_0603a140(0, 0, 0);
  }
  f_0603a0f2(0x20);
  f_0603a140(0, 0, 0);
  f_0603a106();
  if (split_screen()) {
    f_06020078(G<uint>(0x06041488 + param_1 * 4));
  }
  else if (G<uchar>(0x06004e39) == 4 && G<int>(0x06006618) == 1) {
    f_06020078(G<uint>(0x060414ac));
  }
  else {
    f_06020078(G<uint>(0x0604141c + (sbyte)(param_1 * 12)));
  }
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  set_blit(blit, 0, 0, 0x80, split_screen() ? 0x20 : 0x40, 0x25e48000, 0x060c0004, 2, 6);
  f_0602a55a(Ptr<short>(blit));
  G<uint>(blit + 8) = 0x25e4c000;
  f_0602a55a(Ptr<short>(blit));
  if (split_screen()) {
    G<uint>(blit + 8) = 0x25e58000;
    f_0602a55a(Ptr<short>(blit));
  }
  f_0602b36a(0, 0x800000);
  if (split_screen()) {
    f_0602b3d4(0, 0x800000);
  }
  int result = G<int>(0x06006618);
  if (result == 1) {
    if (G<int>(0x06006948) == 1) {
      f_06020078(0x0603e5f8);
    }
    else {
      const uint mode = G<uchar>(0x06004e39);
      f_06020078((mode == 2 || mode == 8) ? 0x0603e604 : 0x0603e610);
    }
    result = 0;  // r0 as 0x06020078 leaves it (the callers ignore it)
  }
  return result;
}

// 0x0602b36a: scroll NBG1 to (param_1, param_2), the vertical position halved on the split screen
void f_0602b36a(undefined4 param_1, int param_2)
{
  int y = param_2;
  if (split_screen()) {
    y = param_2 >> 1;
  }
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006030)}(param_1, y, 0);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x0602b3d4: on the split screen, scroll NBG3 to (param_1, param_2 / 2 - 0x70 lines)
void f_0602b3d4(undefined4 param_1, int param_2)
{
  if (split_screen()) {
    CodeRef{G<uint>(0x06006028)}(0x20);
    CodeRef{G<uint>(0x06006030)}(param_1, (param_2 >> 1) - 0x700000, 0);
    CodeRef{G<uint>(0x0600602c)}();
  }
}

// 0x0602b430: clear the 88 x 32 cell blocks at (0, 0) of the scroll pages at 0x25e40000 and 0x25e58000
undefined4 f_0602b430()
{
  f_0602a682(0, 0, 0x25e40000, 0x58, 0x20);
  f_0602a682(0, 0, 0x25e58000, 0x58, 0x20);
  return 0;  // the SH-2 code leaves whatever 0x0602a682 left in r0
}

// 0x0602b45a: clear the word at 0x06046064
void f_0602b45a()
{
  G<undefined4>(0x06046064) = 0;
}

// 0x0602b466: draw up to param_6 characters of param_4 (A-Z, '.', ' ') with 0x0602db30 in font param_3 from x =
// param_1, stepping param_5; returns the x after the last
int f_0602b466(int param_1, undefined4 param_2, undefined4 param_3, Ptr<char> param_4, int param_5, int param_6)
{
  for (int i = 0; *param_4 != '\0' && i < param_6; i++) {
    int glyph = (sbyte)*param_4;
    if (glyph == 0x20) {
      glyph = 0x1b;
    }
    else if (glyph == 0x2e) {
      glyph = 0x1a;
    }
    else {
      glyph = glyph - 0x41;
      if (glyph < 0 || 0x1c < glyph) {
        glyph = 0;
      }
    }
    f_0602db30((undefined2)param_1, (int)param_2, (int)param_3, glyph);
    param_4++;
    param_1 += param_5;
  }
  return param_1;
}

// 0x0602b74c: set up the table at 0x060472a8: the short at +0x2a to 0x32, the words at +0x30 and +0x34 to 0x0002f000;
// the short at 0x06041854 to 1
void f_0602b74c()
{
  G<undefined2>(0x060472a8 + 0x2a) = 0x32;
  G<uint>(0x060472a8 + 0x30) = 0x0002f000;
  G<uint>(0x060472a8 + 0x34) = 0x0002f000;
  G<undefined2>(0x06041854) = 1;
}

// 0x0602b762: fill entries param_1 up to param_2 of the line-scroll table at 0x25e5e000 with param_3
void f_0602b762(int param_1, int param_2, undefined4 param_3)
{
  uint p = 0x25e5e000 + param_1 * 4;
  for (int n = param_2 - param_1; 0 < n; n--) {
    G<undefined4>(p) = param_3;
    p += 4;
  }
}

// 0x0602b7ac: results screen set-up: clear the two scroll pages, draw the headings and rows of phase 0, the line scroll
// at -0x2c0, then show it (0x0604607d = 1) and step the state at 0x06006324
void f_0602b7ac()
{
  G<undefined1>(0x0604607d) = 0;
  f_0602a682(0, 0, 0x25e58000, 0x58, 0x40);
  f_0602b89c();
  f_0602b94c();
  G<undefined4>(0x0600632c) = 0;
  G<uint>(0x0600627c) = G<uint>(0x0600627c) & 3;
  f_0602b95a();
  if ((int)G<uint>(0x0600627c) < 2) {
    G<undefined4>(0x0604601c) = 0xd;
  }
  else {
    G<undefined4>(0x0604601c) = 0xe;
  }
  f_0602ba24(0);
  f_0602db30(0x12, 4, 0x17, 0);
  f_0602db30(6, 10, 0x14, 0);
  G<uint>(0x060065c8) = G<uint>(0x060065c8) & 1;
  if (G<uint>(0x060065c8) == 1) {
    f_0602db30(0x48, 5, 0x15, 0);
  }
  f_0602b74c();
  f_0602b762(0, 0x40, 0);
  G<undefined4>(0x06046024) = 0xfffffd40;
  f_0602bc2e(0xfffffd40);
  G<undefined1>(0x0604607d) = 1;
  G<undefined4>(0x0600632c) = 1;
  G<int>(0x06006324) = G<int>(0x06006324) + 1;
}

// 0x0602b77e: run the handler for state 0x06006324 (low 3 bits) of the table at 0x0603e7a0; none: state back to 0
void f_0602b77e()
{
  const uint handler = G<uint>(0x0603e7a0 + (G<uint>(0x06006324) & 7) * 4);
  if (handler != 0) {
    CodeRef{handler}();
    return;
  }
  G<int>(0x06006324) = 0;
}

// 0x0602b89c: set up the screens of the results: priorities and colour set-up, NBG0-3 reset, the four scroll pages at
// 0x25e58000-0x25e5e000 in the configuration 0x060397b2 takes
void f_0602b89c()
{
  SatStack frame;
  const uint c = frame.alloc<undefined1>(0x1c).addr;
  f_06039174(3, 0, 3);
  f_0603ad5c(0x20, 7, 0);
  f_0603a0f2(4);
  f_0603a140(0, 0, 0);
  f_0603a2c8(Ptr<undefined>(0x00010000), Ptr<undefined>(0x00010000));
  f_0603a0f2(0x10);
  f_0603a140(0, 0, 0);
  f_0603a0f2(0x20);
  f_0603a140(0, 0, 0);
  f_0603a106();
  f_0603a0f2(8);
  f_0603a2c8(Ptr<undefined>(0x00010000), Ptr<undefined>(0x00020000));
  f_0603a106();
  f_06039f40(0x060414b8);
  G<undefined1>(c + 0) = 1;
  G<undefined1>(c + 1) = 0;
  G<undefined1>(c + 2) = 1;
  G<undefined1>(c + 3) = 0;
  G<undefined1>(c + 5) = 0;
  G<undefined1>(c + 6) = 0;
  G<undefined1>(c + 8) = 1;
  G<undefined2>(c + 10) = 4;
  G<uint>(c + 12) = 0x25e58000;
  G<uint>(c + 16) = 0x25e5a000;
  G<uint>(c + 20) = 0x25e5c000;
  G<uint>(c + 24) = 0x25e5e000;
  f_060397b2(0x20, Ptr<byte>(c));
}

// 0x0602b94c: set the pointer at 0x06046044 to 0x0603ed74 and run 0x06020078 on the string at 0x0603ee9c
void f_0602b94c()
{
  G<uint>(0x06046044) = 0x0603ed74;
  f_06020078(0x0603ee9c);
}

// 0x0602b95a: limit the 8 entries of three tables at 0x060062a0 (to 0-7), 0x06006280 (0-1) and 0x060062c0 (0-0x7f,
// then at most 11)
void f_0602b95a()
{
  for (uint i = 0; i < 8; i++) {
    G<uint>(0x060062a0 + i * 4) = G<uint>(0x060062a0 + i * 4) & 7;
    G<uint>(0x06006280 + i * 4) = G<uint>(0x06006280 + i * 4) & 1;
    G<uint>(0x060062c0 + i * 4) = G<uint>(0x060062c0 + i * 4) & 0x7f;
    if (G<int>(0x060062c0 + i * 4) >= 12) {
      G<int>(0x060062c0 + i * 4) = 11;
    }
  }
}

// 0x0602ba24: draw the columns of the 8 result rows that phase param_1 (0-3) brings in, even and odd rows sliding in
// from opposite sides: rank, number, name (0x0602b466), time (0x0602c1ac), and the last columns; notes the y of the
// highlighted row (0x06006320) at 0x06046020
void f_0602ba24(char param_1)
{
  const int phase = param_1;
  for (int i = 0; i < 8; i++) {
    const int odd = i & 1;
    const int y = i * 4 + 0x10;
    const bool a = (odd == 0 && phase == 0) || (odd == 1 && phase == 2);
    if (a) {
      f_0602db30(6, y, 0, i);
    }
    if (a) {
      f_0602db30(0xd, y, 0xf, G<int>(0x060062a0 + i * 4));
    }
    const undefined4 font = G<undefined4>(0x0604601c);
    const int length = G<sbyte>(0x0603e79c + G<int>(0x0600627c));
    if (G<int>(0x0600627c) < 2) {
      if (a) {
        f_0602b466(0x12, (undefined4)y, font, Ptr<char>(G<uint>(0x06006300 + i * 4)), 4, length);
      }
    }
    else if (a) {
      f_0602b466(0x11, (undefined4)y, font, Ptr<char>(G<uint>(0x06006300 + i * 4)), 2, length);
    }
    int x;
    if (phase == 1) {
      x = f_0602c1ac(0x20, (undefined4)y, G<uint>(0x060062e0 + i * 4), 0x11);
    }
    else {
      x = 0x32;
    }
    if ((odd == 0 && phase == 1) || (odd == 1 && phase == 0)) {
      f_0602db30((undefined2)x, y, G<int>(0x060062c0 + i * 4) + 1, 0);
    }
    const bool c = (odd == 0 && phase == 3) || (odd == 1 && phase == 0);
    if (c) {
      f_0602db30((undefined2)(x + 0x11), y, 0x12, G<int>(0x0603e76c + G<int>(0x060062c0 + i * 4) * 4));
    }
    if (c) {
      f_0602db30((undefined2)(x + 0x1d), y, 0x10, G<int>(0x06006280 + i * 4));
    }
    if (G<int>(0x06006320) == i) {
      G<int>(0x06046020) = y;
    }
  }
}

// 0x0602bc2e: set the line scroll of the 8 result rows to param_1 and -param_1 alternately
void f_0602bc2e(int param_1)
{
  int line = 0x10;
  for (int n = 8; n != 0; n--) {
    f_0602b762(line, line + 4, (undefined4)(param_1 << 0x10));
    line += 4;
    param_1 = -param_1;
  }
}

// 0x0602bc6c: slide step of the results: draw phase 1; when the scroll reaches 0 (or 0x2a0) hide it (0x0604607d = 0),
// step the state at 0x06006324 and set the wait at 0x06006328 to 300 frames
void f_0602bc6c()
{
  f_0602a49a(1);
  const int scroll = G<int>(0x06046024);
  if (scroll == 0 || scroll == 0x2a0) {
    G<undefined1>(0x0604607d) = 0;
    G<int>(0x06006324) = G<int>(0x06006324) + 1;
    G<undefined4>(0x06006328) = 300;
  }
}

// 0x0602bca8: phase 1 of the results: clear the outgoing half of each of the 8 rows on NBG0
void f_0602bca8(char param_1)
{
  for (int i = 0; i < 8; i++) {
    if (param_1 == '\x01') {
      f_0602a682((i & 1) == 0 ? 0 : 0x2c, i * 4 + 0x10, 0x25e40000, 0x2c, 4);
    }
  }
}

// 0x0602bd08: results wait: blink the cursor of row 5 (drawn in the first half of every 16 fields, erased in the
// second), count the wait at 0x06006328 down; at the end (or when a start/button bit of the pad at 0x06006614 is
// pressed in mode 1) erase the cursor, hide the screen and step the state
void f_0602bd08()
{
  if (-1 < G<int>(0x06006320)) {
    if ((G<uint>(0x060425d4) & 0xf) < 8) {
      f_0602dc00(5, G<undefined4>(0x06046020), 0x13, 0);
    }
    else {
      f_0602dc92(5, G<undefined4>(0x06046020), 0x13);
    }
  }
  G<int>(0x06006328) = G<int>(0x06006328) - 1;
  if ((G<int>(0x06006328) < 0) || ((G<int>(0x06006618) == 1 && ((G<ushort>(0x06006614) & 0xe00) != 0)))) {
    if (-1 < G<int>(0x06006320)) {
      f_0602dc92(5, G<undefined4>(0x06046020), 0x13);
    }
    G<undefined1>(0x0604607d) = 2;
    G<int>(0x06006324) = G<int>(0x06006324) + 1;
  }
}

// 0x0602bdb2: clear the 88 x 49 cells of the page at 0x25e40000, set the line scroll to 0; with 0x06006618 = 1 step
// the state at 0x06006324, else step it and set 0x0600632c to 2
void f_0602bdb2()
{
  f_0602a682(0, 0, 0x25e40000, 0x58, 0x31);
  f_0602bc2e(0);
  G<int>(0x06006324) = G<int>(0x06006324) + 1;
  if (G<int>(0x06006618) != 1) {
    G<undefined4>(0x0600632c) = 2;
  }
}

// 0x0602bdf4: empty handler
void f_0602bdf4()
{
}

// 0x0602bdf8: draw the result screen's titles for page param_1 (0-2) on NBG3
void f_0602bdf8(int param_1)
{
  if (param_1 == 0) {
    f_0602dc00(6, 3, 0x18, 0);
    f_0602dc00(0x10, 0x19, 0x1b, 0);
  }
  else if (param_1 == 1) {
    f_0602a682(6, 0x19, 0x25e58000, 0x4e, 0x17);
    f_0602dc00(0xe, 0x19, 0x19, 0);
    f_0602dc00(0x34, 0x19, 0x1d, 0);
  }
  else if (param_1 == 2) {
    f_0602a682(0x53, 10, 0x25e58000, 1, 10);
    f_0602dc00(3, 3, 0x1a, 0);
    f_0602dc00(10, 10, 0x1e, 0);
    f_0602dc00(0x2e, 10, 0x1c, 0);
  }
}

// 0x0602bebe: run the callback in slot (frame counter 0x06006488 & 7) of the table at 0x0603e914, or when the slot is
// empty reset the counter and return 0x288; sets the byte 0x0604607e to 1 either way
undefined4 f_0602bebe()
{
  const uint slot = G<uint>(0x0603e914 + (G<uint>(0x06006488) & 7) * 4);
  undefined4 result;
  if (slot == 0) {
    result = 0x288;
    G<uint>(0x06006488) = 0;
  }
  else {
    result = (undefined4)CodeRef{slot}(0x06006200u);  // r4 = 0x06006200 at the jsr (Ghidra drops it)
  }
  G<byte>(0x0604607e) = 1;
  return result;
}

// 0x0602bef0: pick the result lists: in modes 2 and 8 the lists 0x0603ec08/0x0603e848 (flag 0x060460b0 for mode 2 with
// 0x06004e61 = 1, 7 rows, limit 0x23, 0x7fff0000 positions, state 0x06006488 = 6), otherwise 0x0603e934/0x0603e840
// (5 rows, limit 0xd, step the state); then reset row 0
void f_0602bef0()
{
  G<undefined1>(0x060460b0) = 0;
  if ((G<char>(0x06004e39) == 2) || (G<char>(0x06004e39) == 8)) {
    G<Ptr<undefined>>(0x06046044) = P<undefined1>(0x0603ec08);
    G<Ptr<undefined>>(0x06046034) = P<undefined1>(0x0603e848);
    if ((G<char>(0x06004e39) == 2) && (G<char>(0x06004e61) == 1)) {
      G<undefined1>(0x060460b0) = 1;
    }
    G<undefined1>(0x060460b1) = 7;
    G<undefined4>(0x060460b4) = 0x23;
    G<undefined4>(0x06046094) = 0x7fff0000;
    G<undefined4>(0x0604609c) = 0x7fff0000;
    G<int>(0x06006488) = 6;
  }
  else {
    G<Ptr<undefined>>(0x06046044) = P<undefined1>(0x0603e934);
    G<Ptr<undefined>>(0x06046034) = P<undefined1>(0x0603e840);
    G<undefined1>(0x060460b1) = 5;
    G<undefined4>(0x060460b4) = 0xd;
    G<int>(0x06006488) = G<int>(0x06006488) + 1;
  }
  f_0602bfc0(0);
}

// 0x0602bfc0: reset result row param_1 (stride 0x80 from 0x06006400): clear its time, counters and 20 entries, clamp
// its fields, pick the fonts and run 0x0602c954
void f_0602bfc0(int param_1)
{
  const uint row = 0x06006400 + (uint)param_1 * 0x80;
  G<undefined4>(row + 0x24) = 0;
  G<undefined4>(row + 0x2c) = 0;
  G<undefined4>(row + 0x30) = 0;
  G<undefined4>(0x06046040) = 0;
  for (uint i = 0; i < 0x14; i++) {
    G<undefined4>(row + 0x38 + i * 4) = 0;
  }
  G<byte>(0x06046030) = (byte)G<undefined4>(row + 0x30);
  if (G<int>(row + 0x10) < 0) {
    G<int>(row + 0x10) = 0;
  }
  else if (7 < G<int>(row + 0x10)) {
    G<int>(row + 0x10) = 7;
  }
  G<undefined4>(row + 0x8c) = 1;
  G<uint>(row + 0x18) = G<uint>(row + 0x18) & 1;
  if (0x13 < G<int>(row + 0x34)) {
    G<int>(row + 0x34) = 0x13;
  }
  G<undefined4>(0x06046058) = (G<undefined4>(row + 0x10) == 0) ? 0xb : 0xd;
  G<undefined4>(0x0604605c) = 0xc;
  G<undefined4>(0x06046038) = G<undefined4>(row + 0x28);
  G<undefined4>(0x0604603c) = 0xffffffff;
  f_0602c954();
}

}  // namespace spe::game
