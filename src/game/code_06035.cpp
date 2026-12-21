// Ported from the decompiled main program (docs/porting.md): functions at 0x06035000-0x06035FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x060350de: wheel param_1 in the air: its suspension height from 0x06018278, drawn through the matrix services;
// the vector at 0x060cdbc0 is taken off the sum at 0x060cdb00; returns the draw service's result
undefined4 f_060350de(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  const int h = f_06018278(P<int>(param_3), (int)param_1, (int)param_2);
  CodeRef{G<uint>(0x060d017c)}(0x50, 0x50);
  const int off = (int)(signed char)(param_1 * 12);
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(3);
  v[0] = G<int>(0x0603f430 + off);
  v[1] = G<int>(0x0603f434 + off) + h;
  v[2] = G<int>(0x0603f438 + off);
  const uint r = CodeRef{G<uint>(0x060d014c)}(0x50, 0x50, v);
  G<int>(0x060cdb00) = G<int>(0x060cdb00) - G<int>(0x060cdbc0);
  G<int>(0x060cdb04) = G<int>(0x060cdb04) - G<int>(0x060cdbc4);
  G<int>(0x060cdb08) = G<int>(0x060cdb08) - G<int>(0x060cdbc8);
  return r;
}

// 0x06035152: scale the vector at 0x060cdb54 by 200 into 0x060cdbc0, draw the body point (0x0603f514) through the
// matrix services and take the vector off the sum at 0x060cdb00
void f_06035152()
{
  CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);
  G<int>(0x060cdbc0) = (int)f_06018b08(G<int>(0x060cdb54), 0xc80000);
  G<int>(0x060cdbc4) = (int)f_06018b08(G<int>(0x060cdb58), 0xc80000);
  G<int>(0x060cdbc8) = (int)f_06018b08(G<int>(0x060cdb5c), 0xc80000);
  CodeRef{G<uint>(0x060d017c)}(0x50, 0x50);
  CodeRef{G<uint>(0x060d014c)}(0x50, 0x50, 0x0603f514);
  G<int>(0x060cdb00) = G<int>(0x060cdb00) - G<int>(0x060cdbc0);
  G<int>(0x060cdb04) = G<int>(0x060cdb04) - G<int>(0x060cdbc4);
  G<int>(0x060cdb08) = G<int>(0x060cdb08) - G<int>(0x060cdbc8);
}

// 0x060351c2: transform through matrix service 0x060d0154 (slot 0x4f) and copy the result vector at 0x060cdbb4 to
// param_1; returns the service's result. The service takes a fifth argument on the stack (param_3 again), which
// the registry cannot carry.
int f_060351c2(Ptr<undefined4> param_1, undefined4 param_2, undefined4 param_3)
{
  const int r = (int)CodeRef{G<uint>(0x060d0154)}(0x4f, param_2, 0, param_3);
  param_1[0] = G<undefined4>(0x060cdbb4);
  param_1[1] = G<undefined4>(0x060cdbb8);
  param_1[2] = G<undefined4>(0x060cdbbc);
  return r;
}

// 0x060351ee: the heading from the object at param_1 to the point param_2 (atan2 service), less its own heading
// and a quarter turn, passed to service 0x060d00b0; returns that service's result
int f_060351ee(Ptr<int> param_1, Ptr<undefined4> param_2)
{
  const uint wrap = G<uint>(0x060d00b0);
  const int a = (int)CodeRef{G<uint>(0x060d00ac)}(param_2[2], param_2[0]);
  return (int)CodeRef{wrap}((a - G<int>(param_1.addr + 0x1c)) + (int)0xfffe6de1);
}

// 0x0603521e: param_1 scaled (16.16) by entry param_2 & 7 of the table whose address is at 0x06046d90
uint f_0603521e(undefined4 param_1, uint param_2)
{
  return f_06018b08((int)param_1, G<int>(G<uint>(0x06046d90) + (param_2 & 7) * 4));
}

