// Ported from the decompiled main program (docs/porting.md): functions at 0x0602E000-0x0602EFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0602e064: draw the 3 cursor/arrow cells (x 0x32, 0x3a, 0x42) of the row at 0x06046048
void f_0602e064()
{
  int x = 0x32;
  const int row = G<int>(0x06046048) * 3 + 0xf;
  for (int n = 3; n != 0; n--) {
    f_0602db30(x, row, 0x18, 0xc);
    f_0602db30(x + 3, row, 0x18, 0xc);
    f_0602db30(x + 6, row, 0x18, 0xd);
    x += 8;
  }
}

// 0x0602e0ae: count a list timer (0x06006544) down by 2; when it runs out step the list (cursor 0x06046050, last
// 0x0604604c) and advance the state 0x06006540
void f_0602e0ae()
{
  G<int>(0x06006544) = G<int>(0x06006544) - 2;
  if (G<int>(0x06006544) < 0) {
    if (G<int>(0x0604604c) == -2) {
      G<int>(0x06006544) = 1;
    }
    else if (G<int>(0x06046054) == 2) {
      G<int>(0x06006544) = 0x1e;
    }
    else {
      f_0602dc00(0xf, (G<int>(0x06046050) + 1) * 3 + 0xe, 0x1a, 0);
      const int row = (G<int>(0x06046050) + 1) * 3 + 0xf;
      if (G<int>(0x06046050) == G<int>(0x0604604c)) {
        f_0602c292(0x32, row, G<uint>(0x0600653c), 0x18);
      }
      else {
        f_0602db30(0x32, row, 0x19, 0);
      }
      G<int>(0x06006544) = 0x78;
    }
    G<int>(0x06006540) = G<int>(0x06006540) + 1;
  }
}

// 0x0602e158: count the timer 0x06006544 down; when it goes negative set the word 0x06006548 to 2 and advance the
// state 0x06006540 (r0 at the rts is only an offset left over: it returns nothing)
void f_0602e158()
{
  G<int>(0x06006544) = G<int>(0x06006544) - 1;
  if (G<int>(0x06006544) < 0) {
    G<undefined4>(0x06006548) = 2;
    G<int>(0x06006540) = G<int>(0x06006540) + 1;
  }
}

// 0x0602e17a: empty handler
void f_0602e17a()
{
}

// 0x0602e17e: run the state handler of player param_1 (state at 0x06006558 + slot, low 3 bits, in the table at
// 0x0603ee30, or 0x0603ee50 for 2 players); in a 1-player game first load the pause graphic set; a 0 entry clears the
// state
void f_0602e17e(undefined4 param_1)
{
  const int slot = (sbyte)(param_1 * 0x18);
  uint handler;
  if (G<int>(0x06006948) == 0) {
    handler = G<uint>(0x0603ee30 + (G<uint>(0x06006558 + slot) & 7) * 4);
    if (G<sbyte>(0x06004e39) == 8) {
      const uint src = (G<sbyte>(0x06006b01) == 1) ? 0x06076060 : 0x06076080;
      f_0603aa30(0x7c0, 0x10, src);
    }
    else {
      f_0603aa30(0x7c0, 0x20, 0x06076000);
    }
  }
  else {
    handler = G<uint>(0x0603ee50 + (G<uint>(0x06006558 + slot) & 7) * 4);
  }
  if (handler == 0) {
    G<uint>(0x06006558 + slot) = 0;
  }
  else {
    CodeRef{handler}(param_1);
  }
}

// 0x0602e21c: reset the state of slot param_1 (0x06006560 0) and advance its state (0x06006558); clears 0x0604607e
void f_0602e21c(char param_1)
{
  G<sbyte>(0x0604607e) = 0;
  if (G<int>(0x06006948) == 0) {
    f_0602b430();
  }
  const int slot = (sbyte)(param_1 * 0x18);
  G<uint>(0x06006560 + slot) = 0;
  G<int>(0x06006558 + slot) = G<int>(0x06006558 + slot) + 1;
}

// 0x0602e29c: for 2 players clear a text area of NBG (side by param_1), then draw and advance the state of the slot
void f_0602e29c(int param_1)
{
  if (G<int>(0x06006948) != 0) {
    f_0602a682(0, (param_1 == 0) ? 0 : 0xf, 0x25e40000, 0x58, 0xe);
  }
  f_0602b45a();
  const int slot = (sbyte)(param_1 * 0x18);
  G<int>(0x06006558 + slot) = G<int>(0x06006558 + slot) + 1;
}

