// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06067000-0x06067FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06067144: build the 2 x 3 x 8 table at 0x0600695c: for each (side, slot, level) the OR of the 0x06073c04 words
// whose entry in the 10-byte row of 0x060634c8 equals the level (a slot value of 3 takes the row of the other block).
void f_06067144()
{
  for (int side = 0; side < 2; side++) {
    char s = (char)side;
    for (int slot = 0; slot < 3; slot++) {
      char block = (char)G<char>(0x06004e43 + slot + (char)(s * 3));
      if (block == 3) block = s + 3;
      Ptr<ushort> out = P<ushort>(0x0600695c + slot * 0x10 + (int)(char)(s * 0x30));
      for (int level = 0; level < 8; level++) {
        Ptr<ushort> src = P<ushort>(0x06073c04);
        ushort bits = 0;
        Ptr<char> row = P<char>(0x060634c8 + (int)(char)(block * 10) + slot * 0x32);
        for (int i = 0; i < 10; i++) {
          if (*row == level) bits = bits | *src;
          src = src + 1;
          row = row + 1;
        }
        *out = bits;
        out = out + 1;
      }
    }
  }
}

// 0x06067210: copy the two sides' settings from 0x060630c0 / 0x060630c2 (20 bytes apart) to 0x06004e37 / 0x06004e3c,
// four more single bytes to 0x06004e3f / 0x06004e63..6, and the three 20-byte rows of 0x060634c8 (+0x1e) to 0x06004e84.
void f_06067210()
{
  for (int i = 0; i < 2; i++) {
    int off = (char)(i * 20);
    G<uchar>(0x06004e37 + i) = G<uchar>(0x060630c0 + off);
    G<uchar>(0x06004e3c + i) = G<uchar>(0x060630c2 + off);
  }
  G<uchar>(0x06004e3f) = G<uchar>(0x060630c8);
  G<uchar>(0x06004e63) = G<uchar>(0x060630d8);
  G<uchar>(0x06004e64) = G<uchar>(0x060630da);
  G<uchar>(0x06004e65) = G<uchar>(0x060630dc);
  G<uchar>(0x06004e66) = G<uchar>(0x060630e2);
  char dst = 0;
  for (uint src = 0x060634c8; src < 0x0606355e; src += 0x32) {
    Ptr<uchar> from = P<uchar>(src + 0x1e);
    Ptr<uchar> to = P<uchar>(0x06004e84 + dst);
    for (int n = 0; n < 20; n++) {
      *to = *from;
      to = to + 1;
      from = from + 1;
    }
    dst = (char)(dst + 20);
  }
}

// 0x060672bc: service +0xFC(0x0604A000, 0x0604E000, a 12-byte local), then returns service +0x100(0x06002400)
// (0x060672E0 tests it).
undefined4 f_060672bc()
{
  SatStack frame;
  Ptr<uint> out = frame.alloc<uint>(3);
  CodeRef{G<uint>(0x060060fc)}(0x0604a000, 0x0604e000, out);
  return CodeRef{G<uint>(0x06006100)}(0x06002400);
}

// 0x060672e0: when 0x060672bc succeeds, tail-call service +0x104 (0x06006104) with its result and return that.
undefined4 f_060672e0()
{
  undefined4 r = f_060672bc();
  if (r != 0) return CodeRef{G<uint>(0x06006104)}(r);
  return 0;
}

// 0x060672fa: an endless loop (bra to itself).
void f_060672fa()
{
  for (;;) wait_field();
}

