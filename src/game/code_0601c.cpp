// Ported from the decompiled main program (docs/porting.md): functions at 0x0601C000-0x0601CFFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601c04c: set up the screen state at 0x060425b8 from the first entry of the table at 0x0603d464, with the
// per-player flag at 0x06004e37 forced to 1 while 0x06025b28 runs, then install handler 0x0601e120
void f_0601c04c()
{
  f_0601bff2(1, 0, 3);
  G<undefined4>(0x06006b8c) = 0;
  G<undefined4>(0x06006bc8) = 8;
  G<undefined4>(0x0600622c) = 4;
  G<undefined4>(0x060066c0) = 7;
  G<undefined4>(0x060066bc) = 7;
  G<uint>(0x060425b8) = G<uint>(0x0603d464);
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x0603d464));
  const uint flagAddr = 0x06004e37 + (uint)(int)G<sbyte>(0x06004e5b);
  const undefined1 saved = G<undefined1>(flagAddr);
  G<undefined1>(flagAddr) = 1;
  f_06025b28((int)G<uint>(0x060425b8));
  G<undefined1>(flagAddr) = saved;
  G<uint>(0x06006150) = 0x0601e120;
}

// 0x0601c0c0: set up the screen state at 0x060425b8 from the pointer at 0x0603d444, then install handler 0x0601f79a
void f_0601c0c0()
{
  f_0601bff2(0, 0, 0);
  G<undefined4>(0x06006b8c) = 0;
  G<uint>(0x060425b8) = G<uint>(0x0603d444);
  G<undefined4>(0x060066a8) = 1;
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006150) = 0x0601f79a;
}

// 0x0601c0f2: set up the screen state at 0x060425b8 from the first entry of the table at 0x0603d464, then install
// handler 0x0601e908
void f_0601c0f2()
{
  f_0601bff2(0, 1, 3);
  G<undefined4>(0x06006b8c) = 0;
  G<undefined4>(0x06006bc8) = 8;
  G<uint>(0x060425b8) = G<uint>(0x0603d464);
  f_06025b28((int)G<uint>(0x0603d464));
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006150) = 0x0601e908;
}

// 0x0601c132: as 0x0601c0f2 but with the 12-byte entry of table 0x0603d68c selected by 0x0600622c; handler 0x0601e908
void f_0601c132()
{
  f_0601bff2(0, 0, 3);
  G<undefined4>(0x06006b8c) = 0;
  G<undefined4>(0x06006bc8) = 8;
  G<uint>(0x060425b8) = 0x0603d68c + (uint)(int)(sbyte)((int)G<undefined4>(0x0600622c) * 12);
  f_06025b28((int)G<uint>(0x060425b8));
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006150) = 0x0601e908;
}

// 0x0601c1b8: reset the screen state and install handler 0x0601ca68
void f_0601c1b8()
{
  f_0601bff2(0, 0, 0);
  G<undefined4>(0x06006b8c) = 0;
  G<undefined4>(0x060066a8) = 1;
  G<undefined4>(0x06006bcc) = 0;
  G<uint>(0x06006150) = 0x0601ca68;
}

// 0x0601c1de: set up the screen state from the table at 0x0603d468 (mode 4) or the 12-byte entries of the table at
// 0x0603d448 (modes below 4), both indexed by the byte at 0x06006220, and install the callbacks 0x0601ee14/0x0601ee5e
void f_0601c1de()
{
  f_0601bff2(0, 0, 3);
  G<undefined4>(0x06006b8c) = 0;
  int mode = G<int>(0x0600622c);
  if (4 < mode) {
    mode = 4;
  }
  const uint index = 4 * (uint)(int)G<sbyte>(0x06006220);
  if (mode == 4) {
    G<uint>(0x060425b8) = G<uint>(0x0603d468 + index);
  }
  else {
    G<uint>(0x060425b8) = G<uint>(0x0603d448 + index) + (uint)(mode * 0xc);
  }
  f_06025b28((int)G<uint>(0x060425b8));
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006154) = 0x0601ee14;
  G<uint>(0x06006158) = 0x0601ee5e;
}

