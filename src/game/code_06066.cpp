// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06066000-0x06066FFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x060661ae: move player param_1's cursor in the button-assignment table: param_2 is the row (50 bytes each at
// 0x060634c8, ten bytes per player block from +30). A button word bit picks a column directly or steps the value
// under the cursor up/down (0..7), then the current value is copied to the 0x06004e84 shadow.
void f_060661ae(int param_1, int param_2)
{
  if (param_1 == 1 && param_2 == -1) return;
  Ptr<char> cursor = P<char>(0x0607528e) + param_1;
  int block = (char)((param_1 + 3) * 10);
  ushort keys = G<ushort>(0x06006614 + param_1 * 2);
  int row = param_2 * 0x32 + block;
  Ptr<char> table = P<char>(0x060634c8);
  if (keys & 0x800) {
    G<char>(0x0607528c + param_1) = 0;
  }
  else if (keys & 0x400) {
    *cursor = 0;
  }
  else if (keys & 0x100) {
    *cursor = 1;
  }
  else if (keys & 0x200) {
    *cursor = 2;
  }
  else if (keys & 0x40) {
    *cursor = 3;
  }
  else if (keys & 0x20) {
    *cursor = 4;
  }
  else if (keys & 0x10) {
    *cursor = 5;
  }
  else if (keys & 8) {
    *cursor = 6;
  }
  else if (keys & 0x80) {
    *cursor = 7;
  }
  else if (keys & 0x1000) {
    *cursor = 8;
  }
  else if (keys & 0x2000) {
    *cursor = 9;
  }
  else if (keys & 0x4000) {
    table[*cursor + row] = table[*cursor + row] - 1;
    if ((char)table[*cursor + row] < 0) {
      table[(int)(char)G<char>(0x0607528e + param_1) + row] = 7;
    }
  }
  else if (keys & 0x8000) {
    table[*cursor + row] = table[*cursor + row] + 1;
    if ((char)table[*cursor + row] > 7) {
      table[(int)(char)G<char>(0x0607528e + param_1) + row] = 0;
    }
  }
  G<char>(0x06004e84 + (int)(char)G<char>(0x0607528e + param_1) + (int)(char)(param_1 * 10) +
          (int)(char)(param_2 * 20)) = table[(int)(char)G<char>(0x0607528e + param_1) + row];
}

// 0x060663ac: draw the title's option list (0x06069d82) with its flag set when either 0x060752e4 or 0x060752e5 is 1.
void f_060663ac()
{
  f_06069d82(G<char>(0x060752e4) == 1 || G<char>(0x060752e5) == 1 ? 1 : 0);
}

// 0x060663c6: when either player's 0x060752e6/7 flag is 1, play sound 0x62, set the countdown 0x06075294 to 20 and the
// screen word 0x060630bc to 14. The value left in r0 is not used by callers.
void f_060663c6()
{
  if (G<char>(0x060752e6) == 1 || G<char>(0x060752e7) == 1) {
    CodeRef{G<uint>(0x06006078)}(0x62);
    G<int>(0x06075294) = 0x14;
    G<int>(0x060630bc) = 0xe;
  }
}

// 0x06066414: a title screen's confirm wait: set both players' cursors (0x060752a5/6) to 2, run f_06065ebc for each
// player with the mode word of 0x060752dc, draw the options (f_06069d82(1)) and count down 0x06075294; when it runs out
// call 0x06006018 (0), set the screen word 0x060630bc to 9 and finish with f_060672e0.
void f_06066414()
{
  G<byte>(0x060752a5) = 2;
  G<byte>(0x060752a6) = 2;
  for (int player = 0; player < 2; player++) {
    f_06065ebc(player, G<uint>(0x060752dc + player * 4));
  }
  f_06069d82(1);
  G<int>(0x06075294) = G<int>(0x06075294) - 1;
  if (G<int>(0x06075294) < 1) {
    CodeRef{G<uint>(0x06006018)}(0);
    G<int>(0x060630bc) = 9;
    f_060672e0();
  }
}