// 0x06035280: a computer car's target speed (param_1[0x24]) and lateral line (param_1[0x25]) from the course
// segment it is on, its lane window param_2 and the race state
void f_06035280(Ptr<int> param_1, Ptr<int> param_2)
{
  const int obj = param_1[0];
  const uint car = G<byte>(obj + 0x4f);
  const uint tab = G<uint>(0x06046d94) + car * 8;
  const int line = G<int>(G<uint>(0x06046d9c) + car * 4);
  const uint seg = 0x0605d000 + (uint)((int)G<short>(obj + 0x58) * 0x30);
  SatStack frame;
  Ptr<int> lat = frame.alloc<int>(2);  // the lateral offset and the speed term 0x060183b4 fills
  lat[0] = 0;
  const int w = param_2[3];
  const int sq = (int)f_06018b08(w, w);
  lat[1] = (int)f_06018b08(G<int>(tab), sq);
  f_060183b4(P<int>(obj), (int)seg, lat, lat + 1);
  if ((int)G<short>(obj + 0x5a) > G<int>(0x060066a8) * 300 + G<int>(0x060066b4)) {
    param_1[0x24] = rate::scale(0xfd70, param_1[0x24]) + rate::half(0x1e5);
  } else {
    if (G<char>(0x06004e5b) == 1) {
      param_1[0x24] = (int)f_0603521e(G<uint>(tab + 4), G<byte>(obj + 0x4f)) + (int)lat[1];
    } else {
      param_1[0x24] = G<int>(tab + 4) + (int)lat[1];
    }
    if (G<byte>(0x06004e39) == 3) {
      param_1[0x24] = (int)param_1[0x24] - (int)param_1[0x2a];
    }
    if ((int)param_1[0x24] < 0x8e38) {
      param_1[0x24] = 0x8e38;
    }
  }
  if ((int)f_06018b08(G<int>(obj + 0x2c), G<int>(obj + 0x30)) > 0) {
    int a = lat[0];
    if (a < 0) {
      a = -a;
    }
    int step;
    if (a > 0x83) {
      // Avoidance is a lateral push per tick. The racing line below is an absolute target.
      step = rate::half((int)CodeRef{G<uint>(0x060d0098)}((int)lat[0], 0x3333));
    } else {
      const int target = G<int>(line + ((int)G<short>(obj + 0x58) >> 2) * 4 + 4);
      step = (int)CodeRef{G<uint>(0x060d0098)}(target - (int)param_1[0x25], rate::half(0x3333));
    }
    param_1[0x25] = (int)param_1[0x25] + step;
  }
  if ((int)param_1[0x25] < (int)param_2[0] - (int)param_2[1]) {
    param_1[0x25] = (int)param_2[0] - (int)param_2[1];
  }
  if ((int)param_1[0x25] > (int)param_2[0] + (int)param_2[2]) {
    param_1[0x25] = (int)param_2[0] + (int)param_2[2];
  }
}

// 0x0603543e: matrix service 0x060d015c (slot 0x42) with param_1 as both operands; returns its result
uint f_0603543e(undefined4 param_1)
{
  return CodeRef{G<uint>(0x060d015c)}(param_1, param_1, 0x42);
}

// 0x0603544e: a computer car that is moving: follow the point at 0x060cdb3c, find its lane window on the current
// segment (0x06046da4..) and steer (0x06035280) or brake (0x06018968), then run the car's step
void f_0603544e(Ptr<int> param_1)
{
  const int obj = param_1[0];
  if (G<int>(obj + 0x2c) + G<int>(obj + 0x30) <= 0) {
    return;
  }
  if ((int)f_06018c22(P<uint>(0x060cdb3c), P<uint>(0x060cdb18)) < 0x83) {
    G<int>(0x060cdb18) = G<int>(0x060cdb3c);
    G<int>(0x060cdb1c) = G<int>(0x060cdb40);
    G<int>(0x060cdb20) = G<int>(0x060cdb44);
  } else {
    CodeRef{G<uint>(0x060d0150)}(0x42, 0x42);
  }
  const uint seg = 0x0605d000 + (uint)((int)G<short>(obj + 0x58) * 0x30);
  G<uint>(0x06046da4) = f_06018ae0(P<int>(obj), P<int>(seg + 0x20));
  G<int>(0x06046da8) = (int)f_06018ae0(P<int>(obj), P<int>(seg)) - 0x20000;
  G<int>(0x06046dac) = -(int)f_06018ae0(P<int>(obj), P<int>(seg + 0x10)) - 0x20000;
  G<int>(0x06046dbc) = obj;
  G<uint>(0x06046dc0) = seg;
  G<int>(0x06046db4) = param_1[0x25];
  G<int>(0x06046db8) = (int)G<short>(obj + 0x58);
  G<undefined4>(0x06046dc4) = f_060188e0(0x06046db4);
  if (G<int>(0x06046dc8) > 0) {
    f_06018910(0x06046db4);
    f_06035280(param_1, P<int>(0x06046da4));
  } else {
    f_06018968(0x06046db4, (int)param_1.addr);
  }
  CodeRef{G<uint>(0x060d0150)}(0x4e, 0x4e);
  f_06018550((int)param_1.addr);
  SatStack frame;
  Ptr<undefined4> out = frame.alloc<undefined4>(4);
  f_06018604(P<int>(obj), (int)param_1.addr, out);
}

