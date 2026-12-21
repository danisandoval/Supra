// Ported from the decompiled main program (docs/porting.md): functions at 0x06024000-0x06024FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0602403e: set param_1 to the animation param_2 (param_2[0] the length, [1] the time in steps of 1/4 key, [2] the
// 96-byte keys) at its time: the key, or the blend with the next key (as 0x06023e7c without the course modes)
void f_0602403e(int param_1, Ptr<int> param_2)
{
  SatStack frame;
  Ptr<int> next = frame.alloc<int>(24);
  Ptr<int> key = frame.alloc<int>(24);
  int index = f_06018d60(4, param_2[1]);
  f_06018f24(96, key.addr, param_2[2] + index * 96);
  if (!((index + 1) * 4 < param_2[0])) {
    f_06018f24(96, (uint)param_1, key.addr);
    return;
  }
  int step = f_06018e44(4, param_2[1]);
  // Four ticks per key. The grid holds its cursor until both samples have been drawn.
  int t = f_06018b94((step << 16) + (rate::sub() << 15), 0x40000);
  f_06018f24(96, next.addr, param_2[2] + (index + 1) * 96);
  f_06023d56(P<int>(param_1), key, next, (undefined4)t);
  for (int i = 0; i < 4; ++i) {
    int a = G<int>(key.addr + 44 + i * 4);
    G<int>(param_1 + 44 + i * 4) = a + (int)f_06018b08(t, G<int>(next.addr + 44 + i * 4) - a);
    a = G<int>(key.addr + 60 + i * 4);
    G<int>(param_1 + 60 + i * 4) = a + (int)f_06018b08(t, G<int>(next.addr + 60 + i * 4) - a);
  }
  f_06018e8c(12, (uint)param_1 + 76, key.addr + 76);
  f_06018fe4(4, (uint)param_1 + 88, key.addr + 88);
}

// 0x06024198 (from the disassembly; no Ghidra function, export 0x060060A4): clear the counter of slot param_1
// (16-byte records at 0x06006B0C)
void f_06024198(int param_1)
{
  G<uint>(0x06006b0c + uint(param_1) * 16) = 0;
}

// 0x060241fe: step the counter of slot param_1 (table at 0x06006b0c) while it is below its limit (0x06006b08);
// returns the new count, or -1 when at the limit
int f_060241fe(int param_1)
{
  if ((int)(P<uint>(0x06006b0c))[param_1 * 4] < (int)(P<uint>(0x06006b08))[param_1 * 4]) {
    int value = (int)(P<uint>(0x06006b0c))[param_1 * 4];
    (P<uint>(0x06006b0c))[param_1 * 4] = value + 1;
    return value + 1;
  }
  return -1;
}

// 0x0602424a: when slot param_2's count (0x06006b0c) is below its limit (0x06006b08), set param_1 to the slot's
// animation (0x0602403e) and return param_1; else return 0
undefined4 f_0602424a(undefined4 param_1, int param_2)
{
  uint slot = 0x06006b08 + param_2 * 16;
  if (G<int>(slot + 4) < G<int>(slot)) {
    f_0602403e((int)param_1, P<int>(slot));
    return param_1;
  }
  return 0;
}

// 0x0602427a: set the counter of slot param_1 to param_2, limited to the slot's limit; returns the stored value
undefined4 f_0602427a(int param_1, int param_2)
{
  (P<uint>(0x06006b0c))[param_1 * 4] = param_2;
  if ((int)(P<uint>(0x06006b08))[param_1 * 4] < param_2) {
    (P<uint>(0x06006b0c))[param_1 * 4] = (P<uint>(0x06006b08))[param_1 * 4];
  }
  return (P<uint>(0x06006b0c))[param_1 * 4];
}

// 0x060242ba: fill the 5 sixteen-byte slots at 0x06006b08: limit from the table at param_1, zero counts, and the
// block pointer param_1 + 0x100 advancing by 0xa8c0
void f_060242ba(int param_1)
{
  uint block = param_1 + 0x100;
  int off = 0;
  do {
    G<uint>(0x06006b08 + off) = G<uint>(param_1 + off);
    G<uint>(0x06006b0c + off) = 0;
    G<uint>(0x06006b14 + off) = 0;
    G<uint>(0x06006b10 + off) = block;
    block = block + 0xa8c0;
    off = off + 0x10;
  } while (block < (uint)(param_1 + 0x34cc0));
}

