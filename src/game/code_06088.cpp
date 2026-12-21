#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x06088090: the results screen's entry (SRCRSLTU's header word): step 0x0608A4F4 += 2, then the routine of step
// 0x060063FC & 0xF in the table at 0x0608A158 (a null entry: the step restarts at 0)
void f_06088090()
{
  G<int>(0x0608a4f4) = G<int>(0x0608a4f4) + 2;
  const uint routine = G<uint>(0x0608a158 + (G<uint>(0x060063fc) & 0xf) * 4);
  if (routine != 0) {
    CodeRef{routine}();
    return;
  }
  G<int>(0x060063fc) = 0;
}

// 0x060880c6: result screen scene set-up (clear state, install the step callback, start the first fade)
void f_060880c6() {
  f_0608954c(0);
  f_060881c6();
  CodeRef{G<uint>(0x06006074)}(0x06088158);
  CodeRef{G<uint>(0x060060f4)}(0x20);
  f_06088314();
  CodeRef{G<uint>(0x0600607c)}(0x1e);
  CodeRef{G<uint>(0x06006078)}(0x28);
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
  if ((G<int>(0x06006330) == 3) || (G<int>(0x06006330) == 6)) {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 1;
  } else {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 3;
  }
  G<int>(0x0600640c) = 0;
}

// 0x06088158: per-field step that advances the scroll value 0x0608a4e4 towards 0 and redraws it
void f_06088158() {
  if (G<int>(0x0608a4fc) != 1) return;
  G<int>(0x0608a4e4) = (int)((uint)G<int>(0x0608a4e4) + 0x60000u);
  if (G<int>(0x0608a4e4) >= 0) {
    G<int>(0x0608a4e4) = 0;
  }
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, G<int>(0x0608a4e4));
  if ((G<int>(0x06006330) == 3) || (G<int>(0x06006330) == 6)) {
    CodeRef{G<uint>(0x06006028)}(0x10);
    CodeRef{G<uint>(0x06006030)}(0, G<int>(0x0608a4e4));
  }
  CodeRef{G<uint>(0x0600602c)}();
  if (G<int>(0x0608a4e4) >= 0) {
    G<int>(0x0608a4fc) = 2;
  }
}

// 0x060881c6: reset the screen state and clamp the saved selections to their valid ranges
void f_060881c6() {
  G<int>(0x0608a4f4) = 0;
  G<int>(0x0608a4f8) = 0;
  G<int>(0x0608a4fc) = 0;
  G<ushort>(0x0608a500) = 0xf70;
  if (G<int>(0x06006954) == 1) {
    G<ushort>(0x0608a4a2) = 0x5000;
    G<ushort>(0x0608a4a0) = 0xa000;
  } else {
    G<ushort>(0x0608a4a2) = 8;
    G<ushort>(0x0608a4a0) = 0x80;
  }
  G<int>(0x06006404) = 0;
  if (G<int>(0x06006330) < 0) {
    G<int>(0x06006330) = 0;
  } else if (G<int>(0x06006330) > 7) {
    G<int>(0x06006330) = 7;
  }
  if (G<int>(0x060065c4) == 3) {
    G<int>(0x0608a4a4) = G<int>(0x06006330);
    G<int>(0x06006330) = 3;
  }
  G<uint>(0x06006338) = G<byte>(0x06004e3e) & 3;
  G<uint>(0x06006334) = G<uint>(0x06006334) & 7;
  for (uint i = 0; i < 8; ++i) {
    uint o = i * 4;
    G<uint>(0x0600635c + o) = G<uint>(0x0600635c + o) & 1;
    G<uint>(0x0600637c + o) = G<uint>(0x0600637c + o) & 7;
    if (G<int>(0x0600633c + o) < 0) {
      G<int>(0x0600633c + o) = 0;
    } else if (G<int>(0x0600633c + o) > 4) {
      G<int>(0x0600633c + o) = 4;
    }
    if (G<int>(0x0600639c + o) >= 12) {
      G<int>(0x0600639c + o) = 11;
    }
  }
  G<byte>(0x0608a4e0) = 4;
}

