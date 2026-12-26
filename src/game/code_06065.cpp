// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06065000-0x06065FFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06065034 (screen 5): as screen 1 (0x06064C6C) with the second picture (0x06069366): timer 120, NBG layers set
// (services +0x28, +0x64, +0x2C), layers on (+0x20), then a fade in (0x060752A7 = 1) on screen 6.
void f_06065034()
{
  G<int>(0x06075294) = 0x78;
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x0600602c)}();
  f_06069366(0, 0, 0, 0);
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006020)}(4, 0);
  CodeRef{G<uint>(0x06006018)}(1);
  G<uchar>(0x060752a7) = 1;
  G<int>(0x060630bc) = 6;
}

// 0x06065084: the fade step of the option screen: with 0x060752A7 = 1 the offset 0x060752AA grows by 0x18 up to 0 and
// the state clears; with 2 it shrinks by 0x18 to -0xFF, the state clears and the screen word 0x060630BC goes to 1;
// otherwise the countdown 0x06075294 runs and at 0 the state becomes 2 (fade out). The offset goes to the hook +0xD8
// (0, 0x11C, offset x 3; the fifth argument rides on the SH-2 stack). It is screen 6, the second title picture. At 60
// (game/rate.h) the fades take half steps and the countdown counts per tick.
void f_06065084()
{
  const char state = G<char>(0x060752a7);
  if (state == 1) {
    G<short>(0x060752aa) = G<short>(0x060752aa) + rate::half(0x18);
    if (-1 < G<short>(0x060752aa)) {
      G<short>(0x060752aa) = 0;
      G<char>(0x060752a7) = 0;
    }
  } else if (state == 2) {
    G<short>(0x060752aa) = G<short>(0x060752aa) - rate::half(0x18);
    if (G<short>(0x060752aa) < -0xfe) {
      G<short>(0x060752aa) = -0xff;
      G<char>(0x060752a7) = 0;
      G<int>(0x060630bc) = 1;
    }
  } else if (rate::full()) {
    G<int>(0x06075294) = G<int>(0x06075294) - 1;
    if (G<int>(0x06075294) < 1) {
      G<char>(0x060752a7) = 2;
    }
  }
  // Service +0xD8 (0x0603BA90, which 0x060205B4 always installs) with the level as R, G and B: the SH-2 pushes the
  // fifth argument, B, on the stack (0x0606511C), which a call through a code address cannot carry (it passed 0: the
  // option screen faded with blue held at 0; found by export_args.py's hook check, 2026-12-17).
  const short level = G<short>(0x060752aa);
  f_0603ba90(0, 0x11c, level, level, level);
}

// 0x06065140 (screen 8): set up the option screen: clear the display, 0x06006be4 = 1, work out the date variant
// (f_0606531a), 0x06006114 hook (0x0603B960) with the single-screen window, the three NBG layers at scale 1.0 and
// scroll 0, 0x060752AA = 0 and the fade hook to 0, the page and selection bytes cleared, the first page's pictures
// (f_0606989a twice, f_060699d0 with the byte 0x0607529A), layer 8 on, then the next screen word = 8.
void f_06065140()
{
  CodeRef{G<uint>(0x06006018)}(0);
  G<int>(0x06006be4) = 1;
  f_0606531a();
  f_060672e0();
  f_0606a0be(0);
  f_0603b960(0, 0, 0, 0, 0, 0x70, 0x2bf, 0x70);  // the hook at 0x06006114
  G<int>(0x0600632c) = 2;
  G<int>(0x06006548) = 2;
  G<uchar>(0x060752a3) = 0;
  G<uchar>(0x060752a4) = 0;
  extras::refresh_menu();
  G<uchar>(0x060630f9) = G<char>(0x06006bf9) == 1 || G<char>(0x06006b90) != 0;
  G<uchar>(0x06006bfb) = 0;
  G<int>(0x060752ac) = 0xc80000;
  G<int>(0x060752b0) = 0x640000;
  G<int>(0x060752b4) = 0xc80000;
  G<int>(0x060752b8) = 0x640000;
  for (int i = 0; i < 2; ++i) {
    G<short>(0x06006b02 + i * 2) = 0;
    G<short>(0x06006bfc + i * 2) = 0;
  }
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006020)}(8, 0);
  CodeRef{G<uint>(0x06006020)}(0x10, 0);
  G<short>(0x060752aa) = 0;
  CodeRef{G<uint>(0x060060d8)}(0, 0x11c, 0, 0);  // the fifth argument (0) rides on the SH-2 stack
  CodeRef{G<uint>(0x0600603c)}(0xff00, 0);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_060699d0(G<char>(0x0607529a));
  G<uchar>(0x0607530c) = 0;
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006018)}(1);
  CodeRef{G<uint>(0x0600607c)}(2);
  G<int>(0x060630bc) = 8;
}

