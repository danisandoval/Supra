// Ported from the decompiled main program (docs/porting.md): functions at 0x0601f000-0x0601ffff, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601f00c: per-slot set-up step of a slot param_1 (tables of words at 0x06006648 countdown, 0x06006658 stage,
// 0x0600677c, 0x06006154 handler; slot records of 36 and 40 bytes at 0x06006200 / 0x06006728): stage 0 starts the
// countdown from the slot's value, stage 1 sets the slot up, then the slot's handler becomes 0x0601f3b8; when the
// countdown reaches 4 in stage 0 it plays sound 0x22 and the slot's state becomes 3
void f_0601f00c(int param_1)
{
  f_06037a70(param_1);
  if (G<int>(0x06006658 + param_1 * 4) > 0) {
    f_06022b1a();
  }
  if (G<int>(0x06006648 + param_1 * 4) < 1) {
    int rec = (int)(sbyte)(param_1 * 36);
    if (G<int>(0x06006658 + param_1 * 4) == 0) {
      f_0602ec7e();
      int r = (int)f_06018b08((int)(G<char>(0x06006223 + rec) * 0x1e0000), 0x11154);
      G<int>(0x06006648 + param_1 * 4) = (int)(short)((uint)r >> 16);
      G<int>(0x06006658 + param_1 * 4) = 1;
    }
    else if (G<int>(0x06006658 + param_1 * 4) == 1) {
      f_06021e2c(param_1);
      G<int>(0x06006658 + param_1 * 4) = 2;
    }
    else {
      f_06023c9a((char)param_1, 1, 1);
      f_0602ed06(0);
      G<char>(0x0600672a + (int)(sbyte)(param_1 * 40)) = 8;
      if (G<int>(0x06006590 + param_1 * 16) != 0) {
        G<int>(0x06042630) = 1;
        if (G<int>(0x06006590 + param_1 * 16) == 2) {
          if (G<int>(0x06006bc4) == 0) {
            G<int>(0x06006bc4) = 1;
            f_06022c56(extras::race_music_start(G<uint>(G<int>(0x0600622c + rec) * 4 + G<int>(0x060425bc))));
          }
          G<int>(0x0600677c + param_1 * 4) = 0;
          G<uint>(0x06006154 + param_1 * 4) = 0x0601f3b8;
        }
      }
    }
  }
  else {
    G<int>(0x06006648 + param_1 * 4) = G<int>(0x06006648 + param_1 * 4) - 1;
    if (G<int>(0x06006648 + param_1 * 4) == 4 && G<int>(0x06006658 + param_1 * 4) == 0) {
      G<int>(0x06006bc4) = 0;
      f_060254fe(0x22);
      f_06023c9a((char)param_1, 1, 0);
      G<int>(0x0600677c + param_1 * 4) = 3;
    }
  }
}

// 0x0601f1c2: the same per-slot step without the extra set-up calls (0x06022b1a, 0x0602ec7e, the 0x06006bc4 flag) and
// with its own handler 0x0601f47c; 0x06037a70 and 0x0602ed06 are skipped when the mode byte 0x06004e39 is 8
void f_0601f1c2(int param_1)
{
  if (G<uchar>(0x06004e39) != 8) {
    f_06037a70(param_1);
  }
  if (G<int>(0x06006648 + param_1 * 4) < 1) {
    int rec = (int)(sbyte)(param_1 * 36);
    if (G<int>(0x06006658 + param_1 * 4) == 0) {
      int r = (int)f_06018b08((int)(G<char>(0x06006223 + rec) * 0x1e0000), 0x11154);
      G<int>(0x06006648 + param_1 * 4) = (int)(short)((uint)r >> 16);
      G<int>(0x06006658 + param_1 * 4) = 1;
    }
    else if (G<int>(0x06006658 + param_1 * 4) == 1) {
      f_06021e2c(param_1);
      G<int>(0x06006658 + param_1 * 4) = 2;
      return;
    }
    if (G<int>(0x06006658) < 2) {
      f_06023c9a((char)param_1, 1, 1);
      if (G<uchar>(0x06004e39) != 8) {
        f_0602ed06(1);
      }
    }
    G<char>(0x0600672a + (int)(sbyte)(param_1 * 40)) = 8;
    if (G<int>(0x06006590 + param_1 * 16) != 0) {
      G<int>(0x06042630) = 1;
      if (G<int>(0x06006590 + param_1 * 16) == 2) {
        if (G<int>(0x06006bc4) == 0) {
          G<int>(0x06006bc4) = 1;
          f_06022c56(extras::race_music_start(G<uint>(G<int>(0x0600622c + rec) * 4 + G<int>(0x060425bc))));
        }
        G<int>(0x0600677c + param_1 * 4) = 0;
        G<uint>(0x06006154 + param_1 * 4) = 0x0601f47c;
      }
    }
  }
  else {
    G<int>(0x06006648 + param_1 * 4) = G<int>(0x06006648 + param_1 * 4) - 1;
    if (G<int>(0x06006648 + param_1 * 4) == 4 && G<int>(0x06006658 + param_1 * 4) == 0) {
      f_060254fe(0x22);
      f_06023c9a((char)param_1, 1, 0);
      G<int>(0x0600677c + param_1 * 4) = 3;
    }
  }
}