// 0x0602e2ea: pick the value of 0x06046060 for the record of slot param_1 (stride 0x18 from 0x06006550; 0xb when its
// first word is -1 and the check mode 0x06004e39 is not 6, else 0x18) and count its word at +8 up
void f_0602e2ea(char param_1)
{
  const int off = (char)(param_1 * 0x18);
  if (G<int>(0x06006550 + off) == -1 && G<char>(0x06004e39) != 6) {
    G<undefined4>(0x06046060) = 0xb;
  } else {
    G<undefined4>(0x06046060) = 0x18;
  }
  G<int>(0x06006558 + off) = G<int>(0x06006558 + off) + 1;
}

// 0x0602e32a: draw the result panel of slot param_1 (record stride 0x18 at 0x0600654c) by the mode 0x06004e39:
// mode 8 a single message; mode 5 the three values of 0x0601fcca through the routine at 0x060d01e4; a state of -1
// (mode not 6) the 0x0602c370/0x0602c396 panel with a wait of 60; else the messages and values by the player count
// 0x060065c4. Then raises the record's flag (+0x14) and counts its step (+0xc) up. Returns the last call's r0.
undefined4 f_0602e32a(char param_1)
{
  const int off = (char)(param_1 * 0x18);
  const uint rec = 0x0600654c + off;  // +0 value, +4 state, +8 value, +0xc step, +0x10 wait, +0x14 flag
  G<uint>(rec) = G<uint>(rec) & 7;
  const byte mode = G<byte>(0x06004e39);
  undefined4 ret;
  if (mode == 8) {
    ret = f_0602db30(0x10, 9, G<char>(0x06006b01) == 1 ? 0x14 : 0x15, 0);
  } else if (mode == 5) {
    SatStack frame;
    Ptr<int> vals = frame.alloc<int>(2);  // [0] r5 out (signed), [1] r4 out
    const undefined4 third = f_0601fcca(as<Ptr<undefined4>>(vals.addr + 4), as<Ptr<undefined4>>(vals.addr));
    G<uint>(rec + 4) = G<uint>(rec + 4) & 7;
    f_0602db30(0x16, 8, 0x1c, 0);
    f_0602db30(0x18, 0x15, 0x1d, 0);
    f_0602c292(0x2c, 0x15, G<uint>(rec + 8), G<int>(0x06046060));
    uint v = CodeRef{G<uint>(0x060d01e4)}(vals[1]);
    f_0602c292(0x32, 0xd, v, 0xc);
    if (vals[0] < 0) {
      f_0602db30(0x2e, 0xf, 0x18, 0xc);
      if (vals[0] < 0) {
        vals[0] = -vals[0];
      }
    }
    v = CodeRef{G<uint>(0x060d01e4)}(vals[0]);
    f_0602c292(0x32, 0xf, v, 0xd);
    f_0602db30(0x18, 0x12, 1, 0);
    v = CodeRef{G<uint>(0x060d01e4)}(third);
    f_0602c292(0x32, 0x12, v, 0xd);
    f_0602db30(0x14, 0xd, 0x1e, 0);
    ret = f_0602db30(0x27, 0xf, 0x1f, G<int>(rec + 4));
    G<undefined4>(rec + 0x10) = 1;
  } else if (G<int>(rec + 4) == -1 && mode != 6) {
    f_0602db30(0x1a, 8, 0x1b, 0);
    f_0602c370(6, 0xe);
    ret = f_0602c396(6, 0xe, G<uint>(rec + 8));
    G<undefined4>(rec + 0x10) = 0x3c;
  } else {
    G<uint>(rec + 4) = G<uint>(rec + 4) & 7;
    f_0602db30(0x16, 8, 0x1c, 0);
    int x;
    undefined4 y;
    if (G<int>(0x060065c4) == 1) {
      f_0602db30(0x17, 0xe, 0x1d, 0);
      x = 0x2b;
      y = 0xe;
    } else {
      f_0602db30(0x18, 0x12, 0x1d, 0);
      const bool plain = G<int>(0x060065c4) == 2 || mode == 7 || mode == 4 || mode == 6;
      if (G<int>(rec + 4) == 6) {
        if (G<int>(0x060065c4) != 2) {
          f_0602db30(0x12, 0xd, 0x20, 0);
        }
      } else if (!plain) {
        f_0602db30(0x12, 0xd, 0x1e, 0);
        f_0602db30(0x25, 0xf, 0x1f, G<int>(rec + 4));
      }
      f_0602dc00((undefined2)(plain ? 0x21 : 0x2c), 0xd, 0x21, G<int>(rec));
      x = 0x2c;
      y = 0x12;
    }
    ret = f_0602c292(x, y, G<uint>(rec + 8), G<int>(0x06046060));
    G<undefined4>(rec + 0x10) = 1;
  }
  G<undefined4>(rec + 0x14) = 1;
  G<int>(rec + 0xc) = G<int>(rec + 0xc) + 1;
  return ret;
}