// 0x0601c24e: clear the flag at 0x06006948, run 0x0601c1de, then tail-call 0x0601bfb8
void f_0601c24e()
{
  G<undefined4>(0x06006948) = 0;
  f_0601c1de();
  f_0601bfb8();
}

// 0x0601c25e: set up the screen state from the table at 0x0603d464 indexed by a byte of the table at 0x06004e3c
// (selected by the player at 0x06004e5b); handler 0x0601e120
void f_0601c25e()
{
  const int player = (int)G<sbyte>(0x06004e5b);
  f_0601bff2(0, 0, 1);
  G<undefined4>(0x06006bc8) = 8;
  G<undefined4>(0x0600622c) = 4;
  G<undefined4>(0x060066c0) = 7;
  G<undefined4>(0x060066bc) = 7;
  G<uint>(0x060425b8) = G<uint>(0x0603d464 + 4 * (uint)G<byte>(0x06004e3c + (uint)player));
  f_06025b28((int)G<uint>(0x060425b8));
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006150) = 0x0601e120;
}

// 0x0601c30c: as 0x0601c132 with table 0x0603d4f8 and handler 0x0601e120
void f_0601c30c()
{
  f_0601bff2(0, 0, 2);
  G<undefined4>(0x06006bc8) = 1;
  G<uint>(0x060425b8) = 0x0603d4f8 + (uint)(int)(sbyte)((int)G<undefined4>(0x0600622c) * 12);
  f_06025b28((int)G<uint>(0x060425b8));
  G<undefined4>(0x06006bcc) = G<undefined4>(G<uint>(0x060425b8));
  G<uint>(0x06006150) = 0x0601e120;
}

// 0x0601c350: set up the screen state for the screen kind in 0x06004e39 (0 to 8; other values as 2), then mask the
// counter at 0x06006408 to 0..7 and point 0x060425bc at the 20-byte record of the table 0x0603d474 it selects.
// Returns 0 (r0 = r14 = 0 at the rts; 0x0601c460 tests it)
int f_0601c350()
{
  switch (G<sbyte>(0x06004e39)) {
    case 0: f_0601c1b8(); break;
    case 1: f_0601c1de(); break;
    case 3: f_0601c132(); break;
    case 4: f_0601c04c(); break;
    case 5: f_0601c0c0(); break;
    case 6: f_0601c0f2(); break;
    case 7: f_0601c25e(); break;
    case 8: f_0601c24e(); break;
    default: f_0601c30c(); break;
  }
  G<uint>(0x06006408) = G<uint>(0x06006408) & 7;
  G<uint>(0x060425bc) = 0x0603d474 + (uint)(int)(sbyte)(((sbyte)G<uint>(0x06006408) - 1) * 20);
  return 0;
}

// 0x0601c414: clear six work buffers (0x060461cc, 0x060464cc, 0x06046c8c, 0x06046cac, 0x06046ccc, 0x06046cf0)
void f_0601c414()
{
  f_0601932c(P<undefined1>(0x060461cc), 0, 0x300);
  f_0601932c(P<undefined1>(0x060464cc), 0, 0x7c0);
  f_0601932c(P<undefined1>(0x06046c8c), 0, 0x20);
  f_0601932c(P<undefined1>(0x06046cac), 0, 0x20);
  f_0601932c(P<undefined1>(0x06046ccc), 0, 0x24);
  f_0601932c(P<undefined1>(0x06046cf0), 0, 0x20);
}