// 0x06066488 (screen 0xF): set up the button-assignment screen: the display hook (+0x11C), the state reset
// (f_060665c4, f_06066a42, f_0606ad98), the 0x06006114 hook (0x0603B960) with a window of (0x10, 0x10)-(0x13B, 0x199),
// the first-time pictures (f_0606ae98 once, flag 0x0607530C), the layers at scale 1.0 with the scroll step 0x060666F0
// (hook +0x74) and the screen word 0x10.
void f_06066488()
{
  CodeRef{G<uint>(0x0600611c)}();
  f_060665c4();
  f_06066a42();
  f_0606ad98();
  f_0603b960(0, 0, 0x10, 0x10, 0, 0x13b, 0x2bf, 0x199);  // the hook at 0x06006114
  if (G<char>(0x0607530c) == 0) {
    f_0606ae98();
    G<char>(0x0607530c) = 1;
  }
  f_0606989a(4, 0, 0, 0x58, 0x38);
  f_0606aef4();
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0x80000);
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006074)}(0x060666f0);
  CodeRef{G<uint>(0x06006018)}(1);
  CodeRef{G<uint>(0x06006020)}(4, 1);
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006020)}(0x10, 1);
  CodeRef{G<uint>(0x06006020)}(0x20, 1);
  G<int>(0x060630bc) = 0x10;
}

// 0x060665c4: reset the button-assignment screen's state (0x060752ec..0x060752ff) and derive its option flags from the
// settings at 0x06004e16/7 and 0x06004e6c/70/74.
void f_060665c4()
{
  Ptr<uchar> p = P<uchar>(0x060752ed);
  G<uchar>(0x060752ec) = 0;
  do {
    *p = 0;
    p = p + 1;
  } while (p < P<uchar>(0x060752f6));
  G<int>(0x060752e8) = 0;
  G<uchar>(0x060752f6) = 0;
  G<uchar>(0x060752f7) = 0;
  G<int>(0x060752f8) = 0;
  G<uchar>(0x060752fc) = 1;
  G<uchar>(0x060752fd) = 1;
  G<uchar>(0x060752ff) = 0;
  G<bool>(0x06063141) = 0 < extras::unlock_arcade();
  G<bool>(0x0606313f) = 1 < extras::unlock_arcade();
  G<bool>(0x06075300) = 0 < extras::unlock_saturn();
  G<bool>(0x06063144) = G<bool>(0x06075300);
  G<bool>(0x06063165) = G<bool>(0x06075300);
  G<bool>(0x0606317b) = 0 < G<int>(0x06004e74);
  if (G<bool>(0x0606317b)) {
    G<uchar>(0x060752f5) = 2;
  }
  G<bool>(0x0606317a) = 0 < G<int>(0x06004e70);
  if (G<bool>(0x0606317a)) {
    G<uchar>(0x060752f5) = 1;
  }
  G<bool>(0x06063148) = G<bool>(0x0606317a) || G<bool>(0x0606317b);
  if (0 < G<int>(0x06004e6c)) {
    G<bool>(0x06063148) = true;
    G<uchar>(0x060752f5) = 0;
  }
  G<bool>(0x06063179) = 0 < G<int>(0x06004e6c);
  G<bool>(0x0606316c) = 1 < extras::unlock_saturn();
}