// 0x0606531a: pick the title's date-limited variant 0x06006b90 (0 none, 1-3 for the three windows), from the date and
// hour of 0x06068a48 (BCD 0xYYYYMMDD and the hour): all three need a date from 0x19970C25 12:00 to 0x19980402 09:00;
// 1 is the span to 0x19970C26 12:00 (while the count at 0x06004e6c is under 0x5a0), 2 the span from 0x19980214 00:00
// to 0x19980215 00:00 (0x06004e70), 3 the span from 0x19980401 09:00 (0x06004e74).
void f_0606531a()
{
  SatStack frame;
  Ptr<uint> date = frame.alloc<uint>(1);
  Ptr<short> hour = frame.alloc<short>(1);
  f_06068a48(date, hour);
  G<uchar>(0x06006b90) = 0;
  const uint d = date[0];
  const int h = hour[0];
  if (!(d < 0x19980402 || (d == 0x19980402 && h < 9))) return;
  if (!(d >= 0x19970c25 && (d != 0x19970c25 || h >= 12))) return;
  if ((d == 0x19970c25 && h >= 12) || (d == 0x19970c26 && h < 12)) {
    if (G<int>(0x06004e6c) < 0x5a0) G<uchar>(0x06006b90) = 1;
  } else if (d >= 0x19980214 && (d != 0x19980214 || h >= 0)) {
    if ((d == 0x19980214 && h >= 0) || (d == 0x19980215 && h < 0)) {
      if (G<int>(0x06004e70) < 0x5a0) G<uchar>(0x06006b90) = 2;
    } else if (d >= 0x19980401 && (d != 0x19980401 || h >= 9) && G<int>(0x06004e74) < 0x5a0) {
      G<uchar>(0x06006b90) = 3;
    }
  }
}