// 0x06024328: load the animation set of course class param_1 (1/4, 2/5 or 3/6: files 0x0603dce4, 0x0603dcf0,
// 0x0603dcfc) and fill the sixteen-byte slots at 0x06006b08: limit from 0x06082000, zero counts, and the block
// pointer from 0x06082100 advancing by 0xa1b8 (0xa8c0 for class 2)
void f_06024328(int param_1)
{
  if (param_1 == 1 || param_1 == 4) {
    f_06020078(0x0603dce4);
    uint block = 0x06082100;
    int off = 0;
    do {
      G<uint>(0x06006b08 + off) = G<uint>(0x06082000 + off);
      G<uint>(0x06006b0c + off) = 0;
      G<uint>(0x06006b14 + off) = 0;
      G<uint>(0x06006b10 + off) = block;
      block = block + 0xa1b8;
      off = off + 0x10;
    } while (block < 0x060b4998u);
  }
  if (param_1 == 2 || param_1 == 5) {
    f_06020078(0x0603dcf0);
    uint block = 0x06082100;
    int off = 0;
    do {
      G<uint>(0x06006b08 + off) = G<uint>(0x06082000 + off);
      G<uint>(0x06006b0c + off) = 0;
      G<uint>(0x06006b10 + off) = block;
      block = block + 0xa8c0;
      G<uint>(0x06006b14 + off) = 0;
      off = off + 0x10;
    } while (block < 0x060b6cc0u);
  }
  if (param_1 == 3 || param_1 == 6) {
    f_06020078(0x0603dcfc);
    uint block = 0x06082100;
    int off = 0;
    do {
      G<uint>(0x06006b08 + off) = G<uint>(0x06082000 + off);
      G<uint>(0x06006b0c + off) = 0;
      G<uint>(0x06006b14 + off) = 0;
      G<uint>(0x06006b10 + off) = block;
      block = block + 0xa1b8;
      off = off + 0x10;
    } while (block < 0x060b4998u);
  }
}

// 0x0602446c: while slot param_2's count (0x06006b0c) is below its limit, set param_1 to the slot's animation pose
// (0x06023e7c) and return its key address; else return 0
undefined4 f_0602446c(undefined4 param_1, int param_2)
{
  uint slot = 0x06006b08 + param_2 * 16;
  if (G<int>(slot + 4) < G<int>(slot)) {
    return (undefined4)f_06023e7c((int)param_1, P<int>(slot));
  }
  return 0;
}

// 0x06024498: load the camera state: position and offset from param_1 (0x060cdab8/0x060cdadc, sum at 0x060cdaac),
// angles (0x060cdad0) and their offset from param_2 + 0x24 (sum at 0x060cdac4), the vector at param_2 + 0x18
// (0x060cdaf4) and the one at 0x0603de50 (0x060cdb00), then call the routine at 0x060d01cc (0x45, param_2[0x30])
void f_06024498(Ptr<int> param_1, int param_2)
{
  G<int>(0x060cdab8) = param_1[0];
  G<int>(0x060cdabc) = param_1[1];
  G<int>(0x060cdac0) = param_1[2];
  G<int>(0x060cdadc) = param_1[3];
  G<int>(0x060cdae0) = param_1[4];
  G<int>(0x060cdae4) = param_1[5];
  G<int>(0x060cdaac) = G<int>(0x060cdab8) + G<int>(0x060cdadc);
  G<int>(0x060cdab0) = G<int>(0x060cdabc) + G<int>(0x060cdae0);
  G<int>(0x060cdab4) = G<int>(0x060cdac0) + G<int>(0x060cdae4);
  G<int>(0x060cdad0) = param_1[6];
  G<int>(0x060cdad4) = param_1[7];
  G<int>(0x060cdad8) = param_1[8];
  G<int>(0x060cdae8) = G<int>(param_2 + 0x24);
  G<int>(0x060cdaec) = G<int>(param_2 + 0x28);
  G<int>(0x060cdaf0) = G<int>(param_2 + 0x2c);
  G<int>(0x060cdac4) = G<int>(0x060cdad0) + G<int>(0x060cdae8);
  G<int>(0x060cdac8) = G<int>(0x060cdad4) + G<int>(0x060cdaec);
  G<int>(0x060cdacc) = G<int>(0x060cdad8) + G<int>(0x060cdaf0);
  G<int>(0x060cdaf4) = G<int>(param_2 + 0x18);
  G<int>(0x060cdaf8) = G<int>(param_2 + 0x1c);
  G<int>(0x060cdafc) = G<int>(param_2 + 0x20);
  G<int>(0x060cdb00) = G<int>(0x0603de50);
  G<int>(0x060cdb04) = G<int>(0x0603de54);
  G<int>(0x060cdb08) = G<int>(0x0603de58);
  CodeRef{G<uint>(0x060d01cc)}(0x45, G<uint>(param_2 + 0x30));
}

// 0x06024536: call the three library routines at 0x060d00d0, 0x060d0198 (0x39), 0x060d0194 (0x3b) and 0x060d0190
// (0x46, 0x0603de5c), then clear the nine words at 0x060cdb0c..0x060cdb38
void f_06024536()
{
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x39);
  CodeRef{G<uint>(0x060d0194)}(0x3b);
  CodeRef{G<uint>(0x060d0190)}(0x46, P<undefined1>(0x0603de5c));
  G<uint>(0x060cdb30) = 0;
  G<uint>(0x060cdb34) = 0;
  G<uint>(0x060cdb38) = 0;
  G<uint>(0x060cdb24) = 0;
  G<uint>(0x060cdb28) = 0;
  G<uint>(0x060cdb2c) = 0;
  G<uint>(0x060cdb0c) = 0;
  G<uint>(0x060cdb10) = 0;
  G<uint>(0x060cdb14) = 0;
}