// 0x06035580: one step of a car's physics: the four wheels against the ground (0x06034ef4 / 0x060350de), the
// body, lap counting, the course segment, the driving mode (0x0600677c) and the damping of the body's speeds
void f_06035580(Ptr<int> param_1)
{
  const int obj = param_1[0];
  const uint car = G<byte>(obj + 0x4f);
  const int slot = (int)car * 6 + 0xd;
  SatStack frame;
  // The 52-byte frame: [0] the wheel's ground flags, [1] its spring, [6..8] the body state for 0x060187a0,
  // [9..12] the four wheels' segments.
  Ptr<int> sp = frame.alloc<int>(13);
  // (60 Hz, game/rate.h: the car's step runs on both passes, a half tick each: 0x0601869C and 0x060187A0 integrate
  // half a tick, the factors and eases take a half tick's share (0x06018550, 0x06018604, 0x06034EF4), the dampers'
  // rates and the velocity change are doubled (0x06018278, 0x060187A0); the wheel probes and the predicted pose stay a
  // tick ahead (0x0601815C). The car's force row (the slot's, the collision's push for the tick) takes the wheels'
  // pushes (0x06034EF4) for this step only: at 60 it is put back after the step, so the odd step starts from the
  // collision's push again)
  const uint force_row = 0x060cd800 + (uint)slot * 12;
  const int collision[3] = {G<int>(force_row), G<int>(force_row + 4), G<int>(force_row + 8)};
  f_0601815c((int)param_1.addr, P<int>(obj), slot + 1);
  CodeRef{G<uint>(0x060d00c8)}();
  f_06034e48();
  for (int i = 0; i < 4; i++) {
    CodeRef{G<uint>(0x060d01c8)}(i + 0x4a, 0x39, 0x4f, 0x48);
    CodeRef{G<uint>(0x060d01d0)}(0x48, sp + 1, sp, sp + 9 + i);
    const uint flags = (uint)(int)sp[0];
    G<uint>(obj + 0x54) = (G<uint>(obj + 0x54) >> 8) | ((flags & 0xf0000) << 8) | (flags & 0x80000000);
    if (((uint)(int)sp[0] & 0x8000) != 0) {
      f_06034ef4(i, (undefined4)(int)sp[1], param_1, slot);
    } else {
      f_060350de(i, (undefined4)(int)sp[1], param_1.addr);
    }
  }
  f_06035152();
  CodeRef{G<uint>(0x060d00cc)}();
  const int seg0 = sp[9];
  if (((int)param_1[0x29] + 1) * 300 <= (int)G<short>(obj + 0x5a)) {
    param_1[0x2a] = (int)param_1[0x2a] + 0x71c;
    param_1[0x29] = (int)param_1[0x29] + 1;
  }
  param_1[0x28] = seg0;
  G<ushort>(obj + 0x58) = (ushort)(seg0 & 0xfff);
  f_060349bc(P<short>(obj + 0x58));
  f_0601869c(sp + 6, slot);
  if (rate::halves()) {
    G<int>(force_row) = collision[0];
    G<int>(force_row + 4) = collision[1];
    G<int>(force_row + 8) = collision[2];
  }

  int arg = 0xfecb;
  const int mode = G<int>(0x0600677c);
  if (mode == 0 || mode == 1) {
    if (G<byte>(obj + 0x52) != 0) {
      if ((int)CodeRef{G<uint>(0x060d013c)}(0x42) < 0x51e) {
        G<byte>(obj + 0x52) = 0;
        param_1[0x23] = 0;
        G<int>(0x060cdb18) = 0;
        G<int>(0x060cdb1c) = 0;
        G<int>(0x060cdb20) = 0;
      }
      arg = 0xe70a;
    } else {
      if (rate::contact_sample() && (int)CodeRef{G<uint>(0x060d01c0)}(car) > 0) {
        param_1[0x23] = (int)CodeRef{G<uint>(0x060d013c)}(0x42);
      }
      if ((int)CodeRef{G<uint>(0x060d013c)}(0x46) > 0x6666) {
        G<byte>(obj + 0x52) = 1;
      } else {
        f_0603544e(param_1);
      }
    }
  } else if (mode == 2) {
    sp[3] = param_1[7];
    sp[4] = 0;
    sp[5] = param_1[9];
    G<int>(0x060cdb18) = sp[3];
    G<int>(0x060cdb1c) = sp[4];
    G<int>(0x060cdb20) = sp[5];
    param_1[0x23] = (int)CodeRef{G<uint>(0x060d013c)}(0x42);
    // (the heading taken whole in a tick: a step's own difference, as a rate that 0x060187A0 adds half of; game/rate.h)
    G<uint>(0x060cdaec) = (uint)rate::twice((int)CodeRef{G<uint>(0x060d00b0)}((int)param_1[0xb] - G<int>(obj + 0x1c)));
    const uint seg = 0x0605d000 + (uint)((int)G<short>(obj + 0x58) * 0x30);
    sp[2] = (int)seg;
    param_1[0x25] = (int)f_06018ae0(P<int>(obj), P<int>(seg + 0x20));
    G<int>(obj + 0xc) = param_1[7];
    G<int>(obj + 0x14) = param_1[9];
  } else if (mode == 3 || mode == 4) {
    arg = 0;
  }
  f_060187a0((int)(sp + 6).addr, param_1.addr, P<int>(obj), arg);

  const uint s1 = (int)param_1[0x12] < 0 ? 0xffff0000u : 0x10000u;
  const uint s2 = G<int>(obj + 0x20) < 0 ? 0xffff0000u : 0x10000u;
  if (s1 == s2) {
    const int v = G<int>(obj + 0x20);
    sp[2] = v;
    int q = (int)f_06018b08(v, v);
    if (G<int>(obj + 0x20) < 0) {
      q = -q;
    }
    G<int>(obj + 0x20) = G<int>(obj + 0x20) - rate::half((int)f_06018b08(0x1cccc, q));  // (a tick's damping)
  }
  const uint t1 = (int)param_1[0x10] < 0 ? 0xffff0000u : 0x10000u;
  const uint t2 = G<int>(obj + 0x18) < 0 ? 0xffff0000u : 0x10000u;
  if (t1 == t2) {
    const int v = G<int>(obj + 0x18);
    sp[2] = v;
    int q = (int)f_06018b08(v, v);
    if (G<int>(obj + 0x18) < 0) {
      q = -q;
    }
    G<int>(obj + 0x18) = G<int>(obj + 0x18) - rate::half((int)f_06018b08(0x1cccc, q));
  }
  const uint len = f_06018c22(P<uint>(0x060cdb3c), P<uint>(0x060cdadc));
  const int d = (int)f_06018b08((int)len, 0x35555);
  sp[2] = d;
  G<uint>(obj + 0x28) = CodeRef{G<uint>(0x060d00b0)}(G<int>(obj + 0x28) + rate::half(d));  // (the wheels' turn)
}