// 0x060666f0: the scroll-in/out step of the button-assignment screen: while 0x060752f7 is 1 (2) the offset
// 0x060752f8 grows (shrinks) by 4 and the flag clears when it reaches a multiple of 24; the offset (+8, 16.16) goes to
// the scroll routine (+0x30) for layer 0x10 and the fade level 0x060752e8 (0..0x100, step 0x20 while 0x060752ff is
// 2 up / 1 down) for layer 4.
void f_060666f0()
{
  if (G<char>(0x060752f7) == 1) {
    G<int>(0x060752f8) = G<int>(0x060752f8) + 4;
    if (f_06063c38(24, G<int>(0x060752f8)) == 0) G<char>(0x060752f7) = 0;
  } else if (G<char>(0x060752f7) == 2) {
    G<int>(0x060752f8) = G<int>(0x060752f8) - 4;
    if (f_06063c38(24, G<int>(0x060752f8)) == 0) G<char>(0x060752f7) = 0;
  }
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, (G<int>(0x060752f8) + 8) << 16);
  if (G<char>(0x060752ff) == 2) {
    G<int>(0x060752e8) = G<int>(0x060752e8) + 0x20;
    if (G<int>(0x060752e8) >= 0x100) {
      G<int>(0x060752e8) = 0x100;
      G<char>(0x060752ff) = 0;
    }
  } else if (G<char>(0x060752ff) == 1) {
    G<int>(0x060752e8) = G<int>(0x060752e8) - 0x20;
    if (G<int>(0x060752e8) <= 0) {
      G<int>(0x060752e8) = 0;
      G<char>(0x060752ff) = 0;
    }
  }
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006030)}(G<int>(0x060752e8) << 16, 0);
  CodeRef{G<uint>(0x0600602c)}();
  f_0606b07c();
}

// 0x060667a8: the button-assignment screen's handler (while the scroll state 0x060752F7 is 0): pad 0x20 (when the
// byte 0x060752FD is set) goes to screen 0x11 (sound 99); 0x900 leaves to screen 7 (sound 0x62); right/left
// (0x060752C6/C8 of the repeat word 0x060752D0) step the row 0x060752EC through the enabled rows (tables 0x06063180 /
// 0x0606317E; sound 0x7A; the fade flag 0x060752FF goes to 2 / 1 on rows 5 / 4); up/down (0x060752C2/C4) step the
// choice 0x060752ED+row through its enabled entries (table 0x06063149, count table 0x06063134; sound 0x79) and
// rebuild with f_06066a42. The held word 0x06006610 (0x40 / 0x10) starts the scroll out / in (0x060752F7 = 2 / 1) and
// moves the page counter 0x060752F6. Always ends with f_0606b0c4.
void f_060667a8()
{
  if (G<char>(0x060752f7) == 0) {
    const uint keys = G<ushort>(0x060752d0);
    if ((keys & 0x20) != 0) {
      if (0 < G<char>(0x060752fd)) {
        CodeRef{G<uint>(0x06006078)}(99);
        CodeRef{G<uint>(0x06006074)}(0);
        G<int>(0x060630bc) = 0x11;
      }
    } else if ((keys & 0x900) != 0) {
      CodeRef{G<uint>(0x06006078)}(0x62);
      CodeRef{G<uint>(0x0600607c)}(0x14);
      CodeRef{G<uint>(0x06006074)}(0);
      G<int>(0x060630bc) = 7;
    } else {
      int row = G<char>(0x060752ec);
      if ((G<ushort>(0x060752c6) & keys) != 0) {
        if (G<char>(0x060752ff) == 0) {
          int next;
          char enabled;
          do {
            next = row + 1;
            if (8 < next) break;
            enabled = G<char>(0x06063180 + row);
            row = next;
          } while (enabled == 0);
          if (next < 9) {
            CodeRef{G<uint>(0x06006078)}(0x7a);
            G<char>(0x060752ec) = (char)next;
          }
          if (G<char>(0x060752ec) == 5) G<char>(0x060752ff) = 2;
        }
      } else if ((G<ushort>(0x060752c8) & keys) != 0) {
        if (G<char>(0x060752ff) == 0) {
          int next;
          char enabled;
          do {
            next = row - 1;
            if (next < 0) break;
            enabled = G<char>(0x0606317e + row);
            row = next;
          } while (enabled == 0);
          if (-1 < next) {
            CodeRef{G<uint>(0x06006078)}(0x7a);
            G<char>(0x060752ec) = (char)next;
          }
          if (G<char>(0x060752ec) == 4) G<char>(0x060752ff) = 1;
        }
      } else if ((G<ushort>(0x060752c2) & keys) != 0) {
        CodeRef{G<uint>(0x06006078)}(0x79);
        const int r = G<char>(0x060752ec);
        do {
          G<char>(0x060752ed + r) = G<char>(0x060752ed + r) - 1;
          if (G<char>(0x060752ed + r) < 0) G<char>(0x060752ed + r) = G<char>(0x06063134 + r) - 1;
        } while (G<char>(0x06063149 + G<char>(0x060752ed + r) + (char)(r * 6)) == 0);
        f_06066a42();
      } else if ((G<ushort>(0x060752c4) & keys) != 0) {
        CodeRef{G<uint>(0x06006078)}(0x79);
        const int r = G<char>(0x060752ec);
        do {
          G<char>(0x060752ed + r) = G<char>(0x060752ed + r) + 1;
          if (G<char>(0x06063134 + r) - 1 < G<uchar>(0x060752ed + r)) G<char>(0x060752ed + r) = 0;
        } while (G<char>(0x06063149 + G<uchar>(0x060752ed + r) + (char)(r * 6)) == 0);
        f_06066a42();
      }
    }
    const uint held = G<ushort>(0x06006610);
    if ((held & 0x40) == 0) {
      if ((held & 0x10) != 0 && (G<uchar>(0x060752ed) != 1 || G<char>(0x060752ee) != 3)) {
        if (G<int>(0x060752f8) < 0x78) G<char>(0x060752f7) = 1;
        if (G<char>(0x060752f6) < 5) G<char>(0x060752f6) = G<char>(0x060752f6) + 1;
      }
    } else if (G<uchar>(0x060752ed) != 1 || G<char>(0x060752ee) != 3) {
      if (0 < G<int>(0x060752f8)) G<char>(0x060752f7) = 2;
      if (0 < G<char>(0x060752f6)) G<char>(0x060752f6) = G<char>(0x060752f6) - 1;
    }
  }
  f_0606b0c4();
}