// 0x0601c460: start a race: set up the screen state (0x0601c350 returns 0), clear the race counters and flags, load the
// race files (0x0603d78c at 0x06077000), set the handler state and advance the counter at 0x06006204
void f_0601c460()
{
  f_06039174(0, 0, 3);
  f_0601c414();
  if (f_0601c350() == 0) {
    f_0602acc4(G<undefined4>(0x06006bcc), G<undefined4>(0x060066a8));
    G<undefined4>(0x06006bd0) = 1;
    G<undefined1>(0x060425c0) = 0;
    undefined4 value = f_06022492(0);
    value = f_060340c4(value);
    f_0601bb84(value);
    G<undefined4>(0x06006760) = 0;
    G<undefined4>(0x06006738) = 0;
    f_06023c9a(0, 0, 0);
    if (G<int>(0x06006948) == 1) {
      f_06023c9a(1, 0, 0);
    }
    G<undefined4>(0x06006660) = 0;
    G<undefined4>(0x060066a4) = 0;
    G<undefined4>(0x060066a0) = 0;
    G<undefined4>(0x060066ac) = 0;
    G<undefined4>(0x060066b0) = 0;
    G<undefined4>(0x06006bb8) = 0;
    G<undefined4>(0x06006bbc) = 0;
    G<undefined4>(0x0600684c) = 0;
    f_060266d0();
    f_0602765a();
    f_06036cd0();
    undefined4 level = (G<uint>(0x06006b58) == 2 || 10 < G<int>(0x06006228)) ? 10 : 2;
    f_06023ad4(0, level);
    f_06023ad4(1, level);
    f_06023078(0);
    f_06023078(1);
    f_060200c0(0x0603d78c, 0x06077000);
    f_0601be20();
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x0603d79c);
    G<undefined4>(0x06006840) = 2;
    f_06019768();
    if (G<char>(0x06004e39) != 8 && (G<uint>(0x06006b58) & 0xff) != 2) {
      f_060192e8(P<undefined1>(0x06049000), P<undefined1>(0x06004f04), 0xc20);
    }
    G<int>(0x06006204) = G<int>(0x06006204) + 1;
  } else {
    f_0602a7e4(1);
    G<int>(0x06006204) = 0;
  }
}

// 0x0601c624: unless 0x06006948 is set, step the save check state at 0x06006b58: 0 -> 1; at 2 look the file up in
// backup memory (0x06028062) and, when found, set 0x0600621c to 2, else go back to 1
void f_0601c624()
{
  if (G<int>(0x06006948) != 0) {
    return;
  }
  if (G<int>(0x06006b58) == 0) {
    G<int>(0x06006b58) = 1;
    return;
  }
  if (G<int>(0x06006b58) != 2) {
    return;
  }
  f_06028062(0x002d2000, P<undefined4>(0x06006228), P<undefined4>(0x06006224));
  if (G<int>(0x06006228) >= 0) {
    G<int>(0x0600621c) = 2;
  }
  else {
    G<int>(0x06006b58) = 1;
  }
}

// 0x0601c678: reset the two views (0x06020b70), clear 0x060425d4, run 0x0602aa54(8, 0x18), then save-state handling by
// 0x06006b58: when it is 2 and 0x06006ba8 is set, write the save through 0x06028270 and swap the work blocks (0xa94 bytes
// at 0x06006200 / 0x06006c94 through 0x0607f000, 0xbb4 bytes 0x002ff400 -> 0x060461cc), then set 0x06006b58 = 2 and
// 0x06006ba8 = 1; otherwise read the save by 0x0602805c / 0x06028232 and, when 0x060066ac is 2, copy the blocks the
// other way. Ends by setting bit 8 of 0x06006b58
void f_0601c678()
{
  f_06020b70(0);
  f_06020b70(1);
  G<uint>(0x060425d4) = 0;
  f_0602aa54(8, 0x18);
  if (G<uint>(0x06006b58) == 2) {
    if (G<int>(0x06006ba8) != 0) {
      f_06028270(0x002d2000, G<int>(0x060066ac) + 1);
      f_060192e8(P<undefined1>(0x0607f000), P<undefined1>(0x06006200), 0xa94);
      f_060192e8(P<undefined1>(0x06006200), P<undefined1>(0x06006c94), 0xa94);
      f_060192e8(P<undefined1>(0x06006c94), P<undefined1>(0x0607f000), 0xa94);
      f_060192e8(P<undefined1>(0x060461cc), P<undefined1>(0x002ff400), 0xbb4);
      G<uint>(0x06006b58) = 2;
      G<int>(0x06006ba8) = 1;
    }
  }
  else {
    f_0602805c(0x002d2000, G<uint>(0x06006228), G<uint>(0x06006224));
    f_06028232(0x002d2000, G<int>(0x060066ac) + 1);
    if (G<int>(0x060066ac) == 2) {
      f_060192e8(P<undefined1>(0x06006c94), P<undefined1>(0x06006200), 0xa94);
      f_060192e8(P<undefined1>(0x002ff400), P<undefined1>(0x060461cc), 0xbb4);
    }
  }
  G<uint>(0x06006b58) = G<uint>(0x06006b58) | 0x100;
}