// 0x060358c0: reset a car controller: clear its speeds and state, take the position and heading of its object
void f_060358c0(Ptr<undefined4> param_1)
{
  const Ptr<undefined4> obj(param_1[0]);
  param_1[0x12] = 0;
  param_1[0x11] = 0;
  param_1[0x10] = 0;
  param_1[0xf] = 0;
  param_1[0xe] = 0;
  param_1[0xd] = 0;
  param_1[0x19] = 0;
  param_1[0x18] = 0;
  param_1[0x17] = 0;
  param_1[0x1c] = 0;
  param_1[0x1b] = 0;
  param_1[0x1a] = 0;
  param_1[0x1f] = 0;
  param_1[0x1e] = 0;
  param_1[0x1d] = 0;
  param_1[0x22] = 0;
  param_1[0x21] = 0;
  param_1[0x20] = 0;
  param_1[4] = obj[0];
  param_1[5] = obj[1];
  param_1[6] = obj[2];
  param_1[10] = obj[6];
  param_1[0xb] = obj[7];
  param_1[0xc] = obj[8];
  param_1[7] = obj[3];
  param_1[8] = obj[4];
  param_1[9] = obj[5];
  param_1[0x13] = 0x3e80000;
  param_1[0x15] = 0x10;
  param_1[0x14] = 10;
  param_1[0x16] = 0x10;
  param_1[0x24] = 0;
  param_1[0x23] = 0;
  param_1[0x25] = 0;
  param_1[0x28] = 0;
  param_1[0x29] = 0;
  param_1[0x2a] = 0;
  G<byte>(param_1.addr + 0xac) = 0;
  G<byte>(param_1.addr + 0xb0) = 0;
  G<byte>(param_1.addr + 0xad) = 0;
  G<byte>(param_1.addr + 0xae) = G<byte>(obj.addr + 0x4f);
}