// 0x0601f3b8: per-slot step: load the slot's value, run the per-frame calls, and switch the slot's handler to 0x0601f510
// once 0x06025d1e reports done (or the mode byte is 2)
void f_0601f3b8(int param_1)
{
  if (rate::full()) f_06022b1a();
  P<undefined4>(0x060066bc)[param_1] = P<undefined4>(0x06046cf0)[*(Ptr<byte>)(P<undefined4>(0x06046c8c)[param_1] + 0x50)];
  if (rate::full()) {
    if (G<char>(0x06006b01) == '\0') f_06037a70(param_1);
    f_0602ed06(0);
  }
  int iVar1 = f_06025d1e(param_1);
  if ((iVar1 != 0) || (G<char>(0x06006b01) == '\x02')) {
    P<undefined4>(0x06006688)[param_1] = P<undefined4>(0x06006688)[param_1] + P<undefined4>(0x06006674)[G<int>(0x060066ac)];
    P<undefined4>(0x06006658)[param_1] = 0;
    P<undefined4>(0x06006154)[param_1] = Ptr<code>(0x0601f510);
  }
  if (rate::full()) f_0601ed54();
}

// 0x0601f47c: like 0x0601f3b8 for the other mode (mode byte 1 ends it; skipped when 0x06004e39 is 8)
void f_0601f47c(int param_1)
{
  P<undefined4>(0x060066bc)[param_1] = P<undefined4>(0x06046cf0)[*(Ptr<byte>)(P<undefined4>(0x06046c8c)[param_1] + 0x50)];
  if (rate::full() && G<char>(0x06004e39) != '\b' && G<char>(0x06006b01) == '\0') {
    f_06037a70(param_1);
    f_0602ed06(1);
  }
  int iVar1 = f_06025d1e(param_1);
  if ((iVar1 != 0) || (G<char>(0x06006b01) == '\x01')) {
    P<undefined4>(0x06006688)[param_1] = P<undefined4>(0x06006688)[param_1] + P<undefined4>(0x06006674)[G<int>(0x060066ac)];
    P<undefined4>(0x06006658)[param_1] = 0;
    P<undefined4>(0x06006154)[param_1] = Ptr<code>(0x0601f510);
  }
}

// 0x0601f510: end-of-lap step for player param_1: count the flag at 0x06006b01 (1 or 2 by player) and a per-player
// timer (capped at 0xb4), start the player's finish display (state 0xb at 0x0600672a + 0x28 a player) once, and when
// it is shown count 0x06006648 down; at the end release the player (state 4, handler step 6 at 0x06006204)
void f_0601f510(int param_1)
{
  if (G<char>(0x06006b01) == '\0') {
    G<char>(0x06006b01) = (param_1 == 0) ? '\x01' : '\x02';
    int off = param_1 * 2;
    if (G<char>(0x06004e39) == '\x01') {
      if (G<short>(0x06006b02 + off) < 0xb4) {
        G<short>(0x06006b02 + off) = (short)(G<short>(0x06006b02 + off) + 1);
      }
    }
    else if (G<short>(0x06006bfc + off) < 0xb4) {
      G<short>(0x06006bfc + off) = (short)(G<short>(0x06006bfc + off) + 1);
    }
  }
  G<undefined4>(0x06042630) = 0;
  if (G<int>(0x06006658 + param_1 * 4) == 0) {
    f_0601cd2c(param_1, G<undefined4>(0x06006674 + G<int>(0x060066ac) * 4),
               G<undefined4>(0x0600622c + (int)(char)((char)param_1 * '$')));
    G<byte>(0x0600672a + (int)(char)((char)param_1 * '(')) = 0xb;
    G<undefined4>(0x06006bb8 + param_1 * 4) = 1;
    f_06023078(param_1);
    G<int>(0x06006648) = 0x1c2;
  }
  if ((((G<int>(0x06006948) == 0) && (G<char>(0x0600672a) == '\v')) ||
       ((G<int>(0x06006948) != 0 && ((G<char>(0x0600672a) == '\v' || (G<char>(0x06006752) == '\v')))))) &&
      (G<int>(0x06006658 + param_1 * 4) == 1)) {
    f_0602e17e(param_1);
    int count = G<int>(0x06006648);
    G<int>(0x06006648) = count - 1;
    if (count < 0) {
      f_06023c9a((char)param_1, 0, 1);
      if (G<char>(0x06004e39) == '\b') {
        G<int>(0x06006948) = 1;
        f_0601ca44();
      }
      G<undefined4>(0x0600677c + param_1 * 4) = 4;
      G<undefined4>(0x06006204) = 6;
    }
  }
}