// 0x0601c786: step the save access state at 0x06006b58 (2: poll 0x0602822a on the buffer at 0x2d2000 and reset the
// state when it is done; 1: start 0x06027fc8 on it), poll the second buffer at 0x2e8a00 in screen kind 2, then run
// 0x0601c678
void f_0601c786()
{
  if (G<int>(0x06006b58) == 2) {
    if ((int)f_0602822a(0x002d2000) < 1) {
      G<int>(0x06006b58) = 0;
      return;
    }
  }
  else if (G<int>(0x06006b58) == 1) {
    const undefined4 arg = (G<sbyte>(0x06004e39) == 2) ? 0x1d4c : 0x5a47;
    f_06027fc8(0x002d2000, 0x002d20e4, arg);
  }
  if (G<sbyte>(0x06004e39) == 2 && G<sbyte>(0x06004e62) != 0 && (int)f_0602822a(0x002e8a00) < 1) {
    G<undefined1>(0x06004e62) = 0;
  }
  f_0601c678();
}

// 0x0601c808: unless 0x06006948 is set, clear bit 8 of the state word at 0x06006b58 (r0 left at the rts: 0x958 when
// cleared, else the flag; no caller uses it)
int f_0601c808()
{
  int ret = G<int>(0x06006948);
  if (ret == 0) {
    ret = 0x958;
    G<uint>(0x06006b58) = G<uint>(0x06006b58) & 0xfffffeff;
  }
  return ret;
}

// 0x0601c860: save the 0x800 bytes of VDP2 colour RAM to 0x06073000 (four 0x200-byte steps), then copy the entry for the
// mode at 0x06006228 from 0x06075000 back (0x100 bytes in the colour RAM's second bank for modes 4, 5, 10 and 11, else
// 0x200 bytes at the entry's own offset); set the flag 0x060425c0 to 1
void f_0601c860()
{
  for (int off = 0; off < 0x800; off += 0x200) {
    f_060204ba(P<undefined4>(0x06073000 + off), P<undefined4>(0x25f00000 + off), 2);
  }
  const int mode = G<int>(0x06006228);
  const int entry = (int)G<sbyte>(0x060409f8 + (uint)mode) * 0x200;
  if (mode == 4 || mode == 5 || mode == 10 || mode == 0xb) {
    f_060204ba(P<undefined4>(0x25f00100), P<undefined4>(0x06075000 + entry), 1);
  }
  else {
    f_060204ba(P<undefined4>(0x25f00000 + entry), P<undefined4>(0x06075000 + entry), 2);
  }
  G<undefined1>(0x060425c0) = 1;
}

// 0x0601c90c: with param_1 zero, restore the colour RAM entry for the mode at 0x06006228 from 0x06073000 and clear the
// flag 0x060425c0; otherwise restore all 0x800 bytes from 0x06074000, then for modes 4, 5, 10 and 11 the 0x100-byte
// second bank from the mode's entry, and set the flag to 2
void f_0601c90c(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  if (param_1 == 0) {
    const int entry = (int)G<sbyte>(0x06040a04 + (uint)G<int>(0x06006228)) * 0x200;
    f_060204ba(P<undefined4>(0x25f00000 + entry), P<undefined4>(0x06073000 + entry), 2);
    G<undefined1>(0x060425c0) = 0;
  }
  else {
    for (int off = 0; off < 0x800; off += 0x200) {
      f_060204ba(P<undefined4>(0x25f00000 + off), P<undefined4>(0x06074000 + off), 2);
    }
    const int mode = G<int>(0x06006228);
    if (mode == 4 || mode == 5 || mode == 10 || mode == 0xb) {
      const int entry = (int)G<sbyte>(0x060409f8 + (uint)mode) * 0x200;
      f_060204ba(P<undefined4>(0x25f00100), P<undefined4>(0x06074000 + entry), 1);
    }
    G<undefined1>(0x060425c0) = 2;
  }
}

