// Ported from the decompiled main program (docs/porting.md): functions at 0x06023000-0x06023FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06023078: from object param_1's (0x06046c8c table) position relative to its course point (48-byte records at
// 0x0605d000, index in the object's short at +0x58) set the tilt state words at 0x06042648/50/58/60
void f_06023078(int param_1)
{
  int off = param_1 * 4;
  int obj = G<int>(0x06046c8c + off);
  int rec = 0x0605d000 + (int)G<short>(obj + 0x58) * 48;
  int a = (int)f_06018b08(G<int>(rec + 0x2c), G<int>(obj) - G<int>(rec + 0x20));
  int b = (int)f_06018b08(G<int>(rec + 0x28), G<int>(obj + 8) - G<int>(rec + 0x24));
  G<int>(0x06042648 + off) = 0x50000;
  G<int>(0x06042650 + off) = 0;
  if (a - b < 0) {
    G<int>(0x06042658 + off) = 0;
    G<int>(0x06042660 + off) = 0x28f;
  }
  else {
    G<int>(0x06042658 + off) = 0x3243f;
    G<int>(0x06042660 + off) = -0x28f;
  }
}

// 0x060230f4: draw object param_1 (0x06046c8c table) with its tilt state: begin, position (0, 0, word at 0x06042648),
// the angle words at 0x06042650/58/60, then end the frame bookkeeping for it
void f_060230f4(int param_1)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  int off = param_1 * 4;
  int obj = G<int>(0x06046c8c + off);
  CodeRef{G<uint>(0x060d00d0)}();
  pos[0] = 0;
  pos[1] = 0;
  pos[2] = G<int>(0x06042648 + off);
  CodeRef{G<uint>(0x060d00e0)}(pos.addr);
  int base = f_06018b94(0x3243f, 0x120000);
  CodeRef{G<uint>(0x060d00e8)}(base + (G<int>(0x06042650 + off) >> 4));
  int angle = G<int>(0x06042658 + off);
  angle += rate::half(G<int>(0x06042660 + off));
  G<int>(0x06042658 + off) = angle;
  CodeRef{G<uint>(0x060d00ec)}(angle);
  CodeRef{G<uint>(0x060d01ec)}(obj, 0xffff0000);
  f_06026b4e((G<uint>(G<int>(0x06046c8c + off) + 0x54) & 0x8080808) == 0);
  f_06026828(param_1);
  G<int>(0x06006778) = 1;
  f_06037570(G<int>(0x06046c8c + off));
}

// 0x06023220: clear player param_1's words at 0x06042680 and 0x06042684 (40-byte records)
void f_06023220(char param_1)
{
  int rec = (int)(sbyte)(param_1 * 40);
  G<int>(0x06042680 + rec) = 0;
  G<int>(0x06042684 + rec) = 0;
}

// 0x0602323a: add to player param_3's pair of words (+0x14, +0x10) a damped step: the sum of three scaled terms from
// the object's word at +0x3c in the 0xf8-byte record param_1 of the table at 0x06006848
void f_0602323a(int param_1, undefined4 param_2, int param_3, undefined4 param_4)
{
  int src = G<int>(0x06006848) + param_1 * 0xf8 + 0x3c;
  int a = (int)f_06018b08(G<int>(0x0603dc90), G<int>(src));
  int b = (int)f_06018b08(-G<int>(0x0603dc94), ((G<int>(param_3 + 0x14) + G<int>(src)) >> 1) + G<int>(param_3 + 0x10));
  int c = (int)f_06018b08(-G<int>(0x0603dc98), G<int>(param_3 + 0x14));
  int step = f_06018b94(a + b + c, G<int>(0x0603dc90));
  // (60 Hz, game/rate.h: the spring's rate and position take half their per-tick increments a step)
  int v = G<int>(param_3 + 0x14) + rate::half(step);
  G<int>(param_3 + 0x14) = v;
  G<int>(param_3 + 0x10) = G<int>(param_3 + 0x10) + rate::half(v);
}

