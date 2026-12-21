// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606A000-0x0606AFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The scroll screen set-up block handed to service +0x68 (on the SH-2 a local in the caller's frame; 28 bytes:
// bytes at +0..+8, a word at +10, four VRAM addresses at +12..+24).
struct ScrollBlock {
  uint addr;
  void byte_at(int off, int v) const { G<uchar>(addr + off) = (uchar)v; }
  void word_at(int off, int v) const { G<ushort>(addr + off) = (ushort)v; }
  void maps(uint a, uint b, uint c, uint d) const
  {
    G<uint>(addr + 12) = a;
    G<uint>(addr + 16) = b;
    G<uint>(addr + 20) = c;
    G<uint>(addr + 24) = d;
  }
};

}  // namespace

// 0x0606a024: 32 rows of the picture 0x06069392(0x288000, param_2 + 4) copied by 0x06069414 into NBG3's map at
// 0x25E58000 (row i, 0x200 / 13 / 16 / 1 on the stack), starting param_3 cells in, 32 cells (64 bytes) a row.
void f_0606a024(undefined4 param_1, int param_2, int param_3)
{
  int offset = param_3 * 2;
  for (int i = 0; i < 0x20; i++) {
    const int base = f_06069392(0x288000, param_2 + 4);
    f_06069414((int)param_1, i, 0x25e58000, P<short>((uint)(base + offset + 4)), 0x200, 13, 16, 1);
    offset += 0x40;
  }
}

// 0x0606a08c: copy the 0x58 x 6 picture block 3 of the file at 0x288000 (from offset 0xf24) into NBG0's map at row
// 0x16; returns what 0x06069414 returns.
undefined4 f_0606a08c()
{
  const int block = f_06069392(0x00288000, 3);
  return (undefined4)f_06069414(0, 0x16, 0x25e40000, P<short>(block + 0xf24), 2, 7, 0x58, 6);
}

// 0x0606a0be: when param_1 is 0 set four screens' values through hook +0x3C (0x10 7, 0x20 6, 4 3, 8 2), then the menu
// scroll screens by 0x0606a0fc (param_1 != 0).
void f_0606a0be(int param_1)
{
  if (param_1 == 0) {
    CodeRef{G<uint>(0x0600603c)}(0x10, 7);
    CodeRef{G<uint>(0x0600603c)}(0x20, 6);
    CodeRef{G<uint>(0x0600603c)}(4, 3);
    CodeRef{G<uint>(0x0600603c)}(8, 2);
  }
  f_0606a0fc(param_1 != 0);
}

// 0x0606a0fc: the four scroll screens set for the menus: the colour set (service +0x108, 0x060633B4 when param_1 is
// set, else 0x060633C4), priorities (+0x70: NBG0 0 or 7, NBG1 0, NBG2 7 or 0, NBG3 7) and each screen's maps
// (+0x68) at 0x25E40000/0x25E48000/0x25E50000/0x25E58000; param_1 picks which of NBG0/NBG2 shows (block byte +5).
void f_0606a0fc(int param_1)
{
  const bool set = param_1 != 0;
  const uint colours = set ? 0x060633b4 : 0x060633c4;
  const int nbg0 = set ? 0 : 7;
  const int nbg2 = set ? 7 : 0;
  CodeRef{G<uint>(0x06006108)}(colours);
  CodeRef{G<uint>(0x06006070)}(4, nbg0, 0);
  CodeRef{G<uint>(0x06006070)}(8, 0, 0);
  CodeRef{G<uint>(0x06006070)}(0x10, nbg2, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, 7, 0);
  SatStack frame;
  const ScrollBlock b{frame.alloc<uint>(7).addr};
  b.byte_at(0, 1);
  b.byte_at(2, 1);
  b.byte_at(1, 0);
  b.byte_at(6, 0);
  b.byte_at(8, 1);
  b.byte_at(5, set ? 1 : 0);
  b.byte_at(3, 0);
  // Byte +4 (bitmap size) is never written by the SH-2 code: it is what the stack held, 2 on the oracle (CHCTLA
  // shadow 0x06047260 = 0x1818 at screen 4). The port's frame is zero-filled, so the oracle's value is written. It
  // has no effect on the picture: the screens are not bitmaps (byte +6 = 0).
  b.byte_at(4, 2);
  b.word_at(10, 0xc);
  b.maps(0x25e40000, 0x25e42000, 0x25e44000, 0x25e46000);
  CodeRef{G<uint>(0x06006068)}(4, b.addr);
  b.byte_at(5, 1);
  b.word_at(10, 0);
  b.maps(0x25e48000, 0x25e4a000, 0x25e4c000, 0x25e4e000);
  CodeRef{G<uint>(0x06006068)}(8, b.addr);
  b.byte_at(5, set ? 0 : 1);
  b.word_at(10, 4);
  b.maps(0x25e50000, 0x25e52000, 0x25e54000, 0x25e56000);
  CodeRef{G<uint>(0x06006068)}(0x10, b.addr);
  b.byte_at(0, 0);
  b.byte_at(5, 0);
  b.word_at(10, 4);
  b.maps(0x25e58000, 0x25e5a000, 0x25e5c000, 0x25e5e000);
  CodeRef{G<uint>(0x06006068)}(0x20, b.addr);
}