// 0x0601c9c6: in mode 5 with the flag at 0x060425c0 set, copy the saved colour RAM (0x06073000) back to VDP2 colour RAM,
// 0x800 bytes in four 0x200-byte steps
void f_0601c9c6()
{
  if (G<int>(0x06006204) != 5 || G<char>(0x060425c0) == 0) {
    return;
  }
  for (uint off = 0; (int)off < 0x800; off += 0x200) {
    f_060204ba(P<undefined4>(0x25f00000 + off), P<undefined4>(0x06073000 + off), 2);
  }
}

// 0x0601ca44: when the pending entry at 0x06006bea is 6 or more, pass it (less 6) to 0x0601bc7c; then clear it to -1
void f_0601ca44()
{
  if (G<sbyte>(0x06006bea) >= 6) {
    f_0601bc7c(G<sbyte>(0x06006bea) - 6);
  }
  G<sbyte>(0x06006bea) = -1;
}

// 0x0601ca68: set up the intro state: copy the value after the first word of the table at 0x0603d444, clear the
// fade values, scale the entry of table 0x0603c7d4 chosen by the low two bits of the player byte through 0x06018b08,
// save the colour RAM through 0x0601c860 and install handler 0x0601cae4
void f_0601ca68()
{
  G<undefined4>(0x060066b4) = G<undefined4>(G<uint>(0x0603d444) + 4);
  G<undefined4>(0x060066ac) = 0xffffffff;
  const uint player = (uint)G<undefined1>(0x06004e37 + (uint)(int)G<sbyte>(0x06004e5b)) & 3;
  const uint scaled = f_06018b08((int)(G<uint>(0x0603c7d4 + 4 * player) << 16), 0x000111eb);
  G<int>(0x06006698) = (int)(short)(scaled >> 16);
  G<undefined4>(0x060066a8) = 1;
  G<undefined4>(0x060066a0) = 0;
  G<undefined4>(0x06006664) = 0;
  G<undefined4>(0x0600666c) = 0;
  G<undefined4>(0x06006688) = 0;
  G<undefined4>(0x060066bc) = 0;
  G<undefined4>(0x06006bb8) = 0;
  f_06022f70(0, 0x20);
  f_0601c860();
  G<undefined4>(0x06006648) = 0;
  G<uint>(0x06006150) = 0x0601cae4;
}

// 0x0601cae4: count down 0x06006648; at zero run 0x0601c786 and 0x060224aa(0, 0), call the hook at 0x06071000 when
// the save state is 2 or the mode at 0x06006228 is 11 or more, set the timer to 30 and install handler 0x0601cb84
void f_0601cae4()
{
  if (G<int>(0x06006648) != 0) {
    G<int>(0x06006648) = G<int>(0x06006648) - 1;
    return;
  }
  G<undefined4>(0x0600677c) = 4;
  f_0601c786();
  f_060224aa(0, 0);
  if ((G<uint>(0x06006b58) & 0xff) == 2 || 10 < G<int>(0x06006228)) {
    CodeRef{G<uint>(0x06071000)}();
  }
  G<undefined4>(0x06006658) = 0;
  G<int>(0x06006648) = 0x1e;
  G<uint>(0x06006150) = 0x0601cb84;
}