// 0x06024578: draw viewport param_1's layer: move the camera by the vector at 0x060cdb54 (scaled by param_3), call
// the routine at 0x060d017c (0x47), then 0x060d014c (0x47, 0x47, the param_1th triple at 0x0603dd08 with param_2
// added to its middle word), and take the vector back off 0x060cdb24
void f_06024578(char param_1, int param_2, undefined4 param_3)
{
  SatStack frame;
  Ptr<int> local = frame.alloc<int>(3);
  G<int>(0x060cdb0c) = G<int>(0x060cdb0c) + G<int>(0x060cdb54);
  G<int>(0x060cdb10) = G<int>(0x060cdb10) + G<int>(0x060cdb58);
  G<int>(0x060cdb14) = G<int>(0x060cdb14) + G<int>(0x060cdb5c);
  G<int>(0x060cdb54) = (int)f_06018b08(G<int>(0x060cdb54), (int)param_3);
  G<int>(0x060cdb58) = (int)f_06018b08(G<int>(0x060cdb58), (int)param_3);
  G<int>(0x060cdb5c) = (int)f_06018b08(G<int>(0x060cdb5c), (int)param_3);
  G<int>(0x060cdb30) = G<int>(0x060cdb30) + G<int>(0x060cdb54);
  G<int>(0x060cdb34) = G<int>(0x060cdb34) + G<int>(0x060cdb58);
  G<int>(0x060cdb38) = G<int>(0x060cdb38) + G<int>(0x060cdb5c);
  CodeRef{G<uint>(0x060d017c)}(0x47, 0x47);
  uint row = 0x0603dd08 + (int)(sbyte)(param_1 * 12);
  local[0] = G<int>(row);
  local[1] = G<int>(row + 4) + param_2;
  local[2] = G<int>(row + 8);
  CodeRef{G<uint>(0x060d014c)}(0x47, 0x47, local.addr);
  G<int>(0x060cdb24) = G<int>(0x060cdb24) - G<int>(0x060cdb54);
  G<int>(0x060cdb28) = G<int>(0x060cdb28) - G<int>(0x060cdb58);
  G<int>(0x060cdb2c) = G<int>(0x060cdb2c) - G<int>(0x060cdb5c);
}

// 0x06024638: scale the vector at 0x060cdaf4 into 0x060cdb54, call the routines at 0x060d017c and 0x060d014c with
// 0x47, then subtract the scaled vector from the one at 0x060cdb24
void f_06024638()
{
  G<int>(0x060cdb54) = f_06018b08(G<int>(0x060cdaf4), 0xc80000);
  G<int>(0x060cdb58) = f_06018b08(G<int>(0x060cdaf8), 0xc80000);
  G<int>(0x060cdb5c) = f_06018b08(G<int>(0x060cdafc), 0xc80000);
  CodeRef{G<uint>(0x060d017c)}(0x47, 0x47);  // in place (r4 = r5)
  CodeRef{G<uint>(0x060d014c)}(0x47, 0x47, P<undefined1>(0x0603de68));
  G<int>(0x060cdb24) = G<int>(0x060cdb24) - G<int>(0x060cdb54);
  G<int>(0x060cdb28) = G<int>(0x060cdb28) - G<int>(0x060cdb58);
  G<int>(0x060cdb2c) = G<int>(0x060cdb2c) - G<int>(0x060cdb5c);
}

// 0x0602469e: call the routine at 0x060d0150 (0x41), scale the two vectors at 0x060cdb30 and 0x060cdb24 (by 0x41
// and by the vector at 0x060cdb00) and add them into the accumulators at 0x060cdadc and 0x060cdae8
void f_0602469e()
{
  CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);  // normalized in place (r4 = r5)
  G<int>(0x060cdb30) = f_06018b08(G<int>(0x060cdb30), 0x41);
  G<int>(0x060cdb34) = f_06018b08(G<int>(0x060cdb34), 0x41);
  G<int>(0x060cdb38) = f_06018b08(G<int>(0x060cdb38), 0x41);
  // (60 Hz, game/rate.h: the velocities' increments are per tick: half of them a step, 0x060248C4)
  G<int>(0x060cdadc) = G<int>(0x060cdadc) + rate::half(G<int>(0x060cdb30));
  G<int>(0x060cdae0) = G<int>(0x060cdae0) + rate::half(G<int>(0x060cdb34));
  G<int>(0x060cdae4) = G<int>(0x060cdae4) + rate::half(G<int>(0x060cdb38));
  G<int>(0x060cdb24) = f_06018b08(G<int>(0x060cdb24), G<int>(0x060cdb00));
  G<int>(0x060cdb28) = f_06018b08(G<int>(0x060cdb28), G<int>(0x060cdb04));
  G<int>(0x060cdb2c) = f_06018b08(G<int>(0x060cdb2c), G<int>(0x060cdb08));
  G<int>(0x060cdae8) = G<int>(0x060cdae8) + rate::half(G<int>(0x060cdb24));
  G<int>(0x060cdaec) = G<int>(0x060cdaec) + rate::half(G<int>(0x060cdb28));
  G<int>(0x060cdaf0) = G<int>(0x060cdaf0) + rate::half(G<int>(0x060cdb2c));
}