// 0x06066a42: set up the button-assignment screen: the six option bytes of the row 0x060752ed (0x0606313d + 6 x row)
// copied to 0x0606314f, the flag bytes 0x06063181..0x06063187 and 0x06063164/5 from the choice 0x060752ee, the two
// selection bytes 0x060752fc/d (the second says which page, the first whether its save slot is empty), then the
// offset 0x060752f8 and flag 0x060752f6 cleared and the screen drawn (0x0606ba34).
void f_06066a42()
{
  if (G<char>(0x060752ec) == 0) G<char>(0x060752ee) = 0;
  const int row = (char)(G<char>(0x060752ed) * 6);
  for (int i = 0; i < 6; ++i) G<uchar>(0x0606314f + i) = G<uchar>(0x0606313d + row + i);
  const char choice = G<char>(0x060752ee);
  if (choice == 4) {
    G<uchar>(0x06063181) = 0;
    G<uchar>(0x06063182) = 0;
    G<uchar>(0x06063183) = 1;
    G<uchar>(0x06063184) = 0;
    G<uchar>(0x06063185) = 0;
    G<uchar>(0x06063186) = 0;
    G<uchar>(0x06063187) = 0;
    G<uchar>(0x06063164) = extras::unlock_arcade_course() == 1;
    G<uchar>(0x06063165) = 0;
    if (G<char>(0x060752f1) == 4) G<char>(0x060752f1) = 0;
  } else if (choice == 1) {
    G<uchar>(0x06063181) = 1;
    G<uchar>(0x06063182) = 1;
    G<uchar>(0x06063183) = 0;
    G<uchar>(0x06063184) = 0;
    G<uchar>(0x06063185) = 0;
    G<uchar>(0x06063186) = 0;
    G<uchar>(0x06063187) = 0;
  } else if (choice == 3) {
    G<uchar>(0x06063181) = 0;
    G<uchar>(0x06063182) = 0;
    G<uchar>(0x06063183) = 1;
    G<uchar>(0x06063184) = 1;
    G<uchar>(0x06063185) = 1;
    G<uchar>(0x06063186) = 1;
    G<uchar>(0x06063187) = 0;
    G<uchar>(0x06063164) = extras::unlock_saturn_course() == 1;
    G<uchar>(0x06063165) = G<uchar>(0x06075300);
  } else {
    const bool not_five = choice != 5;
    G<uchar>(0x06063181) = not_five;
    G<uchar>(0x06063182) = 0;
    G<uchar>(0x06063183) = 0;
    G<uchar>(0x06063184) = 0;
    G<uchar>(0x06063185) = 0;
    G<uchar>(0x06063186) = 0;
    G<uchar>(0x06063187) = !not_five;
  }
  G<uchar>(0x060752fc) = 0;
  G<uchar>(0x060752fd) = 0;
  if (G<char>(0x060752ed) == 0 && G<char>(0x060752ee) == 0 && G<char>(0x060752ef) == 0) {
    G<uchar>(0x060752fd) = 1;
    if ((G<uchar>(0x06002ac7) & 0x80) == 0) G<uchar>(0x060752fc) = 1;
  } else if (G<char>(0x060752ed) == 1 && G<char>(0x060752ee) == 5) {
    G<uchar>(0x060752fd) = 2;
    const char slot = G<char>(0x060752f5);
    if ((slot == 0 && (G<uchar>(0x06004c37) & 0x80) == 0) || (slot == 1 && (G<uchar>(0x06004cd7) & 0x80) == 0)) {
      G<uchar>(0x060752fc) = 2;
    } else if (slot == 2 && (G<uchar>(0x06004d77) & 0x80) == 0) {
      G<uchar>(0x060752fc) = 2;
    }
  }
  G<uchar>(0x060752f6) = 0;
  G<int>(0x060752f8) = 0;
  f_0606ba34();
}

