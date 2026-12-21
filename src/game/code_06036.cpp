// Ported from the decompiled main program (docs/porting.md): functions at 0x06036000-0x06036FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0603631c: update the engine/sound value at +8 of the record at 0x060471e4 from param_1 and param_2 through the
// 16.16 multiply and divide helpers
void f_0603631c(undefined4 param_1, int param_2)
{
  const uint rec = G<uint>(0x060471e4);
  const int q = f_06018ba8(G<int>(0x0603f9e4), G<int>(rec + 0x10));
  const int base = G<int>(0x0603f9e0) + q;
  const int d = (int)f_06018b08((int)param_1, G<int>(rec + 0x18));
  G<int>(G<uint>(0x060471e4) + 8) = param_2 - d;
  uint v = f_06018b08(G<int>(0x0603f9ec), G<int>(G<uint>(0x060471e4) + 8));
  v = (uint)f_06018b70((int)v, 0x4ccc, G<int>(G<uint>(0x060471e4) + 0x10));
  const uint p = G<uint>(0x060471e4) + 8;
  const int r = f_06018ba8((int)v, base);
  G<int>(p) = r << 8;
  const uint p2 = G<uint>(0x060471e4) + 8;
  G<uint>(p2) = f_06018b08(G<int>(G<uint>(0x060471e4) + 8), 0xfe76);
}

// 0x06036394: start the car sound effects of the car at param_1 (its byte +4 picks the engine set, byte +7 the
// variant when 0x06006948 is 1): reset the record at 0x060471f0, send the sound commands, store the effect ids at
// +0x10..+0x14 and the level callback at +0x18 (0x06036718 or 0x060366d8)
void f_06036394(int param_1)
{
  int set = f_060340c4(G<byte>(param_1 + 4));
  const uint rec = G<uint>(0x060471f0);
  G<int>(rec + 0xc) = 0;
  G<int>(rec + 8) = 0;
  G<int>(rec) = 0;
  G<int>(rec + 4) = 1;
  while (f_06025418() != 1) {
  }
  if (G<int>(0x06006948) == 1) {
    const int row = (signed char)(G<byte>(param_1 + 7) * 5);
    for (int i = 0; i < 5; i++) {
      G<byte>(rec + 0x10 + i) = G<byte>(0x0603fa86 + row + i);
    }
    const uint v = (uint)G<byte>(param_1 + 7) * 4;
    f_060254fe(G<byte>(0x0604170c + v));
    f_060254fe(G<byte>(0x0604170d + v));
    f_060254fe(G<byte>(0x0604170f + v));
  } else {
    f_060254fe(G<byte>(0x0603fa78 + set));
    f_060254fe(6);
    f_060254fe(G<byte>(0x0603fa7f + set));
    G<byte>(rec + 0x10) = 0x15;
    G<byte>(rec + 0x11) = 0x18;
    G<byte>(rec + 0x12) = 0x19;
    G<byte>(rec + 0x13) = 0x16;
    G<byte>(rec + 0x14) = 0x17;
  }
  while (f_06025418() != 1) {
  }
  if (G<int>(0x06006948) == 1) {
    G<uint>(rec + 0x18) = 0x06036718;
  } else {
    G<uint>(rec + 0x18) = 0x060366d8;
  }
}