// 0x06065430: the option page menu handler: entry 3 of page 1 is skipped unless both players' pads (0x06006954/58)
// are present or 0x06004e17 > 1; draw the page's enabled entries (f_06069b24, table 0x060630ea, eight per page) with
// the cursor 0x060752a1+page; up/down (0x1000/0x2000 of 0x060752d0) move over disabled entries (sound 0x61); cancel
// (0x060752c0) leaves for screen 3 (sound 0x62, the pictures redrawn); confirm (0x060752be) goes to the entry's
// screen in 0x06063112 (sound 99, fade), on page 1 entry 7 only with the extra 0x06006bf8/0x06006610 keys or 0x06006b90.
void f_06065430()
{
  const char page = G<char>(0x06004e5b);
  const int row = page * 8;
  bool both_pads;
  if (G<int>(0x06006954) == -1 || G<int>(0x06006958) == -1) {
    both_pads = false;
    G<uchar>(0x0606311d) = 0xff;
  } else {
    both_pads = true;
    G<uchar>(0x0606311d) = 0x1c;
  }
  const bool vs_open = 1 < extras::unlock_saturn();
  if (vs_open) G<uchar>(0x0606311d) = 0x1c;
  const int p = page;
  int shown = 0;
  for (int i = 0; i < G<char>(0x060630e8 + p); i++) {
    int dimmed = 0;
    int lit;
    if (i == G<char>(0x060752a1 + p)) {
      lit = 1;
    } else {
      lit = 0;
      if (page == 1 && i == 3 && !both_pads && !vs_open) dimmed = 1;
    }
    if (G<char>(0x060630ea + i + row) == 1) {
      f_06069b24(i, lit, shown, dimmed);
      shown = shown + 1;
    }
  }
  const bool skip3 = page == 1 && !both_pads && !vs_open;
  if ((G<ushort>(0x060752be) & G<ushort>(0x06006614)) == 0) {
    if ((G<ushort>(0x060752c0) & G<ushort>(0x06006614)) == 0) {
      Ptr<char> cursor = P<char>(0x060752a1 + p);
      if ((G<ushort>(0x060752d0) & 0x2000) == 0) {
        if ((G<ushort>(0x060752d0) & 0x1000) != 0) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          do {
            *cursor = *cursor - 1;
            if (*cursor == 3 && skip3) *cursor = *cursor - 1;
            if (*cursor < 0) *cursor = G<char>(0x060630e8 + p) - 1;
          } while (G<char>(0x060630ea + *cursor + row) == 0);
        }
      } else {
        CodeRef{G<uint>(0x06006078)}(0x61);
        do {
          *cursor = *cursor + 1;
          if (*cursor == 3 && skip3) *cursor = *cursor + 1;
          if (G<char>(0x060630e8 + p) <= *cursor) *cursor = 0;
        } while (G<char>(0x060630ea + *cursor + row) == 0);
      }
    } else {
      CodeRef{G<uint>(0x06006078)}(0x62);
      CodeRef{G<uint>(0x0600607c)}(0x14);
      f_0606989a(4, 0, 0, 0x58, 0x38);
      f_06069680(0, 0, 0x25e48000, 0, 0x80, 0x40);
      f_06069680(0, 0, 0x25e4c000, 0, 0x80, 0x40);
      CodeRef{G<uint>(0x06006028)}(4);
      CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
      CodeRef{G<uint>(0x0600602c)}();
      f_0606a0be(1);
      f_06069142(G<char>(0x0607529a), 1);
      f_060691c4();
      f_06069218();
      G<int>(0x060630bc) = 3;
    }
  } else if (G<char>(0x06063112 + G<char>(0x060752a1 + p) + row) != -1) {
    char go = 1;
    if (page == 1 && G<char>(0x060752a2) == 7 && G<char>(0x06006bf9) == 1) {
      if (G<char>(0x06006bf8) >= 1 && (G<ushort>(0x06006610) & 0x40) != 0) {
        G<uchar>(0x06006bfb) = 1;
      } else if (G<char>(0x06006bf8) >= 2 && (G<ushort>(0x06006610) & 0x20) != 0) {
        G<uchar>(0x06006bfb) = 2;
      } else if (G<char>(0x06006bf8) >= 3 && (G<ushort>(0x06006610) & 0x10) != 0) {
        G<uchar>(0x06006bfb) = 3;
      } else if (extras::menu_event() != 0) {  // (none of the buttons held: the settings menu's event, D0010)
        G<uchar>(0x06006bfb) = (uchar)extras::menu_event();
      } else if (G<char>(0x06006b90) == 0) {
        go = 0;
      }
    }
    if (go == 1) {
      CodeRef{G<uint>(0x06006078)}(99);
      CodeRef{G<uint>(0x0600607c)}(0x1e);
      CodeRef{G<uint>(0x06006018)}(0);
      CodeRef{G<uint>(0x0600607c)}(1);
      G<int>(0x06006948) = (page == 1 && G<char>(0x060752a2) == 3) ? 1 : 0;
      G<int>(0x060630bc) = G<char>(0x06063112 + G<char>(0x060752a1 + p) + row);
    }
  }
}

// 0x060657ec: set up the option list page: clear the display, load the page's file (hook +0xEC, 0x06073C7C to
// 0x25E7F700), draw its pictures (f_0606989a, f_06069bb2, f_06069bd8), set the layers (0x10 priority, scale 1.0,
// scroll 0, layer 8 on) and start the list at entry 0 (0x06075304 = 0), next screen word 10.
void f_060657ec()
{
  CodeRef{G<uint>(0x06006018)}(0);
  f_0606a0be(0);
  CodeRef{G<uint>(0x060060ec)}(0x06073c7c, 0x25e7f700);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_06069bb2();
  f_06069bd8();  // its caller's page choice (r4) is not read by the routine
  CodeRef{G<uint>(0x0600603c)}(0x10, 1);
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);  // r4 = r5 = 1.0 (mov r5,r4 in the delay slot)
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006020)}(0x10, 1);
  CodeRef{G<uint>(0x06006020)}(8, 0);
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x06075304) = 0;
  G<int>(0x060630bc) = 10;
}

