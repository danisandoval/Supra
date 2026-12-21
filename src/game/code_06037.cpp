// Ported from the decompiled main program (docs/porting.md): functions at 0x06037000-0x06037FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"
#include "game/wide.h"

namespace spe::game {

// 0x060370c8: copy ten halfwords from each of two tables (starting at the index at 0x060417dc, wrapping at 10) into
// the buffers at 0x06046e94 / 0x06046eb0, hand both to the hooks at 0x060060f0 (ids 0x461 / 0x471) and advance the index
void f_060370c8()
{
  int dst = 0;
  int idx = G<int>(0x060417dc);
  do {
    if (9 < idx) {
      idx = 0;
    }
    G<ushort>(0x06046e94 + dst * 2) = G<ushort>(0x0603fd4c + idx * 2);
    G<ushort>(0x06046eb0 + dst * 2) = G<ushort>(0x0603fd60 + idx * 2);
    dst = dst + 1;
    idx = idx + 1;
  } while (dst < 10);
  CodeRef{G<uint>(0x060060f0)}(0x461, 10, 0x06046e94);
  CodeRef{G<uint>(0x060060f0)}(0x471, 10, 0x06046eb0);
  CodeRef{G<uint>(0x06006024)}();
  G<int>(0x060417dc) = G<int>(0x060417dc) + 1;
  if (9 < G<int>(0x060417dc)) {
    G<int>(0x060417dc) = 0;
  }
}

// 0x06037150: call 0x060d01e0 (0xb00000, 0x700000, param_1, 0x20000) and class its result: -1 when negative,
// otherwise 0..4 by thresholds 0x400000, 0x300000, 0x200000, 0x100000
undefined4 f_06037150(undefined4 param_1)
{
  int v = (int)CodeRef{G<uint>(0x060d01e0)}(0xb00000, 0x700000, param_1, 0x20000);
  if (v < 0) {
    return 0xffffffff;
  }
  if (v > 0x400000) {
    return 0;
  }
  if (v > 0x300000) {
    return 1;
  }
  if (v > 0x200000) {
    return 2;
  }
  if (v > 0x100000) {
    return 3;
  }
  return 4;
}

// 0x060371e0: pick one of eight direction slots from the rotation words at 0x060cd848..0x060cd850 (table row chosen by
// their signs, from 0x0604175c) and call the hook at 0x06046e90 on the object's two matching words
void f_060371e0(int param_1, int param_2)
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00f8)}();
  CodeRef{G<uint>(0x060d019c)}(6);
  CodeRef{G<uint>(0x060d0150)}(6, 6);  // vector 6 normalized in place (r4 = r5 = 6)
  int z = G<int>(0x060cd850);
  int y = G<int>(0x060cd84c);
  int x = G<int>(0x060cd848);
  int absx = x;
  CodeRef{G<uint>(0x060d00cc)}();
  if (x < 0) {
    absx = -x;
  }
  uint row = (uint)(x < 0);
  if (y < 0) {
    row = row + 2;
    y = -y;
  }
  Ptr<char> slots = P<char>(G<uint>(0x0604175c + row * 4));
  int slot;
  if (y < 0x578d) {
    if (-0xb505 < z) {
      slot = (int)(z < 0xb505 ? slots[3] : slots[4]);
    } else if (absx < 0x578e) {
      slot = (int)(absx < 0x2c71 ? slots[0] : slots[1]);
    } else {
      slot = (int)slots[2];
    }
  } else if (-0xb505 < z) {
    slot = (int)(z < 0xb505 ? slots[6] : slots[7]);
  } else {
    slot = (int)slots[5];
  }
  uint first = (param_2 == 0) ? G<uint>(param_1 + 4) : G<uint>(param_1 + 0x84);
  wide::car_part_put(G<int>(0x060d93e8), first, wide::CarPart::Body);
  CodeRef{G<uint>(0x06046e90)}(first, G<ushort>(0x06046ecc));
  wide::body_put(G<int>(0x060d93e8), uint(param_1));  // (host capture only, read-only: drawn as the whole body)
  CodeRef{G<uint>(0x06046e90)}(G<uint>(param_1 + (slot + 5) * 4), G<ushort>(0x06046ecc));
}

