// Ported from the decompiled main program (docs/porting.md): functions at 0x06033000-0x06033FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0603307c: smooth a slot's value: the part of param_1 above 0x3333 (scaled by the word at +0x10 of the table
// at 0x060471ec, >> 2) plus param_1 scaled by +0x40 / +0x48, minus the previous value's drop (entry
// param_3 of the list at param_2) scaled by +0x44 / +0x4c (entries 0-1 / 2-3); the result, floored at 0, is
// stored in 0x06046d10[param_3], param_1 (capped at 0x3333) in the list; returns the result
int f_0603307c(int param_1, int param_2, int param_3)
{
  const uint t = G<uint>(0x060471ec);
  int over = 0;
  if (param_1 > 0x3333) {
    over = (int)f_06018b08(param_1 - 0x3333, G<int>(t + 0x10) >> 2);
    param_1 = 0x3333;
  }
  // (the load's drop since the last step is the damper's rate: per tick at 60, game/rate.h)
  const int drop = rate::twice(G<int>(param_2 + param_3 * 4) - param_1);
  int base;
  int off;
  if (param_3 < 2) {
    base = (int)f_06018b08(param_1, G<int>(G<uint>(0x060471ec) + 0x40));
    off = 0x44;
  } else {
    base = (int)f_06018b08(param_1, G<int>(G<uint>(0x060471ec) + 0x48));
    off = 0x4c;
  }
  int result = over + base - (int)f_06018b08(drop, G<int>(G<uint>(0x060471ec) + off));
  if (result < 0) {
    result = 0;
  }
  G<int>(0x06046d10 + param_3 * 4) = result;
  G<int>(param_2 + param_3 * 4) = param_1;
  return result;
}

// 0x06033118: *param_2 = param_3 scaled by the result of service 0x060d009c on param_1 less the word at +0xc of
// the table at 0x060471ec (added when param_1 is negative)
void f_06033118(int param_1, Ptr<undefined4> param_2, undefined4 param_3)
{
  const int d = G<int>(G<uint>(0x060471ec) + 0xc);
  const int v = (int)CodeRef{G<uint>(0x060d009c)}(param_1 - (param_1 < 0 ? -d : d));
  param_2[0] = f_06018b08((int)param_3, v);
}

// 0x06033170: for a channel (param_1 * 12 as a signed byte): average the 3-word value at 0x060cdc80 with the
// 3 words at +0x40 of the table at 0x060471e8, and store the average in both
void f_06033170(char param_1)
{
  const int off = (int)(char)(param_1 * 12);
  for (int i = 0; i < 3; i++) {
    const uint slot = G<uint>(0x060471e8) + 0x40 + off + i * 4;
    // (an easing filter of share 1/2 a tick: the kept value moves half way to the new one; game/rate.h)
    const int avg = rate::halves() ? G<int>(slot) + rate::ease(0x8000, G<int>(0x060cdc80 + i * 4) - G<int>(slot))
                                   : (G<int>(slot) + G<int>(0x060cdc80 + i * 4)) >> 1;
    G<int>(0x060cdc80 + i * 4) = avg;
    G<int>(slot) = avg;
  }
}

