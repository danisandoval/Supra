// Ported from the decompiled main program (docs/porting.md): functions at 0x06026000-0x06026FFF, in address order.
#include "game/functions.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x06026182: keep the smaller of the stored word and the new value, in the table at 0x06046094
void f_06026182(int param_1, int param_2)
{
  if (param_2 < (int)(P<uint>(0x06046094))[param_1]) {
    (P<uint>(0x06046094))[param_1] = param_2;
  }
}

// 0x06026196: for each 0x60-byte entry whose flag is clear, derive a value from the distance to the reference
// position, latch it and set the flag
void f_06026196()
{
  int base;
  short off;
  int dist;
  int i;

  for (i = 0; base = G<int>(0x06006664), i < G<int>(0x0600684c); i = i + 1) {
    off = (short)(i * 0x60);
    if ((P<ushort>(0x06006a60))[i * 4] == 0) {
      if (G<int>(0x06006b84) == 0) {
        dist = G<int>(0x0604278c) - *(Ptr<short>)(P<byte>(0x06046226) + off);
      }
      else {
        dist = *(Ptr<short>)(P<byte>(0x06046226) + off) - G<int>(0x0604278c);
      }
      if (0 < dist) {
        dist = f_06018b08(dist << 0x10, 0x1b64);
        base = base + dist;
      }
      (P<uint>(0x06006a64))[i * 2] = base;
      (P<ushort>(0x06006a62))[i * 4] = (ushort)(byte)(P<byte>(0x0604621b))[off];
      (P<ushort>(0x06006a60))[i * 4] = 0xffff;
    }
  }
}

// 0x06026272: for each of the entries (count at 0x06006b5c) whose slot id (halfword at 0x06006aa2) is still free
// (state 0 in 0x06006a40), add its amount (0x06006aa4) to the slot's sorted entry, mark it taken (1, or 2 when its
// halfword at 0x06006aa0 is not 1), then re-sort and refill the slot arrays
void f_06026272(undefined4 param_1, Ptr<int> param_2)
{
  for (int i = 0; i < G<int>(0x06006b5c); i = i + 1) {
    int slot = (int)(short)(P<ushort>(0x06006aa2))[i * 4];
    if ((P<uint>(0x06006a40))[slot] == 0) {
      Ptr<int> entry = P<int>(0x060069c0) + (P<uint>(0x06006ae0))[slot] * 4;
      *entry = *entry + (P<int>(0x06006aa4))[i * 2];
      (P<uint>(0x06006a40))[slot] = ((P<ushort>(0x06006aa0))[i * 4] == 1) ? 1 : 2;
    }
  }
  f_060258f4();
  f_06025a2c();
}

// 0x06026314: set up the 8 entries of the table at 0x060069c0 (16 bytes each, name at +4, id at +0xd, team at +0xe,
// slot at +0xf) for a race: all "COM" and free, entry 0 the player (copy of 0x06006740, "YOU", plus a state of 2
// when its first word is above 0x13880000); the others get the values of 0x0603e174 in turn, ids by order, then sort
// and refill the arrays (0x060258f4, 0x06025a2c)
void f_06026314()
{
  for (int i = 0; i < 8; ++i) {
    G<int>(0x06006a40 + i * 4) = 0;
    G<uchar>(0x060069cd + i * 16) = 0xff;
    f_06026792(P<char>(0x060069c4 + i * 16), P<char>(0x0603e194));
    G<int>(0x06006ae0 + i * 4) = i;
  }
  f_060192e8(P<undefined1>(0x060069c0), P<undefined1>(0x06006740), 0x10);
  G<uchar>(0x060069cd) = 0;
  if (0x13880000 < G<int>(0x060069c0)) {
    G<int>(0x06006a40) = 2;
  }
  f_06026792(P<char>(0x060069c4), P<char>(0x0603e19c));
  uint offset = (uchar)(G<uchar>(0x0600674f) - 1) & 3;
  int n = 0;
  for (int i = 0; i < 8; ++i) {
    if (G<uchar>(0x060069cd + i * 16) != 0) {
      int rec = i * 16;
      G<uint>(0x060069c0 + i * 16) = G<uint>(0x0603e174 + n * 4);
      G<uchar>(0x060069cd + rec) = (uchar)i;
      G<uchar>(0x060069ce + rec) = (uchar)(n & 1);
      G<uchar>(0x060069cf + rec) = (uchar)((n + offset) & 3);
      n = n + 1;
    }
  }
  f_060258f4();
  f_06025a2c();
}