// 0x0601f6a2: the counter at 0x060425c4 plus one (not stored)
int f_0601f6a2()
{
  return G<int>(0x060425c4) + 1;
}

// 0x0601f6e4: call 0x0601a5c0 with a two-word result buffer; return its first word
undefined4 f_0601f6e4()
{
  SatStack frame;
  Ptr<int> buf = frame.alloc<int>(2);
  f_0601a5c0(buf + 1, as<Ptr<undefined4>>(buf));
  return buf[0];
}

// 0x0601f6fe: tail call 0x0603af04 with 0xff00 and the argument
void f_0601f6fe(undefined4 param_1)
{
  f_0603af04(0xff00, param_1);
}

// 0x0601f70c: reset the scene state words, call the set-up routines and load the two scene files named by the string
// at 0x0603d79c and the table at 0x06040a10 (tail call 0x0601a3ce)
void f_0601f70c(undefined4 param_1)
{
  G<int>(0x060425c8) = G<int>(0x060425c8) + 1;
  G<undefined4>(0x060066ac) = 0xffffffff;
  G<undefined4>(0x060066a8) = 1;
  G<undefined4>(0x060066b0) = 3;
  G<undefined4>(0x060066a0) = 0;
  G<undefined4>(0x06006664) = 0;
  G<undefined4>(0x0600666c) = 0;
  G<undefined4>(0x060066bc) = 0;
  G<undefined4>(0x06006bb8) = 0;
  G<undefined4>(0x06006648) = 0;
  f_0601f6fe(0);
  f_0602a750(4, 0);
  f_0602a750(8, 0);
  f_0602a750(0x10, 0);
  f_0602a750(0x20, 0);
  f_06022f70(G<int>(0x060425c8), param_1);
  f_06020078(as<undefined4>(P<char>(0x0603d79c)));
  f_06020078(P<undefined4>(0x06040a10)[G<int>(0x060425c8) - 1]);
  f_0601a3ce(0xffffffff);
}

// 0x0601f79a: reset the scene: clear the counters at 0x060425c8 / 0x060425c4 and the three words at 0x06006674, copy
// the word at 0x0603d444 to 0x060425b8, set the state words (0x060066b0 = 3, 0x06006688 = 0), run 0x0601f70c(1) and
// 0x0601c786 (with 0x060066ac holding the counter at 0x060425c4), and point the handler at 0x0601f87c
void f_0601f79a()
{
  G<int>(0x060425c8) = 0;
  G<int>(0x060425c4) = 0;
  for (int i = 0; i < 3; ++i) G<int>(0x06006674 + i * 4) = 0;
  G<uint>(0x060425b8) = G<uint>(0x0603d444);
  G<int>(0x060066b0) = 3;
  G<int>(0x060066ac) = -1;
  G<int>(0x06006688) = 0;
  f_0601f70c(1);
  G<int>(0x060066ac) = G<int>(0x060425c4);
  f_0601c786();
  G<int>(0x060066ac) = -1;
  G<uint>(0x06006150) = 0x0601f87c;
}

// 0x0601f7f8: advance the counter at 0x060425c4, run the set-up calls, and point the handler at 0x0601f87c
void f_0601f7f8()
{
  G<int>(0x060425c4) = G<int>(0x060425c4) + 1;
  f_0601f70c(0x20);
  G<int>(0x060066ac) = G<int>(0x060425c4);
  f_0601c678();
  G<int>(0x060066ac) = 0xffffffff;
  G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601f87c);
}