// 0x06037314: draw up to four wheel pieces of the object at param_2 (record table at 0x0603fadc, 0xc bytes each; piece
// values at +0x2c in the range -0x8001..0x6667 only), each through the hook at 0x06046e90 with a word of param_1
void f_06037314(int param_1, int param_2)
{
  int angle = G<int>(param_2 + 0x28);
  uint rec = 0x0603fadc + (uint)(int)(short)((ushort)G<uchar>(param_2 + 0x4c) * 0x30);
  for (uint i = 0; (int)i < 4; i = i + 1) {
    int val = G<int>(param_2 + 0x2c + i * 4);
    if ((-0x8001 < val) && (val < 0x6667)) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d01e8)}(rec, G<uint>(param_2 + 0x2c + i * 4));
      if ((int)i < 2) {
        CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_2 + 0x24));
      }
      if ((i & 1) == 0) {
        CodeRef{G<uint>(0x060d00e8)}(-angle);
      } else {
        CodeRef{G<uint>(0x060d00ec)}(0x3243f);
        CodeRef{G<uint>(0x060d00e8)}(angle);
      }
      uint src = param_1 + 8;
      if ((i & 2) != 0) {
        src = param_1 + 0xc;
      }
      wide::car_part_put(G<int>(0x060d93e8), G<uint>(src), wide::CarPart::Wheel);
      CodeRef{G<uint>(0x06046e90)}(G<uint>(src), G<ushort>(0x06046ece));
      CodeRef{G<uint>(0x060d00cc)}();
    }
    rec = rec + 0xc;
  }
}