// 0x060232d4: set the rotation of the matrix routines to object param_1's heading and a blend of its direction and
// param_3's, mix the two rotated vectors by a clamped factor, add it to param_3's heading (+0x18) and wrap it
void f_060232d4(int param_1, int param_2, int param_3)
{
  CodeRef{G<uint>(0x060d00c8)}();
  int obj = G<int>(0x06046c8c + param_1 * 4);
  G<int>(0x060cd830) = G<int>(obj + 0xc);
  G<int>(0x060cd834) = 0;
  G<int>(0x060cd838) = G<int>(obj + 0x14);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00ec)}(G<int>(G<int>(param_2 + 0xc) + 4));
  CodeRef{G<uint>(0x060d018c)}(5, 0x0603dc9c);
  int t = (int)CodeRef{G<uint>(0x060d0150)}(4, 4);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00ec)}(G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d018c)}(6, 0x0603dc9c);
  f_06018d02(P<int>(0x060cd830), P<uint>(0x060cd848), P<uint>(0x060cd830));
  int y0 = G<int>(0x060cd834);
  f_06018d02(P<int>(0x060cd83c), P<uint>(0x060cd848), P<uint>(0x060cd83c));
  int y1 = G<int>(0x060cd840);
  if (t > 0x10000) {
    t = 0x10000;
  }
  if ((int)f_06018b08(0x1999, t) <= 0x10000) {
    t = (int)f_06018b08(0x1999, t);
  }
  else {
    t = 0x10000;
  }
  int a = (int)f_06018b08(y0, t);
  int b = (int)f_06018b08(y1, 0x10000 - t);
  // (the heading eases a share 0x1999 a tick towards the blend: the per-step share at 60, game/rate.h)
  int d = rate::ease(0x1999, a + b);
  G<int>(param_3 + 0x18) = G<int>(param_3 + 0x18) + d;
  CodeRef{G<uint>(0x060d00cc)}();
  G<int>(param_3 + 0x18) = (int)CodeRef{G<uint>(0x060d00b0)}(G<int>(param_3 + 0x18));
}

// 0x0602342c: with the player's flag 0x200 (word at 0x060425ec, 44-byte records) set, make both state words 2; then
// place the object: the routine at 0x060d01e8, its y from the 0x060d00f0 half of the height, the 0x060d00e8 shift by
// the 48-ths of its offset, the 0x060d00ec heading, 0x060d011c; at state 2 clear param_3's word at +0x20
void f_0602342c(char param_1, Ptr<undefined4> param_2, int param_3)
{
  const bool full = rate::full();  // (the state words: UPDATE; the placement runs on both passes)
  if (full && (G<uint>(0x060425ec + (int)(sbyte)(param_1 * 44)) & 0x200) != 0) {
    G<int>(param_3 + 0x24) = 2;
    G<int>(param_2.addr) = 2;
  }
  int shape = G<int>(param_2.addr + 12);
  CodeRef{G<uint>(0x060d01e8)}(0x0603dca8, G<int>(param_3 + 0x20));
  int h = -G<int>(shape + 8);
  CodeRef{G<uint>(0x060d00f0)}((h + (h < 0 ? 1 : 0)) >> 1);
  int shift = f_06018d60(48, -G<int>(shape) + G<int>(param_3 + 0x10));
  CodeRef{G<uint>(0x060d00e8)}(shift);
  CodeRef{G<uint>(0x060d00ec)}(-G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d011c)}(G<int>(param_2.addr + 8));
  if (full && G<int>(param_3 + 0x24) == 2) {
    G<int>(param_3 + 0x20) = 0;
  }
}

// 0x060234a8: set player param_1's state word (0x06006788, 44-byte records) to 1 and clear its word at 0x06042690
// (40-byte records)
void f_060234a8(char param_1)
{
  G<int>(0x06006788 + (int)(sbyte)(param_1 * 44)) = 1;
  G<int>(0x06042690 + (int)(sbyte)(param_1 * 40)) = 0;
}

