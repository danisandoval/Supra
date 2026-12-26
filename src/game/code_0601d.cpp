// Ported from the decompiled main program (docs/porting.md): functions at 0x0601D000-0x0601DFFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601d090: per-field handler: with the phase at 0x06006658 zero run 0x0601c808 and 0x0601cdfc(0); else run 0x0602dce4,
// count the timer at 0x06006648 down and, once it is below zero, set the slot state, the time word and install the
// handler 0x0601cea2
void f_0601d090()
{
  G<undefined4>(0x06042630) = 0;
  if (G<int>(0x06006658) == 0) {
    f_0601c808();
    f_0601cdfc(0);
    return;
  }
  f_0602dce4();
  int timer = G<int>(0x06006648);
  G<int>(0x06006648) = timer - 1;
  if (timer < 0) {
    G<undefined4>(0x0600677c) = 4;
    G<undefined4>(0x06006740) = 0x23280000;
    G<int>(0x06006658) = 0;
    G<uint>(0x06006150) = 0x0601cea2;
  }
}

// 0x0601d0e2: pick the course's record list (table 0x0603d444, or 0x0603d454 when 0x060066c4 is set, indexed by the byte
// of 0x06004e3c the mode selects), clear one counter per record (up to the -1 end marker), reset the race state and
// install the handler 0x0601d200
void f_0601d0e2()
{
  uint table = G<int>(0x060066c4) == 0 ? 0x0603d444 : 0x0603d454;
  G<uint>(0x060425b8) = G<uint>(table + (uint)G<byte>(0x06004e3c + G<char>(0x06004e5b)) * 4);
  G<undefined4>(0x0600663c) = 1;
  for (G<int>(0x060066b0) = 0; G<int>(G<uint>(0x060425b8) + G<int>(0x060066b0) * 0xc) != -1;
       G<int>(0x060066b0) = G<int>(0x060066b0) + 1) {
    G<undefined4>(0x06006674 + G<int>(0x060066b0) * 4) = 0;
  }
  G<undefined4>(0x0600684c) = 0;
  f_060258b0();
  G<undefined4>(0x06006688) = 0;
  G<undefined4>(0x06006690) = 0x7fff0000;
  G<undefined4>(0x06006698) = 0;
  G<uint>(0x060066ac) = (uint)G<byte>(0x06004e3f);
  G<undefined4>(0x06006660) = 0;
  G<undefined4>(0x06006658) = 0;
  G<uint>(0x06006150) = 0x0601d200;
  f_06022e6a();
}

// 0x0601d18c: copy 2 words from 0x25f00800 to 0x06076e00 (0x060204ba) and run 0x0602f8b8
void f_0601d18c()
{
  f_060204ba(P<undefined4>(0x25f00800), P<undefined4>(0x06076e00), 2);
  f_0602f8b8();
}

// 0x0601d200: set up the screen for the current slot (0x060066ac) and enter the handler at 0x0601d26c
void f_0601d200()
{
  int slot = G<int>(0x060066ac);
  if (G<int>(0x06006ba8) != 0) {
    f_0601d18c();
  }
  f_06025b28(slot * 0xc + G<int>(0x060425b8));
  f_06025c98();
  G<undefined4>(0x06006bb8) = 0;
  f_06022f70(G<undefined4>(slot * 0xc + G<int>(0x060425b8)), rate::one_field() ? 4 : 0x20);
  if (!sat::machine().round_transition.map) sat::machine().round_transition = {};
  G<undefined4>(0x06006648) = 0;
  G<undefined4>(0x06006840) = 2;
  G<undefined4>(0x06006658) = 0;
  G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601d26c);
}