// 0x06024788: fill 4 points (x, y pairs) at param_1 from the pairs at param_2 + param_3 * 8, each offset by the
// entry of the 300-entry ring (index from param_3 - 1, wrapping) scaled by param_4
void f_06024788(Ptr<int> param_1, int param_2, int param_3, undefined4 param_4)
{
  int index = param_3 + -1;
  if (index < 0) {
    index = param_3 + 299;
  }
  Ptr<int> src = Ptr<int>(param_3 * 8 + param_2);
  Ptr<int> end = param_1 + 8;
  do {
    int entry = f_0601839c(index);
    int dx = f_06018b08(G<uint>(entry + 0x2c), param_4);
    *param_1 = dx + *src;
    int y = src[1];
    int dy = f_06018b08(G<uint>(entry + 0x28), param_4);
    int next = index + 1;
    param_1[1] = y - dy;
    if (299 < next) {
      next = index + -299;
    }
    param_1 = param_1 + 2;
    src = src + 2;
    index = next;
  } while (param_1 < end);
}

// 0x06024812: rotate the four (x, z) points at param_2 by angle param_3 (matrix from the routine at 0x060d00b4) and
// store the first row's dot products of the x and z columns in param_1[0] and param_1[2]
void f_06024812(Ptr<undefined4> param_1, Ptr<undefined4> param_2, undefined4 param_3, undefined4 param_4)
{
  SatStack frame;
  Ptr<uint> local = frame.alloc<uint>(16);  // the SH-2 frame: [8..11] the column, [12..15] the matrix row
  uint row = local.addr + 48;
  uint col = local.addr + 32;
  CodeRef{G<uint>(0x060d00b4)}(param_3, row, param_3, param_4);
  local[8] = param_2[0].get();
  local[9] = param_2[2].get();
  local[10] = param_2[4].get();
  local[11] = param_2[6].get();
  param_1[0] = f_06018c46(P<uint>(row), P<uint>(col));
  local[8] = param_2[1].get();
  local[9] = param_2[3].get();
  local[10] = param_2[5].get();
  local[11] = param_2[7].get();
  param_1[2] = f_06018c46(P<uint>(row), P<uint>(col));
}