// 0x06088314: result screen set-up: pick the layout table (0x0608a2c4 for modes 3 and 6, else 0x0608a240), clear
// three VRAM areas, run the loader callback on the mode's resource names and draw the first cell
void f_06088314() {
  const int mode = G<int>(0x06006330);
  const bool wide = (mode == 3) || (mode == 6);
  G<uint>(0x0608a4f0) = wide ? 0x0608a2c4u : 0x0608a240u;
  f_06089824(Ptr<undefined2>(0x25e00000u), 0, 0x20);
  f_06089824(Ptr<undefined2>(0x25e20000u), 0, 0x20);
  f_06089824(Ptr<undefined2>(0x25e60000u), 0, 0x20);
  if (G<int>(0x06006330) != 0) {
    const int m = G<int>(0x06006330);
    CodeRef{G<uint>(0x060060f8)}(((m == 3) || (m == 6)) ? 0x0608a358u : 0x0608a364u);
  }
  const int m2 = G<int>(0x06006330);
  CodeRef{G<uint>(0x060060f8)}(((m2 == 3) || (m2 == 6)) ? 0x0608a370u : 0x0608a37cu);
  if (G<int>(0x06006330) != 0) {
    f_060891ca(0, 0, 0, 0, 8);
  }
}

// 0x060883f8: reset the cursor state, pick the 0x11/0x12 mode by 0x06006338 and advance the step
void f_060883f8() {
  G<int>(0x0608a4cc) = 0;
  G<int>(0x0608a4a8) = 0;
  G<int>(0x0608a4ac) = 0;
  G<int>(0x0608a4b4) = 0;
  if (G<int>(0x06006338) < 2) {
    G<int>(0x0608a4b0) = 0x11;
  } else {
    G<int>(0x0608a4b0) = 0x12;
  }
  f_06088fe4();
  G<int>(0x060063fc) = G<int>(0x060063fc) + 1;
}

// 0x0608847c: draw the standings table (first call: callback 0x06006018 only): the header, the player's row (entry 0)
// and entries 1..7 below it, each with position, name, best time and points; remember the selected entry's row
void f_0608847c() {
  // The entry's name: its own string, or one of the shared names (table by player count) when its choice is set.
  auto name_of = [](uint i, uint shared_table) -> uint {
    const uint choice = G<uint>(0x0600633c + i * 4);
    return (choice == 0) ? G<uint>(0x060063dc + i * 4) : G<uint>(shared_table + (choice - 1) * 4);
  };
  if (G<int>(0x0600640c) == 0) {
    CodeRef{G<uint>(0x06006018)}(1);
  } else {
    f_060891ca(8, 3, 0x24, 0, 0x20);
    f_060891ca(6, 10, 1, 0, 0x20);
    f_060891ca(6, 0x16, 2, 0, 0x20);
    const bool wide = G<int>(0x060065c4) == 3;
    const uint shade = G<uint>(0x0608a198 + (uint)G<int>(0x06006338) * 4);
    // The player's row (the loop runs for entry 0 only).
    int y = 0xe;
    for (uint i = 0; i < 1; ++i) {
      const uint o = i * 4;
      const int course = G<int>(0x0600639c + o);
      f_060891ca(6, y, 3, (int)i, 0x20);
      f_060891ca(7, y + 5, G<char>(0x0608a14c + (uint)course) + 4, 0, 0x20);
      f_060891ca(0x17, y, 0x10, G<int>(0x0600637c + o), 0x20);
      int x = wide ? 0x25 : 0x21;
      if (G<int>(0x06006338) < 2) {
        f_06088cc8(x + 1, y, G<uint>(0x0608a4b0), Ptr<char>(name_of(i, 0x0608a1bc)), 4, (int)shade, 0x20);
      } else {
        f_06088cc8(x, y, G<uint>(0x0608a4b0), Ptr<char>(name_of(i, 0x0608a1cc)), 2, (int)shade, 0x20);
      }
      if (!wide) {
        if (G<int>(0x060063bc + o) == 0) {
          f_060891ca(x + 0x17, y, 0x20, 0, 0x20);
        } else {
          f_06088d64(x + 0x17, y, 3, G<uint>(0x060063bc + o), 0x1e, 0x20);
        }
      }
      f_060891ca(0x20, y + 5, G<int>(0x0608a0ec + (uint)course * 4), 0, 0x20);
      f_060891ca(0x4b, y + 5, 0x1b, G<int>(0x0600635c + o), 0x20);
      if ((int)i == G<int>(0x06006334)) {
        G<int>(0x0608a4ec) = y;
      }
      y += 10;
    }
    // Entries 1..7, one compact line each.
    y += 2;
    for (uint i = 1; i < 8; ++i) {
      const uint o = i * 4;
      const int course = G<int>(0x0600639c + o);
      f_060891ca(6, y, 3, (int)i, 0x20);
      const int x0 = wide ? 0xd : 0xc;
      f_060891ca(x0, y, 0x1a, G<int>(0x0600637c + o), 0x20);
      int x = wide ? x0 + 8 : x0 + 4;
      if (G<int>(0x06006338) < 2) {
        f_06088cc8(x + 1, y, G<uint>(0x0608a4b0), Ptr<char>(name_of(i, 0x0608a1bc)), 4, (int)shade, 0x20);
      } else {
        f_06088cc8(x, y, G<uint>(0x0608a4b0), Ptr<char>(name_of(i, 0x0608a1cc)), 2, (int)shade, 0x20);
      }
      if (wide) {
        x += 0x11;
      } else if (G<int>(0x060063bc + o) == 0) {
        f_060891ca(x + 0x13, y, 0x20, 0, 0x20);
        x += 0x21;
      } else {
        x = f_06088d64(x + 0xf, y, 2, G<uint>(0x060063bc + o), 0x1d, 0x20);
      }
      f_060891ca(x, y, G<char>(0x0608a14c + (uint)course) + 4, 0, 0x20);
      x += wide ? 0x13 : 0x11;
      f_060891ca(x, y, 0x1f, G<int>(0x0608a11c + (uint)course * 4), 0x20);
      f_060891ca(x + 0xc, y, 0x1c, G<int>(0x0600635c + o), 0x20);
      if ((int)i == G<int>(0x06006334)) {
        G<int>(0x0608a4ec) = y;
      }
      y += 4;
    }
    f_06088fe8(1);
    f_06089114();
    f_06089122();  // the SH-2 code loads 0x80 into r4; f_06089122 takes no argument
  }
  f_06088fe4();
  if (G<int>(0x0600640c) == 0) {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 3;
    G<int>(0x0600640c) = 1;
  } else {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 4;
  }
}

