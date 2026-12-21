// Ported from the decompiled main program (docs/porting.md): functions at 0x06018000-0x06018fff, in address order.
// The SH-2 MAC unit is used with the S (saturation) bit clear throughout: products accumulate in 64 bits.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// dmuls.l / mac.l: one 32x32 signed product
inline std::int64_t muls(int a, int b) { return (std::int64_t)a * (std::int64_t)b; }

// xtrct of MACH:MACL into one word: the middle 32 bits (16.16 result of a product of two 16.16 values)
inline uint mac_mid(std::int64_t mac) { return (uint)((std::uint64_t)mac >> 16); }

// The on-chip divide unit in 64/32 mode (DVSR, DVDNTH:DVDNTL): the quotient saturates on overflow or divide by zero
inline uint div64(std::int64_t n, int d)
{
  if (d == 0) {
    return n < 0 ? 0x80000000u : 0x7fffffffu;
  }
  std::int64_t q = n / d;
  if (q > 0x7fffffffLL) {
    return 0x7fffffffu;
  }
  if (q < -0x80000000LL) {
    return 0x80000000u;
  }
  return (uint)q;
}

}  // namespace

// 0x06018000: 1.BIN's entry (0.BIN's loader 0x0600AF64 jumps here): its crt0, a word cleared, then the main loop,
// which never returns. (The SH-2 code sets the stack to 0x06002000 first: the port's stack is its own.)
void f_06018000()
{
  f_06018026();
  G<int>(0x060418c4) = 0;
  f_06021c70();
  for (;;) wait_field();
}

// 0x06018026: crt0: two BSS ranges cleared and two data ranges copied, bounds from the literal pool.
void f_06018026()
{
  for (uint a = G<uint>(0x0603c1cc); a < G<uint>(0x0603c1d0); ++a) mem().w8(a, 0);
  for (uint d = G<uint>(0x0603c1c4), s = G<uint>(0x0603c1c0); d < G<uint>(0x0603c1c8); ++d, ++s) mem().w8(d, mem().r8(s));
  for (uint a = G<uint>(0x0603c1b8); a < G<uint>(0x0603c1bc); ++a) mem().w8(a, 0);
  for (uint d = G<uint>(0x0603c1b0), s = G<uint>(0x0603c1ac); d < G<uint>(0x0603c1b4); ++d, ++s) mem().w8(d, mem().r8(s));
}

// 0x060180b4: 16.16 (param_2[0]*r2 + param_2[2]*param_1[0]) plus param_2[4]; r2 is passed explicitly as param_3
int f_060180b4(Ptr<uint> param_1, Ptr<int> param_2, int param_3)
{
  std::int64_t mac = muls((int)param_2[0], param_3) + muls((int)param_2[2], (int)param_1[0]);
  return (int)mac_mid(mac) + (int)param_2[4];
}

// 0x060180cc: proximity test of point param_3 against point param_1 (x at +0, z at +8), the matrix rows param_2 and
// param_2+1 applied to param_1's x/z; 0 = far (|dx| or |dz| over 0xa0000), 1 = inside the near box, 2 = inside the
// outer circle
undefined4 f_060180cc(Ptr<int> param_1, undefined4 param_2, Ptr<int> param_3)
{
  int dx = (int)param_3[0] - (int)param_1[0];
  int dz = (int)param_3[2] - (int)param_1[2];
  if (dx < 0) dx = -dx;
  if (dx > 0xa0000) return 0;
  if (dz < 0) dz = -dz;
  if (dz > 0xa0000) return 0;

  int x = (int)param_1[0];
  int a = f_060180b4(as<Ptr<uint>>(param_1 + 2), as<Ptr<int>>(param_2), x);
  int b = f_060180b4(as<Ptr<uint>>(param_1 + 2), as<Ptr<int>>(param_2 + 4), x);
  int u = a;
  int v = b - 0x20000;
  if (v < 0) v = -v;
  if (u < 0) u = -u;
  u -= 0xe000;
  if (u < 0 && v < 0x16666) return 1;
  if (u > 0x40000 || v > 0x40000) return 0;
  int d2 = (int)mac_mid(muls(u, u) + muls(v, v));
  if (d2 < 0x1f5c2) return 2;
  return 0;
}