// 0x060248c4: the replay camera task (param_1 its task block, +0x34 the camera state): load the camera, draw the four
// viewports with their heights (eased 0x3333 cap, floor 0), step the ring position (0x06006784 per field, 300
// entries), point the camera along the path and store the new state; the countdown at +0x48 ends the task
void f_060248c4(int param_1)
{
  SatStack frame;
  Ptr<int> s = frame.alloc<int>(21);  // the SH-2 frame of 84 bytes
  int cam = G<int>(param_1 + 52);
  if (G<int>(0x0600678c) != 0) {
    G<int>(0x06006778) = 1;
    f_06037570(cam);
  }
  // (60 Hz, game/rate.h: the rolling start's car steps on both passes, in half steps. Its body is a spring-mass
  // system kept in per-tick units: the velocity (cam + 12, the path's pull at x and z, the springs' at y), the turn
  // rate (task + 0x24) and the acceleration (task + 0x18) as at 30, the position, angles, wheel turn and the path
  // each moving by half of them, the springs' and the turn's increments halved (0x0602469E), the springs' damping
  // and the acceleration from per-step differences doubled, the turn rates clamped as at 30, the gravity halved, the
  // countdown per tick)
  f_06024498(P<int>(cam), param_1);
  CodeRef{G<uint>(0x060d00c8)}();
  f_06024536();
  for (int i = 0; i < 4; ++i) {
    CodeRef{G<uint>(0x060d018c)}(0x42, 0x0603dd08 + (int)(sbyte)(i * 12));
    CodeRef{G<uint>(0x060d01c8)}(0x42, 0x39, 0x47, 0x45);
    s[1] = i * 4;
    CodeRef{G<uint>(0x060d01d0)}(0x45, s.addr, s.addr + 8, s.addr + 36 + i * 4);
    G<uint>(cam + 84) = (G<uint>(cam + 84) >> 8) | ((uint)(s[2] & 0xf0000) << 8);
    G<int>(cam + 60 + s[1]) = s[0] + G<int>(0x060cdb1c) - G<int>(cam + 4);
    int scale;
    if (s[0] > 0x3333) {
      scale = (int)f_06018b08(0x00fa0000, s[0] - 0x3333);
      s[0] = 0x3333;
    }
    else {
      scale = 0;
    }
    scale = scale + (int)f_06018b08(s[0], 0x001c0750);
    scale = scale - (int)f_06018b08(rate::twice(G<int>(cam + 44 + s[1]) - s[0]), 0x00285c74);
    if (s[0] < 0) {
      scale = (int)f_06018b08(s[0], 0x002cd880);
      s[0] = 0;
    }
    G<int>(cam + 44 + s[1]) = s[0];
    f_06024578((char)i, s[0], (undefined4)scale);
  }
  f_06024638();
  CodeRef{G<uint>(0x060d00cc)}();
  f_0602469e();
  G<int>(param_1 + 48) = s[9];
  G<short>(cam + 88) = (short)(s[9] & 0xfff);
  int pos = G<int>(param_1 + 60) + rate::half(G<int>(0x06006784));
  G<int>(param_1 + 60) = pos;
  if (pos > 0x10000) {
    G<int>(param_1 + 60) = G<int>(param_1 + 60) - 0x10000;
    int index = G<int>(param_1 + 68) + 1;
    G<int>(param_1 + 68) = index;
    if (index >= 300) {
      G<int>(param_1 + 68) = 0;
    }
  }
  int r7 = G<int>(param_1 + 64);
  f_06024788(P<int>(s.addr + 52), G<int>(param_1 + 56), G<int>(param_1 + 68), (undefined4)r7);
  // r7 passes through 0x06024788 untouched into 0x06024812
  f_06024812(P<undefined4>(s.addr + 24), P<undefined4>(s.addr + 52), (undefined4)G<int>(param_1 + 60), (undefined4)r7);
  s[3] = rate::twice(s[6] - G<int>(cam));  // (the pull to the path point: per tick, half of it to reach it)
  s[5] = rate::twice(s[8] - G<int>(cam + 8));
  s[4] = G<int>(0x060cdae0);
  uint wrap = G<uint>(0x060d00b0);
  int angle = (int)CodeRef{G<uint>(0x060d00ac)}(s[5], s[3]);
  s[1] = (int)CodeRef{wrap}(angle + (int)0xfffe6de1);
  G<int>(0x060cdadc) = s[3];
  G<int>(0x060cdae0) = s[4];
  G<int>(0x060cdae4) = s[5];
  G<int>(0x060cdaec) = (int)CodeRef{G<uint>(0x060d00b0)}(s[1] - G<int>(cam + 28));
  // (the turn rates, register 0x3E (0x060CDAE8..F0), each clamped to +-0.4: export 0x060D016C is the vector clamp
  // 0x060D1578, a limit and not a per-tick step, so it is the same at 30 and 60; the rates are per tick and their
  // integration below takes half of them a step)
  CodeRef{G<uint>(0x060d016c)}(0x3e, 0x3e, 0x6666);
  G<int>(0x060cdab8) = G<int>(0x060cdab8) + rate::half(G<int>(0x060cdadc));
  G<int>(0x060cdabc) = G<int>(0x060cdabc) + rate::half(G<int>(0x060cdae0));
  G<int>(0x060cdac0) = G<int>(0x060cdac0) + rate::half(G<int>(0x060cdae4));
  G<int>(0x060cdad0) = G<int>(0x060cdad0) + rate::half(G<int>(0x060cdae8));
  G<int>(0x060cdad4) = G<int>(0x060cdad4) + rate::half(G<int>(0x060cdaec));
  G<int>(0x060cdad8) = G<int>(0x060cdad8) + rate::half(G<int>(0x060cdaf0));
  CodeRef{G<uint>(0x060d0160)}(0x3c, 0x3c);
  G<int>(0x060cdaf4) = rate::twice(G<int>(0x060cdadc) - G<int>(cam + 12));
  G<int>(0x060cdaf8) = rate::twice(G<int>(0x060cdae0) - G<int>(cam + 16));
  G<int>(0x060cdafc) = rate::twice(G<int>(0x060cdae4) - G<int>(cam + 20));
  G<int>(cam) = G<int>(0x060cdab8);
  G<int>(cam + 4) = G<int>(0x060cdabc);
  G<int>(cam + 8) = G<int>(0x060cdac0);
  G<int>(cam + 24) = G<int>(0x060cdad0);
  G<int>(cam + 28) = G<int>(0x060cdad4);
  G<int>(cam + 32) = G<int>(0x060cdad8);
  G<int>(cam + 12) = G<int>(0x060cdadc);
  G<int>(cam + 16) = G<int>(0x060cdae0);
  G<int>(cam + 20) = G<int>(0x060cdae4);
  G<int>(param_1 + 36) = G<int>(0x060cdae8);
  G<int>(param_1 + 40) = G<int>(0x060cdaec);
  G<int>(param_1 + 44) = G<int>(0x060cdaf0);
  G<int>(param_1 + 24) = G<int>(0x060cdaf4);
  G<int>(param_1 + 28) = G<int>(0x060cdaf8);
  G<int>(param_1 + 32) = G<int>(0x060cdafc);
  G<int>(cam + 16) = G<int>(cam + 16) - rate::half(0x2de);
  wrap = G<uint>(0x060d00b0);
  int len = (int)f_06018c22(P<uint>(0x060cdb48), P<uint>(0x060cdadc));
  int tilt = rate::half((int)f_06018b08(len, 0x00035555));
  G<int>(cam + 40) = (int)CodeRef{wrap}(G<int>(cam + 40) + tilt);
  if (rate::full() && G<int>(param_1 + 72) > 0) {
    int left = G<int>(param_1 + 72) - 1;
    G<int>(param_1 + 72) = left;
    if (left <= 0) {
      G<int>(param_1 + 8) = 0;
      G<int>(0x06006784) = 0x4ccc;
    }
  }
}