// 0x0601d26c: per-field handler of a race's set-up (0x06006150, installed by 0x0601d200), stepped by 0x06006658:
// 0 builds the grid (0x060224aa / 0x06022792), 1 waits for the course's file (0x06025610), 2 starts the screen (its
// countdown 0x0600664c = 30), 3 counts it down, 4 runs it until the race starts, then installs 0x0601d504. The value
// returned is what the SH-2 code leaves in r0 (no caller reads it).
int f_0601d26c()
{
  const uint file = G<int>(0x06006ba8) == 0 ? G<uint>(G<int>(0x060066ac) * 4 + G<int>(0x060425bc)) : 0x23;
  const int step = G<int>(0x06006658);
  auto& m = sat::machine();
  if (!rate::full() && step < 3) return 0;
  if (step == 0) {
    G<undefined4>(0x06006648) = 0;
    G<undefined4>(0x0600677c) = 2;
    f_0601c678();
    f_060224aa(1, 0);
    f_06022792(1);
  } else if (step == 1) {
    G<char>(0x0600672a) = 7;
    while (f_06025610(int(extras::race_music(file))) != 1) {
    }
    G<int>(0x06006658) = step + 1;
    return 0x458;
  } else if (step == 2) {
    G<undefined4>(0x0600677c) = 2;
    G<undefined4>(0x06006bc0) = f_06024c18();
    G<undefined4>(0x0600664c) = 0x1e;
    f_06023c28(0, G<int>(0x06006bc0));
    if ((G<uint>(0x06006b58) & 0xff) == 2 || 10 < G<int>(0x06006228)) {
      CodeRef{G<uint>(0x06071000)}();
      G<undefined4>(0x06006788) = 10;
    }
    while (m.field < m.round_transition.prepare_at) wait_field();
    f_06022c56(extras::race_music_start(file));
  } else if (step == 3) {
    f_06024eae();
    if (!rate::full()) return 0;
    const int count = G<int>(0x0600664c);
    G<int>(0x0600664c) = count - 1;
    switch (count) {
      case 0:
        G<undefined4>(0x06006648) = 1;
        f_06021e2c(0);
        G<int>(0x06006658) = step + 1;
        return 0x458;
      case 1:
        return 1;
      case 2:
        f_0602ec7e();
        G<undefined4>(0x0600678c) = 1;
        return 0x58c;
      case 3:
        f_06037bdc(0);
        return 0;
      case 4:
        f_0603af04(0xff00, 4);
        return 0;
      default:
        return count;
    }
  } else if (step == 4) {
    if (G<int>(0x06006648) == 0 && m.round_transition.map) {
      m.round_transition = {};
    }
    if (rate::full() && G<int>(0x06006648) == 1) {
      G<undefined4>(0x06006648) = 0;
      f_0602a49a(1);
      if (G<int>(0x06006ba8) == 0) {
        G<undefined4>(0x06042630) = 1;
      }
    }
    f_06024eae();
    if (!rate::full()) return 0;
    G<char>(0x0600672a) = 8;
    if (G<int>(0x06006590) == 2 && (G<int>(0x06006948) == 0 || G<char>(0x06006752) == 8)) {
      f_0601b28e(P<int>(G<int>(0x06006848)));
      G<undefined4>(0x0600677c) = 0;
      f_06022a84();
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601d504);
      f_06022b1a();
    }
    f_06025864();
    f_0602ed06(0);
    return 0;
  } else {
    return step;
  }
  G<int>(0x06006658) = G<int>(0x06006658) + 1;
  return 0x458;
}

// 0x0601d504: per-field handler of a result screen: pick the colour (0x060066bc), step the countdown at 0x06006698,
// and switch to the handler at 0x0601dd84, 0x0601dfa4 or 0x0601d66e
void f_0601d504()
{
  int iVar1;

  if (rate::full()) f_06022b1a();
  G<undefined4>(0x060066bc) = (P<undefined4>(0x06046cf0))[G<byte>(G<int>(0x06046c8c) + 0x50)];
  if (rate::full() && G<int>(0x06006ba8) == 0) {
    f_06037a70(0);
    if (0 < G<int>(0x06006698)) {
      G<int>(0x06006698) = G<int>(0x06006698) + -1;
    }
  }
  else if (rate::full()) {
    iVar1 = f_0602f93c(0);
    if (iVar1 == 0) {
      f_0601fda6(0);
      G<undefined4>(0x0600677c) = 4;
      G<int>(0x06006ba8) = 0;
      f_06020486(0x20);
      f_060256ba();
      f_060192e8(P<undefined1>(0x06006200), P<undefined1>(0x06006c94), 0xa94);
      G<undefined4>(0x06006b58) = 0;
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601dd84);
    }
  }
  if (G<int>(0x06006698) < 1) {
    G<undefined1>(0x0600672a) = 10;
    G<undefined4>(0x06006658) = 0;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601dfa4);
  }
  else {
    iVar1 = f_06025d1e(0);
    if (iVar1 != 0) {
      G<int>(0x06006688) = G<int>(0x06006688) + (P<undefined4>(0x06006674))[G<int>(0x060066ac)];
      G<undefined4>(0x06006658) = 0;
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601d66e);
    }
  }
  if (rate::full() && G<int>(0x06006660) == 0) {
    if (G<int>(0x06006ba8) == 0) {
      f_0602ed06(0);
    }
    if (G<int>(0x060066a0) < G<int>(0x060066a8) + -1) {
      f_060320e4();
    }
  }
}