// 0x0603596a: point the car-physics table words at their data (0x06046d94, 0x06046d9c, 0x06046d98)
void f_0603596a()
{
  G<uint>(0x06046d94) = 0x06060c00;
  G<uint>(0x06046d9c) = 0x06060d08;
  G<uint>(0x06046d98) = 0x0605d000;
}

// 0x06035a2a: reset a car object's physics fields (grip terms to 0.2, speeds, flags, segment)
void f_06035a2a(int param_1)
{
  G<uint>(param_1 + 0x38) = 0x3333;
  G<uint>(param_1 + 0x34) = 0x3333;
  G<uint>(param_1 + 0x30) = 0x3333;
  G<uint>(param_1 + 0x2c) = 0x3333;
  G<uint>(param_1 + 0x48) = 0;
  G<uint>(param_1 + 0x44) = 0;
  G<uint>(param_1 + 0x40) = 0;
  G<uint>(param_1 + 0x3c) = 0;
  G<uint>(param_1 + 0x5c) = 0;
  G<uint>(param_1 + 0x28) = 0;
  G<uint>(param_1 + 0x24) = 0;
  G<byte>(param_1 + 0x52) = 0;
  G<uint>(param_1 + 0x54) = 0;
  G<ushort>(param_1 + 0x58) = 0;
  G<ushort>(param_1 + 0x5a) = 0;
}

// 0x06035a60: set up a car's controller: the native physics (reset, wheel matrices, tables by course) or, in a
// network-linked race, the link program at 0x06077010 (flag at 0x06046da0)
int f_06035a60(Ptr<int> param_1)
{
  const int obj = param_1[0];
  if (G<int>(0x06006200) != 0 && G<byte>(0x06004e39) != 4 && G<byte>(0x06004e39) != 5 &&
      G<byte>(0x06004e39) != 6 && G<char>(0x06004e5b) == 1 && G<byte>(0x06004e66) != 0) {
    const int two = (G<uint>(0x06006b58) & 0xff) == 2 ? 1 : 0;
    f_06035a2a(obj);
    const uint r = CodeRef{G<uint>(0x06077010)}(G<byte>(param_1[0] + 0x4f), param_1, two);
    G<int>(0x06046da0) = 1;
    return (int)r;
  }
  G<int>(0x06046da0) = 0;
  const uint car = G<byte>(obj + 0x4f);
  f_060358c0(P<undefined4>(param_1.addr));
  f_06035a2a(obj);
  const uint n = car * 6 + 13;
  CodeRef{G<uint>(0x060d01b4)}(car, 0x0603f520,
                               ((n - 3) << 24) | ((n - 1) << 16) | ((n - 4) << 8) | (n - 2),
                               ((n + 1) << 24) | (n << 16));
  const uint a = 0x060cd800 + n * 12;
  G<uint>(a) = 0;
  G<uint>(a + 4) = 0;
  G<uint>(a + 8) = 0;
  const uint b = 0x060cd800 + (n + 1) * 12;
  G<uint>(b) = 0;
  G<uint>(b + 4) = 0;
  G<uint>(b + 8) = 0;
  G<uint>(0x06046d88) = 0x06006b60;
  G<uint>(0x06046d8c) = 0x06006b5c;
  const int sel = (signed char)G<byte>(0x06004e5b);
  const uint t = 0x0604160c + (uint)G<byte>(0x06004e37 + sel) * 32;
  if (sel == 1) {
    G<uint>(0x06046d90) = t + 0x80;
  } else {
    G<uint>(0x06046d90) = t;
  }
  return sel;
}

// 0x06035bdc: run a car's controller step: the link program's (0x06077014) or the native physics (0x06035580)
void f_06035bdc(Ptr<int> param_1)
{
  if (G<int>(0x06046da0) == 1) {
    CodeRef{G<uint>(0x06077014)}(G<byte>(param_1[0] + 0x4f), param_1);
    return;
  }
  f_06035580(param_1);
}

// 0x06035c34: copy 17 words from param_2 to param_1
void f_06035c34(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  for (int i = 0; i < 0x11; i++) {
    param_1[i] = param_2[i];
  }
}