// 0x06067330: handle player param_1's menu input: confirm (0x600) sets the player's done flag 0x060752e6 when the
// cursor is on item 3, else adjusts the item (0x06067fcc); 0x900 sets 0x060752e6 and 0x060752e4; the 0x2000 / 0x1000
// pad bits of 0x060752d0 move the cursor (0x060752a5) down / up over the enabled items (0x06075324 + 4 * player).
void f_06067330(int param_1)
{
  Ptr<char> cursor = P<char>(0x060752a5) + param_1;
  ushort keys = G<ushort>(0x06006614 + param_1 * 2);
  ushort pad = G<ushort>(0x060752d0 + param_1 * 2);
  if ((keys & 0x600) != 0) {
    CodeRef{G<uint>(0x06006078)}(99);
    if (*cursor != 3) {
      f_06067fcc(param_1, (keys & 0x400) == 0);
      return;
    }
    G<uchar>(0x060752e6 + param_1) = 1;
    return;
  }
  if ((keys & 0x900) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x62);
    G<uchar>(0x060752e6 + param_1) = 1;
    G<uchar>(0x060752e4 + param_1) = 1;
    return;
  }
  if ((pad & 0x2000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    do {
      *cursor = *cursor + 1;
      if (*cursor > 3) *cursor = 0;
    } while (G<uchar>(0x06075324 + param_1 * 4 + *cursor) == 0);
    return;
  }
  if ((pad & 0x1000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    do {
      *cursor = *cursor - 1;
      if (*cursor < 0) *cursor = 3;
    } while (G<uchar>(0x06075324 + param_1 * 4 + *cursor) == 0);
  }
}

// 0x06067460: refresh player param_1's menu: pictures 3p..3p+2 (0x0606a764) lit by the cursor (0x060752a5), the fourth
// item's flag (0x060752e4), then the three bars from the bytes at 0x0607529b + 3p (distance from 0x80 for the first,
// scaled to 0..100 against 0x7f / 0xff) through 0x0606787c.
void f_06067460(int param_1)
{
  for (uint i = 0; i < 4; i++) {
    int lit = (int)(char)G<char>(0x060752a5 + param_1) == (int)i;
    if (i < 3) {
      f_0606a764(param_1 * 3 + i, lit, 0, 0);
    }
    else {
      G<uchar>(0x060752e4 + param_1) = (uchar)lit;
    }
  }
  int idx = (char)(param_1 * 3);
  uint v0 = G<uchar>(0x0607529b + idx);
  uint dist = v0 < 0x80 ? 0x80 - v0 : v0 - 0x80;
  f_0606787c(param_1, 0, (undefined1)f_06063b90(0x7f, dist * 100), (undefined1)v0);
  if (G<uchar>(0x06075325 + param_1 * 4) != 0) {
    uint v1 = G<uchar>(0x0607529c + idx);
    f_0606787c(param_1, 1, (undefined1)f_06063b90(0xff, v1 * 100), (undefined1)v1);
  }
  if (G<uchar>(0x06075326 + param_1 * 4) != 0) {
    uint v2 = G<uchar>(0x0607529d + idx);
    f_0606787c(param_1, 2, (undefined1)f_06063b90(0xff, v2 * 100), (undefined1)v2);
  }
}

namespace {

// The game's integer to 16.16 conversion through the soft-float runtime: (int)((double)(float)value * 65536.0).
int to_fixed16(int value)
{
  SatStack frame;
  const Ptr<uint> widened = frame.alloc<uint>(2);
  const Ptr<uint> product = frame.alloc<uint>(2);
  f_060645c8(f_0606435c(value), widened);
  f_06064458(product, 0x40f00000, 0, widened[0], widened[1]);
  return f_060642d0(product[0], product[1]);
}

}  // namespace

// 0x06067590: set up the per-player menu screen: for each player clear the cursors and flags, take the pad type
// (0x06006954 + 4p) into 0x060752dc; type 1 copies two setting bytes and enables row 0 only, type 2 copies the six
// setting bytes (0x06004e4b + 8p) and enables the rows from the player's slot 2 block (0x06004e45 + 3p, the 10-byte
// rows of 0x060634c8 for block 3). Then clear and redraw the layers and pictures, refresh each enabled player
// (f_06067460), fade in, screen word 0x1e, 0x06075320 = 0.
void f_06067590()
{
  int src = 0;
  Ptr<uchar> done = P<uchar>(0x060752e6);
  Ptr<uchar> rows = P<uchar>(0x06075324);
  for (int i = 0; i < 2; i++) {
    G<uchar>(0x0607528c + i) = 0;
    G<uchar>(0x0607528e + i) = 0;
    G<uchar>(0x060752a5 + i) = 0;
    G<uchar>(0x060752e4 + i) = 0;
    G<int>(0x060752dc + i * 4) = G<int>(0x06006954 + i * 4);
    G<uchar>(0x060752e6 + i) = 1;
    for (int k = 0; k < 4; k++) G<uchar>(0x06075324 + i * 4 + k) = 0;
    const char c = (char)i;
    const int six = (char)(c * 6);
    if (G<int>(0x060752dc + i * 4) == 1) {
      G<uchar>(0x0607530d + six) = G<uchar>(0x06004e49 + src);
      G<uchar>(0x0607530e + six) = G<uchar>(0x06004e4a + src);
      rows[0] = 1;
      rows[3] = 1;
      *done = 0;
    } else if (G<int>(0x060752dc + i * 4) == 2) {
      for (int k = 0; k < 6; k++) G<uchar>(0x0607530d + six + k) = G<uchar>(0x06004e4b + i * 8 + k);
      const uchar block = G<uchar>(0x06004e45 + (char)(c * 3));
      G<uchar>(0x06075324 + i * 4) = 1;
      if (block < 2) {
        G<uchar>(0x06075325 + i * 4) = 1;
        G<uchar>(0x06075326 + i * 4) = 1;
      } else if (block == 3) {
        const int idx = (char)((c + 3) * 10);
        const char a = G<char>(0x06063533 + idx);
        const char b = G<char>(0x06063532 + idx);
        if (a == 0) {
          G<uchar>(0x06075325 + i * 4) = 1;
        } else if (b == 0) {
          G<uchar>(0x06075325 + i * 4) = 2;
        }
        if (b == 1) {
          G<uchar>(0x06075326 + i * 4) = 1;
        } else if (a == 1) {
          G<uchar>(0x06075326 + i * 4) = 2;
        }
      }
      G<uchar>(0x06075327 + i * 4) = 1;
      G<uchar>(0x060752e6 + i) = 0;
    }
    done = done + 1;
    rows = rows + 4;
    src = src + 8;
  }
  CodeRef{G<uint>(0x06006020)}(4, 0);
  CodeRef{G<uint>(0x06006020)}(8, 0);
  CodeRef{G<uint>(0x06006020)}(0x10, 0);
  CodeRef{G<uint>(0x06006020)}(0x20, 0);
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x0600603c)}(0x100, 7);
  CodeRef{G<uint>(0x0600603c)}(0x20, 7);
  CodeRef{G<uint>(0x0600603c)}(0x10, 1);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x58, 0x40);
  f_0606989a(0x20, 0, 0, 0x80, 0x40);
  f_0606a550();
  CodeRef{G<uint>(0x06006020)}(4, 1);
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006020)}(0x10, 1);
  CodeRef{G<uint>(0x06006020)}(0x20, 1);
  for (int i = 0; i < 2; i++) {
    if (G<uchar>(0x06075324 + i * 4) != 0) f_06067460(i);
  }
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x060630bc) = 0x1e;
  G<int>(0x06075320) = 0;
}