// 0x06026438: as 0x06026314 for a race with the grid in the reverse order (slots 7 - i): all "COM" and free, the
// player's copy of 0x06006740 at the entry 0x060066bc ("YOU"; with 0x06006948 set that entry is "RIVAL" and the
// other one, 0x060066c0, gets a copy of 0x06006768), then each entry in slot order is cleared and the free ones are
// numbered with the team 0 / 1 and the slot (running count + the byte at 0x0600678f - 1) & 3
void f_06026438()
{
  for (int i = 0; i < 8; ++i) {
    G<uchar>(0x060069cd + i * 16) = 0xff;
    f_06026792(P<char>(0x060069c4 + i * 16), P<char>(0x0603e194));
    G<int>(0x06006ae0 + i * 4) = 7 - i;
  }
  int first = G<int>(0x060066bc) * 16;
  f_060192e8(P<undefined1>(0x060069c0 + first), P<undefined1>(0x06006740), 0x10);
  uchar base = G<uchar>(0x0600678f);
  uint name;
  if (G<int>(0x06006948) == 0) {
    name = 0x0603e19c;
  }
  else {
    f_06026792(P<char>(0x060069c4 + first), P<char>(0x0603e1a4));
    first = G<int>(0x060066c0) * 16;
    f_060192e8(P<undefined1>(0x060069c0 + first), P<undefined1>(0x06006768), 0x10);
    name = 0x0603e1a4;
  }
  f_06026792(P<char>(0x060069c4 + first), P<char>(name));
  uchar count = 0;
  for (int i = 0; i < 8; ++i) {
    int rec = G<int>(0x06006ae0 + i * 4) * 16;
    G<int>(0x060069c0 + rec) = 0;
    if (G<uchar>(0x060069cd + rec) == 0xff) {
      G<uchar>(0x060069cd + rec) = (uchar)i;
      G<uchar>(0x060069ce + rec) = count & 1;
      G<uchar>(0x060069cf + rec) = (uchar)((count + base - 1) & 3);
      count = count + 1;
    }
  }
}

// 0x060265ac (from the disassembly; no Ghidra function, export 0x06006008): an angle (16.16 radians) wrapped into
// [-pi, pi) by whole turns (0x6487E)
int f_060265ac(int a)
{
  if (a >= 0) {
    while (a >= 0x3243f) a -= 0x6487e;
  } else {
    while (a < int(0xfffcdbc1)) a += 0x6487e;
  }
  return a;
}

// 0x060265ca: evaluate a cubic spline segment at t (16.16 in the low half of param_2; the segment index in the high
// half) with the fixed-point basis functions, for two coordinates of the segment's control values
void f_060265ca(int param_1, uint param_2, Ptr<int> param_3)
{
  int t2;
  int t3;
  int c1;
  int c3;
  int c2;
  int c4;
  int s1;
  int s2;
  int s3;
  int s4;
  int omt;
  uint b0;
  uint b3;
  Ptr<int> p;

  p = P<int>(param_1 + (short)(param_2 >> 0x10) * 8);
  param_2 = param_2 & 0xffff;
  t2 = f_06018b08(param_2, param_2);
  t3 = f_06018b08(t2, param_2);
  omt = 0x10000 - param_2;
  b0 = f_06018b08(omt, omt);
  b0 = f_06018b08(b0, omt);
  b0 = f_06018b08(b0, 0x2aaa);
  b3 = f_06018b08(t3, 0x2aaa);
  c1 = 0xaaaa + ((t3 >> 1) - t2);
  c2 = 0x2aaa + (((t2 >> 1) + ((int)param_2 >> 1)) - (t3 >> 1));
  s1 = f_06018b08(b0, p[0]);
  s2 = f_06018b08(c1, p[2]);
  s3 = f_06018b08(c2, p[4]);
  s4 = f_06018b08(b3, p[6]);
  *param_3 = s4 + s3 + s2 + s1;
  c3 = f_06018b08(b0, p[1]);
  c4 = f_06018b08(c1, p[3]);
  s1 = f_06018b08(c2, p[5]);
  s2 = f_06018b08(b3, p[7]);
  param_3[2] = s2 + s1 + c4 + c3;
  param_3[1] = 0;
}