// 0x06035c7e: set up the gear/engine controller of the car at param_1 (its 17-word block at +0x94 from the table at
// 0x0603f9f0, param_2 at +0xb8, a table pointer at +0xb4), reset the record at 0x060471e4 and, when the record at
// 0x060471e8 asks for it (byte +0x28 is 1), start the car sound effects (0x06036394)
void f_06035c7e(int param_1, undefined4 param_2)
{
  f_06035c34(P<undefined4>(param_1 + 0x94), P<undefined4>(0x0603f9f0));
  G<undefined4>(param_1 + 0xb8) = param_2;
  G<uint>(param_1 + 0xb4) = 0x0603f788;
  const uint rec = G<uint>(0x060471e4);
  G<int>(rec) = 0;
  G<int>(rec + 0xc) = 0x3200000;
  G<int>(rec + 0x14) = 0;
  G<int>(rec + 0x18) = 0;
  G<int>(rec + 4) = 0;
  G<int>(rec + 8) = 0;
  G<uint>(rec + 0x1c) = 0x0603f530;
  if (G<char>(G<uint>(0x060471e8) + 0x28) == 1) {
    f_06036394(param_1);
  }
}

// 0x06035ce4: a value interpolated from the table at +0x1c of the record at 0x060471e4: param_1 (16.16 angle-like
// value, reduced modulo 100 in its integer part) picks the entry and the fraction between two neighbours; the result
// is scaled by param_2, the word at +0x38 of the record at 0x060471ec and by 0x6666 * the word at 0x06046d84 + 1.0
int f_06035ce4(undefined4 param_1, undefined4 param_2)
{
  const int rem = f_06018e44(100, (short)((uint)param_1 >> 16));
  const uint frac = f_06018b08(rem << 16, 0x28f);
  const int idx = (short)(f_06018b08((int)param_1, 0x28f) >> 16);
  const uint tbl = G<uint>(G<uint>(0x060471e4) + 0x1c);
  const int a = G<int>(tbl + idx * 4);
  const int b = G<int>(tbl + (idx + 1) * 4);
  const int base = a + (int)f_06018b08(b - a, (int)frac);
  const uint s = f_06018b08(G<int>(G<uint>(0x060471ec) + 0x38), (int)param_2);
  const uint v = f_06018b08(base, (int)s);
  const int k = (int)f_06018b08(0x6666, G<int>(0x06046d84));
  return (int)f_06018b08((int)v, 0x10000 + k);
}

// 0x06035d6a: step the gear (param_1+0x28, 0..6) by the pad: bit 0x2000 down one (and sets the word at 0x060471e4's
// record to 1), bit 0x1000 up one; returns the new gear
int f_06035d6a(int param_1)
{
  int gear = G<int>(param_1 + 0x28);
  const uint pad = G<uint>(G<uint>(G<uint>(0x060471e8) + 0xc));
  if ((pad & 0x2000) == 0) {
    if ((pad & 0x1000) != 0) {
      gear = gear + 1;
      if (gear > 6) {
        gear = 6;
      }
    }
  } else {
    gear = gear - 1;
    G<int>(G<uint>(0x060471e4)) = 1;
    if (gear < 0) {
      gear = 0;
    }
  }
  return gear;
}

// 0x06035de6: the automatic gear for the car block param_1 (1..6): up one when the speed word [2] is above 0x27100000
// and the record at 0x060471e4 shows the engine strong enough, down one when below a limit from word [0]; gear 1 in
// mode 3
int f_06035de6(Ptr<undefined4> param_1)
{
  if (G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) == 3) {
    return 1;
  }
  const int speed = (int)param_1[2];
  int gear = (int)param_1[10];
  const uint rec = G<uint>(0x060471e4);
  if (speed <= 0x27100000 || 0x1998 < G<int>(rec + 0x14) || 0xcccb < G<int>(rec + 4)) {
    const int limit = (int)f_06018b08(0x7d00000, (int)param_1[0]);
    if (speed < limit + 0x13880000) {
      gear = gear - 1;
    }
  } else {
    gear = gear + 1;
  }
  if (gear < 1) {
    gear = 1;
  } else if (gear > 6) {
    gear = 6;
  }
  return gear;
}