// 0x060234ca: slot param_1's object (param_3): its word at +0x20 is set to 0x20000 when the slot's state (0x0600677c) is
// 3, else it falls by 0x1999 (not below 0); then place it: height 0x40000 + that word at 0x06040af8, the routine
// 0x060d00e0 on 0x06040af0, the two angles from param_2's pointer at +0xc and param_3's words at +0x1c/+0x18, and a
// tail call to 0x060d011c with param_2's word at +8
void f_060234ca(int param_1, int param_2, int param_3)
{
  if (G<int>(0x0600677c + param_1 * 4) == 3) {
    G<int>(param_3 + 0x20) = 0x20000;
  }
  else {
    int v = G<int>(param_3 + 0x20) - rate::half(0x1999);  // (a per-tick fall: half a step at 60, game/rate.h)
    G<int>(param_3 + 0x20) = v;
    if (v < 0) {
      G<int>(param_3 + 0x20) = 0;
    }
  }
  G<int>(0x06040af8) = 0x40000 + G<int>(param_3 + 0x20);
  CodeRef{G<uint>(0x060d00e0)}(0x06040af0);
  CodeRef{G<uint>(0x060d00e8)}(-((G<int>(G<uint>(param_2 + 0xc)) + G<int>(param_3 + 0x1c)) >> 1));
  CodeRef{G<uint>(0x060d00ec)}(0x3243f - G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d011c)}(G<uint>(param_2 + 8));
}

// 0x06023588: place the object: translate by the 0x0603dcb4 vector, then x and y shifts from param_2's shape and
// param_3, then continue into the routine at 0x060d011c with param_2's word at +8 (a tail call)
void f_06023588(undefined4 param_1, int param_2, int param_3)
{
  CodeRef{G<uint>(0x060d00e0)}(0x0603dcb4);
  CodeRef{G<uint>(0x060d00e8)}(-((G<int>(G<int>(param_2 + 0xc)) + G<int>(param_3 + 0x1c)) >> 1));
  CodeRef{G<uint>(0x060d00ec)}(0x3333 - G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d011c)}(G<int>(param_2 + 8));
}

// 0x060235ce: as 0x06023588 with the vector at 0x0603dcc0 and the offset -0x3333
void f_060235ce(undefined4 param_1, int param_2, int param_3)
{
  CodeRef{G<uint>(0x060d00e0)}(0x0603dcc0);
  CodeRef{G<uint>(0x060d00e8)}(-((G<int>(G<int>(param_2 + 0xc)) + G<int>(param_3 + 0x1c)) >> 1));
  CodeRef{G<uint>(0x060d00ec)}(-0x3333 - G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d011c)}(G<int>(param_2 + 8));
}

// 0x06023614: draw the object param_2 (matrix helpers 0x060d00e0/e8/ec/1ec) at the scale in param_3+0x20: start
// the fade out (param_3+0x24 = 1) when the player's flag 0x100 (0x060425ec) is set, then ease the scale towards 0
// (done: *param_2 = 1) or, before that, towards 1.0
void f_06023614(char param_1, Ptr<undefined4> param_2, int param_3)
{
  const bool full = rate::full();  // (the fade's flag and scale: UPDATE; the draw runs on both passes)
  if (full && (G<uint>(0x060425ec + (int)(sbyte)(param_1 * 44)) & 0x100) != 0) {
    G<int>(param_3 + 0x24) = 1;
  }
  uint vec;
  if (G<uchar>(0x06004e35) == 1) {
    G<uint>(0x06040b04) = 0x1cccc + f_06018b08(0x30000, G<int>(param_3 + 0x20));
    vec = 0x06040afc;
  }
  else {
    G<uint>(0x06040b10) = 0x18000 + f_06018b08(0x30000, G<int>(param_3 + 0x20));
    vec = 0x06040b08;
  }
  CodeRef{G<uint>(0x060d00e0)}(vec);
  CodeRef{G<uint>(0x060d00e8)}(G<int>(param_3 + 0x1c) - (G<int>(G<uint>(param_2.addr + 12)) >> 1));
  CodeRef{G<uint>(0x060d00ec)}(-G<int>(param_3 + 0x18));
  uint draw = G<uint>(0x060d01ec);
  int offs = (int)f_06018b08(0x6666, G<int>(param_3 + 0x20));
  CodeRef{draw}(G<uint>(param_2.addr + 8), -0x3333 - offs);
  // (the scale's per-tick factor 0xE666: its square root a step at 60, game/rate.h)
  if (G<int>(param_3 + 0x24) == 1) {
    int scale = rate::scale(0xe666, G<int>(param_3 + 0x20));
    G<int>(param_3 + 0x20) = scale;
    if (scale < 0x1999) {
      G<int>(param_3 + 0x20) = 0;
      G<uint>(param_2.addr) = 1;
    }
  }
  else {
    int scale = rate::scale(0xe666, 0x10000 - G<int>(param_3 + 0x20));
    G<int>(param_3 + 0x20) = 0x10000 - scale;
  }
}