// 0x060266d0: set the 0x060067a4..0x060067b0 block (first preset)
void f_060266d0()
{
  if (G<char>(0x06004e35) == 1) {
    G<uint>(0x060067a8) = 0x9d8000;
  }
  else {
    G<uint>(0x060067a8) = 0x780000;
  }
  G<uint>(0x060067a4) = 0x900000;
  G<uint>(0x060067b0) = 0;
  G<uint>(0x060067ac) = 0;
}

// 0x06026734: set the 0x060067a4..0x060067b0 block (second preset)
void f_06026734()
{
  if (G<char>(0x06004e35) == 1) {
    G<uint>(0x060067a8) = 0x666000;
  }
  else {
    G<uint>(0x060067a8) = 0x4e0000;
  }
  G<uint>(0x060067a4) = 0x5d9999;
  G<uint>(0x060067b0) = 0;
  G<uint>(0x060067ac) = 0;
}

// 0x06026760: call two library routines (pointers at 0x060d0018 and 0x060d01dc) with the values of the block at
// 0x060067a4; the second is a tail call
void f_06026760()
{
  CodeRef{G<uint>(0x060d0018)}(G<uint>(0x060067a4), G<uint>(0x060067a8));
  CodeRef{G<uint>(0x060d01dc)}(G<uint>(0x060067a4), G<uint>(0x060067a8), G<uint>(0x060067ac), G<uint>(0x060067b0));
}

// 0x06026792: copy a string of at most 7 characters into a fixed 8-byte field, padded with zeros
void f_06026792(Ptr<char> param_1, Ptr<char> param_2)
{
  int n = 7;
  if (param_2 != (Ptr<char>)0x0) {
    for (; (n != 0 && (*param_2 != '\0')); param_2 = param_2 + 1) {
      n = n - 1;
      *param_1 = *param_2;
      param_1 = param_1 + 1;
    }
  }
  for (; n != 0; n = n - 1) {
    *param_1 = '\0';
    param_1 = param_1 + 1;
  }
  *param_1 = '\0';
}

// 0x060267e8: is param_1 / 5 in the byte list at 0x060427a4 (count at 0x06042798)
undefined4 f_060267e8(int param_1)
{
  int key = f_06018d60(5, param_1);
  Ptr<char> p = P<char>(0x060427a4);
  for (int i = 0; i < G<int>(0x06042798); i = i + 1, p = p + 1) {
    if (*p == key) {
      return 1;
    }
  }
  return 0;
}

// 0x06026828: work out player param_1's map marker from the camera position (0x060cd80c): its heading into
// 0x060427b4 (turned on the courses flagged at 0x0603e26c, mirrored with 0x06006b80) and its distance scale into
// 0x060427bc; player 0 also steps the 0x06040c48 counter. Set 0x060427d4 when every player is done
void f_06026828(int param_1)
{
  // (the marker is DRAW work: the background scroll from this pass's camera, armed for the draw end's 0x06026984,
  // which sends it with the next pass's list, so the odd pass at 60 arms its own as the even one does; the counter is
  // UPDATE, counted per tick)
  if (G<int>(0x060427d4) == 1) {
    return;
  }
  if (param_1 == 0 && rate::full()) {
    G<int>(0x06040c48) = G<int>(0x06040c48) + 1;
  }
  SatStack frame;
  Ptr<int> s = frame.alloc<int>(5);  // the SH-2 frame: [0..1] the 64-bit square sum, [2..4] the position
  s[2] = G<int>(0x060cd80c);
  s[3] = G<int>(0x060cd810);
  s[4] = G<int>(0x060cd814);
  uint heading = 0x060427b4 + param_1 * 4;
  int angle = (int)CodeRef{G<uint>(0x060d00ac)}(s[2], s[4]);
  G<int>(heading) = f_06018b5c(angle + 0x0003243f, 0x04000000, 0x0006487e);
  if (G<uchar>(0x0603e26c + G<int>(0x06006c04)) != 0) {
    G<int>(heading) = G<int>(heading) + ((G<int>(0x06040c48) >> 3) << 16);
  }
  if (G<int>(0x06006b80) != 0) {
    G<int>(heading) = 0x04000000 - G<int>(heading);
  }
  f_06018b2c((uint)s[2], s[4], P<uint>(s.addr));
  uint scale_fn = G<uint>(0x060d00a8);
  uint wrap_fn = G<uint>(0x060d00b0);
  uint atan_fn = G<uint>(0x060d00ac);
  uint len = f_06018c8c(s[0], (uint)s[1]);
  uint r = CodeRef{atan_fn}(len, s[3]);
  r = CodeRef{wrap_fn}(r);
  r = CodeRef{scale_fn}(r, 0x00800000);
  G<int>(0x060427bc + param_1 * 4) = 0x00880000 - (int)r;
  if (G<int>(0x06006948) != 1 || param_1 == 1) {
    G<int>(0x060427d4) = 1;
  }
}