// 0x06035e54: choose the gear of the car at param_1 (by the pad in mode 1, else automatically), count down the word
// at the record 0x060471e4, play the shift sound (0x52) when it changed in mode 0, and in mode 2 take it from the
// table at 0x0603fa34; returns the gear
int f_06035e54(int param_1)
{
  // (60 Hz, game/rate.h: the shift timer, the pad's shifts and the gear changes stay on the even step, 30 Hz
  // bookkeeping; the odd step keeps the gear the even one chose)
  const bool full = rate::full();
  const uint rec = G<uint>(0x060471e4);
  if (full && 0 < G<int>(rec)) {
    G<int>(rec) = G<int>(rec) - 1;
  }
  int gear;
  if (G<int>(param_1 + 0x24) == 1) {
    gear = full ? f_06035d6a(param_1) : G<int>(param_1 + 0x28);
  } else {
    gear = f_06035de6(P<undefined4>(param_1));
  }
  const uint mode = G<uint>(G<uint>(0x060471e8) + 0x24);
  if (gear != G<int>(param_1 + 0x28) && G<int>(mode) == 0) {
    if (!full) {
      gear = G<int>(param_1 + 0x28);
    } else {
      G<int>(param_1 + 0x28) = gear;
      f_060254fe(0x52);
    }
  }
  if (G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) == 2) {
    const int track = f_06026a42();
    gear = G<int>(0x0603fa34 + track * 4);
    G<int>(param_1 + 0x28) = gear;
  }
  return gear;
}

// 0x06035ee2: the engine level from the pad's throttle byte (record 0x060471e8 +8: 0x30 is zero) as a 16.16 value
// (0x8000 in mode 1), times the word at +0x3c of the record at 0x060471ec; the flag byte param_1[5] says whether it is
// above 0x3333 (not set in mode 1); returns it, at least 0
int f_06035ee2(int param_1)
{
  const int v = (int)G<byte>(G<uint>(G<uint>(0x060471e8) + 8)) - 0x30;
  int level = (((v + (v < 0 ? 1 : 0)) >> 1) << 16) >> 6;
  if (G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) == 1) {
    level = 0x8000;
  } else {
    G<byte>(param_1 + 5) = level > 0x3333 ? 1 : 0;
  }
  int r = (int)f_06018b08(level, G<int>(G<uint>(0x060471ec) + 0x3c));
  if (r < 0) {
    r = 0;
  }
  return r;
}

// 0x06035f40: store and return the brake level (0 in mode 1, 0x3333 in mode 2, else the byte at +4 of the record at
// 0x060471e8 less 0x30 as a fraction of 0x84, limited to 0..1.0) into *param_1
int f_06035f40(Ptr<undefined4> param_1)
{
  const int mode = G<int>(G<uint>(G<uint>(0x060471e8) + 0x24));
  int level = 0;
  if (mode == 2) {
    level = 0x3333;
  } else if (mode != 1) {
    const int q = f_06018ba8(((int)G<byte>(G<uint>(G<uint>(0x060471e8) + 4)) - 0x30) * 0x10000, 0x840000);
    level = q < 0 ? 0 : (q > 0x10000 ? 0x10000 : q);
  }
  param_1[0] = (undefined4)level;
  return level;
}