// 0x06024c18: start the replay camera task on the current path (0x06042740): place the camera at the path start,
// find the ring entry and position the camera is nearest to, set up the camera state (0x060067e0) and the task
// block from 0x06027788 (task 0x060248c4); returns 1, or 0 with no path or no free task
undefined4 f_06024c18()
{
  SatStack frame;
  Ptr<int> s = frame.alloc<int>(20);  // the SH-2 frame of 80 bytes
  int path = G<int>(0x06042740);
  if (G<int>(path + 8) == 0) {
    return 0;
  }
  int start = G<int>(path + 20);
  s[2] = G<int>(start);
  s[0] = G<int>(start + 4);
  s[5] = G<int>(path + 24);
  int task = f_06027788();
  if (task == 0) {
    return 0;
  }
  const uint cam = 0x060067e0;
  s[6] = s[2];
  s[7] = 0;
  s[8] = s[0];
  G<int>(0x060cdab8) = s[6];
  G<int>(0x060cdabc) = s[7];
  G<int>(0x060cdac0) = s[8];
  CodeRef{G<uint>(0x060d01cc)}(0x45, 0);
  CodeRef{G<uint>(0x060d01c8)}(0x3a, 0x3a, 0x41, 0x45);
  CodeRef{G<uint>(0x060d01d0)}(0x45, s.addr + 12, s.addr + 16, s.addr + 4);
  int index = s[1] & 0xfff;
  f_06024788(P<int>(s.addr + 48), G<int>(G<int>(0x06042740) + 8), index, 0);
  G<int>(0x06040b7c) = s[16] - s[14];
  G<int>(0x06040b84) = s[17] - s[15];
  s[9] = s[2] - s[14];
  s[11] = s[0] - s[15];
  G<int>(0x060cdb0c) = G<int>(0x06040b7c);
  G<int>(0x060cdb10) = G<int>(0x06040b80);
  G<int>(0x060cdb14) = G<int>(0x06040b84);
  s[0] = (int)CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);
  G<int>(0x06040b7c) = G<int>(0x060cdb0c);
  G<int>(0x06040b80) = G<int>(0x060cdb10);
  G<int>(0x06040b84) = G<int>(0x060cdb14);
  int a = (int)f_06018b08(G<int>(0x06040b7c), s[9]);
  int b = (int)f_06018b08(G<int>(0x06040b84), s[11]);
  s[0] = f_06018b94(a + b, s[0]);
  s[2] = (int)f_06018ce0(P<int>(s.addr + 36), P<uint>(0x06040b7c));
  index = index - G<int>(G<int>(0x06042740) + 16);
  if (index < 0) {
    index = index + 300;
  }
  f_06024788(P<int>(s.addr + 48), G<int>(G<int>(0x06042740) + 8), index, (undefined4)s[2]);
  f_06024812(P<undefined4>(cam), P<undefined4>(s.addr + 48), (undefined4)s[0], (undefined4)s[2]);
  s[6] = G<int>(cam);
  s[7] = 0;
  s[8] = G<int>(cam + 8);
  G<int>(0x060cdab8) = s[6];
  G<int>(0x060cdabc) = s[7];
  G<int>(0x060cdac0) = s[8];
  CodeRef{G<uint>(0x060d01c8)}(0x3a, 0x3a, 0x41, 0x45);
  CodeRef{G<uint>(0x060d01d0)}(0x45, s.addr + 12, s.addr + 16, s.addr + 4);
  G<int>(cam + 4) = s[3] + 0x50000;
  G<int>(task + 44) = 0;
  G<int>(task + 40) = 0;
  G<int>(task + 36) = 0;
  G<int>(task + 32) = 0;
  G<int>(task + 28) = 0;
  G<int>(task + 24) = 0;
  G<int>(cam + 20) = 0;
  G<int>(cam + 16) = 0;
  G<int>(cam + 12) = 0;
  G<int>(cam + 32) = 0;
  G<int>(cam + 28) = 0;
  G<int>(cam + 24) = 0;
  G<int>(task + 48) = s[1];
  G<uchar>(cam + 76) = 8;
  G<uchar>(cam + 83) = 8;
  G<uchar>(cam + 80) = 8;
  G<int>(cam + 48) = 0x3333;
  G<int>(cam + 44) = 0x3333;
  G<int>(cam + 56) = 0x3333;
  G<int>(cam + 52) = 0x3333;
  G<int>(cam + 64) = 0;
  G<int>(cam + 60) = 0;
  G<int>(cam + 72) = 0;
  G<int>(cam + 68) = 0;
  G<int>(cam + 40) = 0;
  G<int>(cam + 36) = 0;
  G<short>(cam + 88) = 0;
  G<short>(cam + 90) = 0;
  G<int>(task + 52) = (int)cam;
  G<int>(task + 56) = G<int>(G<int>(0x06042740) + 8);
  G<int>(task + 60) = s[0];
  G<int>(task + 68) = index;
  G<int>(task + 64) = s[2];
  G<int>(task + 72) = s[5];
  G<int>(task + 8) = 0x060248c4;
  return 1;
}