// 0x0606787c: draw bar param_2 of player param_1's menu: the bar quads (0x06067eec) from the two bytes of the
// player's 6-byte record at 0x0607530D (+2 for bar 1, +4 for bar 2; bar 0 is centred on 0x80, the others count from
// 0), the three-digit values param_3 and both record bytes scaled to 0..100 (against 0x7F for bar 0, 0xFF for the
// others) at x = 45p + 32 / 45p + 15 / 45p + 32, y = 10 * bar + 18 / 21 / 21, and the marker quad (0x06067e42) at
// param_4.
void f_0606787c(undefined4 param_1, int param_2, undefined1 param_3, undefined1 param_4)
{
  const int player = (int)param_1;
  const int x = player * 0xb4;
  const int y = to_fixed16(41 - param_2 * 40);
  Ptr<byte> rec = P<byte>(0x0607530d + (signed char)(player * 6));
  uint scale;
  if (param_2 == 1 || param_2 == 2) {
    rec = rec + (param_2 == 1 ? 2 : 4);
    f_06067eec(to_fixed16(x - 154), y, rec[0], 0);
    f_06067eec(to_fixed16(x - 54), y, (int)rec[1] - 0x100, 1);
    scale = 0xff;
  } else {
    scale = 0x7f;
    const int left = to_fixed16(x - 104);
    f_06067eec(left, y, rec[0], 0);
    f_06067eec(left, y, -(int)rec[0], 0);
    const int offset = (int)rec[1] - 0x80;
    f_06067eec(to_fixed16(x - 54), y, offset, 1);
    f_06067eec(to_fixed16(x - 154), y, -offset, 1);
  }
  const int row = param_2 * 10;
  f_0606a68c((byte)param_3, player * 45 + 32, row + 18);
  f_0606a68c(f_06063b90(scale, rec[0] * 100u), player * 45 + 15, row + 21);
  f_0606a68c(f_06063b90(scale, rec[1] * 100u), player * 45 + 32, row + 21);
  f_06067e42(to_fixed16(x - 154), to_fixed16(41 - param_2 * 40), (uint)(int)(signed char)param_4);
}