// 0x060364de: drive the three sound-effect levels of the record at 0x060471f0 (volume, pan, pitch bytes at +0x10,
// +0x11, +0x13) toward targets computed from param_1..param_3, one step per call, and call its callback (+0x18) when
// a level changed; with the effect disabled, mute them once
void f_060364de(int param_1, int param_2, int param_3)
{
  const bool active = !(G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) >= 4 || G<int>(0x06006660) != 0);
  const uint st = G<uint>(0x060471f0);
  if (!active) {
    if (G<int>(st + 0xc) != 0) {
      f_060254ba(G<byte>(st + 0x10), 0);
      f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x13), 0);
      f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x11), 0);
      G<int>(G<uint>(0x060471f0) + 0xc) = 0;
    }
    return;
  }
  if (G<int>(st + 0xc) == 0) {
    f_060254ba(G<byte>(st + 0x10), 0x7f);
    f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x13), 0x7f);
    f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x11), 0x7f);
    G<int>(G<uint>(0x060471f0) + 0xc) = 1;
  }
  const int q = f_06018ba8(param_1, 0x3a980000);
  const uint m = f_06018b08(0xcb3333, q);
  int a = (short)(f_06018b08((int)m, q) >> 16);
  int c = (short)(f_06018b08(param_3, 0x5ab6db) >> 16);
  if (a > 0x7f) {
    a = 0x7f;
  } else if (a < 1) {
    a = 1;
  }
  if (c > 0x7f) {
    c = 0x7f;
  } else if (c < 1) {
    c = 1;
  }
  int b;
  if (G<int>(G<uint>(0x060471e4)) == 0) {
    int p = 0xb333 + (int)f_06018b08(0x4ccc, param_2);
    if (p > 0x10000) {
      p = 0x10000;
    }
    b = (short)(f_06018b08(0x7f0000, p) >> 16);
    if (b < 1) {
      b = 1;
    }
  } else {
    b = 0x7f;
    c = 0x7f;
  }
  const uint s = G<uint>(0x060471f0);
  int da = a - G<int>(s);
  int dc = c - G<int>(s + 8);
  const int sa = da < 0 ? -1 : 1;
  const int sc = dc < 0 ? -1 : 1;
  if (da == 0) {
    da = sa;
  }
  if (dc == 0) {
    dc = sc;
  }
  const int na = G<int>(s) + da;
  const int nc = G<int>(s + 8) + dc;
  if (na != G<int>(s) || b != G<int>(G<uint>(0x060471f0) + 4) || nc != G<int>(G<uint>(0x060471f0) + 8)) {
    if (G<int>(G<uint>(G<uint>(0x060471e8) + 0x24)) < 4) {
      CodeRef{G<uint>(G<uint>(0x060471f0) + 0x18)}(na, b, nc);
    }
    G<int>(G<uint>(0x060471f0) + 4) = b;
    G<int>(G<uint>(0x060471f0)) = na;
    G<int>(G<uint>(0x060471f0) + 8) = nc;
  }
}

// 0x060366d8: callback of the record at 0x060471f0: write the three levels to the sound-effect bytes at +0x12..+0x14
void f_060366d8(int param_1, int param_2, int param_3)
{
  f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x12), param_1);
  f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x13), param_2);
  f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x14), param_3);
}

// 0x06036718: the callback 0x06036394 installs when 0x06006948 is 1 (VS RACE's sound set): only the first level, to
// the sound-effect byte at +0x12 (a tail call; no Ghidra function, ported by hand from the disassembly)
void f_06036718(int param_1, int param_2, int param_3)
{
  (void)param_2;
  (void)param_3;
  f_060254ba(G<byte>(G<uint>(0x060471f0) + 0x12), param_1);
}

// 0x0603674c: silence the car sound effects (a different set when 0x06006948 is 1)
void f_0603674c()
{
  int last;
  if (G<int>(0x06006948) == 1) {
    f_060254ba(0x70, 0);
    f_060254ba(0x6e, 0);
    f_060254ba(0x71, 0);
    f_060254ba(0x76, 0);
    f_060254ba(0x74, 0);
    last = 0x77;
  } else {
    f_060254ba(0x19, 0);
    f_060254ba(0x16, 0);
    last = 0x17;
  }
  f_060254ba(last, 0);
}