// 0x0602e5f0: set up the "player is ..." message for slot param_1 (0x06006b01 names the active player): clear the low
// bits of 0x0600654c, draw it, state 1, advance 0x06006558, wait 0xb4 (0x0600655c)
void f_0602e5f0(int param_1)
{
  const int slot = (sbyte)(param_1 * 0x18);
  G<uint>(0x0600654c + slot) = G<uint>(0x0600654c + slot) & 7;
  int row;
  int what;
  if (param_1 == 0) {
    row = 0;
    what = (G<sbyte>(0x06006b01) != 1) ? 6 : 5;
  }
  else {
    row = 0xe;
    what = (G<sbyte>(0x06006b01) != 2) ? 6 : 5;
  }
  f_0602db30(0x1c, row + 6, what, 0);
  G<uint>(0x06006560 + slot) = 1;
  G<int>(0x06006558 + slot) = G<int>(0x06006558 + slot) + 1;
  G<uint>(0x0600655c + slot) = 0xb4;
}

// 0x0602e66e: count down the wait (0x0600655c) of slot param_1; when it is over (a state of -1 at 0x06006550 clears
// both screens and draws the message) go on to state 2 and advance 0x06006558
void f_0602e66e(char param_1)
{
  f_0602ca94();
  const int slot = (sbyte)(param_1 * 0x18);
  G<int>(0x0600655c + slot) = G<int>(0x0600655c + slot) - 1;
  if (G<int>(0x0600655c + slot) < 0) {
    if (G<int>(0x06006550 + slot) == -1) {
      f_0602a682(0, 0, 0x25e40000, 0x58, 0x1c);
      f_0602a682(0, 0, 0x25e58000, 0x58, 0x1c);
      f_0602db30(0, 7, 0x22, 0);
      f_0602c370(6, 10);
      f_0602c396(6, 10, G<uint>(0x06006554 + slot));
    }
    G<uint>(0x06006560 + slot) = 2;
    G<int>(0x06006558 + slot) = G<int>(0x06006558 + slot) + 1;
  }
}

// 0x0602e716: run 0x0602ca94
void f_0602e716()
{
  f_0602ca94();
}

// 0x0602e740: run the handler of the second state machine for slot param_1 (state 0x06006588 + 16 * slot, low 3
// bits, table 0x0603ee70); with none the state is cleared
void f_0602e740(int param_1)
{
  const uint handler = G<uint>(0x0603ee70 + (G<uint>(0x06006588 + param_1 * 0x10) & 7) * 4);
  if (handler != 0) {
    CodeRef{handler}(param_1);  // r4 still holds the slot at the jsr (Ghidra drops the argument)
    return;
  }
  G<uint>(0x06006588 + param_1 * 0x10) = 0;
}

