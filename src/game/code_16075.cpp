// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16075000-0x16075FFF, in address
// order (SH-2 addresses 0x06075000-0x06075FFF).
#include "game/functions.h"

namespace spe::game {

// 0x160750d8: for the game kinds 0, 4, 5 and 6 (byte at 0x06004e39) pack a 16-byte record (a word of 0x06006690, seven
// bytes of 0x06006274, then four state bytes) on the stack and pass it to 0x160744d2 with the kind index 0-3
void f_160750d8()
{
  const uint kind = uint(G<byte>(0x06004e39));
  if (kind != 0 && kind != 4 && kind != 5 && kind != 6) {
    return;
  }
  SatStack frame;
  Ptr<int> record = frame.alloc<int>(4);
  Ptr<byte> bytes = as<Ptr<byte>>(record);
  *record = G<int>(0x06006690);
  for (int i = 0; i < 7; i++) {
    bytes[4 + i] = G<byte>(0x06006274 + uint(i));
  }
  bytes[12] = G<byte>(0x06004e69);
  bytes[13] = G<byte>(0x0600620f);
  bytes[14] = byte(G<uint>(0x06006224));
  bytes[15] = byte(G<uint>(0x06006228));
  int index = 0;
  if (G<byte>(0x06004e39) == 4) {
    index = 1;
  }
  else if (G<byte>(0x06004e39) == 5) {
    index = 2;
  }
  else if (G<byte>(0x06004e39) == 6) {
    index = 3;
  }
  f_160744d2(record, char(index));
}

// 0x16075162: if the screen is in the right state, draw two 0x32/0x34 blocks of the table at 0x060c0000 and run
// 0x160751c4; returns 1 when it drew, else 0
undefined4 f_16075162()
{
  if (((G<char>(0x06006bf9) != '\x01') || (G<char>(0x06006bfb) == '\0')) && (G<char>(0x06004e39) != '\x06')) {
    f_16075b0a(10, 0x32, 0x37, 0);
    f_16075b0a(0x16, 0x34, 0x39, 0);
    f_160751c4();
    return 1;
  }
  return 0;
}

// 0x160751c4: build the date-like text at 0x0606e18f (kind 4) or 0x0606e1a0 (others) from the byte at 0x06004e68 and
// draw it character by character at row 0x32, starting at column 0x1a
void f_160751c4()
{
  int column = 0x1a;
  const int value = int(G<char>(0x06004e68));
  uint text;
  int shown;
  if (G<char>(0x06004e39) == '\x04') {
    text = 0x0606e18f;
    if (value < 0x14) {
      G<byte>(0x0606e198) = 0x33;
      shown = value + 4;
    }
    else {
      shown = value - 0x14;
    }
    G<byte>(0x0606e19a) = byte(f_1606e430(10, int(char(shown))) + '0');
    G<byte>(text + 0xc) = byte(f_1606e46c(10, int(char(shown))) + '0');
  }
  else {
    text = 0x0606e1a0;
    if (value < 0xb) {
      G<byte>(0x0606e1a6) = 0x33;
      G<byte>(0x0606e1a8) = 0x33;
      G<byte>(0x0606e1a9) = 0x31;
      shown = value + 0xd;
    }
    else {
      shown = value - 0xb;
    }
    G<byte>(0x0606e1ab) = byte(f_1606e430(10, int(char(shown))) + '0');
    G<byte>(text + 0xc) = byte(f_1606e46c(10, int(char(shown))) + '0');
  }
  for (int i = 0; G<byte>(text + uint(i)) != 0; i++) {
    const uint ch = uint(G<byte>(text + uint(i)));
    int tile;
    int advance;
    if (ch == 0x20) {
      tile = 10;
      advance = 2;
    }
    else if (ch == 0x2f) {
      tile = 0xb;
      advance = 1;
    }
    else if (ch == 0x3a) {
      tile = 0xc;
      advance = 1;
    }
    else {
      tile = int(ch) - 0x30;
      advance = 2;
    }
    f_16075b0a(column, 0x32, 0x38, tile);
    column = column + advance;
  }
}

// 0x160752d0: draw result row param_1 at screen row param_1 * 4: its place number (param_2, two digits; "--" for row
// 10), name, time, car picture and a trailing marker; row 10 (the player's own line) uses the YOU text
void f_160752d0(int param_1, undefined4 param_2)
{
  SatStack frame;
  Ptr<char> number = frame.alloc<char>(4);
  const int row = param_1 << 2;
  const int line = (param_1 == G<int>(0x06006938) || param_1 == 10) ? 0 : 5;
  number[2] = 0;
  if (param_1 == 10) {
    number[0] = '-';
    number[1] = '-';
  }
  else {
    const uint digits = 0x0606e184;
    char tens = G<char>(digits + uint(f_1606e430(10, int(param_2))));
    if (tens == '0') {
      tens = ' ';
    }
    number[0] = tens;
    number[1] = G<char>(digits + uint(f_1606e46c(10, int(param_2))));
  }
  const int y = line + 0x21;
  f_16075810(3, row, y, number, 0x20);
  if (param_1 == 10) {
    f_16075810(0xc, row, y, as<Ptr<char>>(G<uint>(0x060766e4)), 0x20);
    f_16075810(0x1c, row, y, P<char>(0x06076824), 0x20);
    f_16075c84(0x38, row, line + 0x25, G<uint>(0x060766ac + uint(int(G<char>(0x0607abb5))) * 4));
  }
  else {
    f_16075810(0xc, row, y, as<Ptr<char>>(G<uint>(0x060068e8 + uint(param_1) * 4)), 0x20);
    f_160758fa(0x1c, row, G<uint>(0x06006898 + uint(param_1) * 4), line + 0x22);
    f_16075c84(0x38, row, line + 0x25,
               G<uint>(0x060766ac + uint(int(G<char>(0x06006884 + uint(param_1)))) * 4));
  }
  const int car = (param_1 == 10) ? G<int>(0x06006224) : int(G<char>(0x0600685c + uint(param_1)));
  f_16075c84(0x48, row, car + line + 0x23, 0);
}

// 0x16075434: draw a placeholder time at (param_1, param_2): two dashes, the 0x22 pictures 10 and 11 as separators,
// and a final three dashes
void f_16075434(int param_1, undefined4 param_2)
{
  SatStack frame;
  Ptr<char> text = frame.alloc<char>(4);
  const int style = G<int>(0x0607abb0);
  text[0] = '-';
  text[1] = '-';
  text[2] = 0;
  f_16075810(param_1, param_2, 0x21, text, style);
  f_16075cf4(param_1 + 4, param_2, 0x22, 10, style);
  f_16075810(param_1 + 6, param_2, 0x21, text, style);
  f_16075cf4(param_1 + 10, param_2, 0x22, 0xb, style);
  text[0] = '-';
  text[1] = '-';
  text[2] = '-';
  text[3] = 0;
  f_16075810(param_1 + 0xc, param_2, 0x21, text, style);
}

// 0x160754d2: read the current menu state into four out values; returns the byte at 0x06006bac (-1 when unset)
int f_160754d2(Ptr<int> param_1, Ptr<int> param_2, Ptr<undefined4> param_3, Ptr<undefined4> param_4)
{
  *param_1 = (int)G<char>(0x06004e60);
  const int value = G<int>(0x06006228);
  *param_2 = value;
  if (value < 10) {
    if (5 < *param_2) {
      *param_2 = *param_2 + -6;
    }
  }
  else {
    *param_2 = 4;
  }
  *param_3 = G<undefined4>(0x06006224);
  const int selected = (int)G<char>(0x06006bac);
  if (selected == -1) {
    *param_4 = 0;
    return -1;
  }
  *param_4 = 1;
  return selected;
}

// 0x16075528: draw the results page's picture and handle its pad input: the confirm/cancel/page keys set the
// scroll request at 0x0607abaf and play the sounds (0x06006078/0x06006074/0x0600607c/0x06006018 hooks), then fade the
// palette through 0x160759fc unless the screen state at 0x06006944 is 2
void f_16075528()
{
  if (G<int>(0x0607abdc) == 1) {
    uint source = 0x06073040;
    if (G<int>(0x06006b58) == 2) {
      if ((G<uint>(0x060778b0) & 8) != 0) {
        source = 0x06073000;
      }
    }
    else if ((G<uint>(0x060778b0) & 8) != 0) {
      source = 0x06073020;
    }
    CodeRef{G<uint>(0x06006038)}(0x7e0, 0x10, source);
  }
  else if ((G<uint>(0x060778b0) & 0x18) < 0x10) {
    f_16075810(0x18, 0x32, 0x2b, P<char>(0x06076810), 4);
  }
  else {
    f_1607154a(0x18, 0x32, 0x25e40000, 0, 0x28, 3);
  }
  if (G<char>(0x0607abaf) == '\0') {
    if (G<int>(0x0607abdc) == 1) {
      const uint pad = uint(G<ushort>(0x06006614));
      if ((pad & 0x8000) != 0) {
        if (G<int>(0x06006b58) != 0) {
          CodeRef{G<uint>(0x06006078)}(0x61);
        }
        G<int>(0x06006b58) = 0;
      }
      else if ((pad & 0x4000) != 0) {
        if (G<int>(0x06006b58) != 2) {
          CodeRef{G<uint>(0x06006078)}(0x61);
        }
        G<int>(0x06006b58) = 2;
      }
      else if ((pad & 0xe00) != 0) {
        const bool notTwo = G<int>(0x06006b58) != 2;
        if (notTwo) {
          CodeRef{G<uint>(0x06006078)}(0x62);
          G<uint>(0x0607abe0) = 1;
        }
        else {
          CodeRef{G<uint>(0x06006078)}(99);
          CodeRef{G<uint>(0x0600607c)}(0x1e);
          CodeRef{G<uint>(0x06006018)}(0);
          G<uint>(0x0607abe0) = 0x1e;
        }
        G<byte>(0x0607abe4) = notTwo ? 0 : 1;
        CodeRef{G<uint>(0x06006074)}(0);
        G<int>(0x0600693c) = G<int>(0x0600693c) + 1;
      }
      else if ((pad & 0x100) != 0) {
        CodeRef{G<uint>(0x06006078)}(0x62);
        G<int>(0x06006b58) = 0;
        CodeRef{G<uint>(0x06006074)}(0);
        G<byte>(0x0607abe4) = 0;
        G<uint>(0x0607abe0) = 1;
        G<int>(0x0600693c) = G<int>(0x0600693c) + 1;
      }
    }
    else if ((G<ushort>(0x06006614) & 0x800) != 0) {
      G<int>(0x06006b58) = 0;
      CodeRef{G<uint>(0x06006078)}(99);
      CodeRef{G<uint>(0x0600607c)}(10);
      CodeRef{G<uint>(0x06006074)}(0);
      G<byte>(0x0607abe4) = 0;
      G<uint>(0x0607abe0) = 1;
      G<int>(0x0600693c) = G<int>(0x0600693c) + 1;
    }
    if (G<char>(0x0607abb4) != '\x01') {
      if ((G<ushort>(0x06006610) & 0x1000) == 0) {
        if (((G<ushort>(0x06006610) & 0x2000) != 0) && (0 < G<short>(0x0607abac))) {
          G<char>(0x0607abaf) = '\x02';
        }
      }
      else if (int(G<short>(0x0607abac)) < (G<char>(0x0607abae) - 6) * 0x20) {
        G<char>(0x0607abaf) = '\x01';
      }
    }
  }
  if (G<int>(0x06006944) == 2) {
    return;
  }
  f_160759fc(0x670, 0x25f00d20, as<Ptr<undefined2>>(P<undefined1>(0x0607abb8)));
}

// 0x1607579a (no Ghidra function; installed by 0x16074828 through 0x06006074): the results screen's vblank hook. A
// slide in progress (0x0607abaf: 1 down, 2 up) moves the scroll 0x0607abac by 4 a field and stops on a multiple of
// 32 (0x1606e46c, the remainder); unless 0x0607abb4 is 1, the layer's scroll is set to (scroll - 0xd0) << 16
// through the hooks 0x06006028 / 0x06006030 / 0x0600602c.
void f_1607579a()
{
  const int slide = G<char>(0x0607abaf);
  if (slide == 1 || slide == 2) {
    G<short>(0x0607abac) = short(G<short>(0x0607abac) + (slide == 1 ? 4 : -4));
    if (f_1606e46c(32, G<short>(0x0607abac)) == 0) {
      G<char>(0x0607abaf) = 0;
    }
  }
  if (G<char>(0x0607abb4) == 1) {
    return;
  }
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, uint(G<short>(0x0607abac) - 0xd0) << 16);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x16075810: draw the text param_4 at (param_1, param_2) of table row param_3: each character is a picture block
// (digits 0x30-0x39 -> 15.., letters -> 1.., '.' 0x25, '-' 0x26, others by 0x16075d6a); the advance is the table's
// width byte; param_5 (the stack argument) selects the map
int f_16075810(int param_1, undefined4 param_2, int param_3, Ptr<char> param_4, undefined4 param_5)
{
  const int advance = int(G<char>(uint(param_3 * 4) + G<uint>(0x0607aba8)));
  int result = advance;
  for (; *param_4 != '\0'; param_4 = param_4 + 1) {
    const int ch = int(*param_4);
    if (ch >= 0x30 && ch <= 0x39) {
      result = int(f_16075cf4(param_1, param_2, param_3, ch - 0x15, param_5));
    }
    else if (ch >= 0x41 && ch <= 0x5a) {
      result = int(f_16075cf4(param_1, param_2, param_3, ch - 0x40, param_5));
    }
    else if (ch == 0x2e) {
      result = int(f_16075cf4(param_1, param_2, param_3, 0x25, param_5));
    }
    else if (ch == 0x2d) {
      result = int(f_16075cf4(param_1, param_2, param_3, 0x26, param_5));
    }
    else {
      result = int(f_16075d6a(param_1, param_2, param_3, param_5));
    }
    param_1 = param_1 + advance;
  }
  return result;
}

// 0x160758fa: draw the time param_3 (BCD nibbles: 0.00'00"00 style, digits at nibbles 1..7, separators 10 and 11)
// at (param_1, param_2) of table row param_4; returns the column after the last digit
int f_160758fa(int param_1, undefined4 param_2, uint param_3, int param_4)
{
  const int width = int(G<char>(uint(param_4 * 4) + G<uint>(0x0607aba8)));
  const undefined4 style = G<undefined4>(0x0607abb0);
  const uint tenths = (param_3 >> 4) & 0xf;
  if (tenths != 0) {
    f_16075cf4(param_1, param_2, param_4, tenths, style);
  }
  f_16075cf4(param_1 + width, param_2, param_4, (param_3 >> 8) & 0xf, style);
  int x = param_1 + width + width;
  f_16075cf4(x, param_2, param_4, 10, style);
  x = x + 2;
  f_16075cf4(x, param_2, param_4, (param_3 >> 12) & 0xf, style);
  x = x + width;
  f_16075cf4(x, param_2, param_4, (param_3 >> 16) & 0xf, style);
  x = x + width;
  f_16075cf4(x, param_2, param_4, 0xb, style);
  x = x + 2;
  f_16075cf4(x, param_2, param_4, (param_3 >> 20) & 0xf, style);
  x = x + width;
  f_16075cf4(x, param_2, param_4, (param_3 >> 24) & 0xf, style);
  x = x + width;
  f_16075cf4(x, param_2, param_4, param_3 >> 28, style);
  return x + width;
}

// 0x160759fc: copy 16 colours from param_2 to param_3, brighten each by a triangle wave of the frame counter at
// 0x060778b0 (period 14), then send them through the hook at 0x06006038 with param_1 as the colour address
void f_160759fc(undefined4 param_1, int param_2, Ptr<undefined2> param_3)
{
  for (int i = 0; i < 0x10; i++) {
    G<ushort>(to_u32(param_3) + uint(i) * 2) = G<ushort>(uint(param_2) + uint(i) * 2);
    int phase = int(f_1606e4a8(14, G<uint>(0x060778b0)));
    if (7 < phase) {
      phase = 0xe - phase;
    }
    G<ushort>(to_u32(param_3) + uint(i) * 2) =
        ushort(f_16075a74(uint(G<ushort>(to_u32(param_3) + uint(i) * 2)), phase << 2));
  }
  CodeRef{G<uint>(0x06006038)}(param_1, 0x10, param_3);
}

// 0x16075a74: add param_2 to each 5-bit colour channel of a 15-bit colour, clamped to 0..0x1f
uint f_16075a74(uint param_1, int param_2)
{
  int red = (int)(param_1 & 0x1f) + param_2;
  int green = (int)(param_1 >> 5 & 0x1f) + param_2;
  int blue = (int)(param_1 >> 10 & 0x1f) + param_2;
  if (0x1f < red) {
    red = 0x1f;
  }
  if (0x1f < green) {
    green = 0x1f;
  }
  if (0x1f < blue) {
    blue = 0x1f;
  }
  if (red < 0) {
    red = 0;
  }
  if (green < 0) {
    green = 0;
  }
  if (blue < 0) {
    blue = 0;
  }
  return (uint)(green << 5 | blue << 10 | red);
}

// 0x16075aca: advance the counter at 0x06006204 (reset when the byte at 0x0607abe4 is 1) and set two state words
void f_16075aca()
{
  if (G<char>(0x0607abe4) == '\x01') {
    G<int>(0x06006204) = 0;
  }
  else {
    G<int>(0x06006204) = G<int>(0x06006204) + 1;
  }
  G<undefined4>(0x06006658) = 0;
  G<undefined4>(0x06006944) = 2;
}

// Draws picture param_3 of the size table at 0x0607aba8 (width, height, short at +2) from the pixel table at
// 0x060c0000, frame param_4, at (param_1, param_2) of the given VDP2 map; maps 64 rows deep, the second 0x4000 on.
static void draw_picture_block(undefined4 param_1, int param_2, int param_3, int param_4, uint map, uint map_high)
{
  uint target = map;
  if (0x3f < param_2) {
    param_2 = param_2 + -0x40;
    target = map_high;
  }
  const uint size = (uint)(param_3 * 4 + G<int>(0x0607aba8));
  const int width = (int)G<char>(size);
  const int height = (int)G<char>(size + 1);
  const int pixels = G<int>(0x060c0000 + (uint)(param_3 + 1) * 4);
  f_160713fa(param_1, param_2, (int)target, Ptr<short>(pixels + width * height * param_4 * 2 + 0x60c0004), 2,
             (int)G<short>(size + 2), width, height);
}

// 0x16075b0a: draw a picture block on the map at 0x25e40000 (rows 64 and up on 0x25e44000)
undefined4 f_16075b0a(undefined4 param_1, int param_2, int param_3, int param_4)
{
  draw_picture_block(param_1, param_2, param_3, param_4, 0x25e40000, 0x25e44000);
  return 0;
}

// 0x16075b7a: draw a picture block on the map at 0x25e48000 (rows 64 and up on 0x25e4c000)
undefined4 f_16075b7a(undefined4 param_1, int param_2, int param_3, int param_4)
{
  draw_picture_block(param_1, param_2, param_3, param_4, 0x25e48000, 0x25e4c000);
  return 0;
}

// 0x16075bea: draw a picture block on the map at 0x25e50000 (rows 64 and up on 0x25e54000)
undefined4 f_16075bea(undefined4 param_1, int param_2, int param_3, int param_4)
{
  draw_picture_block(param_1, param_2, param_3, param_4, 0x25e50000, 0x25e54000);
  return 0;
}

// 0x16075c84: draw a picture block on the map at 0x25e58000 (rows 64 and up on 0x25e5c000)
undefined4 f_16075c84(undefined4 param_1, int param_2, int param_3, int param_4)
{
  draw_picture_block(param_1, param_2, param_3, param_4, 0x25e58000, 0x25e5c000);
  return 0;
}

// 0x16075cf4: pick the picture-block drawer by the stack argument (4: map 0x25e40000, 0x10: 0x25e50000, else
// 0x25e58000); r4-r7 pass through
undefined4 f_16075cf4(undefined4 param_1, int param_2, int param_3, int param_4, int param_5)
{
  if (param_5 == 4) {
    f_16075b0a(param_1, param_2, param_3, param_4);
  }
  else if (param_5 == 0x10) {
    f_16075bea(param_1, param_2, param_3, param_4);
  }
  else {
    f_16075c84(param_1, param_2, param_3, param_4);
  }
  return 0;
}

// 0x16075d1e: draw table entry param_3 of 0x0607aba8 on the map at 0x25e40000 at column 0
undefined4 f_16075d1e(undefined4 param_1, undefined4 param_2, int param_3)
{
  const uint size = (uint)(param_3 * 4 + G<int>(0x0607aba8));
  f_1607154a(param_1, param_2, 0x25e40000, 0, (int)G<char>(size), (int)G<char>(size + 1));
  return 0;
}

// 0x16075d44: draw table entry param_3 of 0x0607aba8 on the map at 0x25e58000 at column 0
undefined4 f_16075d44(undefined4 param_1, undefined4 param_2, int param_3)
{
  const uint size = (uint)(param_3 * 4 + G<int>(0x0607aba8));
  f_1607154a(param_1, param_2, 0x25e58000, 0, (int)G<char>(size), (int)G<char>(size + 1));
  return 0;
}

// 0x16075d6a: draw entry param_3 on the map at 0x25e40000 when param_4 (r7) is 4, else on 0x25e58000
undefined4 f_16075d6a(undefined4 param_1, undefined4 param_2, int param_3, int param_4)
{
  if (param_4 == 4) {
    f_16075d1e(param_1, param_2, param_3);
  }
  else {
    f_16075d44(param_1, param_2, param_3);
  }
  return 0;
}

}  // namespace spe::game