// 0x060888e6: reset the cursor state, pick the 0x1c/0x1d mode by 0x06006338 and advance the step
void f_060888e6() {
  if (G<int>(0x06006330) == 0) {
    G<int>(0x06006408) = 1;
  }
  G<int>(0x0608a4cc) = 0;
  G<int>(0x0608a4ac) = 0;
  G<int>(0x0608a4a8) = 0;
  if (G<int>(0x06006338) < 2) {
    G<int>(0x0608a4b0) = 0x1c;
  } else {
    G<int>(0x0608a4b0) = 0x1d;
  }
  f_0608913c();
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
  G<int>(0x060063fc) = G<int>(0x060063fc) + 1;
}

// 0x06088972: draw the result screen's static layout (first call) or redraw the rows (later calls), advance the sequence
void f_06088972() {
  if (G<int>(0x0600640c) == 0) {
    for (uint a = 0x0608a1dc; a < 0x0608a208; a += 4) {
      f_060891ca(3, G<uint>(a), 1, 0, 0x10);
    }
    for (uint a = 0x0608a208; a < 0x0608a214; a += 4) {
      f_060891ca(0, G<uint>(a), 3, 0, 0x10);
    }
    f_060891ca(0x29, 0x30, 4, 0, 0x10);
    f_060891ca(0x43, 0x32, 5, 0, 4);
    f_060891ca(0, 2, 6, 0, 4);
    f_060891ca(3, 2, 7, 0, 4);
    if (G<int>(0x06006330) == 0) {
      f_060891ca(0x42, 0x32, 8, 0, 4);
    }
    if (G<char>(0x06004e34) == '\0') {
      f_060891ca(0x2a, 0xc, 9, 0, 4);
    }
    if (G<int>(0x06006330) == 2 || G<int>(0x06006330) == 5 || G<int>(0x06006330) == 7) {
      f_060891ca(0x2e, 7, 0xb, 0, 4);
    } else {
      f_060891ca(0x37, 7, 10, G<int>(0x06006330), 4);
    }
    if (G<int>(0x06006330) != 0) {
      f_06088fe4();
    }
    CodeRef{G<uint>(0x06006018)}(1);
  } else {
    f_06088afc();
    f_06089114();
    f_06089122();
    if (G<int>(0x06006330) != 0) {
      f_06088fe4();
    }
  }
  if (G<int>(0x0600640c) == 0) {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 1;
    G<int>(0x0600640c) = 1;
    if (G<int>(0x06006330) == 0) {
      f_06089140(G<int>(0x06006408));
    }
  } else {
    G<int>(0x060063fc) = G<int>(0x060063fc) + 2;
  }
}