// 0x0602371c: set player param_1's word at 0x06042694 (40-byte records) and its state word at 0x06006788 to 2
void f_0602371c(char param_1)
{
  G<int>(0x06042694 + (int)(sbyte)(param_1 * 40)) = 2;
  G<int>(0x06006788 + (int)(sbyte)(param_1 * 44)) = 2;
}

// 0x0602373e: place the object with the vector at 0x0603dccc, a y shift from its shape's width, the heading
// -param_3[6], then the routine at 0x060d01ec with param_2's word at +8 and 0xffff6667
void f_0602373e(undefined4 param_1, int param_2, int param_3)
{
  CodeRef{G<uint>(0x060d00e0)}(0x0603dccc);
  int width = G<int>(G<int>(param_2 + 0xc));
  int y = (int)f_06018b08(0x50000, 0x477);
  CodeRef{G<uint>(0x060d00e8)}(y - (width >> 1));
  CodeRef{G<uint>(0x060d00ec)}(-G<int>(param_3 + 0x18));
  CodeRef{G<uint>(0x060d01ec)}(G<int>(param_2 + 8), 0xffff6667);
}

// 0x060237dc: one step of an animated object's pose: for step 0 compute the rotation vector from the blend factor
// param_3[1] / param_3[2], place the object (param_2[3] its shape, param_2[2] its model), advance the step counter
// param_3[1] and, at the end of a phase (counter below 0), switch param_2's state word to 1 or 2
void f_060237dc(undefined4 param_1, Ptr<undefined4> param_2, Ptr<int> param_3)
{
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(3);
  v[0] = 0;
  v[1] = 0;
  v[2] = 0;
  int shape = G<int>(param_2.addr + 12);
  int blend = 0x10000 - (int)f_06018b08((param_3[1] << 16) - (rate::sub() << 15), param_3[2]);
  if (G<int>(param_3.addr) == 0) {
    int a = (int)f_06018b08(blend, 0x3243f);
    int b = (int)CodeRef{G<uint>(0x060d00a4)}(a, 0x120000);
    int c = (int)f_06018b08(0x10000 - blend, b);
    int ang = 0x3243f - (int)f_06018b08(blend, 0x3243f);
    int base = 0x40000 + c;
    int e = (int)f_06018b08(base, 0x3333);
    v[0] = -(int)CodeRef{G<uint>(0x060d00a4)}(ang, e);
    v[1] = 0x20000 - blend;
    v[2] = -(int)CodeRef{G<uint>(0x060d00a8)}(ang, base);
  }
  CodeRef{G<uint>(0x060d00fc)}(-v[0], -v[1], -v[2]);
  CodeRef{G<uint>(0x060d011c)}(v.addr);
  CodeRef{G<uint>(0x060d00f0)}(-G<int>(shape + 8));
  CodeRef{G<uint>(0x060d00e8)}(-G<int>(shape));
  CodeRef{G<uint>(0x060d00ec)}(-G<int>(shape + 4));
  CodeRef{G<uint>(0x060d011c)}(G<int>(param_2.addr + 8));
  if (!rate::last_field()) {
    return;
  }
  if (G<int>(param_3.addr + 4) < 20) {
    G<int>(param_3.addr) = G<int>(param_3.addr) + 1;
    int next = G<int>(0x0603dc80 + G<int>(param_3.addr) * 4);
    G<int>(param_3.addr + 4) = next;
    if (next < 0) {
      G<int>(param_3.addr + 36) = G<int>(param_3.addr + 12);
      if (G<int>(param_3.addr + 12) == 2) {
        G<int>(param_2.addr) = 2;
        G<int>(param_3.addr + 32) = 0;
      }
      else {
        G<int>(param_2.addr) = 1;
      }
    }
    else {
      G<int>(param_3.addr + 8) = f_06018b94(0x10000, next << 16);
    }
  }
  else {
    G<int>(param_3.addr + 4) = G<int>(param_3.addr + 4) - 1;
  }
}

