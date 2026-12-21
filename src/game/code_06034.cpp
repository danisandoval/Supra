// Ported from the decompiled main program (docs/porting.md): functions at 0x06034000-0x06034FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x060340c4: the signed byte at index param_1 of the table at 0x0603f368
int f_060340c4(int param_1)
{
  return (int)G<signed char>(0x0603f368 + param_1);
}

// 0x06034100: clear the first two words of the block at 0x060471dc (the hit sound delays)
void f_06034100()
{
  const uint block = G<uint>(0x060471dc);
  G<uint>(block) = 0;
  G<uint>(block + 4) = 0;
}

// 0x0603410e: body contact of the car: the 6 points' sums of the rows 0x0d.. and 0x0e.. (the second scaled by 0x170a),
// rebuilt into the spin and velocity pushes, scaled by param_1; plays the hit sound when the depth passes 0x60000
// (the delay at +4 of the block 0x060471dc counts down between sounds) and charges the +0x38 meter on a deep hit
uint f_0603410e(undefined4 param_1)
{
  const uint car = G<uint>(0x060471e8);
  int row = G<int>(car + 0x20) * 6;
  int rowIdx = row + 0xd;
  const int depth = (int)CodeRef{G<uint>(0x060d013c)}(rowIdx);
  uint result = 0;
  // A fresh solver sample supplies a tick's force. Keep the original impulse path outside active races.
  if (depth == 0 || !rate::contact_sample()) {
    return 0;
  }
  G<int>(0x060cdc5c) = 0;
  G<int>(0x060cdc60) = 0;
  G<int>(0x060cdc64) = 0;
  G<int>(0x060cdc68) = 0;
  G<int>(0x060cdc6c) = 0;
  G<int>(0x060cdc70) = 0;
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d010c)}(6);
  const uint delayBlock = G<uint>(0x060471dc);
  if (G<int>(delayBlock + 4) == 0) {
    const int again = (int)CodeRef{G<uint>(0x060d013c)}(rowIdx);
    if (again > 0x60000) {
      if (G<int>(G<uint>(car + 0x24)) == 0) {
        f_060254fe(0x33);
      }
      G<uint>(G<uint>(0x060471dc) + 4) = 5;
    }
  } else if (rate::full()) {
    G<int>(delayBlock + 4) = G<int>(delayBlock + 4) - 1;
  }
  const uint rowA = 0x060cd800 + rowIdx * 0xc;
  G<int>(0x060cdc68) = G<int>(0x060cdc68) + G<int>(rowA);
  G<int>(0x060cdc6c) = G<int>(0x060cdc6c) + G<int>(rowA + 4);
  G<int>(0x060cdc70) = G<int>(0x060cdc70) + G<int>(rowA + 8);
  const uint rowB = 0x060cd800 + (row + 0xe) * 0xc;
  for (uint k = 0; k < 12; k += 4) {
    G<uint>(rowB + k) = f_06018b08(G<int>(rowB + k), 0x170a);
  }
  G<int>(0x060cdc5c) = G<int>(0x060cdc5c) + G<int>(rowB);
  G<int>(0x060cdc60) = G<int>(0x060cdc60) + G<int>(rowB + 4);
  G<int>(0x060cdc64) = G<int>(0x060cdc64) + G<int>(rowB + 8);
  CodeRef{G<uint>(0x060d00cc)}();
  G<uint>(0x060cdc68) = f_06018b08(G<int>(0x060cdc68), (int)param_1);
  G<uint>(0x060cdc6c) = f_06018b08(G<int>(0x060cdc6c), (int)param_1);
  G<uint>(0x060cdc70) = f_06018b08(G<int>(0x060cdc70), (int)param_1);
  G<int>(0x060cdc44) = G<int>(0x060cdc44) + rate::contact_delta(G<int>(0x060cdc68));
  G<int>(0x060cdc48) = G<int>(0x060cdc48) + rate::contact_delta(G<int>(0x060cdc6c));
  G<int>(0x060cdc4c) = G<int>(0x060cdc4c) + rate::contact_delta(G<int>(0x060cdc70));
  G<uint>(0x060cdc5c) = f_06018b08(G<int>(0x060cdc5c), G<int>(0x060cdaac));
  G<uint>(0x060cdc60) = f_06018b08(G<int>(0x060cdc60), G<int>(0x060cdab0));
  G<uint>(0x060cdc64) = f_06018b08(G<int>(0x060cdc64), G<int>(0x060cdab4));
  G<uint>(0x060cdc5c) = f_06018b08(G<int>(0x060cdc5c), 0x8000);
  G<uint>(0x060cdc60) = f_06018b08(G<int>(0x060cdc60), 0x8000);
  G<uint>(0x060cdc64) = f_06018b08(G<int>(0x060cdc64), 0x8000);
  G<int>(0x060cdc50) = G<int>(0x060cdc50) + rate::contact_delta(G<int>(0x060cdc5c));
  G<int>(0x060cdc54) = G<int>(0x060cdc54) + rate::contact_delta(G<int>(0x060cdc60));
  G<int>(0x060cdc58) = G<int>(0x060cdc58) + rate::contact_delta(G<int>(0x060cdc64));
  result = G<byte>(car + 0x29);
  if (result == 1) {
    result = G<uint>(car + 0x38);
    if ((int)result < 0x10000) {
      const int clamped = depth < 0x640000 ? depth : 0x640000;
      const int charge = f_06018ba8(clamped, 0x4e200000) >> 4;
      G<int>(car + 0x38) = G<int>(car + 0x38) + rate::contact_delta(charge);
      result = (uint)charge;
    }
  }
  return result;
}

