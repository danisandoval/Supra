#include "game/functions.h"

namespace spe::game {

// 0x360700b0: clear 0x20 units at three VDP2 addresses (0x25e00000, 0x25e20000, 0x25e60000), call the loader at
// offset 0x1a4 of the table at 0x06002000 with one of two blocks (param_1 == 0: 0x06073308, else 0x06073314), then
// tail-call the service at 0x06006038 (0x600, 0x100, 0x06098200)
void f_360700b0(int param_1)

{
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e00000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e20000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e60000)), 0, 0x20);
  const uint32_t loader = G<uint>(G<uint>(0x06002000) + 0x1a4);
  if (param_1 == 0) {
    CodeRef{loader}(0x06073308);
  }
  else {
    CodeRef{loader}(0x06073314);
  }
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, 0x06098200);
}

// 0x36070106: clear 0x06076748 and 0x0607674c, then copy 0x1340 halfwords from entry 0 of the table at 0x060a8000
// (past its 4-byte header) to 0x060740c8
void f_36070106()

{
  G<int>(0x06076748) = 0;
  G<int>(0x0607674c) = 0;
  const int entry = f_360711b8(0x060a8000, 0);
  uint32_t src = entry + 4;
  uint32_t dst = 0x060740c8;
  for (int n = 0x1340; n != 0; n--) {
    G<ushort>(dst) = G<ushort>(src);
    src += 2;
    dst += 2;
  }
}

// 0x36070136: one step of the wipe of the 88x56 picture at 0x060740c8: move the counter at 0x06076748 on by 6, fill
// each row from the left with entry (0x0607674c) of the table at 0x060a8000 (or 0xffff once the counter is past
// 0x90) up to a diagonal edge with a dithered band, send the picture to 0x25e48000; returns 0 while wiping in, 2 from
// 0x90, 1 past 0x120 (param_1 is not read)
int f_36070136(int param_1)

{
  const int entry = f_360711b8(0x060a8000, G<int>(0x0607674c));
  uint32_t dst = 0x060740c8;
  int band = 0x10;
  uint32_t src = entry + 4;
  const int counter = G<int>(0x06076748) + 6;
  G<int>(0x06076748) = counter;
  int edge = counter;
  if (0x90 < edge) {
    edge = counter - 0x90;
  }
  if (0x90 < edge) {
    edge = 0x90;
  }
  for (int row = 0; row < 0x38; row++) {
    int filled = edge - row;
    if (filled > 0x58) {
      filled = 0x58;
    }
    else if (filled < 0) {
      filled = 0;
    }
    for (int col = 0; col < 0x58; col++) {
      if ((col < filled) || ((col < filled + band) && (((col + row) & 1) != 0))) {
        if (G<int>(0x06076748) <= 0x90) {
          G<ushort>(dst) = G<ushort>(src);
        }
        else {
          G<ushort>(dst) = 0xffff;
        }
      }
      else if (G<int>(0x06076748) <= 0x90) {
        G<ushort>(dst) = 0xffff;
      }
      else {
        G<ushort>(dst) = G<ushort>(src);
      }
      src += 2;
      dst += 2;
    }
    if (filled == 0) {
      band = band - 1;
      if (band < 0) {
        band = 0;
      }
    }
  }
  f_36071422(as<Ptr<short>>(P<undefined1>(0x25e48000)), as<Ptr<short>>(P<undefined1>(0x060740c8)), 2, 6);
  if (G<int>(0x06076748) > 0x120) {
    return 1;
  }
  if (G<int>(0x06076748) >= 0x90) {
    return 2;
  }
  return 0;
}

// 0x3607026a: tail-call the routine at offset 0x1a4 of the table at 0x06002000 with the block at 0x06073320
void f_3607026a()

{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x06073320);
}

// 0x36070290: set up the screen: clear three VDP2 areas, copy the palettes of the table at 0x060ac000 into 0x06076750
// and on (one of them halved by 0x36070458), hand the blocks to the loader at 0x06006038, draw the picture at 0x25e50000,
// then draw both players' boxes with 0x36070526 and the rest with 0x360704c0
void f_36070290()