// 0x06088afc: draw the eight result rows (position, name, time) down the screen
void f_06088afc() {
  int y = 7;
  for (uint i = 0; i < 8; ++i) {
    uint o = i * 4;
    if (G<int>(0x0600639c + o) > 11) {
      G<int>(0x0600639c + o) = 11;
    }
    int x = G<int>(0x0608a214 + o);
    f_060891ca(x, y + 1, 0xc, i, 0x20);
    f_060891ca(x + 2, y, 0xd, 0, 0x20);
    f_060891ca(x + 4, y + 2, 0xe, G<int>(0x0600637c + o), 0x20);
    f_060891ca(x + 10, y + 2, G<char>(0x0608a14c + G<uint>(0x0600639c + o)) + 0xf, 0, 0x20);
    int next = f_06088c14(i, x + 4, y);
    if (G<int>(0x060063bc + o) == 0) {
      f_060891ca(next + 1, y, 0x1b, 0, 0x20);
    } else {
      f_06088d64(next + 1, y, 2, G<int>(0x060063bc + o), 0x1e, 0x20);
    }
    if (i == G<uint>(0x06006334)) {
      G<int>(0x0608a4ec) = y;
    }
    y += (i & 1) ? 7 : 5;
  }
}

// 0x06088c14: draw the name of entry param_1 (its own string, or one of the shared names when its choice is set) at
// param_2 with f_06088cc8; returns the next position, param_2 + 7
int f_06088c14(int param_1, int param_2, undefined4 param_3) {
  const uint choice = G<uint>(0x0600633c + (uint)param_1 * 4);
  uint name;
  uint style;
  if (G<int>(0x06006338) < 2) {
    name = (choice == 0) ? G<uint>(0x060063dc + (uint)param_1 * 4) : G<uint>(0x0608a1bc + (choice - 1) * 4);
    style = 2;
  } else {
    name = (choice == 0) ? G<uint>(0x060063dc + (uint)param_1 * 4) : G<uint>(0x0608a1cc + (choice - 1) * 4);
    style = 1;
  }
  const uint shade = G<uint>(0x0608a198 + (uint)G<int>(0x06006338) * 4);
  f_06088cc8(param_2, param_3, G<uint>(0x0608a4b0), Ptr<char>(name), (int)style, (int)shade, 0x20);
  return param_2 + 7;
}

// 0x06088cc8: draw a string cell by cell (param_5 apart, at most param_6 characters) with f_060891ca; ' ' is cell
// 0x1b, '.' is 0x1a, 'A'..'0x5d' is letter - 'A', anything else cell 0; returns the position after the last cell
int f_06088cc8(int param_1, undefined4 param_2, undefined4 param_3, Ptr<char> param_4, int param_5, int param_6, undefined4 param_7) {
  for (int count = 0; (*param_4 != '\0') && (count < param_6); count = count + 1) {
    int cell = (int)*param_4;
    if (cell == 0x20) {
      cell = 0x1b;
    } else if (cell == 0x2e) {
      cell = 0x1a;
    } else {
      cell = cell - 0x41;
      if ((cell < 0) || (0x1c < cell)) {
        cell = 0;
      }
    }
    f_060891ca(param_1, param_2, param_3, cell, param_7);
    param_4 = param_4 + 1;
    param_1 = param_1 + param_5;
  }
  return param_1;
}

// 0x06088d64: draw a time value (nibbles of param_4: tenths-of-hours digit onward, with ':' (10) and '.' (11)
// separators) cell by cell, param_3 apart; returns the position after the last digit
int f_06088d64(int param_1, undefined4 param_2, int param_3, uint param_4, undefined4 param_5, undefined4 param_6) {
  const uint first = (param_4 >> 4) & 0xf;
  if (first != 0) {
    f_060891ca(param_1, param_2, (int)param_5, (int)first, (int)param_6);
  }
  f_060891ca(param_1 + param_3, param_2, (int)param_5, (int)((param_4 >> 8) & 0xf), (int)param_6);
  int pos = param_1 + param_3 + param_3;
  f_060891ca(pos, param_2, (int)param_5, 10, (int)param_6);
  pos += 2;
  f_060891ca(pos, param_2, (int)param_5, (int)((param_4 >> 0xc) & 0xf), (int)param_6);
  pos += param_3;
  f_060891ca(pos, param_2, (int)param_5, (int)((param_4 >> 0x10) & 0xf), (int)param_6);
  pos += param_3;
  f_060891ca(pos, param_2, (int)param_5, 0xb, (int)param_6);
  pos += 2;
  f_060891ca(pos, param_2, (int)param_5, (int)((param_4 >> 0x14) & 0xf), (int)param_6);
  pos += param_3;
  f_060891ca(pos, param_2, (int)param_5, (int)((param_4 >> 0x18) & 0xf), (int)param_6);
  pos += param_3;
  f_060891ca(pos, param_2, (int)param_5, (int)(param_4 >> 0x1c), (int)param_6);
  return pos + param_3;
}

