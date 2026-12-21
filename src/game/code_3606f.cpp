#include "game/functions.h"

namespace spe::game {

// 0x3606f0e8: poll 0x06070136 (0x14); on 2 advance the 0x06074010 counter (capped) and a 0x0607400c counter,
// on 1 run the 0x06006074 service with 0x0606f14e and count one more in 0x06006210; then run 0x3606f1f8
void f_3606f0e8()

{
  int iVar1;

  iVar1 = f_36070136(0x14);
  if (iVar1 == 2) {
    G<int>(0x06074010) = G<int>(0x06074010) + 0x100000;
    if (0x1300000 < G<int>(0x06074010)) {
      G<int>(0x06074010) = 0x1300000;
    }
    if (G<int>(0x0607400c) != 0) {
      G<int>(0x0607400c) = G<int>(0x0607400c) + 0x10;
    }
  }
  if (iVar1 == 1) {
    CodeRef{G<uint>(0x06006074)}(0x0606f14e);
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  f_3606f1f8();
}

// 0x3606f14e: for each of 2 players, when the state word (0x06006228 + 0x24 * i), a flag byte or the values at
// 0x06074014 changed since last time, call 0x36070526 (i, 8); then remember the current values
void f_3606f14e()

{
  for (int i = 0; i < 2; i++) {
    const int offset = (int)(char)((char)i * 0x24);
    if (G<int>(0x06006228 + offset) != G<int>(0x06073fe4 + i * 4) ||
        G<undefined1>(0x06074025 + i) != G<undefined1>(0x06074027 + i) ||
        G<undefined1>(0x0607402a + i) != G<undefined1>(0x0607402c + i) ||
        G<int>(0x06074014 + i * 4) != G<int>(0x0607401c + i * 4)) {
      f_36070526(i, 8);
    }
    G<undefined1>(0x06074027 + i) = G<undefined1>(0x06074025 + i);
    G<int>(0x06073fe4 + i * 4) = G<int>(0x06006228 + offset);
    G<undefined1>(0x0607402c + i) = G<undefined1>(0x0607402a + i);
    G<int>(0x0607401c + i * 4) = G<int>(0x06074014 + i * 4);
  }
}

// 0x3606f1f8: run 0x360704c0, then move the two counters at 0x06073ff0 8 closer to zero (a counter that crosses
// zero is cleared)
void f_3606f1f8()

{
  f_360704c0();
  for (int i = 0; i < 2; i++) {
    const uint32_t counter = 0x06073ff0 + i * 4;
    if (G<int>(counter) == 0) {
      continue;
    }
    if (G<int>(counter) > 0) {
      G<int>(counter) = G<int>(counter) - 8;
      if (G<int>(counter) < 0) {
        G<int>(counter) = 0;
      }
    }
    else {
      G<int>(counter) = G<int>(counter) + 8;
      if (G<int>(counter) > 0) {
        G<int>(counter) = 0;
      }
    }
  }
}

// 0x3606f2c0: two-player set-up menu step: for each player move the cursor of its row (0x06074014: 0 car, 1 yes/no,
// 2 bank entry, 3 option, 4..7 shared settings at 0x06004e5c..5f) by the pad, run 0x3606f1f8, then step each player's
// row up/down/confirm/cancel by the pad (sound 0x61/0x62/99 through 0x06006078). r0 at the rts is a leftover: void.
void f_3606f2c0()

{
  for (int i = 0; i < 2; i++) {
    const int bank = i * 4;
    const int slot = (int)(char)((char)i * 0x24);
    const uint32_t row = 0x06074014 + i * 4;
    const uint32_t cursor = 0x06006bac + i;
    auto pressed = [&](uint32_t mask) { return (G<ushort>(mask) & G<ushort>(0x06073fac + i * 2)) != 0; };
    const int state = G<int>(row);
    if (state == 0) {
      G<undefined1>(cursor) = 0xff;
      G<undefined1>(0x0607402e + i) = 0;
      if (G<int>(0x06073ff0 + i * 4) == 0 && G<undefined1>(0x0607402a + i) == 0) {
        if (!pressed(0x06073fba)) {
          if (pressed(0x06073fb8)) {
            G<int>(0x06006228 + slot) = G<int>(0x06006228 + slot) - 1;
            if (G<int>(0x06006228 + slot) < 0) {
              G<int>(0x06006228 + slot) = 3;
            }
            G<int>(0x06073ff0 + i * 4) = -0x5a;
            CodeRef{G<uint>(0x06006044)}();
          }
        }
        else {
          G<int>(0x06006228 + slot) = G<int>(0x06006228 + slot) + 1;
          if (3 < G<int>(0x06006228 + slot)) {
            G<int>(0x06006228 + slot) = 0;
          }
          G<int>(0x06073ff0 + i * 4) = 0x5a;
          CodeRef{G<uint>(0x06006044)}();
        }
      }
    }
    else if (state == 1) {
      G<undefined1>(0x0607402e + i) = 1;
      G<undefined1>(cursor) = 0xff;
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8)) {
          G<undefined1>(0x06074030 + i) = 1;
        }
      }
      else {
        G<undefined1>(0x06074030 + i) = 0;
      }
      if (G<undefined1>(0x06074030 + i) != G<undefined1>(0x06074032 + i)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
      }
      G<undefined1>(0x06074032 + i) = G<undefined1>(0x06074030 + i);
    }
    else if (state == 2) {
      G<undefined1>(0x0607402e + i) = 2;
      auto entry_empty = [&]() {
        const int sel = (int)G<char>(cursor) + bank;
        return G<undefined1>(0x06074034 + sel) == 0 && G<undefined1>(0x0607403c + sel) == 0;
      };
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8)) {
          if (1 < G<char>(0x06074044 + i)) {
            CodeRef{G<uint>(0x06006078)}(0x61);
          }
          do {
            G<char>(cursor) = (char)(G<char>(cursor) + 1);
            if (3 < G<char>(cursor)) {
              G<char>(cursor) = 0;
            }
          } while (entry_empty());
        }
      }
      else {
        if (1 < G<char>(0x06074044 + i)) {
          CodeRef{G<uint>(0x06006078)}(0x61);
        }
        do {
          G<char>(cursor) = (char)(G<char>(cursor) - 1);
          if (G<char>(cursor) < 0) {
            G<char>(cursor) = 3;
          }
        } while (entry_empty());
      }
      if (G<undefined1>(0x06074034 + (int)G<char>(cursor) + bank) == 1) {
        G<int>(0x06006224 + slot) = 0;
      }
      else {
        G<int>(0x06006224 + slot) = 1;
      }
      G<int>(0x06073fdc + i * 4) = G<int>(0x06006224 + slot);
    }
    else if (state == 3) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8)) {
          G<int>(0x06006224 + slot) = 1;
        }
      }
      else {
        G<int>(0x06006224 + slot) = 0;
      }
      if (G<int>(0x06006224 + slot) != G<int>(0x06073fdc + i * 4)) {
        CodeRef{G<uint>(0x06006040)}();
      }
      G<int>(0x06073fdc + i * 4) = G<int>(0x06006224 + slot);
    }
    else if (state == 4) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8)) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          do {
            G<char>(0x06004e5c) = (char)(G<char>(0x06004e5c) + 1);
            if (4 < G<char>(0x06004e5c)) {
              G<char>(0x06004e5c) = 0;
            }
          } while (G<undefined1>(0x0606e010 + (int)G<char>(0x06004e5c)) == 0);
        }
      }
      else {
        CodeRef{G<uint>(0x06006078)}(0x61);
        do {
          G<char>(0x06004e5c) = (char)(G<char>(0x06004e5c) - 1);
          if (G<char>(0x06004e5c) < 0) {
            G<char>(0x06004e5c) = 4;
          }
        } while (G<undefined1>(0x0606e010 + (int)G<char>(0x06004e5c)) == 0);
      }
    }
    else if (state == 5) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8) && G<char>(0x06004e5d) < 1) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          G<char>(0x06004e5d) = (char)(G<char>(0x06004e5d) + 1);
        }
      }
      else if (0 < G<char>(0x06004e5d)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<char>(0x06004e5d) = (char)(G<char>(0x06004e5d) - 1);
      }
    }
    else if (state == 6) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8) && 0 < G<char>(0x06004e5e)) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          G<char>(0x06004e5e) = (char)(G<char>(0x06004e5e) - 1);
        }
      }
      else if (G<char>(0x06004e5e) < 1) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<char>(0x06004e5e) = (char)(G<char>(0x06004e5e) + 1);
      }
    }
    else if (state == 7) {
      if (!pressed(0x06073fba)) {
        if (pressed(0x06073fb8) && G<char>(0x06004e5f) < 0x1e) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          G<char>(0x06004e5f) = (char)(G<char>(0x06004e5f) + 1);
        }
      }
      else if (-0x1e < G<char>(0x06004e5f)) {
        CodeRef{G<uint>(0x06006078)}(0x61);
        G<char>(0x06004e5f) = (char)(G<char>(0x06004e5f) - 1);
      }
    }
  }
  // The arguments the game passes here are reloaded and then overwritten by the callee: unused.
  f_3606f1f8();
  const int players = (G<int>(0x06073fc4) == 1) ? 1 : 2;
  for (int i = 0; i < players; i++) {
    const uint32_t row = 0x06074014 + i * 4;
    auto pressed = [&](uint32_t mask) { return (G<ushort>(mask) & G<ushort>(0x06073fac + i * 2)) != 0; };
    if (G<int>(row) == 0) {
      if (((G<ushort>(0x06073fb4) | G<ushort>(0x06073fb6)) & G<ushort>(0x06006610 + i * 2)) == 0) {
        G<undefined1>(0x06074025 + i) = 0;
      }
      else {
        G<undefined1>(0x06074025 + i) = 1;
      }
      if (G<undefined1>(0x0607402a + i) == 1) {
        if ((G<ushort>(0x06073fac + i * 2) & 0x40) != 0) {
          G<undefined1>(0x0607402a + i) = 0;
        }
      }
      else if ((G<ushort>(0x06073fac + i * 2) & 0x40) != 0 && G<undefined1>(0x06074029) == 1) {
        G<undefined1>(0x0607402a + i) = 1;
      }
    }
    if (!pressed(0x06073fb0) && -1 < G<int>(0x06006218 + (int)(char)((char)i * 0x24))) {
      if (!pressed(0x06073fb2)) {
        if (!pressed(0x06073fb6)) {
          if (pressed(0x06073fb4) && 4 < G<int>(row)) {
            CodeRef{G<uint>(0x06006078)}(0x61);
            G<int>(row) = G<int>(row) - 1;
          }
        }
        else if (3 < G<int>(row) && G<int>(row) < 7) {
          CodeRef{G<uint>(0x06006078)}(0x61);
          G<int>(row) = G<int>(row) + 1;
        }
      }
      else if (G<int>(row) == 0) {
        CodeRef{G<uint>(0x06006074)}(0);
        CodeRef{G<uint>(0x06006078)}(0x62);
        CodeRef{G<uint>(0x0600607c)}(0x14);
        G<int>(0x06006210) = 0;
      }
      else if (0 < G<int>(row) && G<int>(row) < 5) {
        const int back = G<int>(row) - 1;
        G<int>(row) = back;
        if (back == 2) {
          if (G<char>(0x06074044 + i) < 1) {
            G<int>(row) = 0;
          }
          else if (G<undefined1>(0x06074030 + i) == 0) {
            G<int>(row) = 1;
          }
        }
        else if (G<int>(row) == 3) {
          if (G<undefined1>(0x0607402a + i) == 1 && G<undefined1>(0x06074025 + i) == 1) {
            G<int>(row) = 0;
          }
          else if (G<char>(0x06074030 + i) == 1) {
            G<int>(row) = 2;
          }
        }
      }
    }
    else if (G<int>(row) < 4) {
      CodeRef{G<uint>(0x06006078)}(99);
      const int next = G<int>(row) + 1;
      G<int>(row) = next;
      if (next == 1) {
        if (G<undefined1>(0x0607402a + i) == 1 && G<undefined1>(0x06074025 + i) == 1) {
          G<int>(row) = 4;
        }
        else {
          f_36072f7a(i);
          if (G<char>(0x06074044 + i) < 1) {
            G<int>(row) = 3;
          }
        }
      }
      else if (G<int>(row) == 2) {
        if (G<undefined1>(0x06074030 + i) == 0) {
          G<undefined1>(0x0607402e + i) = 0;
          G<int>(row) = 3;
        }
        else {
          G<undefined1>(0x06006bac + i) = G<undefined1>(0x06074046 + i);
        }
      }
      else if (G<int>(row) == 3) {
        G<int>(row) = 4;
      }
    }
    else if (3 < G<int>(0x06074014) && (3 < G<int>(0x06074018) || G<byte>(0x06004e39) == 8)) {
      CodeRef{G<uint>(0x06006078)}(99);
      G<int>(0x06006218) = 10;
      G<int>(0x06006210) = 0xc;
    }
  }
}