// 0x0606a234: three scroll screens set for a picture: +0x6C(3, 0, 3), the colour set 0x060633F0 + param_1 * 16
// (+0x108), priorities (+0x70: NBG0 7, NBG1 0, NBG2 0) and the maps (+0x68) of NBG0 (0x25E40000) and NBG1/NBG2 (in
// the second 128 KiB of each bank when param_1 is set).
void f_0606a234(int param_1)
{
  CodeRef{G<uint>(0x0600606c)}(3, 0, 3);
  const uint bank = param_1 == 0 ? 0 : 0x20000;
  CodeRef{G<uint>(0x06006108)}(0x060633f0 + (uint)param_1 * 0x10);
  CodeRef{G<uint>(0x06006070)}(4, 7, 0);
  CodeRef{G<uint>(0x06006070)}(8, 0, 0);
  CodeRef{G<uint>(0x06006070)}(0x10, 0, 0);
  SatStack frame;
  const ScrollBlock b{frame.alloc<uint>(7).addr};
  b.byte_at(0, 0);
  b.byte_at(2, 1);
  b.byte_at(1, 0);
  b.byte_at(6, 0);
  b.byte_at(8, 1);
  b.byte_at(5, 0);
  b.byte_at(3, 0);
  b.word_at(10, 0xc);
  b.maps(0x25e40000, 0x25e42000, 0x25e44000, 0x25e46000);
  CodeRef{G<uint>(0x06006068)}(4, b.addr);
  b.byte_at(5, 0);
  b.byte_at(2, 0);
  b.word_at(10, 0);
  b.maps(0x25e48000 + bank, 0x25e4c000 + bank, 0x25e48000 + bank, 0x25e4c000 + bank);
  CodeRef{G<uint>(0x06006068)}(8, b.addr);
  b.byte_at(5, 1);
  b.maps(0x25e50000 + bank, 0x25e54000 + bank, 0x25e50000 + bank, 0x25e54000 + bank);
  CodeRef{G<uint>(0x06006068)}(0x10, b.addr);
}

// 0x0606a364: NBG1's scroll screen set (service +0x68, 8) with maps at 0x25E48000/4A000/4C000/4E000; returns the
// service's r0.
undefined4 f_0606a364()
{
  SatStack frame;
  const ScrollBlock b{frame.alloc<uint>(7).addr};
  b.byte_at(0, 1);
  b.byte_at(2, 1);
  b.byte_at(1, 0);
  b.byte_at(6, 0);
  b.byte_at(8, 1);
  b.byte_at(5, 0);
  b.byte_at(3, 0);
  b.word_at(10, 0);
  b.maps(0x25e48000, 0x25e4a000, 0x25e4c000, 0x25e4e000);
  return CodeRef{G<uint>(0x06006068)}(8, b.addr);
}