// 0x060331fc: contact of wheel param_2 of the car param_1: read its three points, ask the hooks for the contact
// (depth, flags, extra word), and from the depth build the push on the wheel (rows 0x50+ of 0x060cd800), the spin
// pushes (+0xd8 / +0xdc, wheels 0-1 only) and the smoothed value; no contact (or flagged) clears them.
// Returns the contact flag nibble (bits 16-19 of the flags)
uint f_060331fc(int param_1, int param_2)
{
  SatStack frame;
  Ptr<int> st = frame.alloc<int>(6);  // 0: result, 4: depth, 8: flags, 16: spin push, 20: extra, 24: hook value
  const uint depthAddr = st.addr + 4;
  const uint flagsAddr = st.addr + 8;
  const uint extraAddr = st.addr + 20;

  int row = (param_2 + 0x3a) * 0xc;
  G<uint>(0x060cdb6c) = G<uint>(0x060cd800 + row);
  G<uint>(0x060cdb70) = G<uint>(0x060cd804 + row);
  G<uint>(0x060cdb74) = G<uint>(0x060cd808 + row);
  row = (param_2 + 0x43) * 0xc;
  G<uint>(0x060cdb60) = G<uint>(0x060cd800 + row);
  G<uint>(0x060cdb64) = G<uint>(0x060cd804 + row);
  G<uint>(0x060cdb68) = G<uint>(0x060cd808 + row);
  row = (param_2 + 0x4b) * 0xc;
  G<uint>(0x060cdb78) = G<uint>(0x060cd800 + row);
  G<uint>(0x060cdb7c) = G<uint>(0x060cd804 + row);
  G<uint>(0x060cdb80) = G<uint>(0x060cd808 + row);
  CodeRef{G<uint>(0x060d01c8)}(0x49, 0x5a, 0x60, 0x61);
  CodeRef{G<uint>(0x060d01d0)}(0x61, depthAddr, flagsAddr, extraAddr);
  const int depth = G<int>(depthAddr);
  const uint flags = G<uint>(flagsAddr);
  const uint nibble = flags >> 0x10 & 0xf;
  const uint out = 0x060cd800 + (param_2 + 0x50) * 0xc;  // the wheel's push row
  const int off8 = param_2 << 3;

  if ((flags & 0x80008000) == 0) {
    G<uint>(param_1 + 0x8c) = G<uint>(extraAddr);
    G<int>(G<uint>(0x060471d8) + param_2 * 4) = depth + G<int>(0x060cdb70);
    if (0 < depth) {
      f_06033170((char)param_2);
      const uint sm = f_0603307c(depth, param_1 + 100, param_2);
      G<uint>(out) = f_06018b08(G<int>(0x060cdc80), (int)sm);
      G<uint>(out + 4) = f_06018b08(G<int>(0x060cdc84), (int)sm);
      G<uint>(out + 8) = f_06018b08(G<int>(0x060cdc88), (int)sm);
      if (G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) == 2) {
        return nibble;
      }
      f_06018d02(Ptr<int>(0x060cdbfc), Ptr<uint>(0x060cdc80), Ptr<uint>(0x060cdb78));
      f_06018d02(Ptr<int>(0x060cdc08), Ptr<uint>(0x060cdbfc), Ptr<uint>(0x060cdc80));
      CodeRef{G<uint>(0x060d015c)}(4, 0x60, 0x48);
      G<int>(0x060cdb60) = G<int>(0x060cdb60) - G<int>(0x060cd830);
      G<int>(0x060cdb64) = G<int>(0x060cdb64) - G<int>(0x060cd834);
      G<int>(0x060cdb68) = G<int>(0x060cdb68) - G<int>(0x060cd838);
      const uint hookValue = CodeRef{G<uint>(0x060d0150)}(4, 0x48);
      const uint pushA = f_06018c22(Ptr<uint>(0x060cdbfc), Ptr<uint>(0x060cdb60));
      const uint pushB = f_06018c22(Ptr<uint>(0x060cdc08), Ptr<uint>(0x060cdb60));
      st[4] = (int)pushA;
      if (param_2 < 2) {
        const uint hook = G<uint>(0x060d00b8);
        const uint dot = f_06018c22(Ptr<uint>(0x060cdbfc), Ptr<uint>(0x060cd830));
        const uint scaled = CodeRef{hook}(dot);
        f_06033118((int)scaled, Ptr<undefined4>(st.addr + 16), hookValue);
      }
      G<uint>(param_1 + off8 + 0xdc) = pushB;
      G<uint>(param_1 + 0xd8 + off8) = (uint)st[4];
      return nibble;
    }
    G<uint>(0x060415ec) = f_06018b08(depth, 0x59b10);
    G<uint>(out) = G<uint>(0x060415e8);
    G<uint>(out + 4) = G<uint>(0x060415ec);
    G<uint>(out + 8) = G<uint>(0x060415f0);
  } else {
    G<uint>(out) = 0;
    G<uint>(out + 4) = 0;
    G<uint>(out + 8) = 0;
  }
  G<uint>(param_1 + 100 + param_2 * 4) = 0;
  G<uint>(param_1 + 0xd8 + off8) = 0;
  G<uint>(param_1 + off8 + 0xdc) = 0;
  G<uint>(0x06046d10 + param_2 * 4) = 0;
  return nibble;
}