// 0x06067b9c: step the per-player menu (two players): take the two bytes of each present player's record (service
// +0x1cc of the table at 0x06002000, 8 bytes a player, bytes +4..+7) into 0x0607529b (3 bytes a player; bytes +6/+7
// swapped when the player's 0x06075325/6 mode is 2 as written), run f_06067460 for each enabled player and either the
// done / back handling of 0x060752e6 or the input of f_06067330, draw the options (f_06069d82) and, when both players
// are done, set the countdown 0x06075294 to 20 and the screen word 0x060630bc to 0x1f. Then move the scroll
// (0x06075320 += 0x40000) and run the library routines 0x06006028 (0x20), 0x06006030 and 0x0600602c.
void f_06067b9c()
{
  G<uint>(0x0607531c) = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1cc)}();
  for (int player = 0; player < 2; player++) {
    const uint record = G<uint>(0x0607531c) + player * 8;
    const int mode = player * 4;
    if (G<int>(0x06006954 + mode) != -1) {
      const int out = 0x0607529b + (signed char)(player * 3);
      G<byte>(out) = G<byte>(record + 4);
      G<byte>(out + 1) = (G<byte>(0x06075325 + mode) == 2) ? G<byte>(record + 7) : G<byte>(record + 6);
      G<byte>(out + 2) = (G<byte>(0x06075326 + mode) == 2) ? G<byte>(record + 6) : G<byte>(record + 7);
    }
    if (G<byte>(0x06075324 + mode) != 0) {
      f_06067460(player);
      if (G<char>(0x060752e6 + player) == 1) {
        G<byte>(0x060752a5 + player) = 3;
        if ((G<ushort>(0x06006614 + player * 2) & 0x100) != 0) {
          G<byte>(0x060752e6 + player) = 0;
          G<byte>(0x060752a5 + player) = 0;
        }
      } else {
        f_06067330(player);
      }
    }
  }
  f_06069d82((G<char>(0x060752e4) == 1 || G<char>(0x060752e5) == 1) ? 1 : 0);
  if (G<byte>(0x060752e6) == 1 && G<char>(0x060752e7) == 1) {
    G<int>(0x06075294) = 0x14;
    G<int>(0x060630bc) = 0x1f;
  }
  CodeRef{G<uint>(0x06006028)}(0x20);
  G<uint>(0x06075320) = G<uint>(0x06075320) + 0x00040000;
  CodeRef{G<uint>(0x06006030)}(G<uint>(0x06075320), 0, 0);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x06067d3a: a menu's wait: set both cursors (0x060752a5/6) to 3, draw the options (f_06069d82(1)) and count down
// 0x06075294; while it runs run f_06067460 for each enabled player (byte 0x06075324 + 4 * player). When it runs out
// call 0x06006020 (0x20, 0), set the screen word 0x060630bc to 12 and, for each player by the mode word of 0x060752dc,
// copy the chosen bytes of 0x0607530d (6 a player) into the 8-byte settings at 0x06004e49: mode 1 two bytes, mode 2
// six bytes from +2. No result is used by callers (r0 is left over).
void f_06067d3a()
{
  G<byte>(0x060752a5) = 3;
  G<byte>(0x060752a6) = 3;
  f_06069d82(1);
  G<int>(0x06075294) = G<int>(0x06075294) - 1;
  if (G<int>(0x06075294) < 1) {
    CodeRef{G<uint>(0x06006020)}(0x20, 0);
    G<int>(0x060630bc) = 0xc;
    for (int player = 0; player < 2; player++) {
      const uint source = 0x0607530d + player * 6;
      const uint dest = 0x06004e49 + player * 8;
      const uint mode = G<uint>(0x060752dc + player * 4);
      if (mode == 1) {
        G<byte>(dest) = G<byte>(source);
        G<byte>(dest + 1) = G<byte>(source + 1);
      } else if (mode == 2) {
        for (int i = 0; i < 6; i++) {
          G<byte>(dest + 2 + i) = G<byte>(source + i);
        }
      }
    }
  } else {
    for (int player = 0; player < 2; player++) {
      if (G<byte>(0x06075324 + player * 4) != 0) {
        f_06067460(player);
      }
    }
  }
}