// 0x06037428: load the light/scale words at 0x060cd830..0x060cd844 from the four values at param_2 + 0x3c.., scale two
// of them through 0x060d00a8, then draw with the hook at 0x06046e90 on *param_1
void f_06037428(Ptr<undefined4> param_1, int param_2)
{
  int a = G<int>(param_2 + 0x3c);
  int b = G<int>(param_2 + 0x40);
  int c = G<int>(param_2 + 0x44);
  int d = G<int>(param_2 + 0x48);
  CodeRef{G<uint>(0x060d00c8)}();
  G<int>(0x060cd830) = (((a + b) - c) - d) >> 1;
  G<uint>(0x060cd834) = G<uint>(param_2 + 0x1c);
  G<int>(0x060cd838) = (((a + c) - b) - d) >> 1;
  G<uint>(0x060417e0) = CodeRef{G<uint>(0x060d00a8)}(G<uint>(param_2 + 0x18), 0x29999);
  G<uint>(0x060417e8) = CodeRef{G<uint>(0x060d00a8)}(G<uint>(param_2 + 0x20), 0x16666);
  G<uint>(0x060cd83c) = G<uint>(0x060417e0);
  G<uint>(0x060cd840) = G<uint>(0x060417e4);
  G<uint>(0x060cd844) = G<uint>(0x060417e8);
  CodeRef{G<uint>(0x060d0168)}(4, 4, 5);
  CodeRef{G<uint>(0x060d01e8)}(0x0603fd74, (a + b + c + d) >> 2);
  CodeRef{G<uint>(0x060d0194)}(4);
  wide::shadow_put(G<int>(0x060d93e8), param_1[0].get());  // (host capture only, read-only: the HD shadow's place)
  CodeRef{G<uint>(0x06046e90)}(param_1[0].get(), G<ushort>(0x06046ecc));
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06037570: draw a car (pointer table 0x0603fab0 by the byte at +0x53) with the draw hook at 0x06046e90 chosen
// by mode (blinking by the counters 0x06041750/54 for a car in state 1 of mode 2), its level of detail from
// 0x06037150, lights and wheels at full detail, the dust effect (0x06036a44); returns 0x0601a7f4's result, or
// the blink state / a negative detail level when nothing is drawn
int f_06037570(int param_1)
{
  const uint piece = G<uint>(0x0603fab0 + (uint)G<byte>(param_1 + 0x53) * 4);
  CodeRef{G<uint>(0x060d0060)}(0);
  if (G<int>(0x06006b80) == 0) {
    if (G<byte>(0x06004e39) == 2 && G<byte>(param_1 + 0x4f) == 1 && G<byte>(param_1 + 0x4c) != 8 &&
        !rate::full()) {
      // (the odd pass's redraw: the blink as the even pass left it, drawn while 0x06041754 is set; the counters are
      // UPDATE)
      if (G<int>(0x06041754) == 0) {
        return 0;
      }
      G<uint>(0x06046e90) = G<uint>(0x060d01fc);
    } else if (G<byte>(0x06004e39) == 2 && G<byte>(param_1 + 0x4f) == 1 && G<byte>(param_1 + 0x4c) != 8) {
      G<int>(0x06041750) = G<int>(0x06041750) + 1;
      const int n = G<int>(0x06041750);
      if (G<int>(0x06041754) == 0) {
        if (n < 1) {
          return 0;
        }
        G<int>(0x06041750) = 0;
        G<int>(0x06041754) = 1;
      } else if (n > 2) {
        const int r = G<int>(0x06041754);
        G<int>(0x06041750) = 0;
        G<int>(0x06041754) = 0;
        return r;
      }
      G<uint>(0x06046e90) = G<uint>(0x060d01fc);
    } else {
      G<uint>(0x06046e90) = G<uint>(0x060d0078);
    }
  } else {
    G<uint>(0x06046e90) = G<uint>(0x060d01f8);
  }
  const int lod = (int)f_06037150(param_1);
  if (lod < 0) {
    return lod;
  }
  CodeRef{G<uint>(0x060d0074)}();
  const uint kind = G<byte>(param_1 + 0x4c);
  uint pair;
  if (G<byte>(0x06004e39) == 8 && kind >= 11 && G<byte>(param_1 + 0x53) == 9) {
    pair = 0x060417a0;
  } else {
    pair = 0x0604176c + kind * 4;
  }
  G<ushort>(0x06046ecc) = G<ushort>(pair);
  G<ushort>(0x06046ece) = G<ushort>(pair + 2);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d01e8)}(param_1, 0x1999);
  wide::car_placed(uint(param_1));  // (host capture only, read-only: the car's matrix before its rotations, for its shadow)
  const bool detailed = lod == 0 || lod == 1 || lod == 2;
  if (detailed && G<int>(0x06006778) != 0) {
    f_06037428(P<undefined4>(piece), param_1);
  }
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x1c));
  CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x18));
  CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x20));
  if (detailed && G<int>(0x06006778) != 0) {
    f_060371e0((int)piece, G<byte>(param_1 + 0x4d));
    f_06037314((int)piece, param_1);
    if (G<byte>(param_1 + 0x4c) == 8) {
      if (rate::full()) {  // (the step: UPDATE; the odd pass's redraw draws the stored one)
        G<int>(0x06041758) = G<int>(0x06041758) + 3;
        if (G<int>(0x06041758) >= 14 || G<int>(0x06041758) < 0) {
          G<int>(0x06041758) = 0;
        }
      }
      CodeRef{G<uint>(0x06046e90)}(G<uint>(G<uint>(0x060417a4 + (uint)G<int>(0x06041758) * 4)),
                                   G<ushort>(0x06046ecc));
    }
  } else {
    const uint model = (detailed || lod == 3) ? G<uint>(piece + 0x10) : G<uint>(piece + 0x7c);
    wide::car_put(uint(param_1), G<int>(0x060d93e8));  // (host capture only, read-only: drawn at full detail)
    CodeRef{G<uint>(0x06046e90)}(model, G<ushort>(0x06046ecc));
  }
  const bool full = rate::full();  // (the colour cycle and the dust and skid spawns: UPDATE)
  if (full && G<byte>(param_1 + 0x4c) == 8) {
    f_060370c8();
  }
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d007c)}();
  if (!full) {
    return 0;
  }
  f_06036a44(param_1);
  return as<int>(f_0601a7f4(param_1));
}