// 0x0606a3e4: load the picture set of the next screen: TTL file name 0x06073D24 (service +0x1A4), the file at
// 0x06073D0C to 0x00230000 (hook +0xEC; on failure hang), palettes of blocks 0x30, 0x30, 0x2e (banks 4-6) and of blocks
// 0x36, 0x3a, 0x3a, 0x43, 0x4a, 0x7e to bank 7 (entries 0x40, 0x50, 0x70..0xa0; a halved copy of 0x25F00E80 goes to
// 0x25F00EC0 between the second and third), the map of block 0x2f (+0x2C4) at 0x25E48000 (88x56), the item picture
// 0x06069D82(0) and then 0x0606A0FC(0).
void f_0606a3e4()
{
  const uint data = 0x00230000;
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x06073d24);
  if ((int)CodeRef{G<uint>(0x060060ec)}(0x06073d0c, data) < 0) {
    f_060672fa();
  }
  f_060693f2(4, 0, 0x100, f_06069392(data, 0x30) + 4);
  f_060693f2(5, 0, 0x100, f_06069392(data, 0x30) + 4);
  f_060693f2(6, 0, 0x100, f_06069392(data, 0x2e) + 4);
  f_060693f2(7, 0x40, 0x10, f_06069392(data, 0x36) + 4);
  f_060693f2(7, 0x50, 0x10, f_06069392(data, 0x3a) + 4);
  f_0606a804(P<ushort>(0x25f00e80), P<ushort>(0x25f00ec0), 0x10);
  f_060693f2(7, 0x70, 0x10, f_06069392(data, 0x3a) + 4);
  f_060693f2(7, 0x80, 0x10, f_06069392(data, 0x43) + 4);
  f_060693f2(7, 0x90, 0x10, f_06069392(data, 0x4a) + 4);
  f_060693f2(7, 0xa0, 0x10, f_06069392(data, 0x7e) + 4);
  f_06069414(0, 0, 0x25e48000, P<short>(f_06069392(data, 0x2f) + 0x2c4), 2, 6, 0x58, 0x38);
  f_06069d82(0);
  f_0606a0fc(0);
}

// 0x0606a550: clear the 16 longs at 0x25E00000, load the file named at 0x06073D30 (service +0x1A4), the palettes of
// blocks 1, 2, 3 of 0x00288000 (bank 4, entries 0, 0x10, 0x20) and block 0 (bank 5), set up planes 8 and 0x20 (hook
// +0x70), draw the maps of blocks 5 (+0x2C4, at 0x25E50000, 88x56) and 8 (twice at (0, 0x2d) and (0x40, 0x2d) of
// 0x25E58000, 0x34x3), the item picture 0x06069D82(0) and finish with 0x0606A364.
void f_0606a550()
{
  const uint data = 0x00288000;
  for (uint address = 0x25e00000; address < 0x25e00040; address += 4) {
    G<uint>(address) = 0;
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x06073d30);
  f_060693f2(4, 0, 0x10, f_06069392(data, 1) + 4);
  f_060693f2(4, 0x10, 0x10, f_06069392(data, 2) + 4);
  CodeRef{G<uint>(0x06006070)}(8, 4, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, 4, 0);
  f_060693f2(5, 0, 0x100, f_06069392(data, 0) + 4);
  f_06069414(0, 0, 0x25e50000, P<short>(f_06069392(data, 5) + 0x2c4), 2, 5, 0x58, 0x38);
  f_060693f2(4, 0x20, 0x10, f_06069392(data, 3) + 4);
  f_06069414(0, 0x2d, 0x25e58000, P<short>(f_06069392(data, 8) + 4), 2, 2, 0x34, 3);
  f_06069414(0x40, 0x2d, 0x25e58000, P<short>(f_06069392(data, 8) + 0x13c), 2, 2, 0x34, 3);
  f_06069d82(0);
  f_0606a364();
}

// 0x0606a68c: the three digits (hundreds, tens, ones) of param_1 % 1000 drawn at (param_2 + 2 * n, param_3) of NBG1's
// map from block 7 of 0x00288000 (8 bytes a digit); leading zeros are blanked (0x06069680), the ones digit never.
void f_0606a68c(undefined4 param_1, int param_2, undefined4 param_3)
{
  int digits[3];
  digits[0] = (int)f_06063c74(1000, (uint)param_1);
  digits[1] = (int)f_06063c74(100, (uint)digits[0]);
  digits[2] = (int)f_06063c74(10, (uint)digits[1]);
  digits[0] = (int)f_06063b90(100, (uint)digits[0]);
  digits[1] = (int)f_06063b90(10, (uint)digits[1]);
  bool started = false;
  for (int i = 0; i < 3; i++) {
    if (digits[i] != 0 || i == 2) {
      started = true;
    }
    if (started) {
      const int block = f_06069392(0x00288000, 7);
      f_06069414(param_2, (int)param_3, 0x25e48000, P<short>((uint)(block + digits[i] * 8 + 4)), 2, 1, 2, 2);
    }
    else {
      f_06069680(param_2, (int)param_3, 0x25e48000, 0, 2, 2);
    }
    param_2 += 2;
  }
}