// 0x06033480: run the contact of wheel 0 and wheels 1-3 of the car param_1; the +0x90 half word takes the low 12
// bits of +0x8e, and the +0xc flags collect each wheel's nibble shifted left by 8 per wheel
void f_06033480(int param_1)
{
  uint flags = f_060331fc(param_1, 0);
  G<ushort>(param_1 + 0x90) = G<ushort>(param_1 + 0x8e) & 0xfff;
  for (int wheel = 1; wheel < 4; wheel++) {
    flags |= f_0601903c(f_060331fc(param_1, wheel), wheel * 8);
  }
  G<uint>(param_1 + 0xc) = flags;
}

// 0x060334ce: set the HUD/view option bytes of the table at 0x060471e8 (+0x28..+0x2b, +0x1d) and 0x06046d80
// from the game mode byte (0x06004e39), the settings bytes, the scene (param_1, param_2) and a state value
void f_060334ce(int param_1, int param_2)
{
  const int mode = (int)G<byte>(0x06004e39);
  if (mode == 4 || mode == 5 || mode == 6) {
    const uint s = G<uint>(0x060471e8);
    G<byte>(s + 0x2b) = 1;
    G<byte>(s + 0x28) = 1;
    G<byte>(s + 0x29) = 0;
    G<byte>(0x06046d80) = 0;
    G<byte>(s + 0x2a) = mode == 4 ? 0 : 1;
    return;
  }
  const int state = f_06026a42();
  uint s = G<uint>(0x060471e8);
  if (mode == 4 || G<int>(0x06006948) == 1) {
    G<byte>(s + 0x2a) = 0;
  } else if (G<int>(0x060066c4) == 0 || (state != 5 && state != 7 && state != 8)) {
    G<byte>(s + 0x2a) = 1;
  } else {
    G<byte>(s + 0x2a) = 0;
  }
  s = G<uint>(0x060471e8);
  if (param_1 == 0) {
    G<byte>(s + 0x2b) = 1;
  } else if (mode == 1 || mode == 8) {
    G<byte>(s + 0x2b) = 1;
  } else {
    G<byte>(s + 0x2b) = 0;
  }
  if ((param_1 == 0 || G<int>(0x06006948) == 1) && G<int>(0x06006ba8) == 0) {
    G<byte>(s + 0x28) = 1;
  } else {
    G<byte>(s + 0x28) = 0;
  }
  if (G<byte>(0x06004e5b) == 1) {
    if (G<byte>(0x06004e64) == 1) {
      G<byte>(s + 0x29) = (param_1 == 0 || G<int>(0x06006948) == 1) ? 1 : 0;
    } else {
      G<byte>(s + 0x29) = 0;
    }
    G<byte>(0x06046d80) = 0;
    if (mode == 0 || mode == 3 || mode == 7) {
      if (G<byte>(0x06004e63) == 1) {
        G<byte>(0x06046d80) = 1;
      }
    } else if (mode == 1 || mode == 8) {
      if (G<byte>(0x06004e5e) == 1) {
        G<byte>(0x06046d80) = 1;
      }
    }
  }
  G<byte>(s + 0x1d) = (param_2 == 6 || param_2 == 2 || param_2 == 3 || param_2 == 0xb) ? 1 : 0;
}

// 0x060336a4: how far the race counter (halfword at *0x06006b60 + 0x5a) is past param_1's start, capped at 0x23
// and scaled to 0..1.0 (16.16), passed to service 0x060d0094; returns its result
undefined4 f_060336a4(int param_1)
{
  const int d = (int)G<short>(G<uint>(0x06006b60) + 0x5a) - (int)G<short>(param_1 + 2);
  const int c = d > 0x23 ? 0x23 : d;
  int v;
  if ((int)f_06018b08(c << 16, 0x1b7) > 0x10000) {
    v = 0x10000;
  } else {
    v = (int)f_06018b08(c << 16, 0x1b7);
  }
  if (v < 0) {
    v = 0;
  }
  return CodeRef{G<uint>(0x060d0094)}(v);
}