// 0x0601815c: load the work vectors at 0x060cdaac-0x060cdb68 from the record param_2 and the object param_1, and scale
// the three words of entry param_3 (12 bytes each) of the table at 0x060cd800 by 0x4000 (16.16)
void f_0601815c(int param_1, Ptr<int> param_2, int param_3)
{
  G<int>(0x060cdac4) = param_2[0];
  G<int>(0x060cdadc) = param_2[3];
  G<int>(0x060cdaac) = G<int>(0x060cdac4) + G<int>(0x060cdadc);
  G<int>(0x060cdac8) = param_2[1];
  G<int>(0x060cdae0) = param_2[4];
  G<int>(0x060cdab0) = G<int>(0x060cdac8) + G<int>(0x060cdae0);
  G<int>(0x060cdae4) = param_2[5];
  G<int>(0x060cdacc) = param_2[2];
  G<int>(0x060cdab4) = G<int>(0x060cdae4) + G<int>(0x060cdacc);
  G<int>(0x060cdad0) = param_2[6];
  G<int>(0x060cdae8) = G<int>(param_1 + 0x40);
  G<int>(0x060cdab8) = G<int>(0x060cdad0) + G<int>(0x060cdae8);
  G<int>(0x060cdaec) = param_2[0x17];
  G<int>(0x060cdad4) = param_2[7];
  G<int>(0x060cdabc) = G<int>(0x060cdaec) + G<int>(0x060cdad4);
  G<int>(0x060cdad8) = param_2[8];
  G<int>(0x060cdaf0) = G<int>(param_1 + 0x48);
  G<int>(0x060cdac0) = G<int>(0x060cdad8) + G<int>(0x060cdaf0);
  G<int>(0x060cdaf4) = G<int>(param_1 + 0x50);
  G<int>(0x060cdb54) = G<int>(param_1 + 0x34);
  G<int>(0x060cdb58) = G<int>(param_1 + 0x38);
  G<int>(0x060cdaf8) = G<int>(param_1 + 0x54);
  G<int>(0x060cdb5c) = G<int>(param_1 + 0x3c);
  G<int>(0x060cdafc) = G<int>(param_1 + 0x58);
  G<int>(0x060cdb60) = 0;
  G<int>(0x060cdb68) = 0;
  G<uint>(0x060cdb64) = G<uint>(param_1 + 0xa0) & 0xfff;
  // Scale each fresh torque row once. Outside contact phases the row persists for a whole tick.
  uint entry = 0x060cd800 + (uint)param_3 * 12;
  for (uint i = 0; i < 3 && rate::contact_sample(); ++i) {
    G<uint>(entry + i * 4) = mac_mid(muls(G<int>(entry + i * 4), 0x4000));
  }
}

// 0x06018238: with t = mid(param_1 * 0x03e80000), divisor = mid(t * param_1) + 0x0fa00000, return
// mid(param_2 * quotient) where quotient = (2000000 << 32) / divisor in the divide unit
uint f_06018238(int param_1, int param_2)
{
  int t = (int)mac_mid(muls(param_1, 0x03e80000));
  int divisor = (int)(mac_mid(muls(t, param_1)) + 0x0fa00000u);
  int quotient = (int)div64((std::int64_t)0x1e8480 << 32, divisor);
  return mac_mid(muls(param_2, quotient));
}

// 0x06018278: set wheel param_2's load from param_3 (clamped to 0..0x3333), work out its spring/damper force against
// the last load and add the force times the vector at 0x060cdbb4 into the sums at 0x060cdb0c/0x060cdb48; returns the
// clamped load
int f_06018278(Ptr<int> param_1, int param_2, int param_3)
{
  int base = param_1[0];
  Ptr<int> out = P<int>(param_1.addr + 0x5c + (uint)param_2 * 12);
  G<int>(base + 0x3c + param_2 * 4) = param_3 + (G<int>(G<int>(0x06018374 + param_2 * 4) + 4) - G<int>(base + 4));
  Ptr<int> last = P<int>(base + 0x2c + param_2 * 4);
  std::int64_t mac;
  if (param_3 < 0) {
    mac = muls(param_3, 0xb3620);
    param_3 = 0;
    *last = 0;
  }
  else {
    mac = 0;
    if (param_3 > 0x3333) {
      mac = muls(param_3 - 0x3333, G<int>(0x0601838c));
      param_3 = 0x3333;
    }
    mac += muls(param_3, G<int>(0x06018390));
    // (the load's change since the last step is the damper's rate: per tick at 60, game/rate.h)
    mac += muls(rate::twice(*last - param_3), G<int>(0x06018394));
    *last = param_3;
    if ((int)(mac >> 32) < 1) {
      G<int>(0x060cdb0c) = G<int>(0x060cdbb4) + G<int>(0x060cdb0c);
      out[0] = 0;
      G<int>(0x060cdb10) = G<int>(0x060cdbb8) + G<int>(0x060cdb10);
      out[1] = 0;
      G<int>(0x060cdb14) = G<int>(0x060cdbbc) + G<int>(0x060cdb14);
      out[2] = 0;
      G<int>(0x060cdbc0) = 0;
      G<int>(0x060cdbc4) = 0;
      G<int>(0x060cdbc8) = 0;
      return param_3;
    }
  }
  int force = (int)mac_mid(mac);
  G<int>(0x060cdb0c) = G<int>(0x060cdb0c) + G<int>(0x060cdbb4);
  int v = (int)mac_mid(muls(G<int>(0x060cdbb4), force));
  G<int>(0x060cdbc0) = v;
  out[0] = v;
  G<int>(0x060cdb48) = G<int>(0x060cdb48) + v;
  G<int>(0x060cdb10) = G<int>(0x060cdb10) + G<int>(0x060cdbb8);
  v = (int)mac_mid(muls(G<int>(0x060cdbb8), force));
  G<int>(0x060cdbc4) = v;
  out[1] = v;
  G<int>(0x060cdb4c) = G<int>(0x060cdb4c) + v;
  G<int>(0x060cdb14) = G<int>(0x060cdb14) + G<int>(0x060cdbbc);
  v = (int)mac_mid(muls(G<int>(0x060cdbbc), force));
  G<int>(0x060cdbc8) = v;
  int old = out[2];
  out[2] = v;
  G<int>(0x060cdb50) = old + v;  // the game adds the old out[2], not the sum at 0x060cdb50
  return param_3;
}