// 0x06023944: draw object param_3's step with the matrix helpers: a position blended by the time left (param_3[1]) over
// its length (param_3[2]) towards the vector at 0x0603dcd8, its movement since a first position, then count the time
// down; at 0 take the next length from the table at 0x0603dc88 (negative: *param_2 = 5, restart at 0x78)
void f_06023944(undefined4 param_1, Ptr<undefined4> param_2, Ptr<int> param_3)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(6);  // [0..2] the position after the second step, [3..5] before it
  int t = (int)f_06018b08((param_3[1] << 16) - (rate::sub() << 15), param_3[2]);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00e0)}(0x060067e0);
  CodeRef{G<uint>(0x060d01a0)}(pos.addr + 12);
  uint x = G<uint>(0x060067f8);
  int y = (int)f_06018b08(0x10000 - t, 0xa0d9) + G<int>(0x060067fc);
  G<uint>(0x060cd834) = y;
  G<uint>(0x060cd830) = x;
  G<uint>(0x060cd838) = G<uint>(0x06006800);
  CodeRef{G<uint>(0x060d0194)}(4);
  uint helper = G<uint>(0x060d0158);
  G<uint>(0x060cd830) = G<uint>(0x0603dcd8);
  G<uint>(0x060cd834) = G<uint>(0x0603dcdc);
  G<uint>(0x060cd838) = G<uint>(0x0603dce0);
  int blend = (int)f_06018b08(0x10000 - t, 0x30000);
  CodeRef{helper}(4, 4, 0x50000 + blend);
  CodeRef{G<uint>(0x060d0198)}(4);
  CodeRef{G<uint>(0x060d01a0)}(pos);
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00fc)}(pos[3] - pos[0], pos[4] - pos[1], pos[5] - pos[2]);
  CodeRef{G<uint>(0x060d011c)}(pos);
  if (!rate::last_field()) {
    return;
  }
  int left = param_3[1];
  param_3[1] = left - 1;
  if (left - 1 == 0) {
    int idx = param_3[0];
    param_3[0] = idx + 1;
    int len = G<int>(0x0603dc88 + (idx + 1) * 4);
    param_3[1] = len;
    if (len < 0) {
      G<uint>(param_2.addr) = 5;
      param_3[1] = 0x78;
      param_3[0] = 0;
    }
    param_3[2] = f_06018b94(0x10000, param_3[1] << 16);
  }
}

// 0x06023ad4: start player param_1's phase with state param_2: clear its 0x06042680 pair (0x06023220), set the state
// words (0x06006788, 0x06042694, 0x0604267c), flag 0x0600678c, the row of 0x06040c24 picked by 0x060066ac (min 0),
// 0x50000 * 0x477 and clear the counters at 0x06042670..0x06042678 and 0x06042690
void f_06023ad4(char param_1, undefined4 param_2)
{
  f_06023220(param_1);
  int state = 0x06006788 + (int)(sbyte)(param_1 * 44);
  G<uint>(state) = param_2;
  int rec = (int)(sbyte)(param_1 * 40);
  G<uint>(0x06042694 + rec) = param_2;
  G<int>(state + 4) = 1;
  int row = G<int>(0x060066ac);
  if (row < 0) {
    row = 0;
  }
  G<uint>(0x06042688 + rec) = G<uint>(0x06040c24 + row * 4);
  G<uint>(0x0604268c + rec) = f_06018b08(0x50000, 0x477);
  G<int>(0x06042690 + rec) = 0;
  G<int>(0x06042670 + rec) = 0;
  G<int>(0x06042674 + rec) = 0;
  G<int>(0x06042678 + rec) = 0;
  G<uint>(0x0604267c + rec) = param_2;
}