// 0x06067e42: a four-point quad (12-byte x/y/z records, z = 1.0; x = param_1 + 0x6400 * (param_3 & 0xff) -+ 1.0,
// y = param_2 and param_2 - 8.0) passed to service 0x060d004c once for each of the four halfwords at 0x0606319c,
// the points' y moved by 1.0 between calls.
void f_06067e42(int param_1, int param_2, uint param_3)
{
  SatStack frame;
  Ptr<int> pt = frame.alloc<int>(12);
  param_1 = param_1 + (int)((param_3 & 0xff) * 0x6400);
  int left = param_1 - 0x10000;
  int right = param_1 + 0x10000;
  pt[0] = left;
  pt[1] = param_2;
  pt[3] = right;
  pt[4] = param_2;
  pt[6] = right;
  pt[7] = param_2 - 0x80000;
  pt[9] = left;
  pt[10] = param_2 - 0x80000;
  for (int i = 0; i < 4; i++) pt[i * 3 + 2] = 0x10000;
  for (Ptr<short> h = P<short>(0x0606319c); h < P<short>(0x060631a4); h = h + 1) {
    pt[1] = pt[1] - 0x10000;
    pt[4] = pt[4] - 0x10000;
    pt[7] = pt[7] + 0x10000;
    pt[10] = pt[10] + 0x10000;
    CodeRef{G<uint>(0x060d004c)}(pt, 0, (int)*h);
  }
}

// 0x06067eec: as 0x06067e42 for a quad param_3 * 0x6400 wide from x = param_1 (nothing when param_3 is 0); the four
// halfwords come from 0x060631ac when param_4 is 1, else from 0x060631a4.
void f_06067eec(int param_1, int param_2, int param_3, int param_4)
{
  if (param_3 == 0) return;
  SatStack frame;
  Ptr<int> pt = frame.alloc<int>(12);
  Ptr<short> h = (param_4 == 1) ? P<short>(0x060631ac) : P<short>(0x060631a4);
  int right = param_1 + param_3 * 0x6400;
  pt[0] = param_1;
  pt[1] = param_2;
  pt[3] = right;
  pt[4] = param_2;
  pt[6] = right;
  pt[7] = param_2 - 0x80000;
  pt[9] = param_1;
  pt[10] = param_2 - 0x80000;
  for (int i = 0; i < 4; i++) pt[i * 3 + 2] = 0x10000;
  Ptr<short> end = h + 4;
  for (; h < end; h = h + 1) {
    pt[1] = pt[1] - 0x10000;
    pt[4] = pt[4] - 0x10000;
    pt[7] = pt[7] + 0x10000;
    pt[10] = pt[10] + 0x10000;
    CodeRef{G<uint>(0x060d004c)}(pt, 0, (int)*h);
  }
}

// 0x06067fcc: step the value param_1's cursor (0x060752a5) is on, down (param_2 = 0) or up: item 0 is the distance of
// the byte at 0x0607529b + 3p from 0x80 (limits at 0x0607530d/e + 6p), items 1 and 2 are the bytes at 0x0607529c/d;
// the limit bytes are written back (clamped to 0 / 0xff, or 0 / 0x7f for item 0).
void f_06067fcc(int param_1, int param_2)
{
  int item = G<char>(0x060752a5 + param_1);
  int idx = (char)(param_1 * 3);
  int row = (char)(param_1 * 6);
  if (item == 0) {
    uint v = G<uchar>(0x0607529b + idx);
    int d = v < 0x80 ? (int)(0x80 - v) : (int)(v - 0x80);
    if (param_2 == 0) {
      if ((int)G<uchar>(0x0607530e + row) <= d) d = 0;
    }
    else if (d <= (int)G<uchar>(0x0607530d + row)) {
      d = 0x7f;
    }
    G<uchar>(0x0607530d + row + param_2) = (uchar)d;
  }
  else if (item == 1 || item == 2) {
    uint base = item == 1 ? 0x0607529c : 0x0607529d;
    uint lo = item == 1 ? 0x06075310 : 0x06075312;
    uint hi = item == 1 ? 0x0607530f : 0x06075311;
    uint v = G<uchar>(base + idx);
    if (param_2 == 0) {
      if (G<uchar>(lo + row) <= v) v = 0;
    }
    else if (v <= G<uchar>(hi + row)) {
      v = 0xff;
    }
    G<uchar>(hi + param_2 + row) = (uchar)v;
  }
}

}  // namespace spe::game