// 0x06033718: set up the car object param_1 (type byte +4, player byte +7, model byte +9) for a race: the player
// record (0x06038610 with param_2), the view options (0x060334ce), the car data (0x06038b6a with param_3 and the table
// at 0x060471ec), then clear its motion and slot words, load its two scale words from the table (0x06018ba8), clear
// the two work tables at 0x060471d8 and 0x060471e8 and the wheel rows at 0x060cd800 of its slot, and give the
// network-linked types their hook (type 12: 0x06077010, type 11: 0x06077004)
void f_06033718(int param_1, undefined4 param_2, undefined4 param_3)
{
  const int player = (int)G<byte>(param_1 + 7);
  f_06038610(player, (int)param_2);
  f_06038666(player);
  f_060334ce(player, (int)G<byte>(param_1 + 4));
  f_06036c4a();
  f_06038b6a(Ptr<byte>((uint)(param_1 + 4)), G<uint>(0x060471ec), (int)param_3);
  f_06034100();
  f_06035c7e(param_1, G<byte>(param_1 + 9));
  G<int>(param_1 + 0x3c) = 0;
  G<int>(param_1 + 0x38) = 0;
  G<int>(param_1 + 0x34) = 0;
  G<int>(param_1 + 0x24) = 0;
  G<int>(param_1 + 0x20) = 0;
  G<int>(param_1 + 0x1c) = 0;
  G<int>(param_1 + 0x48) = 0;
  G<int>(param_1 + 0x44) = 0;
  G<int>(param_1 + 0x40) = 0;
  for (int i = 0; i < 4; ++i) {
    G<int>(param_1 + 0xd8 + i * 8) = 0;
    G<int>(param_1 + 0xdc + i * 8) = 0;
  }
  G<int>(G<uint>(0x060471d8) + 0x2c) = f_06018ba8(0x10000, G<int>(G<uint>(0x060471ec) + 0x10));
  G<int>(param_1 + 0x54) = f_06018ba8(0x10000, G<int>(G<uint>(0x060471ec) + 0x14));
  G<int>(param_1 + 0x50) = 0x20;
  G<int>(param_1 + 0x58) = 0x41;
  G<int>(param_1 + 0x70) = 0x3333;
  G<int>(param_1 + 0x6c) = 0x3333;
  G<int>(param_1 + 0x68) = 0x3333;
  G<int>(param_1 + 100) = 0x3333;
  G<int>(param_1 + 0x5c) = f_06036c7a();
  G<int>(param_1 + 0x74) = 0;
  G<int>(param_1 + 0x84) = 0;
  G<int>(param_1 + 0x80) = 0;
  G<int>(param_1 + 0x88) = 0;
  G<int>(param_1 + 0x8c) = 0;
  G<short>(param_1 + 0x92) = 0;
  G<short>(param_1 + 0x90) = 0;
  const uint table = G<uint>(0x060471d8);
  G<int>(table + 0xc) = 0;
  G<int>(table + 8) = 0;
  G<int>(table + 4) = 0;
  G<int>(table) = 0;
  const uint state = G<uint>(0x060471e8);
  G<int>(state + 0x88) = 0;
  G<int>(state + 0x84) = 0;
  G<int>(state + 0x80) = 0;
  G<int>(state + 0x7c) = 0;
  for (int i = 0; i < 4; ++i) {
    const uint entry = G<uint>(0x060471e8) + 0x40 + i * 12;
    G<int>(entry) = 0;
    G<int>(entry + 4) = 0x10000;
    G<int>(entry + 8) = 0;
  }
  G<int>(G<uint>(0x060471d8) + 0x10) = 0;
  G<int>(G<uint>(0x060471d8) + 0x28) = 0;
  f_06032fa6(Ptr<undefined4>((uint)param_1));
  uint row = 0x060cd800 + (G<int>(G<uint>(0x060471e8) + 0x20) * 6 + 0xd) * 0xc;
  G<int>(row) = 0;
  G<int>(row + 4) = 0;
  G<int>(row + 8) = 0;
  row = 0x060cd800 + (G<int>(G<uint>(0x060471e8) + 0x20) * 6 + 0xe) * 0xc;
  G<int>(row) = 0;
  G<int>(row + 4) = 0;
  G<int>(row + 8) = 0;
  f_06034b44();
  G<int>(G<uint>(0x060471e8) + 0x38) = 0;
  G<int>(G<uint>(0x060471e8) + 0x3c) = 0;
  G<int>(G<uint>(0x060471e8) + 0x30) = 0x10000;
  G<int>(G<uint>(0x060471e8) + 0x34) = 0x10000;
  G<undefined4>(0x06046d84) = 0;
  if (G<int>(0x06006948) == 1) {
    G<uint>(G<uint>(0x060471e8) + 0x10) = G<byte>(0x060415b4 + G<byte>(param_1 + 7));
  }
  else {
    G<int>(G<uint>(0x060471e8) + 0x10) = 0x1d;
  }
  if (G<char>(param_1 + 4) == '\f') {
    CodeRef{G<uint>(0x06077010)}(G<byte>(param_1 + 7), param_1, 0);
  }
  else if (G<char>(param_1 + 4) == '\v') {
    CodeRef{G<uint>(0x06077004)}(param_1);
  }
  f_06038bf8();
}