// 0x0601d66e: handler of the finish sequence (phase at 0x06006658; r0 at the rts is only scratch, so it returns nothing):
// 0 sets the result slot up and starts the 90-field timer; 1 counts it down (with the demo flag 0x06006ba8 set, until
// 0x0602f93c is done, then restores the state saved at 0x06006c94 and installs 0x0601dd84); 2 steps to the next course
// slot and installs 0x0601da9c or 0x0601d904; 3 leaves for 0x0601dd84 or 0x0601ddf4
void f_0601d66e()
{
  f_06025d1e(0);
  uint phase = G<uint>(0x06006658);
  if (phase == 0) {
    G<undefined4>(0x06006bb8) = 1;
    f_06023078(0);
    G<undefined4>(0x06006558) = 0;
    G<uint>(0x06006554) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006674 + G<int>(0x060066ac) * 4));
    G<int>(0x06006550) = G<int>(0x060066ac);
    if (2 < G<int>(0x060066ac)) {
      G<int>(0x06006550) = 6;
    }
    G<undefined4>(0x0600654c) = G<undefined4>(0x060066bc);
    G<int>(0x0600677c) = 1;
    G<undefined4>(0x06042630) = 0;
    G<int>(0x06006648) = 0x5a;
    if (G<int>(0x06006ba8) == 0) {
      f_060254ba(0x21, 0x20);
    }
    f_0601c808();
    f_060223c2();
  } else {
    if (phase == 1) {
      bool running;
      if (G<int>(0x06006648) < 0) {
        running = false;
        if (G<int>(0x0600677c) != 4) {
          G<int>(0x0600677c) = 4;
        }
      } else {
        running = true;
      }
      if (G<int>(0x06006ba8) == 0) {
        G<int>(0x06006648) = G<int>(0x06006648) - 1;
        f_0602e17e(0);
        if (running) {
          return;
        }
        f_060256ba();
        G<uint>(0x06006658) = G<uint>(0x06006658) + 1;
        return;
      }
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
      if (f_0602f93c(0) != 0) {
        return;
      }
      if (-1 < G<int>(0x06006648)) {
        return;
      }
      f_060256ba();
      f_060192e8(P<undefined1>(0x06006200), P<undefined1>(0x06006c94), 0xa94);
      G<uint>(0x06006150) = 0x0601dd84;
      G<int>(0x06006b58) = 0;
      G<int>(0x06006ba8) = 0;
      return;
    }
    if (phase != 2) {
      if (phase != 3) {
        return;
      }
      if (G<int>(0x06006948) != 0 && G<byte>(0x06006752) != 9) {
        G<undefined1>(0x0600672a) = 9;
        return;
      }
      if (G<int>(0x06006b58) == 2) {
        G<uint>(0x06006150) = 0x0601dd84;
      } else {
        if (G<char>(0x06004e5b) == 1 && G<char>(0x06004e17) < 3 && G<char>(0x060069cf) == 11) {
          G<char>(0x06004e17) = 3;
        }
        G<uint>(0x06006150) = 0x0601ddf4;
      }
      G<uint>(0x06006658) = 0;
      G<undefined1>(0x0600672a) = 9;
      return;
    }
    G<int>(0x060066ac) = G<int>(0x060066ac) + 1;
    if (G<int>(0x060066ac) != G<int>(0x060066b0)) {
      if (G<int>(0x060066ac) == G<int>(0x060066b0) - 1) {
        if (G<char>(0x06004e5b) == 0 && G<char>(0x06004e16) < 1) {
          G<char>(0x06004e16) = 1;
        }
        G<uint>(0x06006150) = 0x0601da9c;
        G<uint>(0x06006658) = 0;
        return;
      }
      f_06020486(0x20);
      f_060200c0(0x0603d7a8, 0x06088000);
      G<uint>(0x06006150) = 0x0601d904;
      G<uint>(0x06006658) = 0;
      G<undefined4>(0x06006840) = 2;
      return;
    }
  }
  G<uint>(0x06006658) = G<uint>(0x06006658) + 1;
}