// 0x06034338: push of wheel param_1 from its offset to the car body (rows 0x3a.. less 0x060cdc38): the offset is
// scaled by the lean (param_3, param_4) and param_2, along the axis at 0x060cdc80, into row param_1 + 99; returns
// what the hook 0x060d013c makes of that row (the push strength)
int f_06034338(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  const int row = (param_1 + 0x3a) * 0xc;
  G<int>(0x060cd830) = G<int>(0x060cd800 + row) - G<int>(0x060cdc38);
  G<int>(0x060cd834) = G<int>(0x060cd804 + row) - G<int>(0x060cdc3c);
  G<int>(0x060cd838) = G<int>(0x060cd808 + row) - G<int>(0x060cdc40);
  G<uint>(0x060cd83c) = G<uint>(0x0603f3d4);
  G<uint>(0x060cd840) = G<uint>(0x0603f3d8);
  G<uint>(0x060cd844) = G<uint>(0x0603f3dc);
  f_06018d02(Ptr<int>(0x060cd83c), Ptr<uint>(0x060cd83c), Ptr<uint>(0x060cdc80));
  const uint dot = f_06018c22(Ptr<uint>(0x060cd830), Ptr<uint>(0x060cd83c));
  const int k = f_06018ab4((int)param_3, (int)param_4, (int)dot);
  const uint out = 0x060cd800 + (param_1 + 99) * 0xc;
  G<uint>(out) = f_06018b08((int)f_06018b08(k, (int)param_2), G<int>(0x060cdc80));
  G<uint>(out + 4) = f_06018b08((int)f_06018b08(k, (int)param_2), G<int>(0x060cdc84));
  G<uint>(out + 8) = f_06018b08((int)f_06018b08(k, (int)param_2), G<int>(0x060cdc88));
  return (int)CodeRef{G<uint>(0x060d013c)}(param_1 + 99);
}