// 0x06026984: when the markers are ready (0x060427d4), draw them (0x0602b36a; 0x0602b3d4 for player 2 in a
// two-player race) from last field's values, then keep this field's (0x060427b4/0x060427bc) and clear the flag
void f_06026984()
{
  // (60 Hz, game/rate.h: with a VDP1 frame every field (rate::field_frames) the list a pass builds is the next
  // field's, as the scroll it sends now: the original's hold of one pass, for a 30 Hz list shown a tick later, put
  // the sky two fields behind the 3D (at a camera cut the old shot's clouds over the new picture). There the markers
  // go with this pass's values.)
  if (rate::field_frames) {
    G<int>(0x060427c4) = G<int>(0x060427b4);
    G<int>(0x060427cc) = G<int>(0x060427bc);
    G<int>(0x060427c8) = G<int>(0x060427b8);
    G<int>(0x060427d0) = G<int>(0x060427c0);
  }
  if (G<int>(0x060427d4) == 1) {
    f_0602b36a(G<undefined4>(0x060427c4), G<int>(0x060427cc));
    if (G<int>(0x06006948) == 1) {
      f_0602b3d4(G<undefined4>(0x060427c8), G<int>(0x060427d0));
    }
  }
  G<int>(0x060427c4) = G<int>(0x060427b4);
  G<int>(0x060427cc) = G<int>(0x060427bc);
  G<int>(0x060427c8) = G<int>(0x060427b8);
  G<int>(0x060427d0) = G<int>(0x060427c0);
  G<int>(0x060427d4) = 0;
}

// 0x060269d0: fetch the two vectors of entry param_3 of the table selected by 0x06006c04 (negative: 0)
void f_060269d0(Ptr<undefined4> param_1, Ptr<undefined4> param_2, int param_3)
{
  int idx = G<int>(0x06006c04);
  if (idx < 0) {
    idx = 0;
  }
  uint entry = (P<uint>(0x06040c00))[idx] + param_3 * 8;
  *param_1 = G<uint>(entry);
  param_1[1] = 0;
  param_1[2] = G<uint>(entry + 4);
  *param_2 = 0;
  param_2[1] = (P<uint>(0x06040c24))[idx];
  param_2[2] = 0;
}

// 0x06026a10: reduce param_1 into 0..59
int f_06026a10(int param_1)
{
  param_1 = param_1 + 0x3c;
  while (true) {
    for (; param_1 < 0; param_1 = param_1 + 0x3c) {
    }
    if (param_1 < 0x3c) break;
    param_1 = param_1 + -0x3c;
  }
  return param_1;
}

// 0x06026a28: reset the 0x06006c04 selector (-1) and the counters at 0x060427b0..0x060427d0
void f_06026a28()
{
  G<uint>(0x06006c04) = 0xffffffff;
  G<uint>(0x060427b0) = 0;
  G<uint>(0x060427c4) = 0;
  G<uint>(0x060427cc) = 0;
  G<uint>(0x060427c8) = 0;
  G<uint>(0x060427d0) = 0;
}