// 0x0606a764: one of six 0x25-by-10 pictures at NBG1's map (x 4 for 0-2, 0x31 for 3-5; y 0xe + 10 per row): the
// picture param_1 (0x2e4 bytes each) of block 6 of 0x00288000, or blanked when param_2 is 0.
void f_0606a764(uint param_1, int param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_3;
  (void)param_4;
  int x;
  uint row;
  if (param_1 < 3) {
    x = 4;
    row = param_1;
  }
  else {
    x = 0x31;
    row = param_1 - 3;
  }
  const int y = (int)(row * 10 + 0xe);
  if (param_2 == 0) {
    f_06069680(x, y, 0x25e48000, 0, 0x25, 10);
  }
  else {
    const int block = f_06069392(0x00288000, 6);
    f_06069414(x, y, 0x25e48000, P<short>((uint)(block + (int)param_1 * 0x2e4 + 4)), 2, 0, 0x25, 10);
  }
}

// 0x0606a804: param_3 RGB555 colours from param_1 to param_2, each component halved.
void f_0606a804(Ptr<ushort> param_1, Ptr<ushort> param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    const uint c = *param_1;
    const uint red = (c & 0x1f) >> 1;
    const uint green = ((c & 0x3e0) >> 5) >> 1;
    const uint blue = (uint)f_0606421e((int)(c & 0x7c00));
    *param_2 = (ushort)(red | (green << 5) | (((blue & 0xffff) >> 1) << 10));
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x0606a86c: a panel on NBG2's map (0x25E50000): a 0x21x0x1d blank at (0 or 0x28, 0x10) for param_1, the palette
// (4 or 5) loaded from block 0x30/0x34/0x32 of 0x00230000 and the picture from block 0x31/0x35/0x33 for param_2 0-2.
void f_0606a86c(int param_1, int param_2)
{
  int x;
  int palette;
  if (param_1 == 0) {
    x = 0;
    palette = 4;
  }
  else {
    x = 0x28;
    palette = 5;
  }
  f_06069680(x, 0x10, 0x25e50000, 0, 0x21, 0x1d);
  int picture;
  int pal_block;
  int w;
  int h;
  int y;
  if (param_2 == 0) {
    picture = 0x31;
    w = 0x21;
    h = 0x1b;
    x += 6;
    y = 0x13;
    pal_block = 0x30;
  }
  else if (param_2 == 1) {
    picture = 0x35;
    w = 0x24;
    h = 0x1c;
    x += 4;
    y = 0x11;
    pal_block = 0x34;
  }
  else if (param_2 == 2) {
    picture = 0x33;
    w = 0x1d;
    h = 0x1d;
    x += 7;
    y = 0x12;
    pal_block = 0x32;
  }
  else {
    return;
  }
  f_060693f2(palette, 0, 0x100, f_06069392(0x00230000, pal_block) + 4);
  f_06069414(x, y, 0x25e50000, P<short>((uint)(f_06069392(0x00230000, picture) + 4)), 2, palette, w, h);
}

// 0x0606a94c: the header strip on NBG0's map (0x25E40000) at x 6 (param_1 0) or 0x2e: blanked 0x1e x 4 at y 0xc, the
// banner from block 0x44/0x45, and, when param_3 != -1, the number by 0x0606aa04 and the name from block
// 0x46 + byte [0x06004e43 + param_3 + (sbyte)(param_1 * 3)].
void f_0606a94c(int param_1, undefined4 param_2, int param_3)
{
  int x;
  int banner;
  if (param_1 == 0) {
    x = 6;
    banner = 0x44;
  }
  else {
    x = 0x2e;
    banner = 0x45;
  }
  f_06069680(x, 0xc, 0x25e40000, 0, 0x1e, 4);
  f_06069414(x, 0xc, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, banner) + 4)), 2, 8, 4, 4);
  if (param_3 != -1) {
    f_0606aa04((int)param_2, x + 6);
    const int index = (sbyte)(param_1 * 3);
    const int name = G<uchar>(0x06004e43 + (uint)(index + param_3)) + 0x46;
    f_06069414(x + 0xb, 0xc, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, name) + 4)), 2, 8, 0xb, 4);
  }
}