// 0x060367a0: which wheels of the car param_1 throw up dust: 0 when the car already has an effect running
// (0x06046dcc by car) or the ground service says no; else a mask of the wheels (bit 0..3) whose load is past 0x2e13
char f_060367a0(int param_1)
{
  if (G<int>(0x06046dcc + (uint)G<byte>(param_1 + 0x50) * 4) != 0) {
    return 0;
  }
  const int x = G<int>(param_1 + 0xc);
  const int z = G<int>(param_1 + 0x14);
  G<int>(0x060cd830) = x;
  G<int>(0x060cd834) = 0;
  G<int>(0x060cd838) = z;
  if ((int)CodeRef{G<uint>(0x060d013c)}(4) < 0x7684) {
    return 0;
  }
  int r = G<int>(param_1 + 0x2c) >= 0x2e14 ? 1 : 0;
  if (G<int>(param_1 + 0x30) >= 0x2e14) {
    r += 2;
  }
  if (G<int>(param_1 + 0x34) >= 0x2e14) {
    r += 4;
  }
  if (G<int>(param_1 + 0x38) >= 0x2e14) {
    r += 8;
  }
  return (char)r;
}

// 0x06036820: step of the timed part-drawing object param_1 (same drawing as 0x06036924): when the counter (+0x40)
// has reached its limit (+0x44) and the 0x060d01e0 service reports more than 0x140000, draw the part selected by the
// counter from the table 0x06041714 through the library (0x060d0064, or 0x060d006c when 0x06006b80 is set); then
// count the counter up. A down-counter at +0x48 runs out: the slot +0x3c of table 0x06046dcc and the field +8 are cleared
void f_06036820(int param_1)
{
  if (!rate::full()) {
    // (the odd pass's redraw: the part the even pass drew is the counter less one, the count being UPDATE; at the
    // counter's limit + 1 whether it drew is not known, so nothing is drawn)
    const int part = G<int>(param_1 + 0x40) - 1;
    if (part < 0 || part >= G<int>(param_1 + 0x44)) {
      return;
    }
    const int d = (int)CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, param_1 + 0x18, 0x10000);
    if (0x140000 < d) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
      CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x34));
      CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x30));
      CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x38));
      CodeRef{G<uint>(0x060d00e4)}(0x20000, 0x20000, 0x20000);
      const uint fn = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
      CodeRef{fn}(G<uint>(G<uint>(0x06041714 + part * 4)), 0x400);
      CodeRef{G<uint>(0x060d00cc)}();
    }
    return;
  }
  if (G<int>(param_1 + 0x40) <= G<int>(param_1 + 0x44)) {
    const int d = (int)CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, param_1 + 0x18, 0x10000);
    if (0x140000 < d) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
      CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x34));
      CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x30));
      CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x38));
      CodeRef{G<uint>(0x060d00e4)}(0x20000, 0x20000, 0x20000);
      const uint fn = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
      const uint part = G<uint>(G<uint>(0x06041714 + G<int>(param_1 + 0x40) * 4));
      CodeRef{fn}(part, 0x400);
      CodeRef{G<uint>(0x060d00cc)}();
    }
    G<int>(param_1 + 0x40) = G<int>(param_1 + 0x40) + 1;
  }
  const int c = G<int>(param_1 + 0x48);
  G<int>(param_1 + 0x48) = c - 1;
  if (c < 0) {
    G<uint>(0x06046dcc + G<int>(param_1 + 0x3c) * 4) = 0;
    G<uint>(param_1 + 8) = 0;
  }
}