// 0x06026a42: the selector at 0x06006c04, or 7 when it is negative
int f_06026a42()
{
  if (G<int>(0x06006c04) < 0) {
    return 7;
  }
  return G<int>(0x06006c04);
}

// 0x06026a84: select course param_1 (0x06006c04, 0x06006c08 cleared): the library set-up at 0x060d01c4 (0x288000)
// and 0x060d01d4 (0x287000), the car tables, the course data (0x060252a4), the course number in the race state
// (0x0600673c, 0x06006764), then 0x0602765a, 0x060369da, 0x0601a7a0, 0x0601a3ce, and reset the lap markers
void f_06026a84(undefined4 param_1)
{
  G<undefined4>(0x06006c04) = param_1;
  G<int>(0x06006c08) = 0;
  CodeRef{G<uint>(0x060d01c4)}(0x00288000);
  CodeRef{G<uint>(0x060d01d4)}(0x00287000);
  f_0603596a();
  f_060252a4((int)param_1);
  G<undefined4>(0x06006764) = param_1;
  G<undefined4>(0x0600673c) = param_1;
  f_0602765a();
  f_060369da();
  f_0601a7a0();
  f_0601a3ce((int)param_1);
  G<int>(0x060427a8) = -1;
  G<int>(0x06046e8c) = 0;
  G<int>(0x060427b0) = 0;
}