// 0x0601839c: address of entry param_1 (0x30 bytes each) of the table whose base is at 0x06046d98
int f_0601839c(int param_1)
{
  return param_1 * 0x30 + G<int>(0x06046d98);
}

// 0x060183b4: push the car param_1 away from each other car in the list at 0x06046d88 (count at **0x06046d8c) that is
// near and closing: the side push goes into *param_3, a slow-down into *param_4 (param_2: the car's heading record)
void f_060183b4(Ptr<int> param_1, int param_2, Ptr<int> param_3, Ptr<int> param_4)
{
  int count = G<int>(G<uint>(0x06046d8c));
  uint list = G<uint>(0x06046d88);
  while (count != 0) {
    count = count - 1;
    int other = G<int>(list);
    list += 4;
    if (G<sbyte>(other + 0x4f) == G<sbyte>(param_1.addr + 0x4f)) {
      continue;
    }
    int dx = G<int>(other) - param_1[0];
    int dz = G<int>(other + 8) - param_1[2];
    if (!(dz < 0x140000) || !(dx < 0x140000)) {
      continue;
    }
    int dist = f_060351c2(P<undefined4>(0x06018538), dx, dz);
    if (dist > 0x140000) {
      continue;
    }
    std::int64_t mac = muls(param_1[5] - G<int>(other + 0x14), G<int>(0x06018540));
    G<int>(0x06018544) = param_1[3] - G<int>(other + 0xc);
    mac += muls(G<int>(0x06018538), G<int>(0x06018544));
    int closing = (int)mac_mid(mac);
    if (closing <= -0xbda) {
      continue;
    }
    int falloff = 0x10000 - (int)mac_mid(muls(dist, 0xccc));
    int push = (int)mac_mid(muls(closing + 0x17b4, falloff));
    G<int>(0x06018544) = dx;
    G<int>(0x06018548) = dz;
    int ahead = (int)mac_mid(muls(G<int>(param_2 + 0x28), dx) + muls(G<int>(param_2 + 0x2c), dz));
    int side = (int)mac_mid(muls(-G<int>(0x06018540), G<int>(param_2 + 0x28)) +
                            muls(G<int>(0x06018538), G<int>(param_2 + 0x2c)));
    int side_mag = side;
    int signed_push = push;
    if (side < 0) {
      side_mag = -side;
      signed_push = -push;
    }
    if (side_mag > 0x8000) {
      *param_3 = *param_3 - signed_push;
      continue;
    }
    if (ahead < 0) {
      continue;
    }
    int point = f_0601839c(G<short>(other + 0x58));
    G<int>(0x06018538) = -(G<int>(other + 8) - G<int>(point + 0x24));
    G<int>(0x0601853c) = G<int>(other) - G<int>(point + 0x20);
    int lateral = (int)mac_mid(muls(G<int>(point + 0x28), G<int>(0x06018538)) +
                               muls(G<int>(point + 0x2c), G<int>(0x0601853c)));
    int lateral_mag = lateral < 0 ? -lateral : lateral;
    if (lateral_mag < 0x20000) {
      *param_3 = *param_3 - signed_push;
    }
    else {
      *param_3 = *param_3 - (lateral < 0 ? -push : push);
    }
    *param_4 = *param_4 - push - push * 4;
  }
}