// 0x060377e6: draw the object's piece (pointer table 0x0603fab0 by the byte at +0x53, word at +0x80) with the hook at
// 0x06046e90 (0x060d0078 in menus mode, else 0x060d01f8, blinking by the counters 0x06041750/54 when the object is
// in state 1 of mode 2), unless the object's flags at +0x54 are all 0x80
void f_060377e6(int param_1)
{
  uint piece = G<uint>(0x0603fab0 + (uint)G<uchar>(param_1 + 0x53) * 4);
  if ((G<uint>(param_1 + 0x54) & 0x80808080) == 0x80808080) {
    return;
  }
  uint hook;
  if (G<int>(0x06006b80) != 0) {
    hook = G<uint>(0x060d0078);
  } else {
    hook = G<uint>(0x060d01f8);
    if (G<uchar>(0x06004e39) == 2 && G<uchar>(param_1 + 0x4f) == 1 && G<uchar>(param_1 + 0x4c) != 8) {
      G<int>(0x06041750) = G<int>(0x06041750) + 1;
      if (G<int>(0x06041754) == 0) {
        if (G<int>(0x06041750) < 1) {
          return;
        }
        G<int>(0x06041750) = 0;
        G<int>(0x06041754) = 1;
      } else if (2 < G<int>(0x06041750)) {
        G<int>(0x06041750) = 0;
        G<int>(0x06041754) = 0;
        return;
      }
    }
  }
  G<uint>(0x06046e90) = hook;
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d01e8)}(param_1, 0x1999);
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x1c));
  CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x18));
  CodeRef{G<uint>(0x060d00f0)}(G<uint>(param_1 + 0x20));
  CodeRef{G<uint>(0x06046e90)}(G<uint>(piece + 0x80), G<ushort>(0x0604176c + (uint)G<uchar>(param_1 + 0x4c) * 4));
  CodeRef{G<uint>(0x060d00cc)}();  // tail call on the SH-2
}

// 0x06037924: draw a small gauge quad under the object (four vertices of three words, width from the projected word
// at +0x0c of the transform record, fill colour from its top halfword capped at 31) in two passes through 0x060d004c
void f_06037924(int param_1)
{
  if ((G<uint>(param_1 + 0x54) & 0x80808080) == 0x80808080) {
    return;
  }
  SatStack frame;
  Ptr<int> poly = frame.alloc<int>(12);  // four vertices: x, y, z
  Ptr<int> rec = frame.alloc<int>(12);   // filled by 0x060d00d4
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d01e8)}(param_1, 0x1999);
  CodeRef{G<uint>(0x060d00d4)}(rec);
  if (0 < rec[11]) {
    int k = -(rec[3] * 4);
    poly[0] = k;
    poly[1] = (int)0xffd40000;
    poly[3] = k + (int)0xfff80000;
    poly[4] = (int)0xffdc0000;
    poly[6] = k + 0x80000;
    poly[7] = (int)0xffdc0000;
    poly[9] = k;
    poly[10] = (int)0xffd40000;
    for (int v = 0; v < 4; v++) {
      poly[v * 3 + 2] = 0x10000;
    }
    CodeRef{G<uint>(0x060d004c)}(poly, 0, 0xffff);
    poly[1] = poly[1] + 0x10000;
    poly[10] = poly[10] + 0x10000;
    poly[3] = poly[3] + 0x20000;
    poly[4] = poly[4] - 0x10000;
    poly[6] = poly[6] - 0x20000;
    poly[7] = poly[7] - 0x10000;
    int level = (int)(short)((uint)rec[11] >> 16);
    if (0x1f < level) {
      level = 0x1f;
    }
    CodeRef{G<uint>(0x060d004c)}(poly, 0, 0x801f + level * 0x20);
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06037a70: fill the 0x80-byte record of slot param_1 at 0x06006410 (fields from the slot's object (0xf8 bytes at
// 0x06006848) at +0xb8, +0xbc, +0x8c/+0x88 (by its type byte 12) and +0x9c, 16.16 products with 0x43ecae, 0xe666
// and 0xeff0, and the callback 0x060d01e4's result), then tail-call 0x0602d608 (slot param_1) or, when 0x06006948 is 0, 0x0602bebe
undefined4 f_06037a70(int param_1)
{
  const int obj = G<int>(0x06006848) + param_1 * 0xf8;
  const int rec = 0x06006400 + param_1 * 0x80;
  const int slot = param_1 * 4;
  G<uint>(rec + 0x14) = G<uint>(0x060066bc + slot);
  G<uint>(rec + 0x18) = G<uint>(obj + 0xb8);
  G<uint>(rec + 0x1c) = G<uint>(obj + 0xbc);
  const int pieceOffset = G<byte>(obj + 4) == 12 ? 0x8c : 0x88;
  G<int>(rec + 0x24) = (short)(f_06018b08(G<int>(obj + pieceOffset), 0x43ecae) >> 16);
  G<int>(rec + 0x2c) = (short)(f_06018b08(0xe666, G<int>(obj + 0x9c)) >> 16);
  G<uint>(rec + 0x30) = G<uint>(0x060066a0 + slot);
  G<int>(rec + 0x34) = G<int>(0x060066a8) - 1;
  G<int>(rec + 0x20) = (short)(f_06018b08(G<int>(0x06006698) << 16, 0xeff0) >> 16);
  const uint index = G<uint>(0x060066a0 + slot);
  G<uint>(rec + 0x38 + index * 4) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x0600666c + slot));
  if (G<int>(0x06006948) != 0) {
    return f_0602d608(param_1);
  }
  return f_0602bebe();
}