// 0x3606fb2a..0x3606fb4c (SRCSCAVU 0x0606FB2A..; no Ghidra functions: the table at 0x06073220; from the
// disassembly): the screen's sub-steps: the first moves the sub-step 0x06006210 on and sets the countdown 0x06006218 to
// 60, the other three only move it on.
void f_3606fb2a()
{
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
  G<int>(0x06006218) = 60;
}

void f_3606fb38() { G<int>(0x06006210) = G<int>(0x06006210) + 1; }
void f_3606fb42() { G<int>(0x06006210) = G<int>(0x06006210) + 1; }
void f_3606fb4c() { G<int>(0x06006210) = G<int>(0x06006210) + 1; }

// 0x3606fb78: when the countdown at 0x06006218 runs out: copy the setup bytes from 0x06004e5c..5f into the two player
// blocks at 0x06006220.., set each player's state (10/11, or +6 below 4), register 0x06006074 and 0x060715e8, copy the
// 0x700-unit block, and count one more in 0x06006210
void f_3606fb78()

{
  G<int>(0x06006218) = G<int>(0x06006218) - 1;
  if (G<int>(0x06006218) < 0) {
    G<undefined1>(0x06006220) = G<undefined1>(0x06004e5d);
    G<undefined1>(0x06006244) = G<undefined1>(0x06004e5d);
    G<undefined1>(0x06006221) = G<undefined1>(0x06004e5e);
    G<undefined1>(0x06006245) = G<undefined1>(0x06004e5e);
    G<int>(0x0600622c) = (int)G<char>(0x06004e5c);
    G<int>(0x06006250) = G<int>(0x0600622c);
    f_3606eae2();
    CodeRef{G<uint>(0x06006024)}();
    for (int i = 0; i < 2; i++) {
      const int offset = (int)(char)((char)i * 0x24);
      if (G<undefined1>(0x0607402a + i) == 1) {
        if (G<undefined1>(0x06074025 + i) == 1) {
          G<int>(0x06006228 + offset) = 0xb;
        }
        else {
          G<int>(0x06006228 + offset) = 10;
        }
      }
      else if (G<undefined1>(0x06074025 + i) == 1 && G<int>(0x06006228 + offset) < 4) {
        G<int>(0x06006228 + offset) = G<int>(0x06006228 + offset) + 6;
      }
    }
    CodeRef{G<uint>(0x06006074)}(0);
    f_360715e8(1);
    f_3606fcd4();
    const char value = G<char>(0x06004e5f);
    if (value < 0) {
      G<undefined1>(0x06006222) = 1;
      G<undefined1>(0x06006246) = 0;
      G<char>(0x06006223) = -value;
      G<char>(0x06006247) = 0;
    }
    else {
      G<undefined1>(0x06006222) = 0;
      G<undefined1>(0x06006246) = 1;
      G<char>(0x06006223) = 0;
      G<char>(0x06006247) = value;
    }
    G<int>(0x0600621c) = 2;
    G<int>(0x06006240) = 2;
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
}

// 0x3606fcd4: copy 0x700 units from work RAM 0x060a0000 to 0x25f00000
void f_3606fcd4()

{
  f_36072370(as<Ptr<undefined2>>(P<undefined1>(0x25f00000)), as<Ptr<undefined2>>(P<undefined1>(0x060a0000)), 0x700);
}

// 0x3606fce0: clear the counter at 0x06006210
void f_3606fce0()

{
  G<int>(0x06006210) = 0;
}

// 0x3606fd08: clear the state block at 0x0607404c.. (set 0x06006778 to 1), seed 0x06074068 from a fixed multiply and
// fill the four-entry tables at 0x06074078 and 0x06074088
void f_3606fd08()

{
  G<int>(0x06006778) = 1;
  G<int>(0x06074054) = 0;
  G<int>(0x06074050) = 0;
  G<int>(0x0607404c) = 0;
  G<int>(0x06074060) = 0;
  G<int>(0x0607405c) = 0;
  G<int>(0x06074058) = 0;
  G<int>(0x0607406c) = 0;
  G<int>(0x06074068) = 0;
  G<int>(0x06074064) = 0;
  G<int>(0x06074070) = 0;
  G<int>(0x06074074) = 0;
  G<undefined1>(0x06074098) = 0;
  G<undefined1>(0x0607409f) = 0;
  G<int>(0x06074068) = (int)f_3606e044(0xffd80000, 0x477);
  for (int i = 0; i < 4; i++) {
    G<int>(0x06074078 + i * 4) = 0x1999;
    G<int>(0x06074088 + i * 4) = 0x12c0000;
  }
}

}  // namespace spe::game