// 0x06066c10: is a NetLink modem on the A-bus? On the Saturn: 1 when the byte at 0x25885029 reads 0x11, else the 40
// bytes of "RSD STN..." (0x06073C18) each written to 0x2589501D, 0 written to 0x2582503D, and read back: 1 when all
// read back equal, 0 at the first that does not. The port has no modem and maps nothing there (D0001: the no-modem
// path only), so it answers as an empty slot fails the test: 0. (To check against the oracle's flag 0x06075308
// when the save-page screen is first reached.)
undefined4 f_06066c10()
{
  return 0;
}

// 0x06066c5a: set up the save-page screen: the pictures of layers 4, 0x10 and 8 (f_0606989a), layer 0x10 scrolled to
// (0, 0), the choice 0x060752FE = 0, the flag 0x06075308 from f_06066c10, the static art (f_0606c3d4, then f_0606c4fc
// when the flag is set) and the screen word 0x12.
void f_06066c5a()
{
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x58, 0x40);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  G<uchar>(0x060752fe) = 0;
  G<int>(0x06075308) = f_06066c10();
  f_0606c3d4(G<int>(0x06075308), 0, 0, 0);
  if (G<int>(0x06075308) != 0) {
    f_0606c4fc(0, 0, 0, 0);
  }
  G<int>(0x060630bc) = 0x12;
}