// 0x06037bdc: set up the 0x80-byte slot param_1 of the table at 0x06006410 (state 7 or the word at 0x060066ac + 1,
// the entries from 0x060066a0 / 0x060066a8 / 0x06006698) and store at +0x18 the result of service 0x060d01e4 for the
// current course mode (byte 0x06004e39): by a constant, a course table or the class of car; clears 0x06046ed0/4
void f_06037bdc(int param_1)
{
  const uint slot = 0x06006410 + (uint)param_1 * 0x80;
  G<int>(slot + 0x78) = 0;
  if (G<int>(0x060066ac) == 3) {
    G<int>(slot) = 7;
  } else {
    G<int>(slot) = G<int>(0x060066ac) + 1;
  }
  G<int>(slot + 0x20) = G<int>(0x060066a0 + param_1 * 4);
  G<int>(slot + 0x24) = G<int>(0x060066a8) - 1;
  G<int>(slot + 0x10) = G<int>(0x06006698);
  const uint service = G<uint>(0x060d01e4);
  const uint mode = G<byte>(0x06004e39);
  uint result;
  if (mode == 8) {
    result = CodeRef{service}(0x7fff0000);
  } else if (mode == 2) {
    SatStack frame;
    Ptr<int> a = frame.alloc<int>(1);
    Ptr<int> b = frame.alloc<int>(1);
    Ptr<undefined4> c = frame.alloc<undefined4>(1);
    Ptr<undefined4> d = frame.alloc<undefined4>(1);
    f_0602848a(a, b, c, d);
    const int ia = (short)((short)a[0] * 0xf0);
    const int ib = ((uint)b[0] * 0x30) & 0xff;
    const int ic = (signed char)((int)c[0] * 0x18);
    const int id = (signed char)((int)d[0] * 12);
    result = CodeRef{service}(G<uint>(0x06002478 + ia + ib + ic + id));
  } else if (mode != 7 && mode != 4 && mode != 6) {
    if (mode == 5) {
      const int track = f_06026a42();
      result = CodeRef{service}(G<uint>(0x0600246c + (track - 1) * 4));
    } else {
      int sel;
      if (G<char>(0x06004e5b) == 1) {
        sel = 2;
      } else if (G<int>(0x0600663c) == 3) {
        sel = 1;
      } else {
        sel = 0;
      }
      const int track = f_06026a42();
      result = CodeRef{service}(G<uint>(0x06002400 + track * 4 + sel * 0x20));
    }
  } else {
    const int cls = mode == 7 ? 0 : (mode == 4 ? 1 : 2);
    result = CodeRef{service}(G<uint>(0x06002460 + cls * 4));
  }
  G<uint>(slot + 0x18) = result;
  G<int>(0x06046ed0) = 0;
  G<int>(0x06046ed4) = 0;
}