// 0x06018550: ease the value at param_1+0x8c toward the target at +0x90 and filter the vector at 0x060cdba8 toward
// 0x060cdb18 by it, then set 0x060cdb18 to the filtered vector scaled by the new value
void f_06018550(int param_1)
{
  int v = G<int>(param_1 + 0x8c);
  int gain = (int)mac_mid(muls(0x170a, v));
  if (gain > 0x3333) {
    gain = 0x3333;
  }
  int d = G<int>(param_1 + 0x90) - v;
  int k;
  if (d < 0) {
    k = 0xeb8;
  }
  else {
    k = d > 0x1638e ? 0x5e3 : 0x2f1;
  }
  // (60 Hz, game/rate.h: the speed eases a share k a tick toward its target, the heading's direction a share gain a
  // tick toward the aim; each step takes the share of a half tick)
  v = v + rate::ease_mac(k, d);
  G<int>(param_1 + 0x8c) = v;
  for (uint i = 0; i < 3; ++i) {
    int prev = G<int>(0x060cdb18 + i * 4);
    int t = rate::ease_mac_now(gain, G<int>(0x060cdba8 + i * 4) - prev) + prev;
    G<int>(0x060cdba8 + i * 4) = t;
    G<uint>(0x060cdb18 + i * 4) = mac_mid(muls(v, t));
  }
}

// 0x06018604: aim point for the car param_1: above a speed (param_2+0x8c) the course point 6 ahead, offset sideways by
// param_2+0x94, else the vector at 0x060cdba8; its x/z go to param_3, and the heading toward it (scaled) to
// 0x060cdaec and param_1[9]
void f_06018604(Ptr<int> param_1, int param_2, Ptr<undefined4> param_3)
{
  uint src;
  if (G<int>(param_2 + 0x8c) > 0x8e38) {
    int idx = G<short>(param_1.addr + 0x58) + 6;
    if (idx >= 300) {
      idx = idx - 300;
    }
    int point = f_0601839c(idx);
    int off = G<int>(param_2 + 0x94);
    G<int>(0x060cdbb4) = (int)mac_mid(muls(G<int>(point + 0x2c), off)) + (G<int>(point + 0x20) - param_1[0]);
    G<int>(0x060cdbb8) = 0;
    G<int>(0x060cdbbc) = (G<int>(point + 0x24) - param_1[2]) - (int)mac_mid(muls(G<int>(point + 0x28), off));
    src = 0x060cdbb4;
  }
  else {
    src = 0x060cdba8;
  }
  param_3[0] = G<uint>(src);
  param_3[2] = G<uint>(src + 8);
  int heading = f_060351ee(param_1, param_3);
  // (60 Hz, game/rate.h: the heading turns a share 0x3333 of its error to the aim a tick, through the yaw step
  // 0x060CDAEC that 0x060187A0 adds half of a step: twice a half tick's share)
  uint r = (uint)rate::twice(rate::ease_mac(0x3333, heading));
  G<uint>(0x060cdaec) = r;
  param_1[9] = (int)r;
}

// 0x0601869c: integrate the work vectors for gear/state param_2 (rows of 12 bytes from 0x3f): velocity 0x060cdb00 and
// angle 0x060cdae8, then the filtered position 0x060cdb48 into 0x060cdadc, copied to param_1 and 0x060cdb18/0x060cdb20
void f_0601869c(Ptr<int> param_1, int param_2)
{
  // (60 Hz, game/rate.h: the torque and force sums times the inverse inertia and mass are a tick's change of the spin
  // and the velocity, kept per tick (0x06035580 tests the force's size); each step adds half of it)
  int row = (param_2 - 0x3f) * 12;
  for (uint i = 0; i < 3; ++i) {
    G<uint>(0x060cdb00 + i * 4) =
        mac_mid(muls(G<int>(0x060cdb00 + row + i * 4) + G<int>(0x060cdb00 + i * 4), G<int>(0x060cdaf4 + i * 4)));
    G<int>(0x060cdae8 + i * 4) = G<int>(0x060cdae8 + i * 4) + rate::half(G<int>(0x060cdb00 + i * 4));
  }
  uint b = 0x060cdaf4 + row;
  G<uint>(0x060cdb48) = mac_mid(muls(G<int>(b) + G<int>(0x060cdb48), 0x41));
  int v = rate::half(G<int>(0x060cdb48)) + G<int>(0x060cdadc);
  G<int>(0x060cdadc) = v;
  param_1[0] = v;
  G<int>(0x060cdb18) = v;
  G<uint>(0x060cdb4c) = mac_mid(muls(G<int>(b + 4) + G<int>(0x060cdb4c), 0x41));
  v = rate::half(G<int>(0x060cdb4c)) + G<int>(0x060cdae0);
  G<int>(0x060cdae0) = v;
  param_1[1] = v;
  G<uint>(0x060cdb50) = mac_mid(muls(G<int>(b + 8) + G<int>(0x060cdb50), 0x41));
  v = rate::half(G<int>(0x060cdb50)) + G<int>(0x060cdae4);
  G<int>(0x060cdae4) = v;
  param_1[2] = v;
  G<int>(0x060cdb20) = v;
  G<int>(0x060cdb1c) = 0;
}