// 0x0602e77c: start slot param_1's blink: pick the marker table 0x06046044 (0x0603eaa0 for a 2-player check mode 1,
// 0x0603ec08 for check mode 2 or 8, else 0x0603e934), set its timer 0x77 and its flag 0, then by the record's state
// either set the delay and the sound (0x06046068) or call 0x060257ee; draw, fade in and advance
void f_0602e77c(int param_1)
{
  if (G<int>(0x06006948) == 1 && G<char>(0x06004e39) == 1) {
    G<uint>(0x06046044) = 0x0603eaa0;
  } else if (G<char>(0x06004e39) == 2 || G<char>(0x06004e39) == 8) {
    G<uint>(0x06046044) = 0x0603ec08;
  } else {
    G<uint>(0x06046044) = 0x0603e934;
  }
  const uint rec = 0x06006584 + param_1 * 0x10;
  G<undefined4>(rec + 8) = 0x77;
  G<undefined4>(rec + 0xc) = 0;
  if ((G<int>(0x060065c4) == 0 || G<int>(0x060065c4) == 1) && G<char>(0x06004e39) != 8 &&
      G<char>(0x06004e39) != 6) {
    if (G<int>(rec) == 0) {
      G<undefined4>(0x06046068) = 2;
      G<int>(rec + 8) = G<int>(rec + 8) + 0x1e;
    } else if (G<int>(rec) == 1 || G<int>(rec) == 4) {
      G<undefined4>(0x06046068) = 0;
      G<int>(rec + 8) = G<int>(rec + 8) + 0x78;
    } else {
      G<undefined4>(0x06046068) = 0;
      G<int>(rec + 8) = G<int>(rec + 8) + 0x3c;
    }
  } else {
    f_060257ee();
    G<undefined4>(0x06046068) = 0;
    G<undefined4>(rec + 0xc) = 1;
    G<int>(rec + 4) = G<int>(rec + 4) + 1;
  }
  if (G<int>(0x06006948) == 1) {
    f_0602db30(0, 0xe, 0x59, 0);
  }
  G<int>(0x06046080) = 0x120;
  f_0603a0f2(0x10);
  f_0603a140(G<uint>(0x06046080) << 0x10, 0, 0);
  f_0603a106();
  G<undefined1>(0x06046091) = 1;
  f_0602db98(4, 0x17, 0x50, 0);
  f_0602ca94();
  if (G<int>(0x06006948) == 1) {
    G<undefined4>(rec + 8) = 0x77;
    G<undefined4>(rec + 0xc) = 1;
    G<int>(rec + 4) = G<int>(rec + 4) + 2;
  } else {
    G<int>(rec + 4) = G<int>(rec + 4) + 1;
  }
}

// 0x0602e948: draw the blinking marker (position/size from the tables at 0x0603ee90 / 0x0603ee96, index 0x06046068)
// and count 0x0600658c of slot param_1 down; at 0x77 draw it solid, call 0x060257ee, set the flag and advance
void f_0602e948(int param_1)
{
  f_0602ca94();
  const int idx = G<int>(0x06046068);
  const int x = G<sbyte>(0x0603ee90 + idx * 2);
  const int y = G<sbyte>(0x0603ee90 + idx * 2 + 1);
  const int tile = G<uint8_t>(0x0603ee96 + idx);
  if (G<sbyte>(0x06004e39) != 5) {
    if ((G<uint>(0x060425d4) & 0x1f) < 0x10) {
      f_0602db30(x, y, tile, 0);
    }
    else {
      f_0602dc68(x, y, tile);
    }
  }
  const int off = param_1 * 0x10;
  G<int>(0x0600658c + off) = G<int>(0x0600658c + off) - 1;
  if (G<int>(0x0600658c + off) == 0x77) {
    if (G<sbyte>(0x06004e39) != 5) {
      f_0602dc68(x, y, tile);
    }
    f_060257ee();
    G<int>(0x06006590 + param_1 * 0x10) = 1;
    G<int>(0x06006588 + off) = G<int>(0x06006588 + off) + 1;
  }
}

// 0x0602ea16: count slot param_1's timer (+8 of its record at 0x06006584) down while drawing the marker with a
// frame picked from the timer (timer / 30 % 30 % 10, low 4 bits, minus 1); at 0x59 and 0x3b call 0x060257ee; below
// 0x1e call 0x060257fe, set the flag, advance the state and draw the final marker
void f_0602ea16(int param_1)
{
  int x;
  int y;
  int z;
  f_0602ca94();
  if (G<int>(0x06006948) == 1) {
    x = 0x27;
    y = (param_1 == 1) ? 0x15 : 7;
    z = 4;
  } else {
    x = 0x25;
    y = 0xd;
    z = 0x25;
  }
  const uint rec = 0x06006584 + param_1 * 0x10;
  const int q = f_06018d60(0x1e, G<int>(rec + 8));
  const int r = f_06018e44(0x1e, q);
  const uint frame = (uint)f_06018e44(10, r) & 0xf;
  const bool skip = G<char>(0x06004e39) == 8 && param_1 == 1;
  if (!skip) {
    f_0602db30(x, y, z, (int)frame - 1);
  }
  G<int>(rec + 8) = G<int>(rec + 8) - 1;
  if (G<int>(rec + 8) == 0x59 || G<int>(rec + 8) == 0x3b) {
    f_060257ee();
  }
  if (G<int>(rec + 8) < 0x1e) {
    f_060257fe();
    G<undefined4>(rec + 0xc) = 2;
    G<int>(rec + 4) = G<int>(rec + 4) + 1;
    if (!skip) {
      f_0602dc68(x, y, z);
    }
  }
}