// 0x06036924: when the object param_1's counter (+0x40) has reached its limit (+0x44) and the library call at
// 0x060d01e0 (0xb00000, 0x700000, object + 0x18, 0x10000) reports more than 0x140000, draw it through the library:
// start (0x060d00c8), position (+0x18) and rotation (+0x34, +0x30, +0x38) set-up, scale 0x20000, the part selected by
// the counter from the table 0x06041714 (0x060d0064, or 0x060d006c when 0x06006b80 is set), then the end call
// 0x060d00cc (a tail jump)
void f_06036924(int param_1)
{
  if (G<int>(param_1 + 0x40) > G<int>(param_1 + 0x44)) {
    return;
  }
  const int room = (int)CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, param_1 + 0x18, 0x10000);
  if (room <= 0x140000) {
    return;
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x34));
  CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x30));
  CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x38));
  CodeRef{G<uint>(0x060d00e4)}(0x20000, 0x20000, 0x20000);
  const uint draw = (G<int>(0x06006b80) == 0) ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
  const uint part = G<uint>(G<uint>(0x06041714 + G<int>(param_1 + 0x40) * 4));
  CodeRef{draw}(part, 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x060369be (from the disassembly; no Ghidra function: the object callback the wheel-effect set-up above stores at
// +8): the
// counter +0x40 cleared, its limit +0x44 = 14, +0x48 = 20, the callbacks +8 = 0x06036820 and +0xc = 0x06036924, then
// 0x06036820 on the object (tail call)
void f_060369be(int param_1)
{
  const uint obj = uint(param_1);
  G<uint>(obj + 0x40) = 0;
  G<uint>(obj + 0x44) = 14;
  G<uint>(obj + 0x48) = 20;
  G<uint>(obj + 8) = 0x06036820u;
  G<uint>(obj + 0xc) = 0x06036924u;
  f_06036820(param_1);
}

// 0x060369da: clear the eight per-car effect flags at 0x06046dcc
void f_060369da()
{
  for (uint a = 0x06046dcc; a < 0x06046dec; a += 4) {
    G<uint>(a) = 0;
  }
}

// 0x06036a44: start a dust effect behind the wheels 0x060367a0 picks: a new effect object (0x06027788) placed
// through the matrix services at the wheels' offset, with the callback 0x060369be; marks the car busy at 0x06046dcc
Ptr<undefined4> f_06036a44(int param_1)
{
  const int sel = f_060367a0(param_1);
  if (sel == 0) {
    return P<undefined4>(0);
  }
  const int obj = f_06027788();
  if (obj == 0) {
    return P<undefined4>(0);
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d01e8)}(param_1, 0x1999);
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x1c));
  CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x18));
  CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x20));
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(3);
  if (sel == 1) {
    v[0] = (int)0xffff4ccd;
    v[1] = 0x1999 + G<int>(param_1 + 0x2c);
    v[2] = 0x14ccc;
  } else if (sel == 2) {
    v[0] = 0xb333;
    v[1] = 0x1999 + G<int>(param_1 + 0x30);
    v[2] = 0x14ccc;
  } else if (sel == 3) {
    v[0] = 0;
    v[1] = ((G<int>(param_1 + 0x2c) + G<int>(param_1 + 0x30)) >> 1) + 0x1999;
    v[2] = 0x14ccc;
  } else if (sel == 4 || sel == 5) {
    v[0] = (int)0xffff4ccd;
    v[1] = 0x1999 + G<int>(param_1 + 0x34);
    v[2] = (int)0xfffeb334;
  } else if (sel == 8 || sel == 10) {
    v[0] = 0xb333;
    v[1] = 0x1999 + G<int>(param_1 + 0x38);
    v[2] = (int)0xfffeb334;
  } else {
    v[0] = 0;
    v[1] = ((G<int>(param_1 + 0x34) + G<int>(param_1 + 0x38)) >> 1) + 0x1999;
    v[2] = 0x14ccc;
  }
  CodeRef{G<uint>(0x060d00f4)}(v, v);
  CodeRef{G<uint>(0x060d00cc)}();
  G<uint>(obj + 8) = 0x060369beu;
  G<uint>(obj + 0x3c) = G<byte>(param_1 + 0x50);
  G<int>(obj + 0x18) = v[0];
  G<int>(obj + 0x1c) = v[1];
  G<int>(obj + 0x20) = v[2];
  G<int>(obj + 0x30) = G<int>(param_1 + 0x18);
  const uint wrap = G<uint>(0x060d00b0);
  const uint rnd = f_06019638();
  G<int>(obj + 0x34) = (int)CodeRef{wrap}((rnd & 0xffff) << 16) + G<int>(param_1 + 0x1c);
  G<int>(obj + 0x38) = G<int>(param_1 + 0x20);
  G<int>(obj + 0x24) = G<int>(param_1 + 0xc) >> 1;
  G<int>(obj + 0x28) = G<int>(param_1 + 0x10) >> 1;
  G<int>(obj + 0x2c) = G<int>(param_1 + 0x14) >> 1;
  G<int>(0x06046dcc + G<uint>(obj + 0x3c) * 4) = 1;
  return P<undefined4>(0x06046dcc);
}