// 0x06023b4a: clear param_3's word at +0x20, set param_2's state word and param_3's word at +0x24 to 1
void f_06023b4a(undefined4 param_1, Ptr<undefined4> param_2, int param_3)
{
  if (!rate::full()) {  // (UPDATE only)
    return;
  }
  G<int>(param_3 + 0x20) = 0;
  G<int>(param_2.addr) = 1;
  G<int>(param_3 + 0x24) = 1;
}

// 0x06023b56: jump to the routine whose address is held at 0x06071004, with the caller's r4-r7 (a tail call)
// (state 10: LIVE.BIN's replay camera 0x06071378, run on both passes at 60: its view is derived from the car each
// step and its turn advances half a tick a step, code_56071.cpp)
uint f_06023b56(uint param_1, uint param_2, uint param_3, uint param_4)
{
  return CodeRef{G<uint>(0x06071004)}(param_1, param_2, param_3, param_4);
}

// 0x06023b5e: run player param_1's phase: take its object from the table at 0x06046c8c (+0x18 into the second word),
// step it (0x0602323a), then for states 2/3 turn it (0x060232d4) else take the helper 0x060d00b0 of its word at
// +4; a state outside -1..10 becomes -1; the state's handler at 0x06040b18 + state*4 is then called
void f_06023b5e(int param_1)
{
  int state = 0x06006788 + (int)(sbyte)((char)param_1 * 44);
  int rec = 0x06042670 + (int)(sbyte)((char)param_1 * 40);
  G<uint>(state + 8) = G<uint>(0x06046c8c + param_1 * 4);
  G<uint>(state + 12) = G<uint>(0x06046c8c + param_1 * 4) + 0x18;
  f_0602323a(param_1, state, rec, 0);  // (the damped step: a half step each pass at 60)
  if (G<int>(state) == 2 || G<int>(state) == 3) {
    f_060232d4(param_1, state, rec);
  }
  else {
    G<uint>(rec + 24) = CodeRef{G<uint>(0x060d00b0)}(G<uint>(G<uint>(state + 12) + 4));
  }
  if (G<int>(state) > 10 || G<int>(state) < -1) {
    G<int>(state) = -1;
  }
  CodeRef{G<uint>(0x06040b18 + G<int>(state) * 4)}(param_1, state, rec);
}

// 0x06023c28: start player param_1's phase: clear its word at 0x06042670, save its state word (0x06006788) into
// 0x0604267c, set state and 0x06042694 to 5 (param_2 0) or 6, take the length from 0x0603dc80/88 and its reciprocal
// into 0x06042678
void f_06023c28(char param_1, int param_2)
{
  int rec = (int)(sbyte)(param_1 * 40);
  int state = 0x06006788 + (int)(sbyte)(param_1 * 44);
  G<int>(0x06042670 + rec) = 0;
  G<int>(0x0604267c + rec) = G<int>(state);
  if (param_2 == 0) {
    G<int>(state) = 5;
    G<int>(0x06042694 + rec) = 5;
    G<int>(0x06042674 + rec) = G<int>(0x0603dc80 + G<int>(0x06042670 + rec) * 4);
  }
  else {
    G<int>(state) = 6;
    G<int>(0x06042694 + rec) = 6;
    G<int>(0x06042674 + rec) = G<int>(0x0603dc88 + G<int>(0x06042670 + rec) * 4);
  }
  G<int>(0x06042678 + rec) = f_06018b94(0x10000, G<int>(0x06042674 + rec) << 16);
}

// 0x06023c9a: store param_2 in player param_1's word at 0x0600678c (44-byte records); with param_3 1 also pass it to
// 0x0602a49a
void f_06023c9a(char param_1, undefined4 param_2, int param_3)
{
  G<undefined4>(0x0600678c + (int)(sbyte)(param_1 * 44)) = param_2;
  if (param_3 == 1) {
    f_0602a49a((int)param_2);
  }
}