// 0x06024eae: move each of the 0x06042744 path followers (sixteen-byte records at 0x060426c0: object, path, position,
// ring index) along its path by 0x06006784 per field, and turn the object to face along its motion
void f_06024eae()
{
  uint rec = 0x060426c0;
  for (int n = 0; n < G<int>(0x06042744); ++n) {
    int obj = G<int>(rec);
    int prev = G<int>(obj);
    // Both the parade and the rolling start advance the followers on each field.
    int pos = G<int>(rec + 8) + rate::half(G<int>(0x06006784));
    G<int>(rec + 8) = pos;
    if (pos > 0x10000) {
      G<int>(rec + 8) = G<int>(rec + 8) - 0x10000;
      int index = G<int>(rec + 12) + 1;
      G<int>(rec + 12) = index;
      if (index >= 300) {
        G<int>(rec + 12) = 0;
      }
    }
    // r7 is whatever the previous iteration's angle routines left; passed as 0 (0x060d00b4 takes the angle in r4)
    f_06024812(P<undefined4>(obj + 16), P<undefined4>(G<int>(rec + 4) + G<int>(rec + 12) * 8),
               (undefined4)G<int>(rec + 8), 0);
    // (60 Hz: the object's way to the new point as a rate a tick, of which the driven car's step 0x060187A0 takes
    // half, so it lands on the point as at 30)
    G<int>(obj + 28) = rate::twice(G<int>(obj + 16) - G<int>(prev));
    G<int>(obj + 36) = rate::twice(G<int>(obj + 24) - G<int>(prev + 8));
    int dx = G<int>(obj + 28);
    int dz = G<int>(obj + 36);
    if (rate::halves()) {
      // (the heading from the motion of a whole tick, as at 30: the follower's point a tick back on its path, not
      // the object's place half a tick ago, whose short chord turns the car in steps the path's rounding shows)
      SatStack frame;
      const Ptr<int> back = frame.alloc<int>(3);
      int fraction = G<int>(rec + 8) - G<int>(0x06006784);
      int index = G<int>(rec + 12);
      if (fraction <= 0) {
        fraction = fraction + 0x10000;
        index = index == 0 ? 299 : index - 1;
      }
      f_06024812(P<undefined4>(back.addr), P<undefined4>(G<int>(rec + 4) + index * 8), (undefined4)fraction, 0);
      dx = G<int>(obj + 16) - back[0];
      dz = G<int>(obj + 24) - back[2];
      // (and the object's rate is that tick's motion plus a quarter of its way back onto the new point: the half
      // step's chord alone, doubled, doubles the path's rounding in the rate the attract's shots aim by (the cars'
      // +3..+5); with a quarter the cars keep within 0.03 units of their points and the shots move as smoothly as at
      // 30)
      G<int>(obj + 28) = dx + (G<int>(obj + 28) - dx) / 4;
      G<int>(obj + 36) = dz + (G<int>(obj + 36) - dz) / 4;
    }
    uint wrap = G<uint>(0x060d00b0);
    int angle = (int)CodeRef{G<uint>(0x060d00ac)}(dz, dx);
    G<int>(obj + 44) = (int)CodeRef{wrap}(angle + (int)0xfffe6de1);
    rec = rec + 16;
  }
}