// 0x06036bf8: steering byte param_1 (centre 0x80) as a signed 16.16 fraction of full lock (0x50), times the value
// the record at 0x060471e0 points to
int f_06036bf8(uint param_1)
{
  const int d = (int)(param_1 & 0xff) - 0x80;
  int mag = d < 0 ? -d : d;
  if (mag > 0x50) {
    mag = 0x50;
  }
  const int frac = f_06018ba8(mag << 16, 0x500000);
  int r = (int)f_06018b08(G<int>(G<uint>(0x060471e0)), frac);
  if (d < 0) {
    r = -r;
  }
  return r;
}

// 0x06036c4a: set both steering values (+4, +8) of the record at 0x060471e0 from the pad's steering byte, and its
// first field to 0x8000
void f_06036c4a()
{
  const uint rec = G<uint>(0x060471e0);
  const int v = f_06036bf8((uint)(int)(signed char)G<byte>(G<uint>(G<uint>(0x060471e8))));
  G<int>(rec + 8) = v;
  G<int>(rec + 4) = v;
  G<int>(G<uint>(0x060471e0)) = 0x8000;
}

// 0x06036c7a: ease the steering value (+4) of the record at 0x060471e0 toward the pad's steering byte; returns it
// negated
int f_06036c7a()
{
  const int v = f_06036bf8((uint)(int)(signed char)G<byte>(G<uint>(G<uint>(0x060471e8))));
  const uint rec = G<uint>(0x060471e0);
  const int step = rate::ease(0xfd70, v - G<int>(rec + 4));  // (a per-tick easing share, game/rate.h)
  const uint p = G<uint>(0x060471e0) + 4;
  G<int>(p) = G<int>(p) + step;
  return -G<int>(G<uint>(0x060471e0) + 4);
}

// 0x06036cd0: reset the eight car slot tables (0x06046c8c, 0x06006b60, 0x06046cac, 0x06046ccc point at a zeroed
// 0x60-byte record at 0x06046dec; 0x060461cc holds eight 0x60-byte records) and clear the two counts
void f_06036cd0()
{
  f_0601932c(P<undefined1>(0x06046dec), 0, 0x60);
  for (int i = 0; i < 8; i++) {
    G<uint>(0x06046c8c + i * 4) = 0x06046dec;
    G<uint>(0x06006b60 + i * 4) = 0x06046dec;
    G<uint>(0x06046cac + i * 4) = 0x06046dec;
    G<uint>(0x06046ccc + i * 4) = 0x06046dec;
    f_0601932c(P<undefined1>(0x060461cc + (short)(i * 0x60)), 0, 0x60);
    G<int>(0x06046cf0 + i * 4) = i;
  }
  G<int>(0x06006b5c) = 0;
  G<int>(0x0600684c) = 0;
}

// 0x06036d5c: rebuild the car slot tables from the count at 0x0600684c (records of 0x060461cc, copies of the
// 8-byte entries 0x06006a60 into 0x06006aa0), then reorder them (0x06036f88)
void f_06036d5c()
{
  for (int i = 0; i < G<int>(0x0600684c); i++) {
    G<uint>(0x06046c8c + i * 4) = 0x060461cc + (short)(i * 0x60);
    G<ushort>(0x06006aa0 + i * 8) = G<ushort>(0x06006a60 + i * 8);
    G<ushort>(0x06006aa2 + i * 8) = G<ushort>(0x06006a62 + i * 8);
    G<uint>(0x06006aa4 + i * 8) = G<uint>(0x06006a64 + i * 8);
  }
  G<int>(0x06006b5c) = G<int>(0x0600684c);
  G<uint>(0x06046ccc) = G<uint>(0x06046c8c);
  G<uint>(0x06046cd0) = 0;
  f_06036f88();
}