// 0x0601f87c: wait for 0x06025418 and 0x06025610(0x2e) to report done, then point the handler at 0x0601f8d8
void f_0601f87c()
{
  G<undefined4>(0x0600677c) = 4;
  f_060224aa(0, 0);
  if ((G<uint>(0x06006b58) & 0xff) == 2) {
    CodeRef{G<uint>(0x06071000)}();
  }
  while (f_06025418() != 1) {
  }
  while (f_06025610(int(extras::race_music(0x2e))) != 1) {
  }
  G<undefined4>(0x0600678c) = 1;
  G<undefined4>(0x06006658) = 0;
  G<undefined4>(0x06006648) = 0x12;
  G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601f8d8);
}

// 0x0601f8d8: per-field handler after 0x0601f87c (0x06006150): step 0 counts 0x06006648 down (at 2 the next start's
// sound 0x2e, phase 3 and the camera; at 0 step 1), step 1 blinks the message and, once 0x06006590 is set, ends the
// race (phase 0 and the handler 0x0601f9f0 when it is 2)
void f_0601f8d8()
{
  if (G<int>(0x06006658) == 0) {
    if (G<int>(0x06006648) != 0) {
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
    }
    if (G<int>(0x06006648) == 2) {
      f_060254fe(int(extras::race_music_start(0x2e)));
      G<undefined4>(0x0600677c) = 3;
      f_06037bdc(0);
      f_0602ec7e();
      f_06022e74(0);
      f_06023c9a(0, 1, 0);  // r6 = 0 (0x0601F91E)
      return;
    }
    if (G<int>(0x06006648) == 0) {
      f_06023c9a(0, 1, 1);  // r6 = 1 (0x0601F932); Ghidra shows two arguments
      f_06021e2c(0);
      G<undefined4>(0x06006658) = 1;
    }
    return;
  }
  f_0602ed06(0);
  if (G<int>(0x06006590) != 0) {
    f_0601f6fe(4);
    G<undefined4>(0x06042630) = 1;
    f_06037a70(0);
    if (G<int>(0x06006590) == 2) {
      G<undefined4>(0x0600677c) = 0;
      f_06022a58();
      f_06022b1a();
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601f9f0);
    }
  }
}

// 0x0601f9f0: lap time step: add 0x1e to the counter 0x06006698 and 0x7ff to the time at 0x06006664; when the lap
// threshold (table 0x06040a1c) is beaten and the time is over 0xd2e22cf go to scene step 8, otherwise correct the time
// by the car's heading (0x06021f38), add the bonus (0x0601a5cc, none for a short time at 300), store the lap
// results and go to handler 0x0601fba6 with a 0x96 field wait
void f_0601f9f0()
{
  G<int>(0x06006698) = G<int>(0x06006698) + 0x1e;
  G<int>(0x06006664) = G<int>(0x06006664) + 0x7ff;
  G<int>(0x0600666c) = G<int>(0x06006664);
  if ((int)G<short>(G<int>(0x060464cc) + 0x5a) < G<int>(0x06040a1c + (G<int>(0x060425c8) + -1) * 4)) {
    if (0xd2e22cf < G<int>(0x06006664)) {
      G<undefined4>(0x06042630) = 0;
      G<undefined4>(0x0600677c) = 4;
      f_06023c9a(0, 0, 1);
      f_0601c808();
      G<undefined4>(0x06006658) = 0;
      f_06019768();
      G<undefined4>(0x06006204) = 8;
      return;
    }
  }
  else {
    if (G<int>(0x060425c8) < 3) {
      f_060254ba(0x21, 0x70);
    }
    G<undefined4>(0x0600677c) = 1;
    G<int>(0x0600666c) = f_06021f38(Ptr<undefined4>(G<uint>(0x06046c8c)), G<int>(0x06006664), 0x1c);
    int bonus = (int)f_0601a5cc();
    if ((f_0601f6e4() == 300) && (G<int>(0x0600666c) < 0x1e0000)) {
      bonus = 0;
    }
    G<int>(0x060425d0) = G<int>(0x0600666c);
    G<int>(0x06006740) = G<int>(0x0600666c);
    G<int>(0x060425cc) = bonus;
    f_060220e0(G<int>(0x0600666c));
    G<undefined4>(0x06006660) = 0;
    G<int>(0x0600666c) = G<int>(0x0600666c) + bonus;
    G<int>(0x06006674 + (G<int>(0x060425c8) + -1) * 4) = G<int>(0x0600666c);
    G<int>(0x06006688) = G<int>(0x06006688) + G<int>(0x06006674 + (G<int>(0x060425c8) + -1) * 4);
    f_0601c808();
    G<undefined4>(0x06042630) = 0;
    G<undefined4>(0x06006bb8) = 1;
    G<undefined4>(0x06006658) = 0;
    f_0601cd2c(0, G<int>(0x06006688), G<int>(0x060425c8) + -1);
    G<undefined4>(0x06006648) = 0x96;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601fba6);
  }
  f_0602ed06(0);
  f_06037a70(0);
}