// 0x060658ae: the option list handler: draw the list (f_06065b88), then with the page's selection 0x060752A3+page and
// its entries (table 0x060630FC, nine per page, count at 0x060630FA): confirm (pad 0x600) picks the entry's screen
// from the table at 0x06063122 (sound 99), or on the trailer entry (or pad 0x900) leaves with sound 0x62 (countdown
// 0x14, screen word 0xB); up/down (0x1000/0x2000 of the repeat word 0x060752D0) step over disabled entries (sound
// 0x79); left/right change the entry's value in the two-byte table 0x060630C0 (value, count; sound 0x7A when the
// count is over 1). Then the code sequence on 0x06006614 (table 0x0606318C) that sets 0x06006BF9 and calls hook +0x48.
void f_060658ae()
{
  f_06065b88();
  const int page = G<char>(0x06004e5b);
  Ptr<char> sel = P<char>(0x060752a3 + page);
  const int base = (char)(page * 9);
  const int count = G<char>(0x060630fa + page);
  const uint pad = G<ushort>(0x06006614);
  const uint keys = G<ushort>(0x060752d0);
  bool leave = false;
  if ((pad & 0x600) != 0) {
    if (*sel != count) {
      const uchar target = G<uchar>(0x06063122 + *sel + base);
      if (target != 0xff) {
        CodeRef{G<uint>(0x06006078)}(99);
        G<int>(0x060630bc) = (char)target;
      }
    } else {
      leave = true;
    }
  } else if ((pad & 0x900) != 0) {
    leave = true;
  } else if ((keys & 0x2000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x79);
    do {
      *sel = *sel + 1;
      if (count < *sel) *sel = 0;
    } while (G<uchar>(0x060630fc + *sel + base) == 0);
  } else if ((keys & 0x1000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x79);
    do {
      *sel = *sel - 1;
      if (*sel < 0) *sel = count;
    } while (G<uchar>(0x060630fc + *sel + base) == 0);
  } else {
    const uint entry = 0x060630c0 + *sel * 2 + (char)(page * 20);
    if ((G<ushort>(0x060752c8) & keys) != 0) {
      if (1 < G<char>(entry + 1)) CodeRef{G<uint>(0x06006078)}(0x7a);
      G<char>(entry) = G<char>(entry) - 1;
      if (G<char>(entry) < 0) G<char>(entry) = G<char>(entry + 1) - 1;
    } else if ((G<ushort>(0x060752c6) & keys) != 0) {
      if (1 < G<char>(entry + 1)) CodeRef{G<uint>(0x06006078)}(0x7a);
      G<char>(entry) = G<char>(entry) + 1;
      if (G<char>(entry + 1) <= G<char>(entry)) G<char>(entry) = 0;
    }
  }
  if (leave) {
    CodeRef{G<uint>(0x06006078)}(0x62);
    G<int>(0x06075294) = 0x14;
    G<int>(0x060630bc) = 0xb;
  }
  if (G<char>(0x06006bf8) != 0 && G<ushort>(0x06006614) != 0) {
    if (7 < G<int>(0x06075304)) G<int>(0x06075304) = 0;
    const int next = G<int>(0x06075304) + 1;
    if (G<ushort>(0x06006614) == G<ushort>(0x0606318c + G<int>(0x06075304) * 2)) {
      G<int>(0x06075304) = next;
      if (next == 8) {
        G<uchar>(0x06006bf9) = 1;
        CodeRef{G<uint>(0x06006048)}();
      }
    } else {
      G<int>(0x06075304) = 0;
    }
  }
  f_06067210();
}

// 0x06065b88: draw the option list of the page 0x06004e5b: each enabled entry (table 0x060630fc, nine per page) is
// drawn through 0x06069c7e with its running row, whether it is the selection (0x060752a3) and its tag, then
// 0x06069d82 draws the trailer, highlighted when the selection is past the last entry.
void f_06065b88()
{
  int row = 0;
  const int page = G<char>(0x06004e5b);
  int i;
  for (i = 0; i < G<char>(0x060630fa + page); ++i) {
    if (G<uchar>(0x060630fc + i + (char)(page * 9)) == 1) {
      f_06069c7e(i, i == G<char>(0x060752a3 + page), row, G<char>(0x060630c0 + i * 2 + (char)(page * 20)));
      ++row;
    }
  }
  f_06069d82(i == G<char>(0x060752a3 + page));
}