// 0x06036de0: 1 when the vector param_1 - param_2 has a negative dot product with the vector at 0x060cd830
undefined4 f_06036de0(Ptr<int> param_1, Ptr<int> param_2)
{
  G<int>(0x060cd83c) = param_1[0] - param_2[0];
  G<int>(0x060cd840) = param_1[1] - param_2[1];
  G<int>(0x060cd844) = param_1[2] - param_2[2];
  return (int)f_06018c22(P<uint>(0x060cd830), P<uint>(0x060cd83c)) < 0 ? 1 : 0;
}

// 0x06036e54: sort the car slot order table 0x06046e4c (starts as 0..n-1, n at 0x06006b5c) by the halfword at +0x5a
// of each car record (table 0x06046c8c), ties broken by the dot product test 0x06036de0 against the course direction
// of the segment at +0x58 (selection sort: the best of the rest is swapped into place)
void f_06036e54()
{
  const int n = G<int>(0x06006b5c);
  for (int i = 0; i < n; i++) {
    G<int>(0x06046e4c + i * 4) = i;
  }
  SatStack frame;
  Ptr<undefined4> dir = frame.alloc<undefined4>(3);
  for (int i = 0; i < G<int>(0x06006b5c); i++) {
    int best = G<int>(0x06046e4c + i * 4);
    int bestPos = i;
    short bestKey = G<short>(G<uint>(0x06046c8c + G<int>(0x06046e4c + i * 4) * 4) + 0x5a);
    for (int j = i + 1; j < G<int>(0x06006b5c); j++) {
      const int cand = G<int>(0x06046e4c + j * 4);
      const short key = G<short>(G<uint>(0x06046c8c + cand * 4) + 0x5a);
      bool better = false;
      if (bestKey < key) {
        better = true;
      } else if (bestKey == key) {
        f_06027590(G<short>(G<uint>(0x06046c8c + best * 4) + 0x58), dir);
        G<undefined4>(0x060cd830) = dir[0];
        G<undefined4>(0x060cd834) = dir[1];
        G<undefined4>(0x060cd838) = dir[2];
        if (f_06036de0(P<int>(G<uint>(0x06046c8c + best * 4)), P<int>(G<uint>(0x06046c8c + cand * 4))) == 1) {
          better = true;
        }
      }
      if (better) {
        best = cand;
        bestPos = j;
        bestKey = key;
      }
    }
    const int cur = G<int>(0x06046e4c + i * 4);
    G<int>(0x06046e4c + i * 4) = best;
    G<int>(0x06046e4c + bestPos * 4) = cur;
  }
}

// 0x06036f88: after the sort (0x06036e54) lay out the slot table 0x06006b60 and the rank table 0x06046cf0 by the
// order in 0x06046e4c
void f_06036f88()
{
  f_06036e54();
  for (int i = 0; i < G<int>(0x06006b5c); i++) {
    const uint idx = G<uint>(0x06046e4c + i * 4);
    G<uint>(0x06006b60 + i * 4) = G<uint>(0x06046c8c + idx * 4);
    G<int>(0x06046cf0 + idx * 4) = i;
  }
}

// 0x06036fcc: order the car slots for the camera: slot param_1 first in 0x06046cac, then the others by the
// distance score of the 0x060d01e0 service (nearest first)
void f_06036fcc(int param_1)
{
  SatStack frame;
  Ptr<int> score = frame.alloc<int>(8);
  G<uint>(0x06046cac) = G<uint>(0x06046c8c + param_1 * 4);
  const int n = G<int>(0x06006b5c);
  for (int i = 0; i < n; i++) {
    if (i == param_1) {
      score[i] = 0x7fff0000;
    } else {
      const int v = (int)CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, G<uint>(0x06046c8c + i * 4), 0x20000);
      score[i] = -v;
    }
  }
  for (int k = 1; k < G<int>(0x06006b5c); k++) {
    int best = 0;
    int low = 0x7fff0000;
    for (int i = 0; i < G<int>(0x06006b5c); i++) {
      if (score[i] < low) {
        low = score[i];
        best = i;
      }
    }
    score[best] = 0x7fff0000;
    G<uint>(0x06046cac + k * 4) = G<uint>(0x06046c8c + best * 4);
  }
}

}  // namespace spe::game