// 0x06034406: charge the meters of the car (+0x38 or +0x3c of the table at 0x060471e8) from the contact depth
// param_2 when the car's mode byte (+0x29) is 1: a wheel whose flag byte (6-byte table at 0x0603f3e0) is 0 charges
// +0x38 (while below 0x1999), another charges +0x3c (while below 0x9999)
void f_06034406(int param_1, int param_2)
{
  SatStack frame;
  Ptr<byte> flags = frame.alloc<byte>(8);
  f_06018fe4(6, flags.addr, 0x0603f3e0);
  const uint car = G<uint>(0x060471e8);
  if (G<byte>(car + 0x29) != 1) {
    return;
  }
  const int clamped = param_2 < 0x1f40000 ? param_2 : 0x1f40000;
  // (60 Hz, game/rate.h: the meters take the depth of a contact a tick. The contact is found a tick ahead and its
  // push stays whole, so at 60 a hit is still seen on the step after it: a new contact (the point's depth slot,
  // written by 0x060344D2 after this call, not marked by the last step) charges whole, one that goes on from the last
  // step half a step, as the body contact's friction (0x060346E4))
  const bool going_on = G<int>(car + 0x7c + param_1 * 4) == -0x270f0000;
  const auto charge = [going_on](int c) { return going_on ? rate::half(c) : c; };
  if (G<byte>(flags.addr + param_1) == 0) {
    if (G<int>(car + 0x38) < 0x1999) {
      G<int>(car + 0x38) = G<int>(car + 0x38) + charge(f_06018ba8(clamped, 0x4dbc0000) >> 4);
    }
  } else if (G<int>(car + 0x3c) < 0x9999) {
    G<int>(car + 0x3c) = G<int>(car + 0x3c) + charge(f_06018ba8(clamped, 0x76c0000) >> 1);
  }
}

// 0x060344d2: contact of the 5 body points (rows 0x3a..) with the ground: for each, ask the hooks; on a contact
// push (via 0x06034338) and charge the meters (0x06034406), keep the strongest and, for the first, add the
// scaled hit direction to the point's push; otherwise store the depth plus the point's height and the axis. May play
// a hit sound (delay at 0x060471dc). param_1 / param_2 go to 0x06034338 as lean values. Returns the strongest push
int f_060344d2(undefined4 param_1, undefined4 param_2)
{
  SatStack frame;
  Ptr<int> st = frame.alloc<int>(4);  // 0: depth, 4: flags, 8: extra word
  const uint car = G<uint>(0x060471e8);
  uint meter = car + 0x40;
  uint depthSlot = car + 0x7c;
  int strongest = 0;
  bool first = true;

  for (int i = 0; i < 5; i++) {
    CodeRef{G<uint>(0x060d01c8)}(i + 0x3a, 0x5a, 0x60, 0x61);
    CodeRef{G<uint>(0x060d01d0)}(0x61, st.addr, st.addr + 4, st.addr + 8);
    const int depth = st[0];
    const uint flags = (uint)st[1];
    const uint row = 0x060cd800 + (i + 99) * 0xc;
    if ((flags & 0x8000) == 0) {
      G<int>(depthSlot) = depth + G<int>(0x060cd804 + (i + 0x3a) * 0xc);
      G<uint>(meter) = G<uint>(0x060cdc80);
      G<uint>(meter + 4) = G<uint>(0x060cdc84);
      G<uint>(meter + 8) = G<uint>(0x060cdc88);
      G<uint>(row) = 0;
      G<uint>(row + 4) = 0;
      G<uint>(row + 8) = 0;
    } else {
      int push = f_06034338(i, depth, param_1, param_2);
      f_06034406(i, push);
      if (strongest < push) {
        strongest = push;
      }
      if (first) {
        first = false;
        CodeRef{G<uint>(0x060d015c)}(5, 5, 3);
        CodeRef{G<uint>(0x060d0150)}(5, 5);  // normalized in place (r4 = r5)
        push = (int)f_06018b08((int)f_06018c22(Ptr<uint>(0x060cdc80), Ptr<uint>(0x060cdc98)), push);
        if (G<byte>(0x06004e39) == 6) {
          push = -push;
        }
        G<uint>(0x060cd83c) = f_06018b08(G<int>(0x060cd83c), push);
        G<uint>(0x060cd840) = f_06018b08(G<int>(0x060cd840), push);
        G<uint>(0x060cd844) = f_06018b08(G<int>(0x060cd844), push);
        G<int>(row) = G<int>(row) - G<int>(0x060cd83c);
        G<int>(row + 4) = G<int>(row + 4) - G<int>(0x060cd840);
        G<int>(row + 8) = G<int>(row + 8) - G<int>(0x060cd844);
      }
      G<int>(depthSlot) = -0x270f0000;
      G<uint>(meter) = G<uint>(0x060cdc80);
      G<uint>(meter + 4) = G<uint>(0x060cdc84);
      G<uint>(meter + 8) = G<uint>(0x060cdc88);
    }
    depthSlot += 4;
    meter += 12;
  }
  const uint delayBlock = G<uint>(0x060471dc);
  if (!rate::full()) {
    // (the hit sound, its random pick and its delay: 30 Hz bookkeeping, game/rate.h)
  } else if (G<int>(delayBlock) == 0) {
    if (strongest > 0x40000 && G<byte>(G<uint>(0x060471e8) + 0x2b) == 1) {
      f_060254fe((f_06019638() & 7) + 0x34);
      G<int>(G<uint>(0x060471dc)) = 10;
    }
  } else {
    G<int>(delayBlock) = G<int>(delayBlock) - 1;
  }
  return strongest;
}