// 0x06037e08: empty
void f_06037e08()
{
}

// 0x06037e0c: select the table pointer at 0x06046edc by the mode (1 or other)
int f_06037e0c(int param_1)
{
  if (param_1 == 1) {
    G<uint>(0x06046edc) = 0x0001147a;
    return 1;
  }
  G<uint>(0x06046edc) = 0x0000fc36;
  return param_1;
}

// 0x06037e22: load the entry of table 0x0603fdb0 chosen by 0x06026a42 into 0x06046ed8, then select by the byte at 0x06004e5b
void f_06037e22()
{
  int idx = f_06026a42();
  G<uint>(0x06046ed8) = G<uint>(0x0603fdb0 + (uint)idx * 4);
  f_06037e0c((int)G<char>(0x06004e5b));
}

// 0x06037e3c: interpolate in the int table param_1 at 16.16 position param_2 (index in the top halfword)
int f_06037e3c(int param_1, int param_2, undefined4 param_3, undefined4 param_4)
{
  (void)param_3;
  (void)param_4;
  int idx = (int)(short)((uint)param_2 >> 0x10);
  int lo = G<int>(param_1 + idx * 4);
  int hi = G<int>(param_1 + (idx + 1) * 4);
  int step = (int)f_06018b08(hi - lo, param_2 - idx * 0x10000);
  return lo + step;
}

// 0x06037e74: take the smaller of two entries of table 0x0603fdd4 (indices param_1 & 7 and param_1 >> 8 & 7) and
// scale it by the word at 0x06046ed8 (tail call to 0x06018b08)
uint f_06037e74(uint param_1)
{
  int a = G<int>(0x0603fdd4 + (param_1 & 7) * 4);
  int b = G<int>(0x0603fdd4 + (param_1 >> 8 & 7) * 4);
  int lo = (a < b) ? a : b;
  return f_06018b08(lo, G<uint>(0x06046ed8));
}