{
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e00000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e20000)), 0, 0x20);
  f_3607238c(as<Ptr<undefined2>>(P<undefined1>(0x25e60000)), 0, 0x20);
  // copy 16 colours of entry `index` of the table at 0x060ac000 to `dest`
  const auto copy_palette = [](int index, uint dest) {
    const int entry = f_360711b8(0x060ac000, index);
    f_36072370(as<Ptr<undefined2>>(P<undefined1>(dest)), as<Ptr<undefined2>>(entry + 4), 0x10);
  };
  copy_palette(0, 0x06076750);
  copy_palette(G<int>(0x06073fc4) == 1 ? 2 : 1, 0x06076770);
  copy_palette(0x3a, 0x06076790);
  copy_palette(0xf, 0x060767b0);
  copy_palette(0x13, 0x060767d0);
  f_36070458(as<Ptr<ushort>>(P<undefined1>(0x06076790)), as<Ptr<ushort>>(P<undefined1>(0x060767f0)), 0x30);
  copy_palette(0x16, 0x06076850);
  copy_palette(0x26, 0x06076890);
  copy_palette(0x28, 0x060768b0);
  copy_palette(0x3c, 0x06076910);
  copy_palette(0x3b, 0x06076930);
  CodeRef{G<uint>(0x06006038)}(0x700, 0x100, 0x06076750);
  int entry = f_360711b8(0x060ae000, 1);
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, entry + 4);
  entry = f_360711b8(0x060ae000, G<char>(0x06004e5c) + 0x14);
  CodeRef{G<uint>(0x06006038)}(0x200, 0x100, entry + 4);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
  entry = f_360711b8(0x060ae000, 0);
  f_360711e6(0, 0, 0x25e50000, as<Ptr<short>>(entry + 0x2c4), 2, 5, 0x58, 0x38);
  for (int i = 0; i < 2; i++) {
    f_36070526(i, 8);
  }
  f_360704c0();
}

// 0x36070458: halve each of the param_3 colour components of the 5-5-5 colours at param_1 into param_2 (the shift by 10
// is the compiler's helper 0x0606e4c2)
void f_36070458(Ptr<ushort> param_1, Ptr<ushort> param_2, int param_3)