// 0x06088e48: step back the sequence when 0x0600640c is 2, then redraw
void f_06088e48() {
  if (G<int>(0x0600640c) == 2) {
    if ((G<int>(0x06006330) == 3) || (G<int>(0x06006330) == 6)) {
      G<int>(0x060063fc) = G<int>(0x060063fc) - 3;
    } else {
      G<int>(0x060063fc) = G<int>(0x060063fc) - 1;
    }
  }
  f_060890a8();
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
}

// 0x06088e98: per-field step: advance the slide-in, redraw, count the timer down and leave on a press once ready
void f_06088e98() {
  const int state = (int)f_06089122();
  if (((G<int>(0x0608a4ec) + 9) * 8 <= G<int>(0x0608a4e8) * 0x80 - 1) &&
      ((G<int>(0x06006330) == 3) || (G<int>(0x06006330) == 6))) {
    f_06088fe8(0);
  }
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
  f_060890a8();
  if (state == 3) {
    G<int>(0x06006404) = 1;
    G<int>(0x06006400) = 0xf0;
    G<int>(0x060063fc) = G<int>(0x060063fc) + 1;
  }
  if (((G<ushort>(0x0608a500) & G<ushort>(0x06006614)) != 0) && (G<int>(0x0608a4fc) == 2)) {
    f_06088fac();
  }
}

// 0x06088f4c: countdown step; leaves for 0x06088fac on timeout or on a button press once ready
void f_06088f4c() {
  f_06088fe8(0);
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
  f_060890a8();
  G<int>(0x06006400) = G<int>(0x06006400) - 1;
  if (G<int>(0x06006400) < 0) {
    f_06088fac();
    return;
  }
  if (((G<ushort>(0x0608a500) & G<ushort>(0x06006614)) != 0) && (G<int>(0x0608a4fc) == 2)) {
    f_06088fac();
  }
}

// 0x06088fac: leave the screen (callback with 0, f_0608954c(1), next step 8)
void f_06088fac() {
  // Keep the completed table only once the player has finished selecting music.
  const uint handler = G<uint>(0x06006150);
  if (rate::one_field() && (handler == 0x0601cea2 || handler == 0x0601d904 || handler == 0x0601da9c))
    sat::machine().round_transition.picture = sat::machine().display;
  CodeRef{G<uint>(0x06006074)}(0);
  f_0608954c(1);
  G<int>(0x06006404) = 2;
  G<int>(0x060063fc) = 8;
}

// 0x06088fce: redraw step
void f_06088fce() {
  f_06088fe8(0);
  if (G<int>(0x06006330) != 0) {
    f_06088fe4();
  }
  f_060890a8();
}

// 0x06088fe4: empty (returns at once)
void f_06088fe4() {}

// 0x06088fe8: draw the result screen's title bar: the divider's quotient G(0x0608a4f4) / 16 picks the strip
// (below 8 and param_1 == 0: the short strip), modes 3 and 6 use the wide variant with a text block
void f_06088fe8(int param_1) {
  const int quotient = f_0608a708(16, G<int>(0x0608a4f4));
  const int mode = G<int>(0x06006330);
  const int choice = G<int>(0x0608a4ec);
  if ((mode == 3) || (mode == 6)) {
    if ((quotient < 8) && (param_1 == 0)) {
      const int tile = (G<int>(0x06006334) < 1) ? 0x21 : 0x23;
      f_060891ca(6, choice, tile, 0, 0x10);
    } else {
      f_0608947e(6, choice, 0x25e50000, 0x52, 8);
    }
  } else {
    const int tile = ((quotient < 8) && (param_1 == 0)) ? 2 : 1;
    f_060891ca(3, choice, tile, 0, 0x10);
  }
}

}  // namespace spe::game