// 0x06018760: limit param_1 to magnitude param_2, keeping its sign
int f_06018760(int param_1, int param_2)
{
  if (param_1 < 0) {
    if (param_2 < -param_1) {
      param_1 = -param_2;
    }
  } else if (param_2 < param_1) {
    return param_2;
  }
  return param_1;
}

// 0x06018778: bring an angle (0x6487e = 2*pi in 16.16) into [-pi, pi]
int f_06018778(int param_1)
{
  if (param_1 < 0) {
    for (; param_1 < -0x3243f; param_1 += 0x6487e) {
    }
  } else {
    for (; 0x3243f < param_1; param_1 -= 0x6487e) {
    }
  }
  return param_1;
}

// 0x060187a0: write the car's orientation (the angle steps at 0x060cdae8 limited to 0x6666, added to 0x060cdad0 and
// wrapped) and, unless all four flag bytes at param_3+0x54 have bit 7 set, its position and velocity from the work
// vectors into param_3 and the deltas into param_2+0x34..+0x3c; otherwise the position from 0x060cdac4 at rest
void f_060187a0(int param_1, undefined4 param_2, Ptr<int> param_3, int param_4)
{
  // (60 Hz, game/rate.h: the rates, the velocity and its kept factor param_4 are per tick; the angles and the position
  // take half of them a step, the kept velocity the factor's square root, and the velocity's change since the last
  // step, a rate (0x06035152's lean), is doubled)
  int rec = (int)param_2;
  int step = f_06018760(G<int>(0x060cdae8), 0x6666);
  G<int>(rec + 0x40) = step;
  param_3[6] = f_06018778(G<int>(0x060cdad0) + rate::half(step));
  step = f_06018760(G<int>(0x060cdaf0), 0x6666);
  G<int>(rec + 0x48) = step;
  param_3[8] = f_06018778(G<int>(0x060cdad8) + rate::half(step));
  step = f_06018760(G<int>(0x060cdaec), 0x6666);
  G<int>(rec + 0x44) = step;
  param_3[7] = f_06018778(G<int>(0x060cdad4) + rate::half(step));
  param_3[0x17] = rate::scale_mac(param_4, step);
  if ((param_3[0x15] & 0x80808080) == (int)0x80808080) {
    param_3[0] = G<int>(0x060cdac4);
    param_3[1] = G<int>(0x060cdac8);
    param_3[2] = G<int>(0x060cdacc);
    param_3[3] = 0;
    param_3[4] = -0x2de;
    param_3[5] = 0;
    G<int>(0x060cdadc) = 0;
    G<int>(0x060cdae0) = 0;
    G<int>(0x060cdae4) = 0;
    G<int>(rec + 0x34) = 0;
    G<int>(rec + 0x38) = 0;
    G<int>(rec + 0x3c) = 0;
    return;
  }
  param_3[0x15] = 0;
  // (the kept vertical velocity +0x10 has a whole tick's gravity 0x2DE taken off, as at 30, so it means the same at
  // both rates: a half step gives back the half it does not use)
  const int unused_gravity = 0x2de - rate::half(0x2de);
  int y = G<int>(0x060cdb1c) + G<int>(param_1 + 4) + unused_gravity;
  G<int>(0x060cdae0) = y;
  param_3[1] = G<int>(0x060cdac8) + rate::half(y);
  G<int>(rec + 0x38) = rate::twice(y - unused_gravity - param_3[4]);
  param_3[4] = y - 0x2de;
  int x = G<int>(0x060cdb18);
  G<int>(0x060cdadc) = x;
  param_3[0] = G<int>(0x060cdac4) + rate::half(x);
  int vx = rate::scale_mac(param_4, x);
  int old = param_3[3];
  param_3[3] = vx;
  G<int>(rec + 0x34) = rate::twice(x - old);
  int z = G<int>(0x060cdb20);
  G<int>(0x060cdae4) = z;
  param_3[2] = G<int>(0x060cdacc) + rate::half(z);
  int vz = rate::scale_mac(param_4, z);
  old = param_3[5];
  param_3[5] = vz;
  G<int>(rec + 0x3c) = rate::twice(z - old);
}

// 0x06018890: 16.16 cross term: reads two objects through r9 (+0xc and +0x10), returns
// (obj2[+0x2c]*-obj1[+0x28] + obj1[+0x2c]*obj2[+0x28]) >> 16; r9 is passed explicitly
uint f_06018890(int param_9)
{
  int obj1 = G<int>(param_9 + 0xc);
  int obj2 = G<int>(param_9 + 0x10);
  std::int64_t mac = muls(-G<int>(obj1 + 0x28), G<int>(obj2 + 0x2c)) + muls(G<int>(obj1 + 0x2c), G<int>(obj2 + 0x28));
  return mac_mid(mac);
}