// 0x06065c22: the list's leave wait: put the selection 0x060752A3+page on the trailer entry (the page's entry count at
// 0x060630FA), redraw the list and count down 0x06075294; at 0 call 0x06006018 (0), set the screen word 0x060630BC to
// 7 and finish with f_06067210 and f_060672e0. Nothing reads a result (the r0 left is not used).
void f_06065c22()
{
  const int page = G<char>(0x06004e5b);
  G<char>(0x060752a3 + page) = G<char>(0x060630fa + page);
  f_06065b88();
  G<int>(0x06075294) = G<int>(0x06075294) - 1;
  if (G<int>(0x06075294) < 1) {
    CodeRef{G<uint>(0x06006018)}(0);
    G<int>(0x060630bc) = 7;
    f_06067210();
    f_060672e0();
  }
}

// 0x06065c98: set up the two-player row screen: clear the button-assignment cursors (0x0607528C..F, 0x060752A5/6) and
// the layers, scroll and scale layers 8 and 0x10 to 0, priority 0x10 = 3, draw the pictures, copy the player modes
// 0x06006954/58 to 0x060752DC/E0, clear the done flags 0x060752E6/7, draw each player's row (f_0606a86c, f_0606a94c
// with the selection set, f_0606aac6), layers 4/8/0x10 on, next screen word 0xD.
void f_06065c98()
{
  G<uchar>(0x0607528c) = 0;
  G<uchar>(0x0607528d) = 0;
  G<uchar>(0x0607528e) = 0;
  G<uchar>(0x0607528f) = 0;
  G<uchar>(0x060752a5) = 0;
  G<uchar>(0x060752a6) = 0;
  CodeRef{G<uint>(0x06006020)}(4, 0);
  CodeRef{G<uint>(0x06006020)}(8, 0);
  CodeRef{G<uint>(0x06006020)}(0x10, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);  // r4 = r5 = 1.0 (mov r5,r4 in the delay slot)
  CodeRef{G<uint>(0x06006030)}(0, 0, 0);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x0600603c)}(0x10, 3);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_0606a3e4();
  G<uint>(0x060752dc) = G<uint>(0x06006954);
  G<uint>(0x060752e0) = G<uint>(0x06006958);
  G<uchar>(0x060752e6) = 0;
  G<uchar>(0x060752e7) = 0;
  for (int i = 0; i < 2; ++i) {
    const uint mode = G<uint>(0x060752dc + i * 4);
    f_0606a86c(i, mode);
    f_0606a94c(i, 1, mode);
    f_0606aac6(i, mode);
  }
  CodeRef{G<uint>(0x06006020)}(4, 1);
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006020)}(0x10, 1);
  G<int>(0x060630bc) = 0xd;
}

// 0x06065df0: the two-player row handler: with 0x060752E0 = 1 and all of the pad bits 0x870 held on the second pad word
// (0x06006616) call hook +0x48 and set the unlock bytes (0x06004E14..17, 0x060630EB/C/F3); then for each player:
// draw the row (f_06065ebc); a done flag 0x060752E6 holds the selection at 2 (and 0x100 clears both); else the
// pad handler f_06065f92, or f_060661ae while the button-assignment flag 0x0607528C is set. Then f_060663ac and f_060663c6.
void f_06065df0()
{
  if (G<int>(0x060752e0) == 1 && (G<ushort>(0x06006616) & 0x870) == 0x870) {
    CodeRef{G<uint>(0x06006048)}();
    G<uchar>(0x06004e16) = 4;
    G<uchar>(0x06004e17) = 4;
    G<uchar>(0x06004e14) = 1;
    G<uchar>(0x06004e15) = 1;
    G<uchar>(0x060630eb) = 1;
    G<uchar>(0x060630ec) = 1;
    G<uchar>(0x060630f3) = 1;
  }
  for (int i = 0; i < 2; ++i) {
    const uint mode = G<uint>(0x060752dc + i * 4);
    f_06065ebc(i, mode);
    if (G<char>(0x060752e6 + i) == 1) {
      G<uchar>(0x060752a5 + i) = 2;
      if ((G<ushort>(0x06006614 + i * 2) & 0x100) != 0) {
        G<uchar>(0x060752e6 + i) = 0;
        G<uchar>(0x060752a5 + i) = 0;
      }
    } else if (G<char>(0x0607528c + i) == 0) {
      f_06065f92(i, Ptr<char>(mode));
    } else {
      f_060661ae(i, (int)mode);
    }
  }
  f_060663ac();
  f_060663c6();
}