// 0x060346e4: wheel contact: transform the five wheel points (table 0x0603f3e8) at the current and the next position
// (0x060cdc14.. + velocity, angles + spin), take their movement vectors, and when 0x060344d2 finds a contact damp the
// spin and rebuild the spin / velocity pushes from the contact points (entries 0x63..0x67); ends in the 0x060d00cc hook
void f_060346e4(undefined4 param_1, undefined4 param_2)
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d010c)}(4);
  for (int i = 5; i != 0; i = i - 1) {
    CodeRef{G<uint>(0x060d018c)}(i + 0x42, 0x0603f3e8 + (char)((char)i * 12));
  }
  G<int>(0x060cdc20) = G<int>(0x060cdc14) + G<int>(0x060cdc50);
  G<int>(0x060cdc24) = G<int>(0x060cdc18) + G<int>(0x060cdc54);
  G<int>(0x060cdc28) = G<int>(0x060cdc1c) + G<int>(0x060cdc58);
  G<int>(0x060cdc38) = G<int>(0x060cdc2c) + G<int>(0x060cdc44);
  G<int>(0x060cdc3c) = G<int>(0x060cdc30) + G<int>(0x060cdc48);
  G<int>(0x060cdc40) = G<int>(0x060cdc34) + G<int>(0x060cdc4c);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x5a);
  CodeRef{G<uint>(0x060d0194)}(0x58);
  for (int i = 5; i != 0; i = i - 1) {
    CodeRef{G<uint>(0x060d018c)}(i + 0x39, 0x0603f3e8 + (char)((char)i * 12));
  }
  for (int i = 5; i != 0; i = i - 1) {
    int now = 0x060cd800 + (i + 0x42) * 0xc;
    int next = 0x060cd800 + (i + 0x39) * 0xc;
    G<int>(now) = G<int>(next) - G<int>(now);
    G<int>(now + 4) = G<int>(next + 4) - G<int>(now + 4);
    G<int>(now + 8) = G<int>(next + 8) - G<int>(now + 8);
  }
  // (60 Hz: whether the last step's body points were in contact too, their depth slots marked by 0x060344D2)
  bool scraping = false;
  for (uint i = 0; i < 5; i++) {
    scraping = scraping || G<int>(G<uint>(0x060471e8) + 0x7c + i * 4) == -0x270f0000;
  }
  int contact = f_060344d2(param_1, param_2);
  if (contact != 0) {
    // (the velocity, normalised in place, keeps its length less a friction 0x83 * contact a tick. At 60 a contact that
    // goes on from the last step (a scrape) takes half of it a step; a new one (a hit) the whole, as the pushes below,
    // which stay whole: the contact is a tick ahead; game/rate.h)
    const int friction = (int)f_06018b08(0x83, contact);
    int damp = (int)CodeRef{G<uint>(0x060d0150)}(0x5b, 0x5b) - (scraping ? rate::half(friction) : friction);
    if (damp < 0) {
      damp = 0;
    }
    G<uint>(0x060cdc44) = f_06018b08(G<int>(0x060cdc44), damp);
    G<uint>(0x060cdc48) = f_06018b08(G<int>(0x060cdc48), damp);
    G<uint>(0x060cdc4c) = f_06018b08(G<int>(0x060cdc4c), damp);
    G<int>(0x060cdc5c) = 0;
    G<int>(0x060cdc60) = 0;
    G<int>(0x060cdc64) = 0;
    G<int>(0x060cdc68) = 0;
    G<int>(0x060cdc6c) = 0;
    G<int>(0x060cdc70) = 0;
    CodeRef{G<uint>(0x060d010c)}(6);
    for (int i = 5; i != 0; i = i - 1) {
      CodeRef{G<uint>(0x060d0184)}(4, i + 0x62);
      CodeRef{G<uint>(0x060d014c)}(4, 4, 0x0603f3e8 + (char)((char)i * 12));
      G<int>(0x060cdc5c) = G<int>(0x060cdc5c) - G<int>(0x060cd830);
      G<int>(0x060cdc60) = G<int>(0x060cdc60) - G<int>(0x060cd834);
      G<int>(0x060cdc64) = G<int>(0x060cdc64) - G<int>(0x060cd838);
    }
    for (int i = 5; i != 0; i = i - 1) {
      int e = 0x060cd800 + (i + 0x62) * 0xc;
      G<int>(0x060cdc68) = G<int>(0x060cdc68) + G<int>(e);
      G<int>(0x060cdc6c) = G<int>(0x060cdc6c) + G<int>(e + 4);
      G<int>(0x060cdc70) = G<int>(0x060cdc70) + G<int>(e + 8);
    }
    G<uint>(0x060cdc68) = f_06018b08(G<int>(0x060cdc68), f_06018ba8(0x10000, (int)param_2));
    G<uint>(0x060cdc6c) = f_06018b08(G<int>(0x060cdc6c), f_06018ba8(0x10000, (int)param_2));
    G<uint>(0x060cdc70) = f_06018b08(G<int>(0x060cdc70), f_06018ba8(0x10000, (int)param_2));
    G<int>(0x060cdc44) = G<int>(0x060cdc44) + G<int>(0x060cdc68);
    G<int>(0x060cdc48) = G<int>(0x060cdc48) + G<int>(0x060cdc6c);
    G<int>(0x060cdc4c) = G<int>(0x060cdc4c) + G<int>(0x060cdc70);
    G<uint>(0x060cdc5c) = f_06018b08(G<int>(0x060cdc5c), G<int>(0x060cdaac));
    G<uint>(0x060cdc60) = f_06018b08(G<int>(0x060cdc60), G<int>(0x060cdab0));
    G<uint>(0x060cdc64) = f_06018b08(G<int>(0x060cdc64), G<int>(0x060cdab4));
    G<int>(0x060cdc50) = G<int>(0x060cdc50) + G<int>(0x060cdc5c);
    G<int>(0x060cdc54) = G<int>(0x060cdc54) + G<int>(0x060cdc60);
    G<int>(0x060cdc58) = G<int>(0x060cdc58) + G<int>(0x060cdc64);
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x060349bc: step the halfword param_1[1] towards param_1[0] on a 300-long loop (the difference taken modulo 300
// and wrapped to -200..200); returns the new value
int f_060349bc(Ptr<short> param_1)
{
  const int prev = param_1[1];
  const int d = f_06018e44(300, (int)param_1[0] - prev);
  int v = prev + d;
  if (d < -200) {
    v += 300;
  } else if (d > 200) {
    v -= 300;
  }
  param_1[1] = (short)v;
  return v;
}

// 0x060349fa: strength of the scrape against the nearby objects of the class at byte +0x50 of param_1: the objects of
// that class (count in 0x06046cf0, pointers in 0x06006b60) within 0x1e0000 and beyond 0x30000 add a falloff
// term built from the distance and the object's direction; the sum is capped at 0xe49b
Ptr<undefined> f_060349fa(Ptr<int> param_1)
{
  int count = G<int>(0x06046cf0 + G<byte>(param_1.addr + 0x50) * 4);
  if (count == 0) {
    return Ptr<undefined>(0);
  }
  G<uint>(0x060cd83c) = G<uint>(param_1.addr);
  G<uint>(0x060cd840) = G<uint>(param_1.addr + 4);
  G<uint>(0x060cd844) = G<uint>(param_1.addr + 8);
  int sum = 0;
  while (--count >= 0) {
    const uint obj = G<uint>(0x06006b60 + count * 4);
    G<int>(0x060cd854) = G<int>(obj) - G<int>(0x060cd83c);
    G<int>(0x060cd858) = G<int>(obj + 4) - G<int>(0x060cd840);
    G<int>(0x060cd85c) = G<int>(obj + 8) - G<int>(0x060cd844);
    const int dist = (int)CodeRef{G<uint>(0x060d0150)}(7, 7);  // normalized in place (r4 = r5); its length
    if (dist > 0x1e0000) {
      break;
    }
    if (dist > 0x30000) {
      G<uint>(0x060cd860) = G<uint>(obj + 12);
      G<uint>(0x060cd864) = G<uint>(obj + 16);
      G<uint>(0x060cd868) = G<uint>(obj + 20);
      G<uint>(0x060cd860) = f_06018b08(G<int>(0x060cd860), 0x8000);
      G<uint>(0x060cd864) = f_06018b08(G<int>(0x060cd864), 0x8000);
      G<uint>(0x060cd868) = f_06018b08(G<int>(0x060cd868), 0x8000);
      const int dot = (int)f_06018c22(Ptr<uint>(0x060cd854), Ptr<uint>(0x060cd860));
      if (dot > 0x10) {
        const uint ratio = (uint)f_06018ba8(dot, dist);
        const uint sq = f_06018b08(dot, dot);
        const uint p4 = f_06018b08((int)sq, (int)sq);
        uint term = f_06018b08((int)p4, (int)ratio);
        term = f_06018b08((int)term, (int)sq);
        term = f_06018b08((int)term, dot >> 2);
        const uint scale = CodeRef{G<uint>(0x060d013c)}(8);
        sum += (int)f_06018b08((int)term, (int)scale);
      }
    }
  }
  if (sum > 0xe49b) {
    sum = 0xe49b;
  }
  return Ptr<undefined>((uint)sum);
}

// 0x06034b44: clear the word at +8 of the block at 0x060471dc
void f_06034b44()
{
  G<uint>(G<uint>(0x060471dc) + 8) = 0;
}

// 0x06034b4e: sound for the speed bumps: while the value at 0x060cdc6c is under 0x10 count up the word at +8 of the
// block at 0x060471dc; otherwise, with the car's byte +0x2b = 1, play 0x57 (after more than 10 counts, value up to
// 0x142e3a) or 0x58 (above it); then restart the count
void f_06034b4e()
{
  const uint block = G<uint>(0x060471dc);
  if (G<int>(0x060cdc6c) < 0x10) {
    G<int>(block + 8) = G<int>(block + 8) + 1;
    return;
  }
  if (G<byte>(G<uint>(0x060471e8) + 0x2b) == 1) {
    if (G<int>(0x060cdc6c) < 0x142e3b) {
      if (G<int>(block + 8) > 10) {
        f_060254fe(0x57);
      }
    } else {
      f_060254fe(0x58);
    }
  }
  G<uint>(G<uint>(0x060471dc) + 8) = 0;
}

// 0x06034be8: ground-surface sound of the car param_1 (only on fields with bit 0 of 0x060425d4 set): when the car is
// on the ground (+0x24 target 0) and fast enough (0x17b4 on the hook's speed), take the first non-zero surface byte
// of the contact flags (+0xc) from the table at 0x0603f3cc, restart the sound (0x1c) when the surface changes and
// set its volume from the speed; leaving the ground or stopping silences it
void f_06034be8(int param_1)
{
  uint flags = G<uint>(param_1 + 0xc);
  if ((G<uint>(0x060425d4) & 1) == 0) {
    return;
  }
  const uint car = G<uint>(0x060471e8);
  if (G<int>(G<uint>(car + 0x24)) != 0) {
    if (G<int>(car + 0x2c) != 0) {
      if (G<int>(0x06006948) != 1) {
        f_060254ba(0x1c, 0);
      }
      G<int>(G<uint>(0x060471e8) + 0x2c) = 0;
    }
    return;
  }
  int speed = (int)CodeRef{G<uint>(0x060d0098)}(G<uint>(param_1 + 0x88), 0x10000);
  if (speed < 0) {
    speed = -(int)CodeRef{G<uint>(0x060d0098)}(G<uint>(param_1 + 0x88), 0x10000);
  } else {
    speed = (int)CodeRef{G<uint>(0x060d0098)}(G<uint>(param_1 + 0x88), 0x10000);
  }
  int surface = 0;
  if (speed >= 0x17b4) {
    for (int i = 0; i < 4; i++) {
      surface = (int)G<signed char>(0x0603f3cc + (flags & 7));
      if (surface != 0) {
        break;
      }
      flags >>= 8;
    }
  }
  if (surface == 0) {
    if (G<int>(G<uint>(0x060471e8) + 0x2c) != 0) {
      if (G<int>(0x06006948) != 1) {
        f_060254ba(0x1c, 0);
      }
      G<int>(G<uint>(0x060471e8) + 0x2c) = 0;
    }
    return;
  }
  if (G<int>(G<uint>(0x060471e8) + 0x2c) != surface) {
    if (G<int>(0x06006948) != 1 && G<byte>(G<uint>(0x060471e8) + 0x2b) == 1) {
      f_060254ba(0x1c, 0);
      f_060254fe(surface + 0xf);
    }
    G<int>(G<uint>(0x060471e8) + 0x2c) = surface;
  }
  if (G<int>(0x06006948) != 1 && G<byte>(G<uint>(0x060471e8) + 0x2b) == 1) {
    const int volume = (int)(short)(f_06018b08(speed, 0x300000) >> 16);
    f_060254ba(0x1c, (uint)volume);
  }
}

// 0x06034d3a: engine-side sound level from the speed param_1: silenced (entry +0x10 of the car table sent with 0)
// when not on the ground, above a waiting state or below 0xa3d; otherwise the speed (capped at 0x10000) scaled by
// 0x200000 gives the volume, sent when it changes (+0x18) and the car's byte +0x2b is 1
void f_06034d3a(Ptr<undefined> param_1)
{
  const uint car = G<uint>(0x060471e8);
  const bool active = G<int>(G<uint>(car + 0x24)) == 0 &&
                      (G<int>(car + 0x2c) == 0 || G<byte>(car + 0x1c) == 0) && G<int>(0x06006660) == 0;
  if (!active) {
    f_060254ba(G<int>(car + 0x10), 0);
    G<byte>(G<uint>(0x060471e8) + 0x1c) = 0;
    G<int>(G<uint>(0x060471e8) + 0x18) = 0;
    return;
  }
  int speed = (int)param_1.addr;
  if (speed < 0xa3d) {
    f_060254ba(G<int>(car + 0x10), 0);
    if (G<byte>(G<uint>(0x060471e8) + 0x1c) != 0) {
      G<byte>(G<uint>(0x060471e8) + 0x1c) = 0;
      G<int>(G<uint>(0x060471e8) + 0x18) = 0;
    }
    return;
  }
  if (speed > 0x10000) {
    speed = 0x10000;
  }
  const int volume = (int)(short)(f_06018b08(speed, 0x200000) >> 16);
  const uint now = G<uint>(0x060471e8);
  if (volume != G<int>(now + 0x18) && G<byte>(now + 0x2b) == 1) {
    f_060254ba(G<int>(now + 0x10), (uint)volume);
    G<int>(G<uint>(0x060471e8) + 0x18) = volume;
    G<byte>(G<uint>(0x060471e8) + 0x1c) = 1;
  }
}

// 0x06034e06: send two sound requests, a pair chosen by the word at 0x06006948
void f_06034e06()
{
  if (G<int>(0x06006948) == 1) {
    f_060254ba(0x72, 0);
    f_060254ba(0x78, 0);
  } else {
    f_060254ba(0x1c, 0);
    f_060254ba(0x1d, 0);
  }
}

// 0x06034e48: set up the matrix services for a car's wheels (slots 0x39..0x4d from the tables at 0x0603f4c0..)
// and clear the three accumulated vectors at 0x060cdb48, 0x060cdb00 and 0x060cdb0c
void f_06034e48()
{
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x39);
  CodeRef{G<uint>(0x060d0194)}(0x3a);
  CodeRef{G<uint>(0x060d018c)}(0x4a, 0x0603f4c0);
  CodeRef{G<uint>(0x060d018c)}(0x4b, 0x0603f4cc);
  CodeRef{G<uint>(0x060d018c)}(0x4c, 0x0603f4d8);
  CodeRef{G<uint>(0x060d018c)}(0x4d, 0x0603f4e4);
  CodeRef{G<uint>(0x060d0190)}(0x43, 0x0603f4f0);
  CodeRef{G<uint>(0x060d0190)}(0x45, 0x0603f4fc);
  G<int>(0x060cdb48) = 0;
  G<int>(0x060cdb4c) = 0;
  G<int>(0x060cdb50) = 0;
  G<int>(0x060cdb00) = 0;
  G<int>(0x060cdb04) = 0;
  G<int>(0x060cdb08) = 0;
  G<int>(0x060cdb0c) = 0;
  G<int>(0x060cdb10) = 0;
  G<int>(0x060cdb14) = 0;
}

// 0x06034ef4: wheel param_1 on the ground: push the body point param_4 by the wheel's offset scaled by its
// spring (param_2), add the wheel's contact vector to the sums at 0x060cdb48/0x060cdb00, draw it through the
// matrix services and damp param_3[0x23]
void f_06034ef4(int param_1, undefined4 param_2, Ptr<int> param_3, int param_4)
{
  const int obj = param_3[0];
  const uint src = 0x060cd800 + (uint)(param_1 + 0x4a) * 12;
  G<int>(0x060cdbc0) = G<int>(src) - G<int>(0x060cdaac);
  G<int>(0x060cdbc4) = G<int>(src + 4) - G<int>(0x060cdab0);
  G<int>(0x060cdbc8) = G<int>(src + 8) - G<int>(0x060cdab4);
  G<uint>(0x060cdba8) = G<uint>(0x0603f508);
  G<uint>(0x060cdbac) = G<uint>(0x0603f50c);
  G<uint>(0x060cdbb0) = G<uint>(0x0603f510);
  f_06018d02(P<int>(0x060cdba8), P<uint>(0x060cdba8), P<uint>(0x060cdbb4));
  const uint len = f_06018c22(P<uint>(0x060cdbc0), P<uint>(0x060cdba8));
  const int k = (int)f_06018238((int)len, (int)param_2);
  const int bx = G<int>(0x060cdbb4), by = G<int>(0x060cdbb8), bz = G<int>(0x060cdbbc);
  const int x = (int)f_06018b08(bx, k);
  const int y = (int)f_06018b08(by, (k + (k < 0 ? 1 : 0)) >> 1);
  const int z = (int)f_06018b08(bz, k);
  G<int>(0x060cdbc0) = x;
  G<int>(0x060cdbc4) = y;
  G<int>(0x060cdbc8) = z;
  const uint dst = 0x060cd800 + (uint)param_4 * 12;
  G<int>(dst) = G<int>(dst) + G<int>(0x060cdbc0);
  G<int>(dst + 4) = G<int>(dst + 4) + G<int>(0x060cdbc4);
  G<int>(dst + 8) = G<int>(dst + 8) + G<int>(0x060cdbc8);

  const int off = (int)(signed char)(param_1 * 12);
  const uint contact = param_3.addr + 0x5c + (uint)off;
  G<int>(0x060cdbc0) = G<int>(contact);
  G<int>(0x060cdbc4) = G<int>(contact + 4);
  G<int>(0x060cdbc8) = G<int>(contact + 8);
  G<int>(0x060cdb48) = G<int>(0x060cdb48) + G<int>(0x060cdbc0);
  G<int>(0x060cdb4c) = G<int>(0x060cdb4c) + G<int>(0x060cdbc4);
  G<int>(0x060cdb50) = G<int>(0x060cdb50) + G<int>(0x060cdbc8);
  CodeRef{G<uint>(0x060d017c)}(0x50, 0x50);
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(3);
  v[0] = G<int>(0x0603f430 + off);
  v[1] = G<int>(0x0603f434 + off) + G<int>(obj + 0x2c + param_1 * 4);
  v[2] = G<int>(0x0603f438 + off);
  CodeRef{G<uint>(0x060d014c)}(0x50, 0x50, v);
  G<int>(0x060cdb00) = G<int>(0x060cdb00) - G<int>(0x060cdbc0);
  G<int>(0x060cdb04) = G<int>(0x060cdb04) - G<int>(0x060cdbc4);
  G<int>(0x060cdb08) = G<int>(0x060cdb08) - G<int>(0x060cdbc8);
  param_3[0x23] = rate::scale(0xfefa, param_3[0x23]);  // (the speed's ground drag a tick, game/rate.h)
}

}  // namespace spe::game