// 0x060188ac: (registers: r4 id, r9 ctx, r0 course point, r6 out, r7 offset) keep the point at ctx+0x10, write the
// vector from the car (ctx+8) to the point moved sideways by the offset into out (y 0), then tail call 0x0603543e(id)
uint f_060188ac(int id, int ctx, int point, Ptr<int> out, int offset)
{
  int car = G<int>(ctx + 8);
  G<int>(ctx + 0x10) = point;
  out[0] = ((int)mac_mid(muls(G<int>(point + 0x2c), offset)) + G<int>(point + 0x20)) - G<int>(car);
  out[2] = (G<int>(point + 0x24) - (int)mac_mid(muls(G<int>(point + 0x28), offset))) - G<int>(car + 8);
  out[1] = 0;
  return f_0603543e(id);
}

// 0x060188e0: aim at the course point 2 ahead of ctx[1] (wrapping at 300) into 0x060cdba8 (id 78), keep the result at
// ctx+0x14 and the cross term at 0x06046db0; returns the point
int f_060188e0(int param_1)
{
  int idx = G<int>(param_1 + 4) + 2;
  if (idx >= 300) {
    idx = idx - 300;
  }
  int point = f_0601839c(idx);
  G<uint>(param_1 + 0x14) = f_060188ac(78, param_1, point, P<int>(0x060cdba8), G<int>(param_1));
  G<uint>(0x06046da4 + 12) = f_06018890(param_1);
  return G<int>(param_1 + 0x10);
}

// 0x06018910: for the course points 3..5 ahead of ctx[1], aim at each (id 79, into 0x060cdbb4); a result above ctx+0x14
// becomes the new best and its vector is copied to 0x060cdba8; each cross term adds into 0x06046db0
void f_06018910(int param_1)
{
  for (int i = 3; i <= 5; ++i) {
    int idx = G<int>(param_1 + 4) + i;
    if (idx >= 300) {
      idx = idx - 300;
    }
    int point = f_0601839c(idx);
    int r = (int)f_060188ac(79, param_1, point, P<int>(0x060cdbb4), G<int>(param_1));
    if (r > G<int>(param_1 + 0x14)) {
      G<int>(param_1 + 0x14) = r;
      G<int>(0x060cdba8) = G<int>(0x060cdbb4);
      G<int>(0x060cdbac) = G<int>(0x060cdbb8);
      G<int>(0x060cdbb0) = G<int>(0x060cdbbc);
    }
    G<int>(0x06046da4 + 12) = G<int>(0x06046da4 + 12) + (int)f_06018890(param_1);
  }
}

// 0x06018968: pick a side offset of +-4.0 from the sign of (the cross term of ctx+0xc's heading with 0x060cdb3c) times
// *0x06046da4, aim at ctx+0x10's point moved by it into 0x060cdba8, and set param_2+0x90 = 0x8e38, +0x94 = the offset
void f_06018968(int param_1, int param_2)
{
  int obj = G<int>(param_1 + 0xc);
  int cross = (int)mac_mid(muls(G<int>(0x060cdb44), -G<int>(obj + 0x28)) + muls(G<int>(obj + 0x2c), G<int>(0x060cdb3c)));
  int scale = G<int>(0x06046da4);
  int high = (int)(muls(scale, cross) >> 32);
  int side = 4;
  if (high > 0) {
    if (scale < 0) {
      side = -4;
    }
  }
  else if (scale >= 0) {
    side = -4;
  }
  side = side << 16;
  int point = G<int>(param_1 + 0x10);
  int car = G<int>(param_1 + 8);
  G<int>(0x060cdba8) = ((int)mac_mid(muls(G<int>(point + 0x2c), side)) + G<int>(point + 0x20)) - G<int>(car);
  G<int>(0x060cdbb0) = (G<int>(point + 0x24) - (int)mac_mid(muls(G<int>(point + 0x28), side))) - G<int>(car + 8);
  G<int>(0x060cdbac) = 0;
  G<int>(param_2 + 0x94) = side;
  G<int>(param_2 + 0x90) = 0x8e38;
}