// 0x0606aa04: the two-part picture at (param_2, 0xc) of NBG0's map: block 0x36 (counter 0x06075290 % 40 below 20) or
// 0x37 of 0x00230000 loaded to colour RAM (hook +0x38, 0x740, 16 colours), then blocks 0x38 and 0x39 drawn 0x10
// cells apart with palette 4 (param_1 == 1) or 6.
void f_0606aa04(int param_1, int param_2)
{
  const int phase = f_06063c38(40, G<int>(0x06075290));
  const int colours = phase < 20 ? 0x36 : 0x37;
  CodeRef{G<uint>(0x06006038)}(0x740, 0x10, f_06069392(0x00230000, colours) + 4);
  const int palette = param_1 == 1 ? 4 : 6;
  for (int block = 0x38; block < 0x3a; block++) {
    f_06069414(param_2, 0xc, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, block) + 4)), 2, palette, 4, 4);
    param_2 += 0x10;
  }
}

namespace {

// 0x0606acc0 (reached by a branch from 0x0606aac6, no function of its own): copy the 16 colours of block 0x3a of
// 0x00230000 (from offset 4) to 0x06075700, each brightened by a triangle wave of the counter 0x06075290 (period 14,
// times 4), and load them to colour RAM (hook +0x38, 0x750); returns the hook's r0.
uint cycle_colours()
{
  uint offset = 4;
  for (uint p = 0x06075700; p < 0x06075720; p += 2) {
    const int block = f_06069392(0x00230000, 0x3a);
    G<ushort>(p) = G<ushort>((uint)(block + (int)offset));
    int k = f_06063c38(14, G<int>(0x06075290));
    if (k > 7) {
      k = 14 - k;
    }
    G<ushort>(p) = (ushort)f_06068fda(G<ushort>(p), k << 2);
    offset += 2;
  }
  return CodeRef{G<uint>(0x06006038)}(0x750, 0x10, 0x06075700);
}

}  // namespace

// 0x0606aac6: the ten items of a menu page on NBG0's map for player param_1 (x 4, or 0x2e and +0x28 for 1) and page
// param_2 (0-2; others return it unchanged): the selected one (byte 0x0607528E when 0x0607528C is 1) in palette 5,
// the others 7, the item pictures from block (0x060633E4 table) of 0x00230000; then cycle_colours().
int f_0606aac6(int param_1, int param_2)
{
  int x;
  int shift;
  if (param_1 == 0) {
    x = 4;
    shift = 0;
    f_06069680(4, 0x14, 0x25e40000, 0, 0x58, 0x1e);
  }
  else {
    x = 0x2e;
    shift = 0x28;
  }
  if (param_2 != 0 && param_2 != 1 && param_2 != 2) {
    return param_2;
  }
  int page = G<uchar>(0x06004e43 + (uint)((int)(sbyte)(param_1 * 3) + param_2));
  if (page == 3) {
    page += param_1;
  }
  int selected;
  if (G<uchar>(0x0607528c + (uint)param_1) == 1) {
    selected = G<sbyte>(0x0607528e + (uint)param_1);
    f_06069414(x, 0x2f, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, 0x4b) + 4)), 2, 9, 0x26, 3);
  }
  else {
    selected = -1;
    if (param_2 == 1 || param_2 == 2) {
      f_06069414(x, 0x2f, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, 0x4c) + 4)), 2, 9, 0x26, 3);
    }
  }
  const uint images = 0x060634c8 + (uint)(param_2 * 0x32 + (int)(sbyte)(page * 10));
  const uint positions = 0x06073cac + (uint)(int)(sbyte)(param_2 * 20);
  for (int i = 0; i < 10; i++) {
    if (param_2 == 1 && (i == 6 || i == 7)) {
      continue;
    }
    const int palette = i == selected ? 5 : 7;
    const int block = G<sbyte>(0x060633e4 + (uint)(int)G<sbyte>(images + (uint)i));
    const uint pos = positions + (uint)i * 2;
    f_06069414((int)G<sbyte>(pos) + shift, (int)G<sbyte>(pos + 1), 0x25e40000,
               P<short>((uint)(f_06069392(0x00230000, block) + 4)), 2, palette, 0xe, 2);
  }
  return (int)cycle_colours();
}

// 0x0606ad40: the picture of block 0x7f of 0x00230000 at (0x32, 0x1a) of NBG0's map, 0x17 x 4 cells, palette 10;
// returns 0x06069414's r0.
undefined4 f_0606ad40(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_1;
  (void)param_2;
  (void)param_3;
  (void)param_4;
  return (undefined4)f_06069414(0x32, 0x1a, 0x25e40000, P<short>((uint)(f_06069392(0x00230000, 0x7f) + 4)), 2, 10,
                                0x17, 4);
}