// 0x0601fba6: count down 0x06006648; at the end go to 0x0601fc68 (scene 3 and later) or back to 0x0601f7f8
void f_0601fba6()
{
  f_0602e17e(0);
  int iVar1 = G<int>(0x06006648);
  G<int>(0x06006648) = G<int>(0x06006648) - 1;
  if (iVar1 < 0) {
    G<undefined4>(0x0600677c) = 4;
    if (2 < G<int>(0x060425c8)) {
      G<undefined4>(0x06006518) = 3;
      G<undefined4>(0x06006514) = 3;
      G<undefined4>(0x0600651c) = 0;
      G<undefined4>(0x0600653c) = 0;
      G<undefined4>(0x06006540) = 0;
      G<undefined4>(0x060066ac) = 3;
      G<int>(0x06006648) = 0xd2;
      G<undefined4>(0x06006658) = 0;
      G<undefined4>(0x06006690) = G<undefined4>(0x06006688);
      f_06022408(0);
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601fc68);
      return;
    }
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601f7f8);
  }
}

// 0x0601fc68: run the scene step; at 0x06006648 < 0x78 start the effect once; at the end of the countdown advance the
// state at 0x06006204
void f_0601fc68()
{
  f_0602dce4();
  if ((G<int>(0x06006658) == 0) && (G<int>(0x06006648) < 0x78)) {
    f_060254ba(0x21, 0x70);
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  bool done = G<int>(0x06006648) < 0;
  G<int>(0x06006648) = G<int>(0x06006648) - 1;
  if (done) {
    G<undefined4>(0x0600677c) = 4;
    f_06023c9a(0, 0, 1);
    G<int>(0x06006658) = 0;
    f_06019768();
    G<int>(0x06006204) = G<int>(0x06006204) + 1;
  }
}

// 0x0601fcca: read two state words into the out pointers; return the word at 0x0600666c
undefined4 f_0601fcca(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  *param_1 = G<undefined4>(0x060425d0);
  *param_2 = G<undefined4>(0x060425cc);
  return G<undefined4>(0x0600666c);
}

// 0x0601fd04: through the SDK table's entry at +0x1c4 and the hooks at 0x060d0080/04/18/20, run the shutdown sequence
void f_0601fd04()
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(4);
  CodeRef{G<uint>(0x060d0080)}();
  CodeRef{G<uint>(0x060d0004)}();
  CodeRef{G<uint>(0x060d0018)}(0x1000000, 0x1000000);  // r4 = r5 (M2E's 0x060D05CE takes both scale words)
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  CodeRef{G<uint>(0x060d0020)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  CodeRef{G<uint>(0x060d0020)}();
  f_0602a49a(1);
}

// 0x0601fd5c: run the hook at 0x060d0014, then tail call 0x06026984
void f_0601fd5c()
{
  CodeRef{G<uint>(0x060d0014)}();
  f_06026984();
}

// 0x0601fd6c: the vblank-out step: run the hook at 0x060d000c, 0x0602f16c, 0x0603b90a and the callback at 0x0600615c
// (if set), then bump the counters at 0x06006bd8 and 0x06042634
void f_0601fd6c()
{
  CodeRef{G<uint>(0x060d000c)}();
  f_0602f16c();
  f_0603b90a();
  if (G<uint>(0x0600615c) != 0) {
    CodeRef{G<uint>(0x0600615c)}();
  }
  G<int>(0x06006bd8) = G<int>(0x06006bd8) + 1;
  G<int>(0x06042634) = G<int>(0x06042634) + 1;
}

// 0x0601fda6: store the argument at 0x0600615c
void f_0601fda6(undefined4 param_1)
{
  G<undefined4>(0x0600615c) = param_1;
}

// 0x0601fdac: run the hook at 0x060d0010, call 0x0603b922, and set the two flags at 0x0604263c/0x06042640
void f_0601fdac()
{
  CodeRef{G<uint>(0x060d0010)}();
  f_0603b922();
  G<undefined4>(0x0604263c) = 1;
  G<undefined4>(0x06042640) = 1;
}

// 0x0601fdc8: clear the counter at 0x06006bd8 and wait until the vblank handler has raised it to param_1
// (r0 is left holding the counter's offset 0x9d8 from 0x06006200)
undefined4 f_0601fdc8(int param_1)
{
  G<undefined4>(0x06006bd8) = 0;
  while (G<int>(0x06006bd8) < param_1) wait_field();
  return 0x9d8;
}

// 0x0601fddc: the error callback 0x0601FE70 gives the SDK table's entry +0x80 (GFS): an error code of -1 sets the
// flag 0x06006BDC; returns the code
int f_0601fddc(undefined4 param_1, int param_2)
{
  (void)param_1;
  if (param_2 == -1) {
    G<int>(0x06006bdc) = 1;
  }
  return param_2;
}

// 0x0601fdec: busy delay of param_1 rounds (nothing in the port, rule 3)
void f_0601fdec(int param_1)
{
  (void)param_1;
}

// 0x0601fe70: install the callback 0x0601fddc through the SDK table's entry at +0x80, then call the entry at +0x5c
// until it returns 0, calling the entry at +0x204 after more than 10 rounds of 0x06006bdc == 1
void f_0601fe70(undefined4 param_1)
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x80)}(0x0601fddc, 0);
  int iVar2 = 0;
  for (;;) {
    G<int>(0x06006bdc) = 0;
    int iVar1 = CodeRef{G<uint>(G<uint>(0x06002000) + 0x5c)}(param_1);
    if (iVar1 == 0) break;
    if (G<int>(0x06006bdc) == 1) {
      iVar2 = iVar2 + 1;
    } else {
      iVar2 = 0;
    }
    if (10 < iVar2) {
      CodeRef{G<uint>(G<uint>(0x06002000) + 0x204)}(1);
    }
    f_0601fdec(2);
    wait_field();
  }
}