// 0x060189f4: copy the fields of the record at param_1 into the work variables at 0x060cdaac-0x060cdc7c; clear two
void f_060189f4(int param_1)
{
  G<uint>(0x060cdc2c) = G<uint>(param_1 + 0x10);
  G<uint>(0x060cdc30) = G<uint>(param_1 + 0x14);
  G<uint>(0x060cdc34) = G<uint>(param_1 + 0x18);
  G<uint>(0x060cdc44) = G<uint>(param_1 + 0x1c);
  G<uint>(0x060cdc74) = G<uint>(param_1 + 0x1c);
  G<uint>(0x060cdc48) = G<uint>(param_1 + 0x20);
  G<uint>(0x060cdc78) = G<uint>(param_1 + 0x20);
  G<uint>(0x060cdc4c) = G<uint>(param_1 + 0x24);
  G<uint>(0x060cdc7c) = G<uint>(param_1 + 0x24);
  G<uint>(0x060cdc14) = G<uint>(param_1 + 0x28);
  G<uint>(0x060cdc18) = G<uint>(param_1 + 0x2c);
  G<uint>(0x060cdc1c) = G<uint>(param_1 + 0x30);
  G<uint>(0x060cdc50) = G<uint>(param_1 + 0x40);
  G<uint>(0x060cdc54) = G<uint>(param_1 + 0x44);
  G<uint>(0x060cdc58) = G<uint>(param_1 + 0x48);
  G<uint>(0x060cdaac) = G<uint>(param_1 + 0x50);
  G<uint>(0x060cdab0) = G<uint>(param_1 + 0x54);
  G<uint>(0x060cdab4) = G<uint>(param_1 + 0x58);
  G<uint>(0x060cdc8c) = 0;
  G<uint>(0x060cdc90) = 0;
}

// 0x06018a84: length of the vector (param_1, param_2): twice the square root of (param_1^2 + param_2^2) / 4 as a 64-bit
// value; param_2 is also stored to the scratch word 0x06018aac, from which mac.l reads it back
int f_06018a84(int param_1, uint param_2)
{
  G<uint>(0x06018aac) = param_2;
  std::uint64_t sum = (std::uint64_t)(muls(param_1, param_1) + muls((int)param_2, (int)param_2)) >> 2;
  return (int)(f_06018c8c((int)(sum >> 32), (uint)sum) << 1);
}

// 0x06018ab4: divide (param_2 * (param_1 >> 1)) by (param_1 + mid(mid(param_2 * param_3) * param_3)) in the divide unit
int f_06018ab4(int param_1, int param_2, int param_3)
{
  int t = (int)mac_mid(muls(param_3, param_2));
  int divisor = (int)(mac_mid(muls(t, param_3)) + (uint)param_1);
  return (int)div64(muls(param_1 >> 1, param_2), divisor);
}

// 0x06018ae0: 16.16 param_2[3]*(param_1[0]-param_2[0]) + (param_1[2]-param_2[1])*-param_2[2]
uint f_06018ae0(Ptr<int> param_1, Ptr<int> param_2)
{
  int dx = (int)((uint)param_1[0] - (uint)param_2[0]);
  int dz = (int)((uint)param_1[2] - (uint)param_2[1]);
  return mac_mid(muls(param_2[3], dx) + muls(dz, -(int)param_2[2]));
}

// 0x06018b08: 16.16 multiply; a result of exactly -1 is returned as 0
uint f_06018b08(int param_1, int param_2)
{
  uint r = mac_mid(muls(param_2, param_1));
  if (r != 0xffffffff) {
    return r;
  }
  return 0;
}

// 0x06018b2c: store param_1 at 0x060418b4 and write the 64-bit sum param_2*param_2 + param_1*param_1 to param_3[0..1]
void f_06018b2c(uint param_1, int param_2, Ptr<uint> param_3)
{
  G<uint>(0x060418b4) = param_1;
  std::int64_t mac = muls(param_2, param_2) + muls((int)param_1, (int)param_1);
  param_3[0] = (uint)((std::uint64_t)mac >> 32);
  param_3[1] = (uint)mac;
}

// 0x06018b5c: divide the 64-bit product param_1*param_2 by param_3 in the divide unit, return the quotient
int f_06018b5c(int param_1, int param_2, int param_3)
{
  return (int)div64(muls(param_2, param_1), param_3);
}

// 0x06018b70: divide the 64-bit product param_1*param_2 by param_3 in the divide unit; -0x80000000 is returned as -0x7fffffff
int f_06018b70(int param_1, int param_2, int param_3)
{
  uint q = div64(muls(param_2, param_1), param_3);
  return (int)(q != 0x80000000u ? q : 0x80000001u);
}

// 0x06018b94: divide param_1 in 16.16 (param_1 << 16 as 64 bits) by param_2 in the divide unit, return the quotient
int f_06018b94(int param_1, int param_2)
{
  return (int)div64((std::int64_t)param_1 << 16, param_2);
}

// 0x06018ba8: divide param_1 in 16.16 by param_2 in the divide unit; -0x80000000 is returned as -0x7fffffff
int f_06018ba8(int param_1, int param_2)
{
  uint q = div64((std::int64_t)param_1 << 16, param_2);
  return (int)(q != 0x80000000u ? q : 0x80000001u);
}

// 0x06018c22: 16.16 dot product of two 3-vectors
uint f_06018c22(Ptr<uint> param_1, Ptr<uint> param_2)
{
  std::int64_t mac = 0;
  for (int i = 0; i < 3; i++) {
    mac += muls((int)param_1[i], (int)param_2[i]);
  }
  return mac_mid(mac);
}