// 0x0601dd3a (no Ghidra function; by hand from the disassembly): the handler after a round's results: phase 0; when
// the round 0x060066ac is the last (0x060066b0 - 1), 0x0601dd84 if 0x060069cd is set, else mark the byte
// 0x06004e14 + (signed) 0x06004e5b and go to 0x0601d200; any other round goes to 0x0601d200 (the next round)
void f_0601dd3a()
{
  G<int>(0x06006658) = 0;
  uint next = 0x0601d200;
  if (G<int>(0x060066ac) == G<int>(0x060066b0) - 1) {
    if (G<byte>(0x060069cd) >= 1) {
      next = 0x0601dd84;
    }
    else {
      G<char>(0x06004e14 + (int)G<sbyte>(0x06004e5b)) = 1;
    }
  }
  G<uint>(0x06006150) = next;
  if (next != 0x0601d200) sat::machine().round_transition = {};
}

// 0x0601d904: five-phase handler (phase at 0x06006658, countdown at 0x06006648): load the screen, wait, wait for
// slot state 9, count down and add the slot amounts (0x06026272), then hand over to 0x0601dd3a; every field it ends by
// running the loaded screen's handler at 0x06088000
void f_0601d904()
{
  int phase = G<int>(0x06006658);
  if (phase == 0) {
    f_06025d1e(0);
    f_06023c9a(0, 0, 1);
    G<undefined4>(0x060063fc) = 0;
    G<uint>(0x06006338) = (uint)G<byte>(0x06004e3e);
    G<undefined4>(0x06006330) = G<undefined4>(0x060066ac);
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 1) {
    f_06025d1e(0);
    if (G<int>(0x0600640c) != 0) {
      G<int>(0x06006648) = 0;
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
  }
  else if (phase == 2) {
    G<char>(0x0600672a) = '\t';
    f_06025d1e(0);
    if ((G<char>(0x0600672a) == '\t') && ((G<int>(0x06006948) == 0 || (G<char>(0x06006752) == '\t')))) {
      if (G<int>(0x06006648) == 0) {
        G<undefined4>(0x0600677c) = 4;
        f_06026196();
        G<int>(0x06006648) = 0;
        G<int>(0x06006658) = G<int>(0x06006658) + 1;
      }
      else {
        G<int>(0x06006648) = G<int>(0x06006648) + -1;
      }
    }
  }
  else if (phase == 3) {
    f_06025d1e(0);
    int count = G<int>(0x06006648);
    G<int>(0x06006648) = count + -1;
    if (count < 0) {
      f_06026272(0, Ptr<int>(0));
      G<int>(0x0600640c) = G<int>(0x0600640c) + 1;
      G<int>(0x06006648) = rate::one_field() ? 0 : 0x1e;
      G<undefined4>(0x0600684c) = 0;
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
  }
  else if ((phase == 4) && (G<int>(0x06006404) == 2)) {
    if (G<int>(0x06006648) == 0) {
      G<int>(0x06006658) = 0;
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601dd3a);
    }
    else {
      G<int>(0x06006648) = G<int>(0x06006648) + -1;
    }
  }
  CodeRef{G<uint>(0x06088000)}();
}

// 0x0601da9c: eight-phase handler (phase at 0x06006658, countdown at 0x06006648) of the results screen: phase 0 starts
// sound 0x2e and a 10 count; 1 waits for the slot flags (0x0600672a, 0x06006752) to reach 9, then counts down and
// starts 0x06026196; 2 waits 0x96 fields' worth of count, then credits the slot results (0x06026272), raises the
// unlock bytes 0x06004e16 / 0x06004e17 and starts 0x06022408; 3 sets up the next screen (0x06023c9a, 0x060200c0);
// 4 copies the slot state and starts sound 0x28 below slot 3; 5 waits for 0x0600640c; 6 counts down; 7 waits for
// 0x06006404 == 2 and restarts the handler 0x0601dd3a. From phase 4 on it ends in the routine at 0x06088000
void f_0601da9c()
{
  const int phase = G<int>(0x06006658);
  if (phase == 0) {
    f_06025d1e(0);
    G<undefined4>(0x06006690) = G<undefined4>(0x06006688);
    f_060254fe(0x2e);
    G<int>(0x06006648) = 10;
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 1) {
    G<char>(0x0600672a) = '\t';
    f_06025d1e(0);
    if (G<char>(0x0600672a) == '\t' && (G<int>(0x06006948) == 0 || G<char>(0x06006752) == '\t')) {
      if (G<int>(0x06006648) == 0) {
        G<undefined4>(0x0600677c) = 4;
        f_06026196();
        G<int>(0x06006648) = 5;
        G<int>(0x06006658) = G<int>(0x06006658) + 1;
      }
      else {
        G<int>(0x06006648) = G<int>(0x06006648) - 1;
      }
    }
  }
  else if (phase == 2) {
    f_06025d1e(0);
    const int count = G<int>(0x06006648);
    G<int>(0x06006648) = count - 1;
    if (count < 0) {
      f_06026272(0, Ptr<int>(0u));
      if (G<char>(0x06004e5b) == '\0' && G<int>(0x060066c4) != 0 && G<char>(0x06004e16) < '\x03') {
        G<char>(0x06004e16) = '\x03';
      }
      else if (G<char>(0x06004e5b) == '\x01' && G<char>(0x060069cd) == '\0' && G<char>(0x06004e17) < '\x01') {
        G<char>(0x06004e17) = '\x01';
      }
      f_06022408(0);
      G<int>(0x06006648) = 0x96;
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
  }
  else if (phase == 3) {
    f_0602dce4();
    if (G<int>(0x06006648) == 0) {
      G<undefined4>(0x0600684c) = 0;
      f_06023c9a(0, 0, 1);
      f_060200c0(0x0603d7a8, 0x06088000);
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
    else {
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
    }
  }
  else if (phase == 4) {
    G<undefined4>(0x060063fc) = 0;
    G<uint>(0x06006338) = (uint)G<byte>(0x06004e3e);
    G<int>(0x06006330) = G<int>(0x060066ac);
    if (G<int>(0x060066ac) < 3) {
      f_060254fe(0x28);
    }
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 5) {
    if (G<int>(0x0600640c) != 0) {
      G<undefined4>(0x0600677c) = 4;
      G<int>(0x06006648) = 5;
      G<int>(0x06006658) = 6;
    }
  }
  else if (phase == 6) {
    const int count = G<int>(0x06006648);
    G<int>(0x06006648) = count - 1;
    if (count < 0) {
      G<int>(0x0600640c) = G<int>(0x0600640c) + 1;
      G<int>(0x06006648) = 0;
      G<int>(0x06006658) = 7;
    }
  }
  else if (phase == 7 && G<int>(0x06006404) == 2) {
    if (G<int>(0x06006648) == 0) {
      G<int>(0x06006658) = 0;
      G<uint>(0x06006150) = 0x0601dd3a;
    }
    else {
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
    }
  }
  if (G<int>(0x06006658) < 4) {
    return;
  }
  CodeRef{G<uint>(0x06088000)}();
}

// 0x0601dd84: run 0x0602a49a(0), 0x0603ba90(0, 0x13c, 0, 0, 0) and 0x0601c9c6, then count the counter at 0x06006204
void f_0601dd84()
{
  f_0602a49a(0);
  f_0603ba90(0, 0x13c, 0, 0, 0);
  f_0601c9c6();
  G<int>(0x06006204) = G<int>(0x06006204) + 1;
}

// 0x0601ddf4: two-phase screen set-up (phase at 0x06006658): phase 0 loads the screen and its palettes with a white
// to black fade (0x0603b094), phase 1 waits for 0x0602829a to report 2 and then enters the handler at 0x0601d200
void f_0601ddf4()
{
  if (G<int>(0x06006658) == 0) {
    int mode = (G<int>(0x060066c4) == 0) ? 3 : 6;
    f_06020486(0x20);
    f_0603ba90(0, 0x13c, 0, 0, 0);
    SatStack frame;
    Ptr<short> white = frame.alloc<short>(3);
    Ptr<short> black = frame.alloc<short>(3);
    black[0] = 0;
    black[1] = 0;
    black[2] = 0;
    white[0] = 0xff;
    white[1] = 0xff;
    white[2] = 0xff;
    f_0603b094(0, 1, 0x78, black, white);
    f_06022cdc(mode);
    f_06020296(0x14, 0x25c47000, 0x000369c0);
    f_060204ba(P<undefined4>(0x06076e00), P<undefined4>(0x25f00800), 2);
    f_060252a4(mode);
    f_06022e02(mode);
    f_060200c0(0x0603d7b8, 0x06071000);
    f_06020078(0x0603d7c4);
    f_060200c0(0x0603d7d0, 0x25f00980);
    G<undefined4>(0x06006ba8) = 1;
    f_06028290();
    f_0602b084(mode);
    f_0601ffa2(0x0603d7dc);
    f_0603b094(0, 1, 0x3c, white, black);
    G<undefined4>(0x0600684c) = 0;
    f_060254fe(0x7e);
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
    G<undefined1>(0x06006bfa) = 1;
  }
  else if (f_0602829a() == 2) {
    G<undefined1>(0x06006bfa) = 0;
    G<undefined4>(0x06006ba8) = 0;
    f_06020486(0x20);
    G<undefined4>(0x06006ba8) = 1;
    G<int>(0x06006658) = 0;
    G<undefined4>(0x060066ac) = 2;
    G<undefined4>(0x06006b58) = 2;
    f_06023ad4(0, 10);
    f_06020002();
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601d200);
  }
}

// 0x0601dfa4: two-phase handler (phase at 0x06006658): phase 0 sets up the end of the slot list and starts a 0x96
// field wait; phase 1 counts it down (silencing at 0x0600664c), then returns to the handler at 0x0601dd84
void f_0601dfa4()
{
  if (G<int>(0x06006658) == 0) {
    G<undefined4>(0x06042630) = 0;
    f_0601c808();
    if (G<int>(0x060066ac) < G<int>(0x060066b0) + -1) {
      f_06022408(0);
    }
    else {
      G<undefined4>(0x06006540) = 0;
      G<undefined4>(0x06006514) = 6;
    }
    f_060254ba(0x21, 0x20);
    G<int>(0x06006648) = 0x96;
    G<int>(0x0600664c) = 4;
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (G<int>(0x06006658) == 1) {
    if ((G<int>(0x0600664c) != 0) && (G<int>(0x0600664c) = G<int>(0x0600664c) + -1, G<int>(0x0600664c) < 1)) {
      G<undefined4>(0x0600677c) = 1;
    }
    f_06022b1a();
    f_0602dce4();
    if (G<int>(0x06006648) == 0) {
      if (G<int>(0x060066ac) != G<int>(0x060066b0) + -1) {
        f_0602a750(8, 0);
        f_0602a682(0, 0, 0x25e40000, 0x58, 0x38);
        f_0602a682(0, 0, 0x25e58000, 0x58, 0x38);
      }
      G<int>(0x06006658) = 0;
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601dd84);
      f_06023c9a(0, 0, 1);
      G<undefined4>(0x0600677c) = 4;
      f_060223c2();
      return;
    }
    G<int>(0x06006648) = G<int>(0x06006648) + -1;
  }
}

}  // namespace spe::game