// 0x06033948: per-field physics step of the car object param_1 (type byte +4: 12 goes to the 0x06077014 hook): damp
// its speeds, run the drive/steer/suspension steps, integrate the velocity (0x060cdc50..) and spin (0x060cdc44..) into
// the position (0x060cdc14..) and angles (0x060cdc2c..) and store them back into the object; r0 is a leftover
void f_06033948(Ptr<int> param_1)
{
  int obj = (int)param_1.addr;
  if (G<byte>(obj + 4) == 0xc) {
    CodeRef{G<uint>(0x06077014)}(G<byte>(obj + 7), obj);
    return;
  }
  auto state = [] { return G<int>(G<int>(G<int>(0x060471e8) + 0x24)); };
  uint tune = G<uint>(0x060471ec);
  f_06038666(G<byte>(obj + 7));
  if (G<char>(0x06046d80) == 1 && 1 < G<int>(0x06006b5c)) {
    G<int>(0x06046d84) = (int)f_060336a4(*param_1 + 0x58);
  }
  else {
    G<int>(0x06046d84) = 0;
  }
  int draft = 0;  // slipstream from the car ahead
  if (!(G<int>(0x06006b5c) < 2 || G<char>(0x06004e39) == 2)) {
    draft = (int)f_060349fa(Ptr<int>(*param_1)).addr;
  }
  if (state() == 0) {
    param_1[0x1d] = f_06036c7a();
  }
  // damp the z and x angles (+0x30, +0x28) while they and their rates (+0x48, +0x40) point the same way.
  // (60 Hz, game/rate.h: the damping, the gravity and the integrations below take half their per-tick increment a
  // step, the per-tick factors their square root; the contact and wheel predictions stay a whole tick ahead)
  if ((param_1[0x12] < 0) == (param_1[0xc] < 0)) {
    int sq = (int)f_06018b08(param_1[0xc], param_1[0xc]);
    if (param_1[0xc] < 0) {
      sq = -sq;
    }
    param_1[0xc] = param_1[0xc] - rate::half((int)f_06018b08(0x1cccc, sq));
  }
  if ((param_1[0x10] < 0) == (param_1[10] < 0)) {
    int sq = (int)f_06018b08(param_1[10], param_1[10]);
    if (param_1[10] < 0) {
      sq = -sq;
    }
    param_1[10] = param_1[10] - rate::half((int)f_06018b08(0x1cccc, sq));
  }
  param_1[8] = param_1[8] - rate::half(0x2de);
  f_060189f4(obj);
  f_06032cf8();
  f_06035fca(obj);
  if (G<char>(0x06004e39) != 2) {
    f_0603410e(G<uint>(G<int>(0x060471d8) + 0x2c));
  }
  f_060346e4(G<uint>(tune + 0x14), G<uint>(tune + 0x10));
  G<uint>(G<int>(0x060471d8) + 0x18) = f_06018b08(param_1[0x19] - param_1[0x1a], 0x50000);
  G<uint>(G<int>(0x060471d8) + 0x1c) =
      f_06018b08(param_1[0x19] + param_1[0x1a] - param_1[0x1b] - param_1[0x1c], 0x50000);
  CodeRef{G<uint>(0x060d00c8)}();
  f_06032d5c(param_1[0x1d]);
  param_1[0x22] = (int)f_06018c22(Ptr<uint>(0x060cdc44), Ptr<uint>(0x060cdb9c));
  if (param_1[0x22] < 0x5ed1) {
    G<int>(G<int>(0x060471d8) + 0x14) = 0;
  }
  else {
    CodeRef{G<uint>(0x060d0150)}(5, 0x5b);
    f_06018d02(P<int>(0x060cd83c), P<uint>(0x060cd83c), P<uint>(0x060cdb9c));
    G<int>(G<int>(0x060471d8) + 0x14) = G<int>(0x060cd840);
  }
  f_06033480(obj);
  f_06032eec(obj + 0x19 * 4);
  if (state() != 4 && state() != 2 && G<int>(0x06006660) == 0) {
    f_06037e9a(obj);
  }
  G<uint>(0x060cdc68) = f_06018b08(G<int>(0x060cdc68), G<int>(G<int>(0x060471d8) + 0x2c));
  G<uint>(0x060cdc6c) = f_06018b08(G<int>(0x060cdc6c), G<int>(G<int>(0x060471d8) + 0x2c));
  G<uint>(0x060cdc70) = f_06018b08(G<int>(0x060cdc70), G<int>(G<int>(0x060471d8) + 0x2c));
  G<int>(0x060cdc44) = G<int>(0x060cdc44) + rate::half(G<int>(0x060cdc68));  // (velocity += the wheels' push)
  G<int>(0x060cdc48) = G<int>(0x060cdc48) + rate::half(G<int>(0x060cdc6c));
  G<int>(0x060cdc4c) = G<int>(0x060cdc4c) + rate::half(G<int>(0x060cdc70));
  G<uint>(0x060cdc5c) = f_06018b08(G<int>(0x060cdc5c), G<int>(0x060cdaac));
  G<uint>(0x060cdc60) = f_06018b08(G<int>(0x060cdc60), G<int>(0x060cdab0));
  G<uint>(0x060cdc64) = f_06018b08(G<int>(0x060cdc64), G<int>(0x060cdab4));
  G<int>(0x060cdc50) = G<int>(0x060cdc50) + rate::half(G<int>(0x060cdc5c));  // (angle rates += the torques)
  G<int>(0x060cdc54) = G<int>(0x060cdc54) + rate::half(G<int>(0x060cdc60));
  G<int>(0x060cdc58) = G<int>(0x060cdc58) + rate::half(G<int>(0x060cdc64));
  if (1 < state() || G<int>(0x06006660) != 0) {
    G<int>(0x060cdc44) = 0;
    G<int>(0x060cdc4c) = 0;
  }
  G<uint>(0x060415f4) = f_06018b08(G<int>(G<int>(0x060471d8) + 0x1c), G<int>(tune + 4));
  G<uint>(0x060415fc) = f_06018b08(G<int>(G<int>(0x060471d8) + 0x18), G<int>(tune + 8));
  G<int>(0x060cd830) = G<int>(0x060415f4);
  G<int>(0x060cd834) = G<int>(0x060415f8);
  G<int>(0x060cd838) = G<int>(0x060415fc);
  G<uint>(0x060cdc5c) = f_06018b08(G<int>(0x060415f4), G<int>(0x060cdaac));
  G<uint>(0x060cdc60) = f_06018b08(G<int>(0x060cd834), G<int>(0x060cdab0));
  G<uint>(0x060cdc64) = f_06018b08(G<int>(0x060cd838), G<int>(0x060cdab4));
  G<int>(0x060cdc50) = G<int>(0x060cdc50) + rate::half(G<int>(0x060cdc5c));
  G<int>(0x060cdc54) = G<int>(0x060cdc54) + rate::half(G<int>(0x060cdc60));
  G<int>(0x060cdc58) = G<int>(0x060cdc58) + rate::half(G<int>(0x060cdc64));
  if (state() == 1) {
    CodeRef{G<uint>(0x060d00d0)}();
    CodeRef{G<uint>(0x060d00ec)}(param_1[0xb]);
    CodeRef{G<uint>(0x060d018c)}(4, 0x0603f3c0);
    f_06018d02(P<int>(0x060cd830), P<uint>(0x060cd830), P<uint>(0x060cd824));
    int lift = (int)f_06018b08(0x28f, (int)f_06018b08(G<int>(0x060cd834), param_1[0x22]));
    G<uint>(0x060cdc50) = rate::scale(0xa3d7, G<int>(0x060cdc50));
    G<uint>(0x060cdc54) = rate::scale(0xa3d7, G<int>(0x060cdc54));
    int vz = rate::scale(0xa3d7, G<int>(0x060cdc58));
    G<int>(0x060cdc50) = G<int>(0x060cdc50) + rate::half(G<int>(0x06041600));
    G<int>(0x060cdc54) = G<int>(0x060cdc54) + rate::half(lift);
    G<int>(0x060cdc58) = vz + rate::half(G<int>(0x06041608));
    G<int>(0x06041604) = lift;
    G<uint>(0x060cdc44) = rate::scale(0xfae7, G<int>(0x060cdc44));
    G<uint>(0x060cdc48) = rate::scale(0xfae7, G<int>(0x060cdc48));
    G<uint>(0x060cdc4c) = rate::scale(0xfae7, G<int>(0x060cdc4c));
  }
  int vz = G<int>(0x060cdc58);
  int vy = G<int>(0x060cdc54);
  int vx = G<int>(0x060cdc50);
  int prev_h = G<int>(G<int>(0x060471d8) + 0x10);
  int cur_h = G<int>(G<int>(0x060471d8) + 0x14);
  int k = (int)f_06018b08(G<int>(tune + 0x1c), 0x10000 + G<int>(0x06046d84));
  int dh = (int)f_06018b08(k, cur_h - prev_h);
  G<int>(G<int>(0x060471d8) + 0x10) = G<int>(G<int>(0x060471d8) + 0x14);
  // (dh, the change of the slip term +0x14 since the last step, takes a smaller share each half step by itself)
  G<uint>(0x060cdc54) = rate::scale(G<int>(tune + 0x18), vy - dh);
  G<int>(0x060cdc50) = vx;
  G<int>(0x060cdc58) = vz;
  CodeRef{G<uint>(0x060d016c)}(0x5c, 0x5c, 0x147a);
  CodeRef{G<uint>(0x060d016c)}(4, 0x5c, 0x1999);
  G<int>(0x060cdc54) = G<int>(0x060cd834);
  int grip = G<int>(tune) - G<int>(G<int>(0x060471e8) + 0x38);
  if (G<int>(G<int>(0x060471e8) + 0x2c) != 0) {
    grip = grip - 0x83;
  }
  int spin = (int)f_06018b08(draft, 0x10000 - grip) + grip;
  if (0x10000 < spin) {
    spin = 0x10000;
  }
  if (0 < G<int>(0x06046d84)) {
    spin = spin + (int)f_06018b08(G<int>(0x06046d84), 0x10000 - spin);
  }
  G<uint>(0x060cdc44) = rate::scale_now(spin, G<int>(0x060cdc44));  // (the velocity's grip/drag factor)
  G<uint>(0x060cdc48) = rate::scale_now(spin, G<int>(0x060cdc48));
  G<uint>(0x060cdc4c) = rate::scale_now(spin, G<int>(0x060cdc4c));
  if (state() == 0 && rate::full()) {  // (the bump sound's count: 30 Hz bookkeeping)
    f_06034b4e();
  }
  CodeRef{G<uint>(0x060d00cc)}();
  G<int>(0x060cdc14) = G<int>(0x060cdc14) + rate::half(G<int>(0x060cdc50));  // (angles += their rates)
  G<int>(0x060cdc18) = G<int>(0x060cdc18) + rate::half(G<int>(0x060cdc54));
  G<int>(0x060cdc1c) = G<int>(0x060cdc1c) + rate::half(G<int>(0x060cdc58));
  CodeRef{G<uint>(0x060d0160)}(0x57, 0x57);  // in place (r4 = r5)
  G<int>(0x060cdc2c) = G<int>(0x060cdc2c) + rate::half(G<int>(0x060cdc44));  // (position += velocity)
  G<int>(0x060cdc30) = G<int>(0x060cdc30) + rate::half(G<int>(0x060cdc48));
  G<int>(0x060cdc34) = G<int>(0x060cdc34) + rate::half(G<int>(0x060cdc4c));
  if (state() == 4) {
    G<int>(0x060cdc50) = 0;
    G<int>(0x060cdc54) = 0;
    G<int>(0x060cdc58) = 0;
  }
  param_1[4] = G<int>(0x060cdc2c);
  param_1[5] = G<int>(0x060cdc30);
  param_1[6] = G<int>(0x060cdc34);
  param_1[10] = G<int>(0x060cdc14);
  param_1[0xb] = G<int>(0x060cdc18);
  param_1[0xc] = G<int>(0x060cdc1c);
  param_1[7] = G<int>(0x060cdc44);
  param_1[8] = G<int>(0x060cdc48);
  param_1[9] = G<int>(0x060cdc4c);
  param_1[0x10] = G<int>(0x060cdc50);
  param_1[0x11] = G<int>(0x060cdc54);
  param_1[0x12] = G<int>(0x060cdc58);
  if (state() == 2 || G<int>(0x06006660) != 0) {
    G<int>(0x060cdc44) = 0;
    G<int>(0x060cdc48) = 0;
    G<int>(0x060cdc4c) = 0;
  }
  else {  // (the velocity's change this step: per tick at 60, the camera's input +0x3C)
    G<int>(0x060cdc44) = rate::twice(G<int>(0x060cdc44) - G<int>(0x060cdc74));
    G<int>(0x060cdc48) = rate::twice(G<int>(0x060cdc48) - G<int>(0x060cdc78));
    G<int>(0x060cdc4c) = rate::twice(G<int>(0x060cdc4c) - G<int>(0x060cdc7c));
  }
  param_1[0xd] = G<int>(0x060cdc44);
  param_1[0xe] = G<int>(0x060cdc48);
  param_1[0xf] = G<int>(0x060cdc4c);
  f_060349bc(Ptr<short>(obj + 0x24 * 4));
  param_1[0x20] = (int)CodeRef{G<uint>(0x060d00b0)}(param_1[0x20] + rate::half(param_1[0x31]));  // (wheel turn)
  if (rate::full()) {  // (the surface and engine sounds: 30 Hz sound gates)
    f_06034be8(obj);
    f_06034d3a(Ptr<undefined>(G<uint>(G<int>(0x060471e8) + 0x14)));
  }
  f_06032fa6(Ptr<undefined4>(obj));
  if ((G<char>(0x06004e39) != 2 || G<char>(obj + 7) != 1) && G<char>(obj + 4) == 0xb &&
      (G<uint>(0x06006b58) & 0xff) != 2) {
    CodeRef{G<uint>(0x06077008)}(obj);
  }
  if (state() < 4 && G<byte>(G<int>(0x060471e8) + 0x2a) == 1 && rate::full()) {  // (sound commands)
    f_06038c2c(param_1[0x23] & 0xfff);
  }
}

}  // namespace spe::game