// 0x0601cb84: phase 0: count 0x06006648 down; at 2 start the sound/effect set-up and the first 0x06023c9a call, at 0
// the second and set phase 1; phase 1: once 0x06006590 is non-zero run 0x06037a70, and at 2 install handler 0x0601cc78
void f_0601cb84()
{
  if (G<int>(0x06006658) != 0) {
    f_0602ed06(0);
    if (G<int>(0x06006590) != 0) {
      G<undefined4>(0x06042630) = 1;
      f_06037a70(0);
      if (G<int>(0x06006590) == 2) {
        G<undefined4>(0x0600677c) = 0;
        f_06022a58();
        f_06022b1a();
        G<uint>(0x06006150) = 0x0601cc78;
      }
    }
    return;
  }
  if (G<int>(0x06006648) != 0) {
    G<int>(0x06006648) = G<int>(0x06006648) - 1;
  }
  if (G<int>(0x06006648) == 2) {
    f_060254fe(0x22);
    extras::race_music_none();
    G<undefined4>(0x0600677c) = 3;
    f_06037bdc(0);
    f_0602ec7e();
    f_06022e74(0);
    f_06023c9a(0, 1, 0);
    return;
  }
  if (G<int>(0x06006648) == 0) {
    f_06023c9a(0, 1, 1);
    f_06021e2c(0);
    G<int>(0x06006658) = 1;
  }
}

// 0x0601cc78: advance the qualifying clock at 0x06006664 by 0x7ff a tick; while the object at 0x060464cc is below 0x148 wait
// for the counter at 0x06006698 and then install handler 0x0601d090, otherwise run the hook at 0x0607700c for kind
// 11, start 0x06021f38/0x060220e0 and install handler 0x0601ce54; then run 0x0602ed06 and 0x06037a70
void f_0601cc78()
{
  G<int>(0x06006664) = G<int>(0x06006664) + rate::half(0x7ff);
  G<int>(0x0600666c) = G<int>(0x06006664);
  if (G<short>(G<uint>(0x060464cc) + 0x5a) < 0x148) {
    if (!rate::full()) return;
    const int count = G<int>(0x06006698);
    G<int>(0x06006698) = count - 1;
    if (count < 0) {
      G<int>(0x06006740) = 0x23280000;
      G<undefined4>(0x06006660) = 0;
      G<undefined4>(0x06006658) = 0;
      G<uint>(0x06006150) = 0x0601d090;
    }
  }
  else {
    if (G<sbyte>(G<uint>(0x06046c8c) + 0x4c) == 0xb) {
      CodeRef{G<uint>(0x0607700c)}(0, G<uint>(0x06046c8c));
    }
    G<int>(0x0600666c) = f_06021f38(Ptr<undefined4>(G<uint>(0x06046c8c)), G<int>(0x06006664), 0x1c);
    G<int>(0x06006740) = G<int>(0x0600666c);
    f_060220e0(G<int>(0x0600666c));
    G<undefined4>(0x06006660) = 0;
    G<undefined4>(0x06006658) = 0;
    G<uint>(0x06006150) = 0x0601ce54;
  }
  if (rate::full()) {
    f_0602ed06(0);
    f_06037a70(0);
  }
}

// 0x0601cd2c: start slot param_1: mark it active, reset its 24-byte record at 0x0600654c, store the value returned by
// the routine at 0x060d01e4 for param_2 and param_3, copy the entry from 0x060066bc, and raise the flags at
// 0x06006648 and 0x06006658
void f_0601cd2c(int param_1, undefined4 param_2, undefined4 param_3)
{
  G<undefined4>(0x0600677c + 4 * (uint)param_1) = 1;
  const uint rec = 0x0600654c + (uint)(int)(sbyte)(param_1 * 0x18);
  G<undefined4>(rec + 12) = 0;
  G<undefined4>(rec + 8) = CodeRef{G<uint>(0x060d01e4)}(param_2);
  G<undefined4>(rec + 4) = param_3;
  G<undefined4>(rec) = G<undefined4>(0x060066bc + 4 * (uint)param_1);
  G<undefined4>(0x06006648) = 0x5a;
  G<undefined4>(0x06006658 + 4 * (uint)param_1) = 1;
}

// 0x0601cdfc: start slot param_1 with fixed values (state at 0x06006514/0x06006518, timer 0x5a) and call 0x060254ba
void f_0601cdfc(int param_1)
{
  G<undefined4>(0x0600677c + 4 * (uint)param_1) = 1;
  G<undefined4>(0x06006540) = 0;
  G<undefined4>(0x06006518) = 0xfffffffe;
  G<undefined4>(0x06006514) = 2;
  G<undefined4>(0x0600651c + 4 * (uint)param_1) = 0;
  G<undefined4>(0x0600653c) = 0;
  G<undefined4>(0x06006648) = 0x5a;
  f_060254ba(0x21, 0x20);
  G<undefined4>(0x06006658 + 4 * (uint)param_1) = 1;
}