// 0x06035fca: engine step of the car object param_1 (engine block at +0x94: level, rpm +0x9c, ...; state record at
// *0x060471e4): throttle and brake levels, engine speed towards the drive wheel speed (capped 0x3a980000), wheel
// spin (+0x84), torque (+0xc4), the engine sound; returns the drive force (also left at +0xcc less the drag)
int f_06035fca(int param_1)
{
  uint rec = G<uint>(0x060471e4);
  G<uint>(param_1 + 0x9c) = f_06018b08(G<int>(param_1 + 0x98), 0x11e7a9a);
  int brake = f_06035f40(Ptr<undefined4>(param_1 + 0x94));
  int throttle = f_06035e54(param_1 + 0x94);
  if (G<int>(rec) != 0) {
    throttle = 0;
    brake = 0x9999;
  }
  int mode = G<int>(G<int>(G<int>(0x060471e8) + 0x24));
  if (mode == 3 || mode == 4) {
    throttle = 0;
  }
  int drag = G<int>(G<int>(0x060471ec) + 0x5c);
  int boost = (int)f_06018b08(G<int>(0x06046d84), 0x9999);
  G<uint>(rec + 0x10) = f_06018b08(G<int>(0x0603fa58 + (throttle + 1) * 4), drag - boost);
  int wheel = (int)CodeRef{G<uint>(0x060d015c)}(4, 0x62, 0x5b);
  int target;
  if (wheel < 0) {
    target = 0;
  }
  else {
    target = (int)f_06018b08(f_06018ba8(wheel, 0x1e28c), G<int>(rec + 0x10));
    if (target < 0x80000) {
      target = (int)f_06018b08(target, 0x7080000);
    }
    else {
      target = 0x3a980000;
    }
  }
  if (throttle == 0) {
    // (out of gear the engine speed takes the last step's free-running target, a tick ahead: half the way at 60,
    // game/rate.h)
    G<int>(param_1 + 0x9c) = G<int>(param_1 + 0x9c) + rate::half(G<int>(rec + 0xc) - G<int>(param_1 + 0x9c));
    G<int>(param_1 + 0xc4) = f_06018ba8(wheel, 0x4ccc);
    G<int>(param_1 + 0x84) = 0;
  }
  else {
    int rpm = G<int>(rec + 8) + target;
    G<int>(rec + 0xc) = rpm;
    G<int>(rec + 0xc) = rpm < 0 ? 0 : (rpm < 0x3a980000 ? rpm : 0x3a980000);
    // (the engine speed's step limit is per tick: half of it a step at 60, game/rate.h)
    const int limit = rate::half(0x1900000);
    int step = G<int>(rec + 0xc) - G<int>(param_1 + 0x9c);
    int mag = step < 0 ? -step : step;
    if (limit < mag) {
      step = step < 1 ? -limit : limit;
    }
    G<int>(param_1 + 0x9c) = G<int>(param_1 + 0x9c) + step;
    if (target < G<int>(param_1 + 0x9c)) {
      int slip = f_06018ba8(G<int>(param_1 + 0x9c) - target, G<int>(param_1 + 0x9c));
      G<int>(param_1 + 0x84) = slip < 0 ? -slip : slip;
      if (0x10000 < G<int>(param_1 + 0x84)) {
        G<int>(param_1 + 0x84) = 0x10000;
      }
    }
    else {
      G<int>(param_1 + 0x84) = 0;
    }
    G<int>(param_1 + 0xc4) = f_06018ba8(G<int>(param_1 + 0x98), G<int>(rec + 0x10));
  }
  if (G<int>(param_1 + 0x9c) < 0x3e80001 || wheel < 1) {
    G<int>(param_1 + 0x84) = 0;
  }
  if (G<int>(param_1 + 0x9c) < 0x17700000 && 0xcccc < brake) {
    G<int>(rec + 0x18) = 0x10000 - f_06018ba8(0x17700000 - G<int>(param_1 + 0x9c), 0x17700000);
  }
  else {
    G<int>(rec + 0x18) = 0x10000;
  }
  G<int>(rec + 0x14) = G<int>(param_1 + 0x84);
  int scale = G<int>(0x0603f9e0) + f_06018ba8(G<int>(0x0603f9e4), G<int>(rec + 0x10));
  int torque = f_06035ce4(G<uint>(param_1 + 0x9c), (undefined4)brake);
  G<int>(rec + 0xc) = f_06018ba8(torque - G<int>(0x0603f9e8), scale) * 0x100 + G<int>(param_1 + 0x9c);
  int rpm = G<int>(rec + 0xc);
  G<int>(rec + 0xc) = rpm < 0 ? 0 : (rpm < 0x3a980000 ? rpm : 0x3a980000);
  // Ghidra drops the value passed: 0x06019296 shifts r0 (8 x shar), which holds 0x06018b08's 16.16 product here
  // (0x06036252-0x06036258), not the high word that call leaves in r4.
  int product = (int)f_06018b08(G<int>(rec + 0xc) - G<int>(param_1 + 0x9c), scale);
  int load = (int)f_06018b08(f_06019296(product), 0xfe76);
  G<uint>(param_1 + 0x98) = f_06018b08(G<int>(param_1 + 0x9c), 0xe4);
  int force = throttle == 0 ? 0 : f_06018b70(load, G<int>(rec + 0x10), 0x4ccc);
  if (rate::full() && G<char>(G<int>(0x060471e8) + 0x28) == 1 && (G<uint>(0x060425d4) & 1) == 0 &&
      G<int>(0x06006660) != 1) {  // (the engine sound on even passes: 30 Hz, game/rate.h)
    f_060364de(G<int>(param_1 + 0x9c), brake, (int)f_06018b08(0x2147, G<int>(param_1 + 0xc4)));
  }
  int drag_force = f_06035ee2(param_1);
  G<int>(rec + 4) = drag_force;
  G<int>(param_1 + 0x60) = drag_force;
  G<int>(param_1 + 0xcc) = force - G<int>(param_1 + 0x60);
  return force;
}

}  // namespace spe::game