// 0x06018c46: 16.16 dot product of two 4-vectors
uint f_06018c46(Ptr<uint> param_1, Ptr<uint> param_2)
{
  std::int64_t mac = 0;
  for (int i = 0; i < 4; i++) {
    mac += muls((int)param_1[i], (int)param_2[i]);
  }
  return mac_mid(mac);
}

// 0x06018c8c: square root of the 64-bit value param_1:param_2 by Newton's method on the divide unit (0 for values <= 0)
uint f_06018c8c(int param_1, uint param_2)
{
  uint guess;
  if (param_1 < 1) {
    if (param_1 != 0 || param_2 == 0) {
      return 0;
    }
    guess = 0x10000;
  } else {
    guess = (uint)param_1 << 16 | param_2 >> 16;
  }
  std::int64_t n = (std::int64_t)(((std::uint64_t)(uint)param_1 << 32) | param_2);
  for (;;) {
    uint quotient = div64(n, (int)guess);
    int next = (int)(guess + quotient) >> 1;
    if (!(next < (int)guess)) {
      return guess;
    }
    guess = (uint)next;
  }
}

// 0x06018ce0: 16.16 param_1[0]*-param_2[2] + param_1[2]*param_2[0]; a result of exactly -1 is returned as 0
uint f_06018ce0(Ptr<int> param_1, Ptr<uint> param_2)
{
  std::int64_t mac = muls(-(int)param_2[2], (int)param_1[0]) + muls((int)param_1[2], (int)param_2[0]);
  uint r = mac_mid(mac);
  if (r != 0xffffffff) {
    return r;
  }
  return 0;
}

// 0x06018d02: cross product of param_2 and param_3 in 16.16 into param_1 (each term of exactly -1 counts as 0)
void f_06018d02(Ptr<int> param_1, Ptr<uint> param_2, Ptr<uint> param_3)
{
  auto term = [](uint a0, uint b1, uint a1, uint b0) {
    // a0*b1 - a1*b0 as 16.16
    uint r = mac_mid(muls(-(int)b0, (int)a1) + muls((int)a0, (int)b1));
    return r == 0xffffffffu ? 0u : r;
  };
  uint v2 = term(param_2[0], param_3[1], param_2[1], param_3[0]);
  uint v0 = term(param_2[1], param_3[2], param_2[2], param_3[1]);
  uint v1 = term(param_2[2], param_3[0], param_2[0], param_3[2]);
  param_1[2] = -(int)v2;
  param_1[0] = -(int)v0;
  param_1[1] = -(int)v1;
}

// 0x06018d60: 32-bit divide in the divide unit with the interrupt mask raised: r0 = divisor, r1 = dividend; returns the quotient
int f_06018d60(int divisor, int dividend)
{
  return (int)div64((std::int64_t)dividend, divisor);
}

// 0x06018d9c: unsigned 32-bit divide by div1 steps (r0 = divisor, r1 = dividend); a divisor of 0 stores the error
// code 0x44e at 0x060418c4 and returns 0
uint f_06018d9c(uint divisor, uint dividend)
{
  if (divisor == 0) {
    G<uint>(0x060418c4) = 0x44e;
    return 0;
  }
  return dividend / divisor;
}

// 0x06018e44: as 0x06018d60 but returns the remainder (DVDNTH); the remainder of a divide by zero is taken as 0
int f_06018e44(int divisor, int dividend)
{
  if (divisor == 0 || divisor == -1) {
    return 0;
  }
  return dividend % divisor;
}

// 0x06018e8c: copy count bytes (a multiple of 4, at most 0x40) of words from src to dst, last word first
void f_06018e8c(uint count, uint dst, uint src)
{
  if (count > 0x40) {
    return;
  }
  for (uint off = count; off >= 4; off -= 4) {
    G<uint>(dst + off - 4) = G<uint>(src + off - 4).get();
  }
}

// 0x06018f24: copy count bytes (r0, a multiple of 4) of words from src (r2) to dst (r1): up to 0x40 bytes last word
// first, more than that first word first
void f_06018f24(uint count, uint dst, uint src)
{
  if (count <= 0x40) {
    for (uint off = count; off >= 4; off -= 4) {
      G<uint>(dst + off - 4) = G<uint>(src + off - 4).get();
    }
    return;
  }
  for (uint off = 0; off + 4 <= count; off += 4) {
    G<uint>(dst + off) = G<uint>(src + off).get();
  }
}

// 0x06018fe4: copy count bytes from src to dst, first byte first (a count of 0 copies nothing)
void f_06018fe4(uint count, uint dst, uint src)
{
  for (uint i = 0; i < count; ++i) {
    G<byte>(dst + i) = G<byte>(src + i).get();
  }
}

}  // namespace spe::game