// 0x0606ad98: the four scroll screens set for the title: colour set 0x060633D4 (+0x108), priorities (+0x70) 7, 7, 7,
// 0 for NBG0-3, four values through hook +0x3C (8 6, 4 5, 0x10 3, 0x20 2) and each screen's maps (+0x68) at
// 0x25E40000/0x25E48000/0x25E50000/0x25E58000.
void f_0606ad98()
{
  CodeRef{G<uint>(0x06006108)}(0x060633d4);
  CodeRef{G<uint>(0x06006070)}(4, 7, 0);
  CodeRef{G<uint>(0x06006070)}(8, 7, 0);
  CodeRef{G<uint>(0x06006070)}(0x10, 7, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, 0, 0);
  CodeRef{G<uint>(0x0600603c)}(8, 6);
  CodeRef{G<uint>(0x0600603c)}(4, 5);
  CodeRef{G<uint>(0x0600603c)}(0x10, 3);
  CodeRef{G<uint>(0x0600603c)}(0x20, 2);
  SatStack frame;
  const ScrollBlock b{frame.alloc<uint>(7).addr};
  b.byte_at(0, 0);
  b.byte_at(2, 1);
  b.byte_at(1, 0);
  b.byte_at(6, 0);
  b.byte_at(8, 1);
  b.byte_at(5, 0);
  b.byte_at(3, 0);
  b.word_at(10, 0xc);
  b.maps(0x25e40000, 0x25e42000, 0x25e44000, 0x25e46000);
  CodeRef{G<uint>(0x06006068)}(4, b.addr);
  b.maps(0x25e48000, 0x25e4a000, 0x25e4c000, 0x25e4e000);
  CodeRef{G<uint>(0x06006068)}(8, b.addr);
  b.maps(0x25e50000, 0x25e52000, 0x25e54000, 0x25e56000);
  CodeRef{G<uint>(0x06006068)}(0x10, b.addr);
  b.byte_at(5, 1);
  b.word_at(10, 4);
  b.maps(0x25e58000, 0x25e5a000, 0x25e5c000, 0x25e5e000);
  CodeRef{G<uint>(0x06006068)}(0x20, b.addr);
}

// 0x0606ae98: a jump to the code at G<0x060060F8> with r4 = 0x06073D3C (its return is this function's).
void f_0606ae98()
{
  CodeRef{G<uint>(0x060060f8)}(0x06073d3c);
}

// 0x0606aef4: load the palette of block 0x4d of 0x00230000 to colour RAM 0x600 (hook +0x38, 0x100 colours), gather the
// palettes of ten more blocks (0x54, 0x64, 0x7b, 0x82, 0x6a, 0x6b, 0x6c, 0x6d, 0x66, 0x67) into 0x060754E0 + 0x20 * n
// halved (0x06068C68), halve 0x30 colours of it into 0x06075540 (0x0606A804), load that set to colour RAM 0x700, run
// hooks +0x24 and +0x7C (2), draw the map of block 0 (+0x2C4) of 0x060C0000 at 0x25E58000 (88x56) and finish with
// 0x0606B07C.
void f_0606aef4()
{
  const uint data = 0x00230000;
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, f_06069392(data, 0x4d) + 4);
  struct Palette {
    uint dest;
    int block;
  };
  static constexpr Palette palettes[] = {{0x060754e0, 0x54}, {0x06075500, 0x64}, {0x06075520, 0x7b},
                                         {0x060755c0, 0x82}, {0x060755e0, 0x6a}, {0x06075600, 0x6b},
                                         {0x06075620, 0x6c}, {0x06075640, 0x6d}, {0x060756a0, 0x66},
                                         {0x060756c0, 0x67}};
  for (const Palette& p : palettes) {
    f_06068c68(P<undefined2>(p.dest), P<undefined2>(f_06069392(data, p.block) + 4), 0x10);
  }
  f_0606a804(P<ushort>(0x060754e0), P<ushort>(0x06075540), 0x30);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x100, 0x060754e0);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
  f_06069414(0, 0, 0x25e58000, P<short>(f_06069392(0x060c0000, 0) + 0x2c4), 2, 6, 0x58, 0x38);
  f_0606b07c();
}

}  // namespace spe::game