// 0x06065ebc: update player param_1's row of the option page: the picture (0x0606aac6), the entry 0 drawn through
// 0x0606a94c when enabled (table 0x0606310e, two per player), and the "ready" flag 0x060752e4+player (set when the
// selection 0x060752a5 is past the last entry and 0x060752dc is not -1); the 0x060752e0 == -1 case redraws the banner.
void f_06065ebc(int param_1, undefined4 param_2)
{
  f_0606aac6(param_1, (int)param_2);
  int i = 0;
  do {
    if (G<uchar>(0x0606310e + i + param_1 * 2) == 1 && i == 0) {
      f_0606a94c(param_1, i == G<char>(0x060752a5 + param_1), param_2);
    }
    ++i;
  } while (i < 2);
  if (i == G<char>(0x060752a5 + param_1) && G<int>(0x060752dc + param_1 * 4) != -1) {
    G<uchar>(0x060752e4 + param_1) = 1;
  } else {
    G<uchar>(0x060752e4 + param_1) = 0;
  }
  if (G<int>(0x060752e0) == -1) f_0606ad40(0, 0, 0, 0);
}

// 0x06065f92: the pad handling of the option row of player param_1 (param_2 points at the saved settings, three
// bytes per player at +0x06004e43). Pad bits 0x600: pick the selection (2 sets the done flag 0x060752e6, else a
// player state of 1 or 2 in 0x06006954 leaves for screen 0x1d with sound 99); 0x800: done, or with row 0 and value 3
// the flag 0x0607528c; 0x100: done; 0x2000/0x1000 step the selection (0..2, skipping disabled entries of table
// 0x0606310e) with sound 0x61; on row 0 the left/right keys (0x060752c8/c6) change the value (0..3) of the entry.
void f_06065f92(int param_1, Ptr<char> param_2)
{
  if (param_1 == 1 && param_2.addr == 0xffffffffu) return;
  const int p = param_1;
  const uint pad = G<ushort>(0x06006614 + p * 2);
  Ptr<char> sel = P<char>(0x060752a5 + p);
  if ((pad & 0x600) != 0) {
    if (*sel != 2) {
      const int state = G<int>(0x06006954 + p * 4);
      if (state != 1 && state != 2) return;
      G<int>(0x060630bc) = 0x1d;
      CodeRef{G<uint>(0x06006078)}(99);
      CodeRef{G<uint>(0x06006018)}(0);
      return;
    }
    G<uchar>(0x060752e6 + p) = 1;
    return;
  }
  const uint row = 0x06004e43 + (char)(p * 3);
  if ((pad & 0x800) != 0) {
    if (*sel == 0 && G<uchar>(param_2.addr + row) == 3) {
      G<uchar>(0x0607528c + p) = 1;
      return;
    }
    G<uchar>(0x060752e6 + p) = 1;
    return;
  }
  if ((pad & 0x100) != 0) {
    G<uchar>(0x060752e6 + p) = 1;
    return;
  }
  const uint keys = G<ushort>(0x060752d0 + p * 2);
  const uint table = 0x0606310e + p * 2;
  if ((keys & 0x2000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    do {
      *sel = *sel + 1;
      if (*sel > 2) *sel = 0;
    } while (G<uchar>(table + *sel) == 0);
  } else if ((keys & 0x1000) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    do {
      *sel = *sel - 1;
      if (*sel < 0) *sel = 2;
    } while (G<uchar>(table + *sel) == 0);
  }
  if (*sel != 0) return;
  const uint value = param_2.addr + row;
  if ((G<ushort>(0x060752c8) & keys) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    G<char>(value) = G<char>(value) - 1;
    if (G<char>(value) < 0) G<uchar>(value) = 3;
  } else if ((G<ushort>(0x060752c6) & keys) != 0) {
    CodeRef{G<uint>(0x06006078)}(0x61);
    G<char>(value) = G<char>(value) + 1;
    if (G<uchar>(value) >= 4) G<uchar>(value) = 0;
  }
}

}  // namespace spe::game