// 0x06026b4e: draw the course map strip: from the current block (0x060d01d8) and the camera heading pick the
// visible blocks (up to 5, or 8 in one-player; turning through the list both ways when nearly straight on, else
// one way) into the byte list at 0x0604279c (count 0x06042794), then draw them: up to 3 near ones (tables at
// 0x0024d000/0x0024d2d0, or 0x0024d3c0/0x0024d690 for param_1 0), one more at 0x0604a000/0x0604a2d0, the rest at
// 0x0027d000/0x0027d2d0, each through 0x060d00e0 and the draw routine (0x060d0078, or 0x060d01f8 mirrored)
void f_06026b4e(int param_1)
{
  if (G<int>(0x06006c04) < 0) {
    return;
  }
  SatStack frame;
  Ptr<int> s = frame.alloc<int>(12);  // the SH-2 frame of 48 bytes
  s[1] = param_1;
  int block = (int)CodeRef{G<uint>(0x060d01d8)}();
  int dot = (int)f_06018c22(P<uint>(0x060cd80c), P<uint>(0x060cd830));
  int mag = dot < 0 ? -dot : dot;
  int dir;
  if (mag < 0x8000) {
    dir = 0;
  }
  else if (dot >= 0) {
    dir = 1;
  }
  else {
    dir = -1;
  }
  s[9] = G<int>(0x060cd80c);
  s[10] = G<int>(0x060cd810);
  s[11] = G<int>(0x060cd814);
  int angle = (int)CodeRef{G<uint>(0x060d00ac)}(s[9], s[11]);
  int t = (int)f_06018b08(angle, 0x517c);
  int column = f_0601928e((t >> 1) + 0x8000);
  int count = G<uchar>(0x0027c800 + block * 16 + column);
  if (G<int>(0x06006948) == 1) {
    if (count > 5) {
      count = 5;
    }
  }
  else if (count > 8) {
    count = 8;
  }
  int span = 0x10000 + ((0x10000 - mag) << 1);
  if (dir != 0) {
    int step = (short)((uint)span >> 16);
    if (dir >= 0) {
      block = block - step;
    }
    else {
      block = block + step;
    }
  }
  int start = f_06026a10(block);
  int cur = start;
  s[2] = start;
  s[0] = start;
  G<int>(0x06042794) = 0;
  const uint list = 0x0604279c;
  if (dir == 0) {
    int n = G<int>(0x06042794);
    G<int>(0x06042794) = n + 1;
    G<sbyte>(list + n) = (sbyte)cur;
    s[0] = s[0] - 1;
    cur = cur + 1;
    while (true) {
      if (--count == 0) {
        break;
      }
      n = G<int>(0x06042794);
      G<int>(0x06042794) = n + 1;
      int v = f_06026a10(cur);
      cur = cur + 1;
      G<sbyte>(list + n) = (sbyte)v;
      if (--count == 0) {
        break;
      }
      n = G<int>(0x06042794);
      G<int>(0x06042794) = n + 1;
      int back = s[0];
      s[0] = back - 1;
      v = f_06026a10(back);
      G<sbyte>(list + n) = (sbyte)v;
    }
  }
  else {
    do {
      if (cur < 0) {
        break;
      }
      G<sbyte>(list + G<int>(0x06042794)) = (sbyte)cur;
      G<int>(0x06042794) = G<int>(0x06042794) + 1;
      cur = f_06026a10(cur + dir);
      if (cur == s[2]) {
        cur = -1;
      }
    } while (--count != 0);
  }
  s[0] = G<int>(0x06042794) > 4 ? 4 : G<int>(0x06042794);
  s[2] = s[0] > 3 ? 3 : s[0];
  G<int>(0x060427ac) = 0;
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d0060)}(1);
  s[7] = 0x0024d000;
  s[8] = 0x0024d2d0;
  if (s[1] == 0) {
    s[7] = 0x0024d3c0;
    s[8] = 0x0024d690;
  }
  s[6] = 0x0604a000;
  s[5] = 0x0604a2d0;
  s[3] = 0x0027d000;
  s[4] = 0x0027d2d0;
  CodeRef{G<uint>(0x060d0074)}();
  int i = 0;
  if (G<int>(0x06006b80) == 0) {
    s[1] = G<int>(0x060d0078);
  }
  else {
    s[1] = G<int>(0x060d01f8);
  }
  uint p = list;
  // each entry: begin (0x060d00c8), set the position (0x060d00e0, 12-byte entry), draw (s[1], 0x500), end (0x060d00cc)
  auto draw = [&](int pos_table, int pic_table) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(pos_table + G<sbyte>(p) * 12);
    int e = G<sbyte>(p);
    p = p + 1;
    // (host capture only, read-only: the block's list entry and this pass's near table, for the best detail)
    wide::course_put(G<int>(0x060d93e8), uint(pos_table), uint(pic_table), e, uint(s[7]), uint(s[8]));
    CodeRef{(uint)s[1]}(G<uint>(pic_table + e * 4), 0x500);
    CodeRef{G<uint>(0x060d00cc)}();
  };
  if (s[2] > 0) {
    do {
      draw(s[7], s[8]);
      i = i + 1;
    } while (i < s[2]);
  }
  if (i < s[0]) {
    do {
      draw(s[6], s[5]);
      i = i + 1;
    } while (i < s[0]);
  }
  while (i < G<int>(0x06042794)) {
    draw(s[3], s[4]);
    i = i + 1;
  }
  CodeRef{G<uint>(0x060d007c)}();
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06026ed0: with a course selected (0x06006c04 >= 0) draw the course select map window: set up the viewport, pick
// the blocks around the current one from the camera heading (list at 0x060427a4), draw them and the cars on them;
// r0 is 0xa04 when nothing is drawn, else what the 0x060d00cc hook leaves
undefined4 f_06026ed0()
{
  if (G<int>(0x06006c04) < 0) {
    return 0xa04;
  }
  SatStack frame;
  Ptr<short> rect = frame.alloc<short>(4);
  CodeRef{G<uint>(0x060d004c)}(0x0603e274, 0, 0x8000);
  short colour = G<short>(0x0603e2d4 + G<int>(0x06006c04) * 2);
  if (G<char>(0x06004e39) == 4) {
    colour = G<short>(0x0603e2e6);
  }
  CodeRef{G<uint>(0x060d004c)}(0x0603e2a4, 0, (int)colour);
  rect[0] = 0x60;
  rect[1] = 10;
  rect[2] = 0x100;
  rect[3] = 0x26;
  CodeRef{G<uint>(0x060d0030)}(rect, 0xb0, 0x18);
  CodeRef{G<uint>(0x060d0018)}(G<int>(0x060067a4) >> 1, G<int>(0x060067a8) >> 1);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d0108)}(0);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e2e8);
  CodeRef{G<uint>(0x060d00e4)}(0x10000, 0x10000, 0xffff0000u);
  CodeRef{G<uint>(0x060d0104)}(0);
  int block = (int)CodeRef{G<uint>(0x060d01d8)}();
  int heading = (int)f_06018c22(Ptr<uint>(0x060cd80c), Ptr<uint>(0x060cd830));
  int dir = heading < 0 ? -heading : heading;
  if (dir < 0x8000) {
    dir = 0;
  }
  else if (heading < 0) {
    dir = -1;
  }
  else {
    dir = 1;
  }
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e2f4);
  CodeRef{G<uint>(0x060d00ec)}(0x3243f);
  CodeRef{G<uint>(0x060d0104)}(0);
  if (heading < 0) {
    heading = -heading;
  }
  CodeRef{G<uint>(0x060d0060)}(1);
  CodeRef{G<uint>(0x060d0074)}();
  uint frac = f_06018b08(0x10000 - heading, dir << 0x10);
  block = f_06026a10(block - (short)((frac & 0x7fffffff) >> 0xf));
  Ptr<char> list = P<char>(0x060427a4);
  int left = 3;
  G<int>(0x06042798) = 0;
  if (dir == 0) {
    // the current block, then the ones after and before it
    G<int>(0x06042798) = 1;
    G<char>(0x060427a4) = (char)block;
    int back = block;
    int ahead = block;
    while (true) {
      back = back - 1;
      ahead = ahead + 1;
      if (left == 1) break;
      P<char>(0x060427a4)[G<int>(0x06042798)] = (char)f_06026a10(ahead);
      G<int>(0x06042798) = G<int>(0x06042798) + 1;
      left = left - 2;
      if (left == 0) break;
      P<char>(0x060427a4)[G<int>(0x06042798)] = (char)f_06026a10(back);
      G<int>(0x06042798) = G<int>(0x06042798) + 1;
    }
  }
  else {
    int n = 0;
    int b = block;
    do {
      if (b < 0) break;
      P<char>(0x060427a4)[G<int>(0x06042798)] = (char)b;
      G<int>(0x06042798) = G<int>(0x06042798) + 1;
      b = f_06026a10(b + dir);
      if (b == block) {
        b = -1;
      }
      n = n + 1;
    } while (n < 3);
  }
  int near_end = G<int>(0x06042798) < 2 ? G<int>(0x06042798) : 1;
  int first_end = near_end < 1 ? near_end : 0;
  G<int>(0x060427ac) = 0;
  CodeRef{G<uint>(0x060d00c8)}();
  uint draw = G<uint>(0x060d0078);
  if (G<int>(0x06006b80) == 0) {
    draw = G<uint>(0x060d01f8);
  }
  int i = 0;
  for (; i < first_end; i = i + 1) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x0024d000 + *list * 0xc);
    CodeRef{draw}(G<uint>(0x0024d2d0 + *list * 4), 0x500);
    CodeRef{G<uint>(0x060d00cc)}();
    list = list + 1;
  }
  for (; i < near_end; i = i + 1) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x0604a000 + *list * 0xc);
    CodeRef{draw}(G<uint>(0x0604a2d0 + *list * 4), 0x500);
    CodeRef{G<uint>(0x060d00cc)}();
    list = list + 1;
  }
  for (; i < G<int>(0x06042798); i = i + 1) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x0027d000 + *list * 0xc);
    CodeRef{draw}(G<uint>(0x0027d2d0 + *list * 4), 0x500);
    CodeRef{G<uint>(0x060d00cc)}();
    list = list + 1;
  }
  CodeRef{G<uint>(0x060d00cc)}();
  f_06036fcc(0);
  G<int>(0x06006778) = 1;
  for (int car = 1; car < G<int>(0x06006b5c); car = car + 1) {
    if (f_060267e8((int)G<short>(P<int>(0x06046cac)[car] + 0x58)) == 1) {
      f_060377e6(P<int>(0x06046cac)[car]);
    }
  }
  CodeRef{G<uint>(0x060d007c)}();
  return CodeRef{G<uint>(0x060d00cc)}();
}

}  // namespace spe::game