// 0x0601fee0: halt (endless loop)
void f_0601fee0()
{
  for (;;) wait_field();
}

// 0x0601fee4: call 0x06025418 until it returns 1
void f_0601fee4()
{
  while (f_06025418() != 1) {
  }
}

// 0x0601fef8: call the SDK table's entry at +0x1a4 with the argument; halt if it fails (entry +0x204 first on -1);
// return its result
int f_0601fef8(undefined4 param_1)
{
  if (G<int>(0x06006be0) == 1) {
    f_0601fee4();
  }
  int iVar1 = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(param_1);
  if (iVar1 == -1) {
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x204)}(1);
  }
  if (iVar1 < 0) {
    f_0601fee0();
  }
  return iVar1;
}

// 0x0601ff40: ask the routine at +0xcc of the object at 0x06002000 for a status block; 1 if it succeeded and the
// low nibble of the first byte is 1 or 2, else 0
undefined4 f_0601ff40()
{
  SatStack frame;
  Ptr<byte> local_10 = frame.alloc<byte>(16);
  int iVar1 = CodeRef{G<uint>(G<uint>(0x06002000) + 0xcc)}(local_10);
  if ((iVar1 == 0) && (((local_10[0] & 0xf) == 1 || ((local_10[0] & 0xf) == 2)))) {
    return 1;
  }
  return 0;
}

// 0x0601ffa2: call the SDK table's entry at +0x1a8 with the argument and 1 (halt if it fails), call the entry at +0x1b0,
// then wait until 0x0601ff40 reports ready; returns 1
int f_0601ffa2(undefined4 param_1)
{
  if (G<int>(0x06006be0) == 1) {
    f_0601fee4();
  }
  int iVar1 = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a8)}(param_1, 1);
  if (iVar1 < 0) {
    f_0601fee0();
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1b0)}();
  while (iVar1 = f_0601ff40(), iVar1 == 0) {
    f_0601fdec(7);
    wait_field();
  }
  return iVar1;
}

// 0x0601fff2: the error callback 0x06020002 gives the SDK table's entry +0x80, as 0x0601FDDC: -1 sets 0x06006BDC
int f_0601fff2(undefined4 param_1, int param_2)
{
  (void)param_1;
  if (param_2 == -1) {
    G<int>(0x06006bdc) = 1;
  }
  return param_2;
}

}  // namespace spe::game