// 0x0602eb46: count slot param_1's timer down while the marker blinks (every 16 fields half the time), draw it
// with the pattern of the mode (0x06006948); when the timer goes negative draw the last frame, clear the timer, set
// the flag to 3 and advance the state (r0 at the rts is scratch: it returns nothing)
void f_0602eb46(int param_1)
{
  int x;
  int y;
  f_0602ca94();
  if (G<int>(0x06006948) == 0) {
    x = 0x26;
    y = 0xd;
  } else {
    x = 0xc;
    y = (param_1 == 1) ? 0x15 : 7;
  }
  const uint rec = 0x06006584 + param_1 * 0x10;
  const bool skip = G<char>(0x06004e39) == 8 && param_1 == 1;
  if (!skip) {
    if (G<int>(0x06006948) == 0) {
      if ((G<uint>(0x060425d4) & 0xf) < 8) {
        f_0602dc00(0x17, y, x, 0);
      } else {
        f_0602dc92(0x17, y, x);
      }
    } else if ((G<uint>(0x060425d4) & 0xf) < 8) {
      f_0602db30(0x1d, y, x, 0);
    } else {
      f_0602dc68(0x1d, y, x);
    }
  }
  G<int>(rec + 8) = G<int>(rec + 8) - 1;
  if (G<int>(rec + 8) < 0) {
    if (!skip) {
      if (G<int>(0x06006948) == 0) {
        f_0602dc92(0x17, y, x);
      } else {
        f_0602dc68(0x1d, y, x);
      }
    }
    G<undefined4>(rec + 8) = 0;
    G<undefined4>(rec + 0xc) = 3;
    G<int>(rec + 4) = G<int>(rec + 4) + 1;
  }
}

// 0x0602ec7a: empty handler
void f_0602ec7a()
{
}

// 0x0602ec7e: reset the pause/menu state: mode 0x0604606c (2 when 0x06004e34 is set), and the counters
void f_0602ec7e()
{
  G<int>(0x0604606c) = (G<sbyte>(0x06004e34) == 0) ? 0 : 2;
  G<int>(0x060418c8) = 0;
  G<int>(0x060418cc) = 0;
  G<int>(0x060418d0) = 0;
  G<int>(0x060418d4) = 0;
  G<int>(0x060418d8) = 0;
  G<int>(0x06046070) = 0;
  G<int>(0x06046074) = 0;
  G<int>(0x06046078) = 0;
}

// 0x0602ecc2: draw the marker (param_1, param_2, param_3) for a countdown param_4: plain when it is 1 or blinking
// (phase 0x060425d4 & 0x3f below 9), else erased; returns param_4 - 1
int f_0602ecc2(undefined4 param_1, undefined4 param_2, undefined4 param_3, int param_4)
{
  if (param_4 - 1 == 0) {
    f_0602dc68(param_1, param_2, param_3);
  }
  else if ((G<uint>(0x060425d4) & 0x3f) < 9) {
    f_0602dc68(param_1, param_2, param_3);
  }
  else {
    f_0602db30(param_1, param_2, param_3, 0);
  }
  return param_4 - 1;
}

// 0x0602ed06: per-player message blink for slot param_1 (counters 0x060418d4 / 0x06046074 / 0x06046070; 1 or 2
// players place it differently)
void f_0602ed06(int param_1)
{
  uint what;
  uint x;
  int y;
  if (G<int>(0x06006948) == 0) {
    what = 0x27;
    x = 0x1e;
    y = 9;
    if (G<int>(0x060418d0) != 0) {
      G<int>(0x06046070) = 0x5a;
      G<int>(0x060418d0) = 0;
    }
  }
  else {
    what = 8;
    x = 0x21;
    y = param_1 * 0xe + 3;
  }
  if (G<int>(0x060418d4 + param_1 * 4) == 0) {
    if (G<int>(0x06046074 + param_1 * 4) != 0) {
      G<int>(0x06046074 + param_1 * 4) = 0;
      f_0602dc68(x, y, what);
    }
  }
  else {
    G<int>(0x06046074 + param_1 * 4) = G<int>(0x06046074 + param_1 * 4) + 1;
    G<int>(0x060418d4 + param_1 * 4) = 0;
  }
  if (0x3c < G<int>(0x06046074 + param_1 * 4)) {
    if (G<int>(0x06046070) != 0) {
      G<int>(0x06046070) = 0;
      f_0602dc68(0x1a, 8, 0x28);
    }
    f_0602ecc2(x, y, what, G<int>(0x06046074 + param_1 * 4));
    return;
  }
  if (G<int>(0x06046070) != 0) {
    G<int>(0x06046070) = f_0602ecc2(0x1a, 8, 0x28, G<int>(0x06046070));
  }
}

