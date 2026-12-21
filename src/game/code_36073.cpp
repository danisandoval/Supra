#include "game/functions.h"

namespace spe::game {

// 0x360730a0: count down the word at 0x06006218; below zero, copy the setup bytes at 0x06004e60 and 0x06004e61 into the
// player blocks at 0x06006220/0x0600622c and 0x06006244/0x06006250, run the hooks and set each present player's state
// word (0x06006228 + 0x24 per player) to 10 or 11 (a player flagged at 0x0607402a; 11 when also flagged at 0x06074025),
// or move an absent-flagged one below 4 on by 6, then redraw (0x360715e8), reset the VDP copy and count one more in
// 0x06006210
void f_360730a0()

{
  G<int>(0x06006218) = G<int>(0x06006218) - 1;
  if (G<int>(0x06006218) >= 0) {
    return;
  }
  G<char>(0x06006220) = G<char>(0x06004e61);
  G<char>(0x06006244) = G<char>(0x06004e61);
  G<int>(0x0600622c) = G<char>(0x06004e60);
  G<int>(0x06006250) = G<char>(0x06004e60);
  f_3606eae2();
  CodeRef{G<uint>(0x06006024)}();
  for (int i = 0; i < 2; i++) {
    const int slot = (int8_t)(i * 0x24);
    if (G<char>(0x0607402a + i) == 1) {
      G<int>(0x06006228 + slot) = G<char>(0x06074025 + i) == 1 ? 0xb : 10;
    }
    else if (G<char>(0x06074025 + i) == 1 && G<int>(0x06006228 + slot) < 4) {
      G<int>(0x06006228 + slot) = G<int>(0x06006228 + slot) + 6;
    }
  }
  CodeRef{G<uint>(0x06006074)}(0);
  f_360715e8(1);
  f_3606fcd4();
  G<int>(0x0600621c) = 2;
  G<int>(0x06006240) = 2;
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x3607318c: clear the word at 0x06006210
void f_3607318c()

{
  G<undefined4>(0x06006210) = 0;
}

// 0x36073194: run the hooks at 0x06006074 (0) and 0x0600607c (0x14), 0x0606fcd4, set 0x06006724 to 1, clear 0x06006204
// and 0x06006200, then tail-call the hook at 0x0600614c with 1
void f_36073194()

{
  CodeRef{G<uint>(0x06006074)}(0);
  CodeRef{G<uint>(0x0600607c)}(0x14);
  f_3606fcd4();
  G<undefined4>(0x06006724) = 1;
  G<undefined4>(0x06006204) = 0;
  G<undefined4>(0x06006200) = 0;
  CodeRef{G<uint>(0x0600614c)}(1);
}

}  // namespace spe::game