// 0x06024f74: add object param_1 as a path follower (next record at 0x060426c0, count 0x06042744): of the current
// path's two lanes (0x06042740 +0 and +4) take the one nearer the object, find its ring index and position there,
// place the object on it and record the follower
void f_06024f74(Ptr<undefined4> param_1)
{
  SatStack frame;
  Ptr<int> s = frame.alloc<int>(12);  // the SH-2 frame of 48 bytes
  int obj = (int)param_1.addr;
  s[2] = 0x060426c0 + G<int>(0x06042744) * 16;
  int pos = G<int>(obj);
  s[9] = G<int>(pos);
  s[10] = 0;
  s[11] = G<int>(pos + 8);
  G<int>(0x060cdab8) = s[9];
  G<int>(0x060cdabc) = s[10];
  G<int>(0x060cdac0) = s[11];
  CodeRef{G<uint>(0x060d01cc)}(0x45, 0);
  CodeRef{G<uint>(0x060d01c8)}(0x3a, 0x3a, 0x41, 0x45);
  CodeRef{G<uint>(0x060d01d0)}(0x45, s.addr + 12, s.addr + 16, s.addr);
  int index = s[0] & 0xfff;
  s[1] = (index + 2) * 8;
  int here = (index + 1) * 8;
  int lane_a = G<int>(G<int>(0x06042740));
  G<int>(0x06040b88) = G<int>(lane_a + s[1]) - G<int>(lane_a + here);
  lane_a = G<int>(G<int>(0x06042740));
  G<int>(0x06040b90) = G<int>(lane_a + s[1] + 4) - G<int>(lane_a + here + 4);
  s[9] = G<int>(pos) - G<int>(G<int>(G<int>(0x06042740)) + here);
  s[11] = G<int>(pos + 8) - G<int>(G<int>(G<int>(0x06042740)) + here + 4);
  G<int>(0x060cdb0c) = G<int>(0x06040b88);
  G<int>(0x060cdb10) = G<int>(0x06040b8c);
  G<int>(0x060cdb14) = G<int>(0x06040b90);
  s[5] = (int)CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);
  G<int>(0x06040b88) = G<int>(0x060cdb0c);
  G<int>(0x06040b8c) = G<int>(0x060cdb10);
  G<int>(0x06040b90) = G<int>(0x060cdb14);
  int lane_b = G<int>(G<int>(0x06042740) + 4);
  G<int>(0x06040b94) = G<int>(lane_b + s[1]) - G<int>(lane_b + here);
  lane_b = G<int>(G<int>(0x06042740) + 4);
  G<int>(0x06040b9c) = G<int>(lane_b + s[1] + 4) - G<int>(lane_b + here + 4);
  s[6] = G<int>(pos) - G<int>(G<int>(G<int>(0x06042740) + 4) + here);
  s[8] = G<int>(pos + 8) - G<int>(G<int>(G<int>(0x06042740) + 4) + here + 4);
  G<int>(0x060cdb0c) = G<int>(0x06040b94);
  G<int>(0x060cdb10) = G<int>(0x06040b98);
  G<int>(0x060cdb14) = G<int>(0x06040b9c);
  s[1] = (int)CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);
  G<int>(0x06040b94) = G<int>(0x060cdb0c);
  G<int>(0x06040b98) = G<int>(0x060cdb10);
  G<int>(0x06040b9c) = G<int>(0x060cdb14);
  int da = (int)f_06018ce0(P<int>(0x06040b88), P<uint>(s.addr + 36));
  if (da < 0) {
    da = -(int)f_06018ce0(P<int>(0x06040b88), P<uint>(s.addr + 36));
  }
  else {
    da = (int)f_06018ce0(P<int>(0x06040b88), P<uint>(s.addr + 36));
  }
  int db = (int)f_06018ce0(P<int>(0x06040b94), P<uint>(s.addr + 24));
  if (db < 0) {
    db = -(int)f_06018ce0(P<int>(0x06040b94), P<uint>(s.addr + 24));
  }
  else {
    db = (int)f_06018ce0(P<int>(0x06040b94), P<uint>(s.addr + 24));
  }
  int along;
  int lane;
  if (da < db) {
    int a = (int)f_06018b08(G<int>(0x06040b88), s[9]);
    int b = (int)f_06018b08(G<int>(0x06040b90), s[11]);
    along = f_06018b94(a + b, s[5]);
    lane = G<int>(G<int>(0x06042740));
  }
  else {
    int a = (int)f_06018b08(G<int>(0x06040b94), s[6]);
    int b = (int)f_06018b08(G<int>(0x06040b9c), s[8]);
    along = f_06018b94(a + b, s[1]);
    lane = G<int>(G<int>(0x06042740) + 4);
  }
  index = index - G<int>(G<int>(0x06042740) + 16);
  if (index < 0) {
    index = index + 300;
  }
  // r7 is whatever 0x06018b94 left; passed as 0 (0x060d00b4 takes the angle in r4)
  f_06024812(P<undefined4>(obj + 16), P<undefined4>(lane + index * 8), (undefined4)along, 0);
  s[9] = G<int>(obj + 16);
  s[10] = 0;
  s[11] = G<int>(obj + 24);
  G<int>(0x060cdab8) = s[9];
  G<int>(0x060cdabc) = s[10];
  G<int>(0x060cdac0) = s[11];
  CodeRef{G<uint>(0x060d01c8)}(0x3a, 0x3a, 0x41, 0x45);
  CodeRef{G<uint>(0x060d01d0)}(0x45, s.addr + 12, s.addr + 16, s.addr);
  G<int>(obj + 20) = s[3] + 0x50000;
  G<int>(pos) = G<int>(obj + 16);
  G<int>(pos + 4) = G<int>(obj + 20);
  G<int>(pos + 8) = G<int>(obj + 24);
  G<int>(obj + 140) = s[0];
  uint rec = (uint)s[2];
  G<int>(rec) = obj;
  G<int>(rec + 4) = lane;
  G<int>(rec + 12) = index;
  G<int>(rec + 8) = along;
  G<int>(0x06042744) = G<int>(0x06042744) + 1;
}

}  // namespace spe::game