{
  for (int i = 0; i < param_3; i++) {
    const uint colour = *param_1;
    const uint low = (colour & 0x1f) >> 1 | (((colour & 0x3e0) >> 5) >> 1) << 5;
    const uint high = (((colour & 0x7c00) >> 10) >> 1) << 10;
    *param_2 = (ushort)(low | high);
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x360704c0: draw both players' pieces (0x36070888, 0x36072062 at line 14 + 44 i, 0x360721b0 at 8 + 54 i), then the
// shared ones (0x360709de, 0x36070b14, 0x36070c68, 0x36070d10, 0x36070f1a, 0x36070ff2) and tail-call 0x06071108
void f_360704c0()

{
  for (int i = 0; i < 2; i++) {
    f_36070888(i, 0, 8, 0);
    f_36072062(i, i * 0x2c + 0xe, 0x14);
    f_360721b0(i, i * 0x36 + 8, 0x1b, 0);
  }
  f_360709de(0x1d, 0x18, 0, 0);
  f_36070b14(0, 0, 0, 0);
  f_36070c68(0, 0, 0, 0);
  f_36070d10();
  f_36070f1a(0x1d, 0x18);
  f_36070ff2();
  f_36071108();
}

// 0x36070526: draw the two boxes of player param_1 at line param_2 + 7 of the map at 0x25e40000 (columns 4 and 0x27, 0x2a
// further on for player 1): plain blocks when the player's word at 0x06074014 is set (or it is player 1 and the byte at
// 0x06004e39 is 8), else the pictures 0x11 and 0x12
void f_36070526(int param_1, int param_2)

{
  const int column = param_1 == 0 ? 0 : 0x2a;
  f_36070618(param_1, param_2, 0);
  const bool set = G<int>(0x06074014 + param_1 * 4) != 0;
  int colour = set ? 3 : 0;
  param_2 = param_2 + 7;
  if ((G<char>(0x06004e39) == 8 && param_1 == 1) || set) {
    f_3607134a(column + 4, param_2, 0x25e40000, 0, 4, 3);
    f_3607134a(column + 0x27, param_2, 0x25e40000, 0, 4, 3);
  }
  else {
    colour = colour + 3;
    int entry = f_360711b8(0x060ac000, 0x11);
    f_360711e6(column + 4, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colour, 4, 3);
    entry = f_360711b8(0x060ac000, 0x12);
    f_360711e6(column + 0x27, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colour, 4, 3);
  }
}

// 0x36070618: draw the panel of player param_1 at line param_2 of the maps at 0x25e40000 and 0x25e58000, with the loader
// at 0x06006038 taking its colours: the pieces come from the player's state word (0x06006228 + 0x24 a player) through
// the tables at 0x060732e2, 0x060732ee and 0x060732fa when param_3 is 1, else from it and the flags at 0x0607402a and
// 0x06074025 (a flagged player shows pieces 7, 14 and 8)
void f_36070618(int param_1, int param_2, int param_3)

{
  const int slot = (int8_t)(param_1 * 0x24);
  int pieceA;
  int pieceB;
  int pieceC;
  if (param_3 == 1) {
    const int state = G<int>(0x06006228 + slot);
    pieceA = G<char>(0x060732e2 + state);
    pieceB = G<char>(0x060732ee + state);
    pieceC = G<char>(0x060732fa + state);
  }
  else if (G<char>(0x0607402a + param_1) == 1) {
    pieceA = 7;
    pieceB = 0xe;
    pieceC = 8;
  }
  else {
    const int state = G<int>(0x06006228 + slot);
    pieceA = state;
    if (state >= 0 && state <= 2 && G<char>(0x06074025 + param_1) == 1) {
      pieceA = state + 4;
    }
    pieceB = state + 10;
    pieceC = state + 6;
  }
  const int column = param_1 == 0 ? 0 : 0x2a;
  const int palette = param_1 + 3;
  int boxPicture = palette;
  int boxWidth = 8;
  if (G<int>(0x06073fc4) == 1 && param_1 == 1) {
    boxPicture = 5;
    boxWidth = 9;
  }
  int entry = f_360711b8(0x060ac000, boxPicture);
  f_360711e6(column + 4, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, param_1, boxWidth, 4);
  f_3607134a(column + 0xd, param_2, 0x25e40000, 0, 0x1f, 3);
  entry = f_360711b8(0x060ac000, pieceC);
  CodeRef{G<uint>(0x06006038)}((param_1 + 0xc) * 0x10 + 0x700, 0x10, entry + 4);
  entry = f_360711b8(0x060ac000, pieceB);
  f_360711e6(column + 0xd, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, param_1 + 0xc, 0x1c, 3);
  int picture = pieceA;
  if (G<char>(0x0607402a + param_1) == 1 && G<char>(0x06074025 + param_1) == 1) {
    picture = pieceA + 1;
    if (param_1 == 1 && G<int>(0x06073fc4) == 1 && G<int>(0x0600694c) == 0) {
      picture = pieceA + 2;
    }
  }
  entry = f_360711b8(0x060ae000, picture + 10);
  CodeRef{G<uint>(0x06006038)}(palette * 0x100, 0x100, entry + 4);
  f_3607084e(param_1, pieceA);
  const int add = param_1 == 0 ? 0xc00 : 0xe00;
  entry = f_360711b8(0x060ae000, pieceA + 2);
  f_360711e6(column + 7, param_2 + 4, 0x25e58000, as<Ptr<short>>(entry + 4), add, palette, 0x20, 8);
}

// 0x3607084e: copy the longwords of entry param_2 of the table at 0x06080000 (its size word >> 2 of them) to the VDP2
// area 0x25e38000 (param_1 == 0) or 0x25e3c000; returns the entry
Ptr<uint> f_3607084e(int param_1, undefined4 param_2)

{
  Ptr<undefined4> dst = as<Ptr<undefined4>>(P<undefined1>(param_1 == 0 ? 0x25e38000 : 0x25e3c000));
  const int base = f_360711b8(0x06080000, param_2);
  Ptr<uint> entry = as<Ptr<uint>>(base);
  const uint count = *entry >> 2;
  Ptr<undefined4> src = as<Ptr<undefined4>>(base + 4);
  for (uint i = 0; i < count; i++) {
    *dst = *src;
    dst = dst + 1;
    src = src + 1;
  }
  return entry;
}

// 0x36070888: draw the pieces of player param_1 on the map at 0x25e40000 at (param_2 + 0x12, param_3 + 0xf): two
// pictures (0x14, 0x15; or plain blocks when the player's bytes at 0x0607402a and 0x06074025 are both 1), lit by the
// player's word at 0x06074014, the tick word at 0x06074048 and the bit 0 of the word at 0x06006224 + 0x24 per player;
// param_4 selects the layout (the second one for the two-player pair); nothing is drawn for player 1 when param_4 == 0 and
// the word at 0x06073fc4 is 1
void f_36070888(int param_1, int param_2, int param_3, int param_4)

{
  if (param_4 == 0 && G<int>(0x06073fc4) == 1 && param_1 == 1) {
    return;
  }
  int colourA;
  int colourB;
  const int state = G<int>(0x06074014 + param_1 * 4);
  // 0x0606e314 is the compiler's unsigned remainder
  if (state <= 3 && (state < 2 || G<uint>(0x06074048) % 40 >= 20)) {
    colourA = 3;
    colourB = 3;
  }
  else if ((G<uint>(0x06006224 + (int8_t)(param_1 * 0x24)) & 1) != 0) {
    colourA = 3;
    colourB = 0;
  }
  else {
    colourA = 0;
    colourB = 3;
  }
  if (param_1 != 0) {
    param_2 = 0x2a;
  }
  int x = param_2 + 0x12;
  int y = param_3 + 0xf;
  if (G<char>(0x0607402a + param_1) == 1 && G<char>(0x06074025 + param_1) == 1) {
    if (param_4 == 0) {
      f_3607134a(x, y, 0x25e40000, 0, 0xc, 3);
    }
    else {
      f_3607134a(x, y, 0x25e40000, 0, 6, 6);
    }
    return;
  }
  int entry = f_360711b8(0x060ac000, 0x14);
  f_360711e6(x, y, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colourA + 4, 6, 3);
  if (param_4 == 0) {
    x = param_2 + 0x18;
  }
  else {
    y = param_3 + 0x12;
  }
  entry = f_360711b8(0x060ac000, 0x15);
  f_360711e6(x, y, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colourB + 4, 6, 3);
}

// 0x360709de: draw the picture 0x19 + (the byte at 0x06002400 + 0x2a5c, 0x2a60 when the byte at 0x06004e39 is 2) of
// the table at 0x060ae000 at (param_1, param_2) of the map at 0x25e58000, then pictures 0x17 at (0x10, 0x29), 0x36070aa0
// at (0x1e, 0x29) (colour 9 when either word at 0x06074014 is 4, else 2) and 0x29 at (0x37, 0x24); the last two
// arguments are not used
void f_360709de(undefined4 param_1, undefined4 param_2, undefined4, undefined4)

{
  const int variant = G<char>(0x06002400 + (G<char>(0x06004e39) == 2 ? 0x2a60 : 0x2a5c));
  int entry = f_360711b8(0x060ae000, variant + 0x19);
  f_360711e6(param_1, param_2, 0x25e58000, as<Ptr<short>>(entry + 4), 2, 2, 0x1e, 0x10);
  entry = f_360711b8(0x060ac000, 0x17);
  f_360711e6(0x10, 0x29, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 8, 0xc, 3);
  const int colour = (G<int>(0x06074014) == 4 || G<int>(0x06074018) == 4) ? 9 : 2;
  f_36070aa0(0x1e, 0x29, colour, 0);
  entry = f_360711b8(0x060ac000, 0x29);
  f_360711e6(0x37, 0x24, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 0xb, 4, 5);
}

// 0x36070aa0: draw picture 0x18 of the table at 0x060ac000, the variant picked by the byte at 0x06002400 + 0x2a5c (0x2a60
// when the byte at 0x06004e39 is 2; 0x54 halfwords a variant), at (param_1, param_2) of the map at 0x25e40000 with the
// colour param_3; the fourth argument is not used
void f_36070aa0(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4)

{
  const int variant = G<char>(0x06002400 + (G<char>(0x06004e39) == 2 ? 0x2a60 : 0x2a5c));
  const int entry = f_360711b8(0x060ac000, 0x18);
  f_360711e6(param_1, param_2, 0x25e40000, as<Ptr<short>>(entry + variant * 0xa8 + 4), 2, param_3, 0x1c, 3);
}

// 0x36070b14: take entry 0x19 of the table at 0x060ac000, call 0x360711e6 on it (to 0x25e40000), then run 0x36070b50
// for 0 and 1; the four arguments are not used
void f_36070b14(undefined4, undefined4, undefined4, undefined4)

{
  const int entry = f_360711b8(0x060ac000, 0x19);
  f_360711e6(0x14, 0x2c, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 8, 8, 3);
  for (int i = 0; i < 2; i++) {
    f_36070b50((char)i);
  }
}

// 0x36070b50: draw the picture of player param_1 (0 or 1) at line 0x2c, column 0x1e (0x2c for player 1): lit (9 or 2
// by whether either word at 0x06074014 is 5) when the player is the one the byte at 0x06002400 + 0x2a5d (0x2a61 when the
// byte at 0x06004e39 is 2) names, else 5; the picture comes from the byte table at 0x060732d8 (0x060732da)
void f_36070b50(char param_1)

{
  const bool two = G<char>(0x06004e39) == 2;
  const uint table = two ? 0x060732da : 0x060732d8;
  const int selected = G<char>(0x06002400 + (two ? 0x2a61 : 0x2a5d));
  const int x = param_1 == 1 ? 0x2c : 0x1e;
  int colour;
  if (param_1 == selected) {
    colour = (G<int>(0x06074014) == 5 || G<int>(0x06074018) == 5) ? 9 : 2;
  }
  else {
    colour = 5;
  }
  f_36070ba4(x, 0x2c, colour, G<char>(table + param_1));
}

// 0x36070ba4: draw at (param_1, param_2) of the map at 0x25e40000: with param_4 == -1 the picture 0x36, else the
// param_4th picture (12 halfwords each) of 0x1a followed by 0x1b two columns on; param_3 is the colour
void f_36070ba4(int param_1, undefined4 param_2, undefined4 param_3, int param_4)

{
  if (param_4 == -1) {
    const int entry = f_360711b8(0x060ac000, 0x36);
    f_360711e6(param_1, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, param_3, 0xe, 3);
    return;
  }
  int entry = f_360711b8(0x060ac000, 0x1a);
  f_360711e6(param_1, param_2, 0x25e40000, as<Ptr<short>>(entry + param_4 * 12 + 4), 2, param_3, 2, 3);
  entry = f_360711b8(0x060ac000, 0x1b);
  f_360711e6(param_1 + 2, param_2, 0x25e40000, as<Ptr<short>>(entry + 4), 2, param_3, 8, 3);
}

// 0x36070c68: draw pictures 0x1c, 0x1d and 0x1e at line 0x2f, columns 0x11, 0x24 and 0x2e of the map at 0x25e40000; the
// colours are 5, or 9 / 2 by whether either word at 0x06074014 is 6, with the pair swapped by the byte at 0x06004e5e;
// the four arguments are not used
void f_36070c68(undefined4, undefined4, undefined4, undefined4)

{
  const int lit = (G<int>(0x06074014) == 6 || G<int>(0x06074018) == 6) ? 9 : 2;
  int second;
  int third;
  if (G<char>(0x06004e5e) == 1) {
    second = lit;
    third = 5;
  }
  else {
    second = 5;
    third = lit;
  }
  int entry = f_360711b8(0x060ac000, 0x1c);
  f_360711e6(0x11, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 8, 0xb, 3);
  entry = f_360711b8(0x060ac000, 0x1d);
  f_360711e6(0x24, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, second, 5, 3);
  entry = f_360711b8(0x060ac000, 0x1e);
  f_360711e6(0x2e, 0x2f, 0x25e40000, as<Ptr<short>>(entry + 4), 2, third, 6, 3);
}

// 0x36070d10: draw the results line at line 50 of the map at 0x25e40000: pictures 0x1f, 0x20, 0x21 (0x22 in a
// two-player game: the word at 0x06073fc4 is 1) and 0x23, the magnitude of the signed byte at 0x06004e5f as two digits
// (0x36070ed8, tens then units), picture 0x25, and picture 0x11 or 0x12 (a plain block otherwise) for its sign; the
// colour is 9 when either word at 0x06074014 is 7 (else 2), and 3 (else 6) for the last three
void f_36070d10()

{
  const bool sevenUp = G<int>(0x06074014) == 7 || G<int>(0x06074018) == 7;
  int palette = sevenUp ? 9 : 2;
  const int value = G<char>(0x06004e5f);
  const bool twoPlayer = G<int>(0x06073fc4) == 1;
  int entry = f_360711b8(0x060ac000, 0x1f);
  f_360711e6(6, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 8, 0x16, 3);
  entry = f_360711b8(0x060ac000, 0x20);
  f_360711e6(0x1f, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 2, 4, 3);
  entry = f_360711b8(0x060ac000, twoPlayer ? 0x22 : 0x21);
  f_360711e6(0x3a, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 2, twoPlayer ? 5 : 4, 3);
  entry = f_360711b8(0x060ac000, 0x23);
  f_360711e6(0x29, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 2, 3);
  const int magnitude = value < 0 ? -value : value;
  f_36070ed8(0x2b, 0x32, magnitude / 10, palette);
  f_36070ed8(0x2d, 0x32, magnitude % 10, palette);
  entry = f_360711b8(0x060ac000, 0x25);
  f_360711e6(0x2f, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 6, 3);
  palette = sevenUp ? 3 : 6;
  if (value < 0) {
    entry = f_360711b8(0x060ac000, 0x11);
    f_360711e6(0x25, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 4, 3);
  }
  else {
    f_3607134a(0x25, 0x32, 0x25e40000, 0, 4, 3);
  }
  if (value > 0) {
    entry = f_360711b8(0x060ac000, 0x12);
    f_360711e6(0x36, 0x32, 0x25e40000, as<Ptr<short>>(entry + 4), 2, palette, 4, 3);
  }
  else {
    f_3607134a(0x36, 0x32, 0x25e40000, 0, 4, 3);
  }
}

// 0x36070ed8: draw digit param_3 (2x3 cells, 12 bytes each, from entry 0x1a of the table at 0x060ac000) at
// (param_1, param_2) of the map at 0x25e40000 with palette param_4
void f_36070ed8(int param_1, int param_2, int param_3, int param_4)

{
  const int entry = f_360711b8(0x060ac000, 0x1a);
  f_360711e6(param_1, param_2, 0x25e40000, as<Ptr<short>>(entry + param_3 * 0xc + 4), 2, param_4, 2, 3);
}

// 0x36070f1a: draw the box at (param_1, param_2) of the map at 0x25e40000: picture 0x27 when either word at
// 0x06074014 is 4 or more and the tick word at 0x06074048 is in the first half of its 40-step cycle, else a plain
// 0x16 x 5 block; with the byte at 0x06004e39 equal to 2, also picture 0x38 at (+13, +17)
void f_36070f1a(int param_1, int param_2)

{
  const bool high = G<int>(0x06074014) >= 4 || G<int>(0x06074018) >= 4;
  // 0x0606e314 is the compiler's unsigned remainder
  const bool lit = high && G<uint>(0x06074048) % 40 < 20;
  if (lit) {
    const int entry = f_360711b8(0x060ac000, 0x27);
    f_360711e6(param_1 + 4, param_2 + 6, 0x25e40000, as<Ptr<short>>(entry + 4), 2, 10, 0x16, 5);
  }
  else {
    f_3607134a(param_1 + 4, param_2 + 6, 0x25e40000, 0, 0x16, 5);
  }
  if (G<char>(0x06004e39) == 2) {
    const int colour = high ? 3 : 6;
    const int entry = f_360711b8(0x060ac000, 0x38);
    f_360711e6(param_1 + 0xd, param_2 + 0x11, 0x25e40000, as<Ptr<short>>(entry + 4), 2, colour, 4, 3);
  }
}

// 0x36070ff2: call 0x36071028 for two blocks at 0x06076b50 and 0x06076b70
void f_36070ff2()

{
  f_36071028(9, 0x3a, as<Ptr<undefined2>>(P<undefined1>(0x06076b50)));
  f_36071028(3, 0xf, as<Ptr<undefined2>>(P<undefined1>(0x06076b70)));
}

}  // namespace spe::game