// 0x06023ce0: copy a 92-byte animation key (19 words, 3 more words last first, then 4 bytes) from param_2 to param_1
void f_06023ce0(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  for (int i = 0; i < 19; ++i) {
    param_1[i] = param_2[i].get();
  }
  f_06018e8c(12, param_1.addr + 76, param_2.addr + 76);
  f_06018fe4(4, param_1.addr + 88, param_2.addr + 88);
}

// 0x06023d56: blend two animation keys: param_1[i] = param_2[i] + (param_3[i] - param_2[i]) * param_4 (16.16) for
// the 11 words, the last five (angles) wrapped by the routine at 0x060d00b0 first
void f_06023d56(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3, undefined4 param_4)
{
  for (int i = 0; i < 6; ++i) {
    int a = param_2[i];
    param_1[i] = a + (int)f_06018b08((int)param_4, param_3[i] - a);
  }
  for (int i = 6; i < 11; ++i) {
    int a = param_2[i];
    int d = (int)CodeRef{G<uint>(0x060d00b0)}(param_3[i] - a);
    param_1[i] = a + (int)f_06018b08((int)param_4, d);
  }
}

// 0x06023e7c: set param_1 to the animation param_2 at its time param_2[1] (4 steps per key; keys of 92 bytes for the
// course modes 1, 3, 4 and 6 of 0x06026a42, else 96, from param_2[2]; param_2[0] the length): the key, or the blend
// with the next one; returns the key's address
int f_06023e7c(int param_1, Ptr<int> param_2)
{
  SatStack frame;
  Ptr<int> next = frame.alloc<int>(24);
  Ptr<int> key = frame.alloc<int>(24);
  // (the attract's odd pass at 60, rate::key_back: the time in half ticks, 8 a key; the same blend at 30)
  const int back = param_2[1] * 2 - rate::key_back;
  const int halves = rate::key_back != 0 && back > 0 ? back : 0;
  int index = rate::key_back != 0 ? halves >> 3 : f_06018d60(4, param_2[1]);
  int mode = f_06026a42();
  bool short_keys = mode == 1 || mode == 3 || mode == 4 || mode == 6;
  int addr;
  if (short_keys) {
    f_06023ce0(P<undefined4>(key.addr), P<undefined4>(param_2[2] + index * 92));
    addr = param_2[2] + index * 92;
  }
  else {
    f_06018f24(96, key.addr, param_2[2] + index * 96);
    addr = index * 96 + param_2[2];
  }
  if (!((index + 1) * 4 < param_2[0])) {
    f_06018f24(96, (uint)param_1, key.addr);
    return addr;
  }
  int t;
  if (rate::key_back != 0) {
    t = f_06018b94((halves & 7) << 16, 0x80000);
  }
  else {
    int step = f_06018e44(4, param_2[1]);
    t = f_06018b94(step << 16, 0x40000);
  }
  if (short_keys) {
    f_06023ce0(P<undefined4>(next.addr), P<undefined4>(param_2[2] + (index + 1) * 92));
  }
  else {
    f_06018f24(96, next.addr, param_2[2] + (index + 1) * 96);
  }
  f_06023d56(P<int>(param_1), key, next, (undefined4)t);
  for (int i = 0; i < 4; ++i) {
    int a = G<int>(key.addr + 44 + i * 4);
    G<int>(param_1 + 44 + i * 4) = a + (int)f_06018b08(t, G<int>(next.addr + 44 + i * 4) - a);
    a = G<int>(key.addr + 60 + i * 4);
    G<int>(param_1 + 60 + i * 4) = a + (int)f_06018b08(t, G<int>(next.addr + 60 + i * 4) - a);
  }
  f_06018e8c(12, (uint)param_1 + 76, key.addr + 76);
  f_06018fe4(4, (uint)param_1 + 88, key.addr + 88);
  return addr;
}

}  // namespace spe::game