// 0x06037e9a: tyre forces of the car object param_1 for the front and the rear axle: from each axle's slip (param_1
// +0xd8.. / +0xe8..), load and the drive force (+0xcc) the lateral and longitudinal forces, cut to the grip limit
// (the excess sets the skid level at +0x14 of the record at 0x060471e8 and wears the grip at +0x30 / +0x34), applied
// at the axle point (0x060417ec / 0x060417f8) into the spin and velocity pushes; then 0x0603631c
void f_06037e9a(int param_1)
{
  uint rec = G<uint>(0x060471e8);
  G<int>(rec + 0x14) = 0;
  int rear_wear = 0x1d;
  if (G<int>(0x0600663c) == 3) {
    if (G<int>(0x060066c4) == 0 && G<char>(G<uint>(0x060471e8) + 0x1d) == 1) {
      rear_wear = 0xe;
    }
  }
  else {
    G<int>(G<uint>(0x060471e8) + 0x30) = 0x10000;
    G<int>(G<uint>(0x060471e8) + 0x34) = 0x10000;
  }
  int front_mid = (G<int>(param_1 + 0x64) + G<int>(param_1 + 0x68)) >> 1;
  int rear_mid = (G<int>(param_1 + 0x6c) + G<int>(param_1 + 0x70)) >> 1;
  // the game multiplies 0x6666 by 0 here (0x06018b08 is pure)
  int rear_base = (int)f_06018b08(0x6666, 0) + G<int>(0x06046edc);
  int grip_scale = G<int>(0x06046edc) + (int)f_06018b08(0x6666, 0);
  int wear = G<int>(G<uint>(0x060471e8) + 0x34) - G<int>(G<uint>(0x060471e8) + 0x3c);
  if (wear < 0x6666) {
    wear = 0x6666;
  }
  uint tune = G<uint>(0x060471ec);
  int rear_load = (int)f_06018b08(wear, G<int>(G<uint>(0x060471ec) + 0x24));
  rear_load = (int)f_06018b08(rear_load, G<int>(G<uint>(0x060471ec) + 0x28));
  rear_load = (int)f_06018b08(rear_load, G<int>(0x06046d18) + G<int>(0x06046d1c));
  int front_load = (int)f_06018b08(G<int>(G<uint>(0x060471e8) + 0x30), G<int>(G<uint>(0x060471ec) + 0x20));
  front_load = (int)f_06018b08(front_load, G<int>(G<uint>(0x060471ec) + 0x28));
  front_load = (int)f_06018b08(front_load, G<int>(0x06046d10) + G<int>(0x06046d14));
  uint hook = G<uint>(0x060d0098);
  int k = (int)f_06018b08(G<int>(G<uint>(0x060471ec) + 0x34), f_06037e74(G<uint>(param_1 + 0xc)));
  int front_limit = (int)f_06018b08(CodeRef{hook}(front_load, k), grip_scale);
  hook = G<uint>(0x060d0098);
  k = (int)f_06018b08(G<int>(G<uint>(0x060471ec) + 0x34), f_06037e74(G<uint>(param_1 + 0xc) >> 0x10));
  int rear_limit = (int)f_06018b08(CodeRef{hook}(rear_load, k), grip_scale);
  rear_load = (int)f_06018b08(rear_load, rear_base);
  int split;  // share of the drive force on the rear axle
  if (G<int>(param_1 + 0xcc) < 0) {
    if (rear_load + front_load < 0x11) {
      split = 0x8000;
    }
    else {
      split = f_06018ba8(front_load, rear_load + front_load);
    }
  }
  else {
    split = G<int>(tune + 0x50);
  }

  int longitudinal = 0;
  // One axle: slip at param_1 + slip_off, drive share, load, grip limit; tune offsets for the slip limit and the curve,
  // the wear word in the record and its rate; the record's force block and the matrix for 0x06018d02; the axle point.
  auto axle = [&](int slip_off, int drive_share, int load, int limit, int slip_limit_off, int curve_off, int wear_off,
                  int wear_rate, int force_off, uint basis, uint point, int mid) {
    int x = G<int>(param_1 + slip_off) + G<int>(param_1 + slip_off + 8);
    int y = G<int>(param_1 + slip_off + 4) + G<int>(param_1 + slip_off + 0xc);
    int len = f_06018a84(x, (uint)y);
    int side;
    if (G<int>(G<uint>(0x060471ec) + slip_limit_off) < len) {
      side = f_06018ba8(x, len);
    }
    else {
      side = x * 5;
    }
    longitudinal = (int)f_06018b08(drive_share, G<int>(param_1 + 0xcc));
    uint turn = G<uint>(0x060d0098);
    if (longitudinal < 0) {
      longitudinal = (int)CodeRef{turn}(longitudinal, f_06018b08(y, 0x701d42));
      if (y < 0) {
        longitudinal = -longitudinal;
      }
    }
    int lateral = -f_06018b70(side, load, G<int>(G<uint>(0x060471ec) + slip_limit_off));
    int total = f_06018a84(lateral, (uint)longitudinal);
    if (limit < total) {
      int cut = f_06018ba8(limit, total);
      int skid = 0x10000 - cut;
      if (G<int>(G<uint>(0x060471e8) + 0x14) < skid) {
        G<int>(G<uint>(0x060471e8) + 0x14) = skid;
      }
      int curve = f_06037e3c(G<int>(G<uint>(0x060471ec) + curve_off), (int)f_06018b08(skid, 0x640000), 0, 0);
      int scale = (int)f_06018b08(cut, curve);
      lateral = (int)f_06018b08(lateral, scale);
      longitudinal = (int)f_06018b08(longitudinal, scale);
      uint grip = G<uint>(0x060471e8) + wear_off;
      int left = G<int>(grip) - rate::half((int)f_06018b08(skid, wear_rate));  // (wear a tick, game/rate.h)
      G<int>(grip) = left < 0x9999 ? 0x9999 : left;
    }
    uint r = G<uint>(0x060471e8);
    G<int>(0x060cdc80) = G<int>(r + force_off) + G<int>(r + force_off + 0xc);
    G<int>(0x060cdc84) = G<int>(r + force_off + 4) + G<int>(r + force_off + 0x10);
    G<int>(0x060cdc88) = G<int>(r + force_off + 8) + G<int>(r + force_off + 0x14);
    G<uint>(0x060cdc80) = f_06018b08(G<int>(0x060cdc80), 0x8000);
    G<uint>(0x060cdc84) = f_06018b08(G<int>(0x060cdc84), 0x8000);
    G<uint>(0x060cdc88) = f_06018b08(G<int>(0x060cdc88), 0x8000);
    CodeRef{G<uint>(0x060d0150)}(0x60, 0x60);
    f_06018d02(P<int>(0x060cdbfc), P<uint>(0x060cdc80), P<uint>(basis));
    f_06018d02(P<int>(0x060cdc08), P<uint>(0x060cdbfc), P<uint>(0x060cdc80));
    G<uint>(0x060cdbb4) = f_06018b08(G<int>(0x060cdbfc), lateral);
    G<uint>(0x060cdbb8) = f_06018b08(G<int>(0x060cdc00), lateral);
    G<uint>(0x060cdbbc) = f_06018b08(G<int>(0x060cdc04), lateral);
    G<uint>(0x060cd830) = f_06018b08(G<int>(0x060cdc08), longitudinal);
    G<uint>(0x060cd834) = f_06018b08(G<int>(0x060cdc0c), longitudinal);
    G<uint>(0x060cd838) = f_06018b08(G<int>(0x060cdc10), longitudinal);
    G<int>(0x060cdbb4) = G<int>(0x060cdbb4) + G<int>(0x060cd830);
    G<int>(0x060cdbb8) = G<int>(0x060cdbb8) + G<int>(0x060cd834);
    G<int>(0x060cdbbc) = G<int>(0x060cdbbc) + G<int>(0x060cd838);
    CodeRef{G<uint>(0x060d0184)}(4, 0x4f);
    G<int>(point + 4) = mid - 0x6666;
    CodeRef{G<uint>(0x060d014c)}(4, 4, point);
    G<int>(0x060cdc5c) = G<int>(0x060cdc5c) - G<int>(0x060cd830);
    G<int>(0x060cdc60) = G<int>(0x060cdc60) - G<int>(0x060cd834);
    G<int>(0x060cdc64) = G<int>(0x060cdc64) - G<int>(0x060cd838);
    G<int>(0x060cdc68) = G<int>(0x060cdc68) + G<int>(0x060cdbb4);
    G<int>(0x060cdc6c) = G<int>(0x060cdc6c) + G<int>(0x060cdbb8);
    G<int>(0x060cdc70) = G<int>(0x060cdc70) + G<int>(0x060cdbbc);
  };
  axle(0xd8, 0x10000 - split, front_load, front_limit, 0x2c, 0x54, 0x30, 0x13, 0x40, 0x060cdb90, 0x060417ec,
       front_mid);
  axle(0xe8, split, rear_load, rear_limit, 0x30, 0x58, 0x34, rear_wear, 0x58, 0x060cdba8, 0x060417f8, rear_mid);
  if (longitudinal < 0x10) {
    longitudinal = G<int>(param_1 + 0xcc);
  }
  f_0603631c((undefined4)longitudinal, G<int>(param_1 + 0xcc));
}

}  // namespace spe::game