// 0x0601ce54: clear 0x06042630; while the phase at 0x06006658 is 0 run 0x0601c808 and start slot 0 with the value at
// 0x0600666c; run 0x0602e17e(0) and count 0x06006648 down; when it goes below zero set 0x0600677c to 4 and install
// handler 0x0601cea2
void f_0601ce54()
{
  G<undefined4>(0x06042630) = 0;
  if (G<int>(0x06006658) == 0) {
    f_0601c808();
    f_0601cd2c(0, G<undefined4>(0x0600666c), 0xffffffff);
  }
  f_0602e17e(0);
  const int count = G<int>(0x06006648);
  G<int>(0x06006648) = count - 1;
  if (count < 0) {
    G<undefined4>(0x0600677c) = 4;
    G<int>(0x06006658) = 0;
    G<uint>(0x06006150) = 0x0601cea2;
  }
}

// 0x0601cea2: phase 0 loads the screen (0x06023c9a, the colour RAM restore, 0x060200c0 into 0x06088000, clears the
// counters) and enters phase 1; phase 1 runs the loaded screen's handler at 0x06088000 and, by the stage in
// 0x0600640c (0: wait 150 fields; 1: when the timer is out and the pad state allows, run 0x06026314 and advance;
// 2: when 0x06006404 is 2 count down and, below zero, pick the table 0x0603d474 record, start 0x060254ba and install
// handler 0x0601d0e2). r0 at the rts is only a scratch offset, so it returns nothing
void f_0601cea2()
{
  // The overlay advances the standings and handles input once per tick. The pit scene owns both fields.
  if (!rate::full()) {
    if (G<int>(0x06006658) != 0) {
      f_06026760();
      f_06031d2e();
    }
    return;
  }
  if (G<int>(0x06006658) == 0) {
    f_06023c9a(0, 0, 1);
    f_0601c90c(G<undefined4>(0x060066c4), 0, 0, 0);
    f_06032ca4(G<int>(0x06006228));
    f_06032cd2();
    f_06020486(0x20);
    f_060200c0(0x0603d7a8, 0x06088000);
    G<undefined4>(0x0600684c) = 0;
    G<undefined4>(0x060063fc) = 0;
    G<uint>(0x06006338) = (uint)G<byte>(0x06004e3e);
    G<undefined4>(0x06006330) = 0;
    G<uint>(0x0600640c) = 0;
    G<int>(0x06006648) = 0;
    G<undefined4>(0x06006660) = 1;
    f_0602fbca(0);
    G<int>(0x06006658) = 1;
    return;
  }
  f_06026760();
  CodeRef{G<uint>(0x06088000)}();
  f_06031d2e();
  const uint stage = G<uint>(0x0600640c);
  if (stage == 0) {
    G<int>(0x06006648) = 0x96;
  }
  else if (stage == 1) {
    if (G<int>(0x06006648) == 0) {
      G<undefined1>(0x0600672a) = 9;
      if (G<int>(0x06006948) == 0 || G<byte>(0x06006752) == 9) {
        f_06026314();
        G<uint>(0x0600640c) = G<uint>(0x0600640c) + 1;
        G<int>(0x06006648) = 0;
        G<undefined4>(0x06006660) = 0;
      }
    }
    else {
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
    }
  }
  else if (stage == 2 && G<uint>(0x06006404) == 2) {
    const int count = G<int>(0x06006648);
    G<int>(0x06006648) = count - 1;
    if (count < 0) {
      G<uint>(0x06006408) = G<uint>(0x06006408) & 7;
      G<uint>(0x060425bc) = 0x0603d474 + (uint)(int)(sbyte)(((sbyte)G<uint>(0x06006408) - 1) * 20);
      f_060254ba(0x1e, 0);
      G<int>(0x06006658) = 0;
      G<uint>(0x06006150) = 0x0601d0e2;
      f_0603af04(0xff00, 0);
    }
  }
}

}  // namespace spe::game