// 0x06066cce: the save-page screen's handler (when the flag 0x06075308 is set): up/down (0x060752C2/C4 of the repeat
// word 0x060752D0) step the choice 0x060752FE (0..2; sound 0x61); the confirm bit 0x060752BE does the choice: 0 saves
// (sound 99 when the byte 0x060752FC is set and f_06066eaa allows it: the 16-byte record is built from the one at the
// pointer 0x0607576C and sent with f_0607029a, else sound 0x62), 1 sends none (sound 99), 2 leaves; the back bit
// 0x060752C0 (or a choice of 2) leaves to screen 0xF (sound 0x62, hook +0x7C = 0x14, hook +0x18 = 0). Then f_0606c4fc
// when the flag is set, and f_0606b0c4.
void f_06066cce()
{
  const uint keys = G<ushort>(0x060752d0);
  if ((G<ushort>(0x060752be) & keys) != 0) {
    if (G<int>(0x06075308) != 0) {
      const char choice = G<char>(0x060752fe);
      if (choice == 0) {
        if (G<char>(0x060752fc) < 1 || f_06066eaa() == 0) {
          CodeRef{G<uint>(0x06006078)}(0x62);
        } else {
          CodeRef{G<uint>(0x06006078)}(99);
          SatStack frame;
          Ptr<uchar> record = frame.alloc<uchar>(16);
          const uint src = G<uint>(0x0607576c);
          G<uint>(record.addr) = G<uint>(src);
          for (int i = 0; i < 7; ++i) record[4 + i] = G<uchar>(src + 4 + i);
          record[11] = 0;
          record[12] = G<uchar>(src + 12);
          record[13] = G<uchar>(src + 13);
          record[14] = G<uchar>(src + 14);
          record[15] = G<uchar>(src + 15) & 0xf;
          f_0607029a((int)record.addr, (char)f_06066f2c(), G<uint>(0x06063188));
        }
      } else if (choice == 1) {
        CodeRef{G<uint>(0x06006078)}(99);
        f_0607029a(0, 0, G<uint>(0x06063188));
      } else if (choice == 2) {
        CodeRef{G<uint>(0x06006018)}(0);
        CodeRef{G<uint>(0x06006078)}(0x62);
        CodeRef{G<uint>(0x0600607c)}(0x14);
        G<int>(0x060630bc) = 0xf;
      }
    }
  } else if ((G<ushort>(0x060752c0) & keys) != 0) {
    CodeRef{G<uint>(0x06006018)}(0);
    CodeRef{G<uint>(0x06006078)}(0x62);
    CodeRef{G<uint>(0x0600607c)}(0x14);
    G<int>(0x060630bc) = 0xf;
  } else if ((G<ushort>(0x060752c2) & keys) != 0) {
    if (G<int>(0x06075308) != 0) {
      CodeRef{G<uint>(0x06006078)}(0x61);
      G<char>(0x060752fe) = G<char>(0x060752fe) - 1;
      if (G<char>(0x060752fe) < 0) G<char>(0x060752fe) = 2;
    }
  } else if ((G<ushort>(0x060752c4) & keys) != 0 && G<int>(0x06075308) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    G<char>(0x060752fe) = G<char>(0x060752fe) + 1;
    if (2 < G<char>(0x060752fe)) G<char>(0x060752fe) = 0;
  }
  if (G<int>(0x06075308) != 0) {
    f_0606c4fc(0, 0, 0, 0);
  }
  f_0606b0c4();
}

// 0x06066eaa: when 0x060752ee is 5, read a packed date and a short from 0x06068a48 and return 0 if it is past the
// cut-off picked by the byte at 0x060752f5 (0x19970c27 / 0x19980216 / 0x19980403 with its short limit); else 1.
undefined4 f_06066eaa()
{
  SatStack frame;
  Ptr<uint> date = frame.alloc<uint>(1);
  Ptr<short> month = frame.alloc<short>(1);
  undefined4 result = 1;
  if (G<char>(0x060752ee) == 5) {
    f_06068a48(date, month);
    uint d = date[0];
    short m = month[0];
    if (G<char>(0x060752f5) == 0) {
      if ((d == 0x19970c27 && 0xb < m) || 0x19970c27 < d) result = 0;
    }
    else if (G<char>(0x060752f5) == 1) {
      if ((d == 0x19980216 && -1 < m) || 0x19980216 < d) result = 0;
    }
    else if ((d == 0x19980403 && 8 < m) || 0x19980403 < d) {
      result = 0;
    }
  }
  return result;
}