// 0x0602edda: in a one-player race, show (param_1 == 1) or clear message 0x29 at cell (0x1c, 0x11)
void f_0602edda(int param_1)
{
  if (G<int>(0x06006948) != 0) {
    return;
  }
  if (param_1 == 1) {
    f_0602db30(0x1c, 0x11, 0x29, 0);
  } else {
    f_0602dc68(0x1c, 0x11, 0x29);
  }
}

// 0x0602ee20: show the pause menu on NBG2: count a frame (0x06046088) for the colour pulse (0x0602f018), the frame,
// the 2-player title (by 0x0600620a), the heading and the 4 items (the one at 0x06046084 highlighted)
void f_0602ee20()
{
  f_0602a750(0x10, 1);
  G<int>(0x06046088) = G<int>(0x06046088) + 1;
  f_0602f018();
  f_0602f0fc(0x1a, 9, 0x56, 0);
  if (G<int>(0x06006948) != 0) {
    if (G<sbyte>(0x0600620a) == 0) {
      f_0602f0fc(0x1b, 10, 0x57, 0);
    }
    else {
      f_0602f0fc(0x37, 10, 0x58, 0);
    }
  }
  f_0602f0fc(0x25, 0xb, 0x51, 0);
  for (int i = 0; i < 4; i++) {
    f_0602f0fc((undefined2)G<sbyte>(0x060414b0 + i * 2), (undefined2)G<sbyte>(0x060414b1 + i * 2), i + 0x52,
               (i == G<sbyte>(0x06046084)) ? 1 : 0);
  }
}

// 0x0602eeb8: the pause menu for player param_1: while paused (0x06006208) and settled (0x06046080 0), 0x1000 /
// 0x2000 move the cursor 0x06046084 (0-3), 0x800 picks it, A+B+C (0x70) shows or hides the menu (0x06046090); draws
// or clears the menu; returns the item picked or -1
int f_0602eeb8(int param_1)
{
  int result = -1;
  if (G<sbyte>(0x06006208) == 1 && G<int>(0x06046080) == 0) {
    const int cursor = G<sbyte>(0x06046084);
    const uint pad = 0x06006614 + param_1 * 2;
    if ((G<ushort>(pad) & 0x800) != 0) {
      result = cursor;
    }
    else if ((G<ushort>(pad) & 0x1000) != 0) {
      if (0 < cursor) {
        G<sbyte>(0x06046084) = (sbyte)(G<sbyte>(0x06046084) - 1);
      }
    }
    else if ((G<ushort>(pad) & 0x2000) != 0) {
      if (cursor < 3) {
        G<sbyte>(0x06046084) = (sbyte)(G<sbyte>(0x06046084) + 1);
      }
    }
    else if ((G<ushort>(pad) & 0x70) == 0x70) {
      if (G<sbyte>(0x06046090) == 1) {
        G<sbyte>(0x06046090) = 0;
      }
      else {
        G<sbyte>(0x06046090) = 1;
      }
    }
  }
  if (G<sbyte>(0x06006208) == 1) {
    if (G<int>(0x06046080) == 0) {
      if (G<sbyte>(0x06046090) == 1) {
        f_0602ee20();
      }
      else {
        f_0602a750(0x10, 0);
        f_0602a682(0x1a, 9, 0x25e50000, 0x24, 0xe);
      }
    }
    else {
      G<sbyte>(0x06046090) = 1;
      f_0602a750(0x10, 1);
    }
  }
  if (result != -1) {
    f_0602a750(0x10, 0);
    f_0602a682(0x1a, 9, 0x25e50000, 0x24, 0xe);
    G<sbyte>(0x06046091) = 1;
  }
  G<int>(0x0604608c) = G<sbyte>(0x06006208);
  if (0 < result) {
    G<int>(0x06006488) = 0;
    G<int>(0x06006508) = 0;
  }
  return result;
}

}  // namespace spe::game