// 0x06066f2c: the 0x060752ee choice as a 0..3 code: 5 gives 1 + the 0x060752f5 selection (0 -> 1, 1 -> 2, else 3),
// anything else 0.
undefined4 f_06066f2c()
{
  if (G<char>(0x060752ee) != 5) return 0;
  if (G<char>(0x060752f5) == 0) return 1;
  if (G<char>(0x060752f5) == 1) return 2;
  return 3;
}

// 0x06066f88: leave the title for the game: stop the scroll step (hook +0x74), set the demo flag 0x060066C4 (page 0
// with the choice 0x060752A1 = 1), clear the display (hooks +0x18, +0x1C), f_060698fc(1), then pick the game mode
// byte 0x06004E39 from the page (0x06004E5B) and its choice (0x060752A1/2): 3 for page 0 / choice 2; on page 1 choices
// 1, 2, 3 give 7, 2, 1 and choice 7 the date variants 4, 5, 6 (the unlocked one 0x06006BFB while 0x06006BF9 is set,
// else the one of 0x06006B90; each raises its count at 0x06004E6C/70/74 from 0 to 1); anything else 0. Then
// f_06067144, f_0606486a unless 0x06006948 or 0x06006B00 = 1, and the counter 0x06006200 is stepped, 0x06006204 = 0.
void f_06066f88()
{
  const char page = G<char>(0x06004e5b);
  CodeRef{G<uint>(0x06006074)}(0);
  G<int>(0x060066c4) = (page == 0 && G<char>(0x060752a1) == 1) ? 1 : 0;
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x0600601c)}();
  f_060698fc(1);
  if (page == 0 && G<char>(0x060752a1) == 2) {
    G<uchar>(0x06004e39) = 3;
  } else if (page == 1 && G<char>(0x060752a2) == 1) {
    G<uchar>(0x06004e39) = 7;
  } else if (page == 1 && G<char>(0x060752a2) == 2) {
    G<uchar>(0x06004e39) = 2;
  } else if (page == 1 && G<char>(0x060752a2) == 3) {
    G<uchar>(0x06004e39) = 1;
  } else if (page == 1 && G<char>(0x060752a2) == 7) {
    if (G<char>(0x06006bf9) == 1 && G<char>(0x06006bfb) != 0) {
      if (G<char>(0x06006bfb) == 1) {
        G<uchar>(0x06004e39) = 4;
        if (G<int>(0x06004e6c) == 0) G<int>(0x06004e6c) = 1;
      } else if (G<char>(0x06006bfb) == 2) {
        G<uchar>(0x06004e39) = 5;
        if (G<int>(0x06004e70) == 0) G<int>(0x06004e70) = 1;
      } else {
        G<uchar>(0x06004e39) = 6;
        if (G<int>(0x06004e74) == 0) G<int>(0x06004e74) = 1;
      }
    } else if (G<char>(0x06006b90) == 1) {
      G<uchar>(0x06004e39) = 4;
      if (G<int>(0x06004e6c) == 0) G<int>(0x06004e6c) = 1;
    } else if (G<char>(0x06006b90) == 2) {
      G<uchar>(0x06004e39) = 5;
      if (G<int>(0x06004e70) == 0) G<int>(0x06004e70) = 1;
    } else {
      G<uchar>(0x06004e39) = 6;
      if (G<int>(0x06004e74) == 0) G<int>(0x06004e74) = 1;
    }
  } else {
    G<uchar>(0x06004e39) = 0;
  }
  f_06067144();
  if (G<int>(0x06006948) == 0 && G<char>(0x06006b00) != 1) {
    f_0606486a();
  }
  G<int>(0x06006200) = G<int>(0x06006200) + 1;
  G<int>(0x06006204) = 0;
}

}  // namespace spe::game
