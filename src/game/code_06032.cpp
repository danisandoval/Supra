// Ported from the decompiled main program (docs/porting.md): functions at 0x06032000-0x06032FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06032034: per-field step of the state entered by 0x060320a8: run the path step 0x06031dec on the slot; when
// the file service (0x0602fcc0) is done or the flag 0x06006660 is clear, end the state (handler cleared, flags
// reset, counter 0x06006488 down, the two scale words at +0x30/+0x34 of the table 0x060471e8 set to 1.0, +0x38/
// +0x3c cleared)
// (60 Hz, game/rate.h: run on both passes (0x060277D8), the scene in half steps; the car's own path, not shown, and
// the sound once a tick. The scene starts on an even pass: until then the race is still shown, pit_starting)
void f_06032034(int param_1)
{
  if (!rate::full() && G<int>(0x06046168) == 0) {
    return;
  }
  f_06038666(0);
  f_06026760();
  if (rate::full()) f_06031dec(param_1);
  const int busy = f_0602fcc0();
  if (busy == 0 || G<int>(0x06006660) == 0) {
    f_060254ba(0x1e, 0);
    G<uint>(param_1 + 8) = 0;
    G<int>(0x06006660) = 0;
    G<uint>(0x0600678c) = 1;
    if (G<int>(0x06006488) != 0) {
      G<int>(0x06006488) = G<int>(0x06006488) - 1;
    }
    const uint t = G<uint>(0x060471e8);
    G<uint>(t + 0x30) = 0x10000;
    G<uint>(t + 0x34) = 0x10000;
    G<uint>(t + 0x38) = 0;
    G<uint>(t + 0x3c) = 0;
  }
  if (rate::full()) f_060254ba(0x1b, 0);
}

// The 17 model parts each have three signed positions and three 16-bit turn fractions.
// Sample the original transforms before projection. Angles take the short arc across the wrap.
static uint actor_pose(SatStack& scratch, uint list, int index, int next)
{
  const uint base = G<uint>(list + 8);
  const uint a = base + (index < 0 ? -index : index) * 0xcc;
  if (rate::full() || index == next) return a;
  const uint b = base + (next < 0 ? -next : next) * 0xcc;
  const uint out = scratch.alloc<short>(17 * 6).addr;
  for (uint offset = 0; offset < 0xcc; offset += 2) {
    const int start = G<short>(a + offset);
    const int delta = G<short>(b + offset) - start;
    const int change = offset % 12 < 6 ? delta : (short)delta;
    G<short>(out + offset) = (short)(start + (change >> 1));
  }
  return out;
}

// 0x060320a8: enter a state: set two flags, start the sound/music of the entry's byte, set the handler to
// 0x06032034, run 0x06031db2 and wait for the CD/file service to report 1, then tail-call 0x0603674c
void f_060320a8(int param_1)
{
  G<int>(0x06006660) = 1;
  G<int>(0x0600678c) = 0;
  f_0602fbca((int)G<byte>(G<uint>(G<uint>(param_1 + 0x2c)) + 0x4f));
  G<uint>(param_1 + 8) = 0x06032034;
  f_06031db2(param_1);
  while (f_06025418() != 1) {
    wait_field();
  }
  f_0603674c();
}

// 0x060320e4: look for the first of the four bytes of the word at +0x54 of the table 0x060464cc whose low three
// bits are all set and, if there is one, start a task (0x06027788) with handler 0x060320a8 and the table as +0x2c
void f_060320e4()
{
  uint bits = G<uint>(G<uint>(0x060464cc) + 0x54);
  for (int i = 0; i < 4; i++) {
    if ((bits & 7) == 7) {
      const int task = f_06027788();
      if (task != 0) {
        G<uint>(task + 8) = 0x060320a8;
        G<uint>(task + 0x2c) = 0x060464cc;
      }
      return;
    }
    bits >>= 8;
  }
}

// 0x06032174: draw the 17 pictures of a list (pointer table at param_1): per entry begin (0x060d00c8), set the
// position (0x060d0110, or 0x060d0118 if param_3), draw (0x060d0078, or 0x060d01f8 mirrored; size 0x400), end
// (0x060d00cc); positions are 12-byte entries from param_2
void f_06032174(Ptr<undefined4> param_1, int param_2, int param_3)
{
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  const uint place = param_3 != 0 ? G<uint>(0x060d0118) : G<uint>(0x060d0110);
  const uint list = param_1.addr;
  for (uint p = list; p < list + 0x44; p += 4) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{place}(param_2);
    CodeRef{draw}(G<uint>(G<uint>(p)), 0x400);
    CodeRef{G<uint>(0x060d00cc)}();
    param_2 = param_2 + 0xc;
  }
}

// 0x060321ea: as 0x06032174, always placed by 0x060d0110, the draw's second argument is param_3
void f_060321ea(Ptr<undefined4> param_1, int param_2, undefined4 param_3)
{
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  const uint list = param_1.addr;
  for (uint p = list; p < list + 0x44; p += 4) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d0110)}(param_2);
    CodeRef{draw}(G<uint>(G<uint>(p)), param_3);
    CodeRef{G<uint>(0x060d00cc)}();
    param_2 = param_2 + 0xc;
  }
}

// 0x06032256: draw the picture at 0x060b6088 centred between two points (halfword x/y/z triples param_1 and
// param_2: their mean, x negated and the sign flipped when param_3), position in 8.8 fixed point
void f_06032256(Ptr<short> param_1, Ptr<short> param_2, int param_3)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  int x;
  if (param_3 == 0) {
    x = (int)G<short>(param_2.addr) + (int)G<short>(param_1.addr);
  } else {
    x = -(int)G<short>(param_1.addr) - (int)G<short>(param_2.addr);
  }
  x = x >> 1;
  const int y = 0;
  const int z = ((int)G<short>(param_2.addr + 4) + (int)G<short>(param_1.addr + 4)) >> 1;
  CodeRef{G<uint>(0x060d00c8)}();
  pos[0] = x << 8;
  pos[1] = y << 8;
  pos[2] = z << 8;
  CodeRef{G<uint>(0x060d00e0)}(pos);
  CodeRef{G<uint>(0x060d00e4)}(0x00018000, 0x00018000, 0x00018000);
  CodeRef{draw}(G<uint>(0x060b6088), 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x0603230a: draw entry |param_2| (0xcc bytes each, list at *0x06084000: count, then array at +8) of the picture
// list: a flat quad from its three shorts at +0x24..+0x28 (x scaled by 256; mirrored when param_4), then the
// pictures (0x06032256, 0x06032174); returns param_2 + param_3, or count - 1 when that runs past the count
int f_0603230a(undefined4 param_1, int param_2, int param_3, int param_4)
{
  const uint list = G<uint>(0x06084000);
  const int count = G<int>(list);
  int next = param_2 + param_3;
  if (count <= (next < 0 ? -next : next)) next = count - 1;
  SatStack scratch;
  const uint e = actor_pose(scratch, list, param_2, next);
  CodeRef{G<uint>(0x060d00c8)}();
  int a = (int)G<short>(e + 0x24) * 0x100;
  int b = 0x10000 + a;
  if (param_4 != 0) {
    a = -a;
    b = -b;
  }
  G<int>(0x060cd840) = (int)G<short>(e + 0x26) * 0x100;
  G<int>(0x060cd844) = (int)G<short>(e + 0x28) * 0x100;
  G<int>(0x060cd83c) = a;
  G<int>(0x060cd84c) = (int)G<short>(e + 0x26) * 0x100;
  G<int>(0x060cd850) = (int)G<short>(e + 0x28) * 0x100;
  G<int>(0x060cd848) = b;
  G<int>(0x060cd830) = G<int>(0x060cd83c) - G<int>(0x060cd848);
  G<int>(0x060cd834) = G<int>(0x060cd840) - G<int>(0x060cd84c);
  G<int>(0x060cd838) = G<int>(0x060cd844) - G<int>(0x060cd850);
  CodeRef{G<uint>(0x060d0198)}(5);
  CodeRef{G<uint>(0x060d0100)}(G<int>(0x060cd830), G<int>(0x060cd834), G<int>(0x060cd838));
  CodeRef{G<uint>(0x060d00e0)}(0x0603f2e8);
  CodeRef{G<uint>(0x060d00ec)}(0xfffe6de1u);
  CodeRef{G<uint>(0x060d00cc)}();
  f_06032256(Ptr<short>(e + 0x78), Ptr<short>(e + 0x9c), param_4);
  f_06032174(Ptr<undefined4>(param_1), e, param_4);
  return rate::last_field() ? next : param_2;
}

// 0x060324bc: as 0x0603230a for the list at *0x06084004, with a second flat quad (the shorts at +0x48..+0x4c) and
// a picture (0x060b60a0, drawn at size 0x400) whose angle comes from |param_2| (0x80..0x8e: a ramp through
// 0x06018b08 and the angle service 0x060d00b0; below 0x80 / from 0x8f the end values, swapped when param_4);
// returns param_2 + param_3, or 0 when that runs past the count
int f_060324bc(undefined4 param_1, int param_2, int param_3, int param_4)
{
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  const uint list = G<uint>(0x06084004);
  const int mag = param_2 < 0 ? -param_2 : param_2;
  uint angle = 0x3243f;
  const int sub = param_3 != 0 ? rate::sub() << 15 : 0;  // (60 Hz: half a step on for the odd pass)
  if (param_4 == 0) {
    if (mag >= 0x80) {
      if (mag >= 0x8f) {
        angle = 0;
      } else {
        const int r = (int)f_06018b08(0x1ace, (param_2 - 0x80) * 0x10000 + sub);
        angle = CodeRef{G<uint>(0x060d00b0)}(0x3243f - r * 2);
      }
    }
  } else {
    if (mag < 0x80) {
      angle = 0;
    } else if (mag < 0x8f) {
      const int r = (int)f_06018b08(0x1ace, (param_2 - 0x80) * 0x20000 + sub * 2);
      angle = CodeRef{G<uint>(0x060d00b0)}(-r);
    }
  }
  const int count = G<int>(list);
  int next = param_2 + param_3;
  if (count <= (next < 0 ? -next : next)) next = count - 1;
  SatStack scratch;
  const uint e = actor_pose(scratch, list, param_2, next);
  CodeRef{G<uint>(0x060d00c8)}();
  int a = (int)G<short>(e + 0x24) * 0x100;
  int b = (int)G<short>(e + 0x48) * 0x100 - 0xa3d;
  if (param_4 != 0) {
    a = -a;
    b = -b;
  }
  G<int>(0x060cd840) = (int)G<short>(e + 0x26) * 0x100;
  G<int>(0x060cd844) = (int)G<short>(e + 0x28) * 0x100;
  G<int>(0x060cd83c) = a;
  G<int>(0x060cd84c) = (int)G<short>(e + 0x4a) * 0x100 + 0x11eb;
  G<int>(0x060cd850) = (int)G<short>(e + 0x4c) * 0x100;
  G<int>(0x060cd848) = b;
  G<int>(0x060cd830) = G<int>(0x060cd83c) - G<int>(0x060cd848);
  G<int>(0x060cd834) = G<int>(0x060cd840) - G<int>(0x060cd84c);
  G<int>(0x060cd838) = G<int>(0x060cd844) - G<int>(0x060cd850);
  CodeRef{G<uint>(0x060d0198)}(5);
  CodeRef{G<uint>(0x060d0100)}(G<int>(0x060cd830), G<int>(0x060cd834), G<int>(0x060cd838));
  CodeRef{G<uint>(0x060d00ec)}(0xfffe6de1u);
  CodeRef{G<uint>(0x060d00e8)}(angle);
  CodeRef{draw}(G<uint>(0x060b60a0), 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
  f_06032256(Ptr<short>(e + 0x78), Ptr<short>(e + 0x9c), param_4);
  f_06032174(Ptr<undefined4>(param_1), e, param_4);
  return rate::last_field() ? next : param_2;
}

// 0x06032714: draw entry |param_2| (0xcc bytes each) of the list at *0x06084008 (count, array at +8): set the quad
// vectors at 0x060cd830.. from its shorts, draw the flat picture (0x060b6094) or, for some angles, the tilted one
// param_4 turned by an angle from |param_2|; then the pictures at +0x78/+0x9c and the list into param_1; returns
// param_2 + param_3, clamped to count - 1 when |param_2 + param_3| reaches the count
int f_06032714(undefined4 param_1, int param_2, int param_3, undefined4 param_4)
{
  int mag = param_2 < 0 ? -param_2 : param_2;
  int angle;
  const int sub = param_3 != 0 ? rate::sub() << 15 : 0;  // (60 Hz: half a step on for the odd pass)
  if (mag < 0xb4) {
    angle = 0;
  }
  else if (mag < 200) {
    angle = (int)f_06018b08(0xa0d, (param_2 - 0xb4) * 0x10000 + sub);
  }
  else if (mag < 0xed) {
    angle = 0x1921f;
  }
  else if (mag <= 0x100) {
    angle = 0x1921f - (int)f_06018b08(0xa0d, (param_2 - 0xed) * 0x10000 + sub);
  }
  else if (0x10f < mag && mag < 0x124) {
    angle = (int)f_06018b08(0x506, (param_2 - 0x110) * 0x10000 + sub);
  }
  else if (0x124 <= mag && mag <= 0x134) {
    angle = 0xc90f - (int)f_06018b08(0x617, (param_2 - 0x124) * 0x10000 + sub);
  }
  else {
    angle = 0;
  }
  int count = G<int>(G<uint>(0x06084008));
  int next = param_2 + param_3;
  if (count <= (next < 0 ? -next : next)) next = count - 1;
  SatStack scratch;
  const uint e = actor_pose(scratch, G<uint>(0x06084008), param_2, next);
  CodeRef{G<uint>(0x060d00c8)}();
  G<int>(0x060cd83c) = G<short>(e + 0x24) * 0x100;
  G<int>(0x060cd840) = G<short>(e + 0x26) * 0x100;
  G<int>(0x060cd844) = G<short>(e + 0x28) * 0x100;
  G<int>(0x060cd848) = G<short>(e + 0x48) * 0x100;
  G<int>(0x060cd84c) = G<short>(e + 0x4a) * 0x100;
  G<int>(0x060cd850) = G<short>(e + 0x4c) * 0x100;
  G<int>(0x060cd830) = G<int>(0x060cd83c) + G<int>(0x060cd848);
  G<int>(0x060cd834) = G<int>(0x060cd840) + G<int>(0x060cd84c);
  G<int>(0x060cd838) = G<int>(0x060cd844) + G<int>(0x060cd850);
  G<uint>(0x060cd854) = f_06018b08(G<int>(0x060cd830), 0x8000);
  G<uint>(0x060cd858) = f_06018b08(G<int>(0x060cd834), 0x8000);
  G<uint>(0x060cd85c) = f_06018b08(G<int>(0x060cd838), 0x8000);
  G<int>(0x060cd830) = G<int>(0x060cd848) - G<int>(0x060cd83c);
  G<int>(0x060cd834) = G<int>(0x060cd84c) - G<int>(0x060cd840);
  G<int>(0x060cd838) = G<int>(0x060cd850) - G<int>(0x060cd844);
  uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  if ((0x85 <= mag && mag < 200) || (0xef <= mag && mag <= 0x142)) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x0603f2f4);
    CodeRef{G<uint>(0x060d0198)}(7);
    CodeRef{G<uint>(0x060d0100)}(G<int>(0x060cd830), G<int>(0x060cd834), G<int>(0x060cd838));
    CodeRef{G<uint>(0x060d00f0)}(angle);
    CodeRef{G<uint>(0x060d00e4)}(0xb333, 0x10000, 0x10000);
    CodeRef{draw}(param_4, 0x200);
    CodeRef{G<uint>(0x060d00cc)}();
  }
  else if (mag < 0x69 || (0x162 < mag && mag < 0x1c3)) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d0198)}(5);
    CodeRef{G<uint>(0x060d0110)}(0x0603f300);
    CodeRef{G<uint>(0x060d00f0)}(0xfffff868u);
    CodeRef{G<uint>(0x060d00ec)}(0xffffc477u);
    CodeRef{G<uint>(0x060d00e8)}(0x288e);
    CodeRef{draw}(G<uint>(0x060b6094), 0x400);
    CodeRef{G<uint>(0x060d00cc)}();
  }
  f_06032256(Ptr<short>(e + 0x78), Ptr<short>(e + 0x9c), 0);
  f_060321ea(Ptr<undefined4>(param_1), e, 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
  return rate::last_field() ? next : param_2;
}

// 0x06032a6e: result of 0x06032714 (the caller's arguments pass through), with +-90 mapped to 0x142 and +-0x181
// to 0x1a9
int f_06032a6e(undefined4 param_1, int param_2, int param_3, undefined4 param_4)
{
  int v = f_06032714(param_1, param_2, param_3, param_4);
  if (!rate::last_field()) return v;
  if ((v < 0 ? -v : v) == 0x5a) {
    v = 0x142;
  } else if ((v < 0 ? -v : v) == 0x181) {
    v = 0x1a9;
  }
  return v;
}

// 0x06032adc: draw one picture: position set from param_1 (0x060d0110) and the entry at param_2 + 4, picture
// pointed to by param_2, size 0x400; ends with 0x060d00cc
void f_06032adc(undefined4 param_1, Ptr<undefined4> param_2)
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d0110)}(param_1);
  CodeRef{G<uint>(0x060d0110)}(param_2.addr + 4);
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0078) : G<uint>(0x060d01f8);
  CodeRef{draw}(G<uint>(G<uint>(param_2.addr)), 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06032b26: draw entry |param_2| (0xcc bytes each) of the list at *0x06084008 (count, array at +8): the
// pictures at +0x24 and +0x48 from the tables at 0x0603f2a8 / 0x0603f2d4 when set, then the pairs (0x06032256,
// 0x060321ea); returns param_2 + param_3, or 0 when that runs past the count
int f_06032b26(undefined4 param_1, int param_2, int param_3)
{
  const uint list = G<uint>(0x06084008);
  const int count = G<int>(list);
  int next = param_2 + param_3;
  if (count <= (next < 0 ? -next : next)) next = 0;
  SatStack scratch;
  const uint e = actor_pose(scratch, list, param_2, next);
  if (G<int>(0x0603f2a8) != 0) {
    f_06032adc(e + 0x24, Ptr<undefined4>(G<uint>(0x0603f2a8)));
  }
  if (G<uint>(0x0603f2d4) != 0) {
    f_06032adc(e + 0x48, Ptr<undefined4>(G<uint>(0x0603f2d4)));
  }
  f_06032256(Ptr<short>(e + 0x78), Ptr<short>(e + 0x9c), 0);
  f_060321ea(Ptr<undefined4>(param_1), e, 0x400);
  return rate::last_field() ? next : param_2;
}

// 0x06032be8: as 0x06032b26 for the list at param_1 without the first two pictures, the destination at param_2;
// returns param_3 + param_4, or count - 1 when that runs past the count
int f_06032be8(Ptr<int> param_1, undefined4 param_2, int param_3, int param_4)
{
  const int count = G<int>(param_1.addr);
  int next = param_3 + param_4;
  if (count <= (next < 0 ? -next : next)) next = count - 1;
  SatStack scratch;
  const uint e = actor_pose(scratch, param_1.addr, param_3, next);
  f_06032256(Ptr<short>(e + 0x78), Ptr<short>(e + 0x9c), 0);
  f_060321ea(Ptr<undefined4>(param_2), e, 0x400);
  return rate::last_field() ? next : param_3;
}

// 0x06032c50: draw entry |param_3| of the list at param_1 (count, array at +8) into param_2 with the size
// param_4 (0x060321ea); returns param_3 + 1, or 0 when that runs past the count
int f_06032c50(Ptr<int> param_1, undefined4 param_2, int param_3, undefined4 param_4)
{
  const int count = G<int>(param_1.addr);
  const uint e = G<uint>(param_1.addr + 8) + (param_3 < 0 ? -param_3 : param_3) * 0xcc;
  f_060321ea(Ptr<undefined4>(param_2), e, param_4);
  param_3 = param_3 + 1;
  if (count <= (param_3 < 0 ? -param_3 : param_3)) {
    param_3 = 0;
  }
  return param_3;
}

// 0x06032ca4: load the file named by table 0x06041594 (entry chosen by the byte at 0x060415a8 + index, index
// clamped to 11) to 0x25f00900 (VDP2 colour RAM)
void f_06032ca4(int param_1)
{
  if (0xb < param_1) {
    param_1 = 0xb;
  }
  if (param_1 >= 0 && param_1 < 0xc) {
    f_060200c0(G<uint>(0x06041594 + (uint)G<byte>(0x060415a8 + param_1) * 4), 0x25f00900);
  }
}

// 0x06032cd2: load the file named at 0x0603f30c to 0x25f008c0 (VDP2 colour RAM)
void f_06032cd2()
{
  f_060200c0(0x0603f30c, 0x25f008c0);
}

// 0x06032cf8: a fixed sequence of service calls (0x060d00c8 ... 0x060d0108 ... 0x060d00cc) that draws a screen
void f_06032cf8()
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0194)}(0x57);
  CodeRef{G<uint>(0x060d0108)}(5);
  CodeRef{G<uint>(0x060d018c)}(0x62, 0x0603f378);
  CodeRef{G<uint>(0x060d00f8)}();
  CodeRef{G<uint>(0x060d0108)}(6);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x59);
  CodeRef{G<uint>(0x060d0194)}(0x57);
  CodeRef{G<uint>(0x060d0108)}(4);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06032d5c: fetch four entries (0x43..0x46) of the 12-byte vector table at 0x060cd800 by 0x060d018c, form sums
// and differences with entries 0x3a..0x3d, copy a few vectors and run 0x060d0184 / 0x060d00ec steps; param_1 goes
// to the first 0x060d00ec call
void f_06032d5c(undefined4 param_1)
{
  CodeRef{G<uint>(0x060d010c)}(4);
  int i = 0;
  uint src = 0x0603f384;
  do {
    CodeRef{G<uint>(0x060d018c)}(i + 0x43, src);
    i = i + 1;
    src = src + 0xc;
  } while (i < 4);
  G<int>(0x060cdc20) = G<int>(0x060cdc14) + G<int>(0x060cdc50);
  G<int>(0x060cdc24) = G<int>(0x060cdc18) + G<int>(0x060cdc54);
  G<int>(0x060cdc28) = G<int>(0x060cdc1c) + G<int>(0x060cdc58);
  G<int>(0x060cdc38) = G<int>(0x060cdc2c) + G<int>(0x060cdc44);
  G<int>(0x060cdc3c) = G<int>(0x060cdc30) + G<int>(0x060cdc48);
  G<int>(0x060cdc40) = G<int>(0x060cdc34) + G<int>(0x060cdc4c);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x5a);
  CodeRef{G<uint>(0x060d0194)}(0x58);
  i = 0;
  src = 0x0603f384;
  do {
    const int a = i + 0x3a;
    CodeRef{G<uint>(0x060d018c)}(a, src);
    const uint dst = (uint)(i + 0x43) * 0xc;
    const uint ref = (uint)a * 0xc;
    i = i + 1;
    G<int>(0x060cd800 + dst) = G<int>(0x060cd800 + ref) - G<int>(0x060cd800 + dst);
    G<int>(0x060cd804 + dst) = G<int>(0x060cd804 + ref) - G<int>(0x060cd804 + dst);
    G<int>(0x060cd808 + dst) = G<int>(0x060cd808 + ref) - G<int>(0x060cd808 + dst);
    src = src + 0xc;
  } while (i < 4);
  CodeRef{G<uint>(0x060d010c)}(5);
  G<uint>(0x060cd830) = G<uint>(0x0603f3b4);
  G<uint>(0x060cd834) = G<uint>(0x0603f3b8);
  G<uint>(0x060cd838) = G<uint>(0x0603f3bc);
  CodeRef{G<uint>(0x060d0184)}(0x4d, 4);
  G<uint>(0x060cdba8) = G<uint>(0x060cdb9c);
  G<uint>(0x060cdbac) = G<uint>(0x060cdba0);
  G<uint>(0x060cdbb0) = G<uint>(0x060cdba4);
  CodeRef{G<uint>(0x060d00ec)}(param_1);
  CodeRef{G<uint>(0x060d0184)}(0x4b, 4);
  CodeRef{G<uint>(0x060d00ec)}(0);
  CodeRef{G<uint>(0x060d0184)}(0x4c, 4);
}

// 0x06032eec: for entries 0x50..0x53: fetch with 0x060d0184, write param_1[i] - 0x6666 into the 12-byte record at
// 0x060415b8 + 12 * i and pass it to 0x060d014c; accumulate the vectors at 0x060cdc5c (minus 0x060cd830's) and
// 0x060cdc68 (plus the entry's vector at 0x060cd800 + 12 * entry)
void f_06032eec(int param_1)
{
  G<int>(0x060cdc5c) = 0;
  G<int>(0x060cdc60) = 0;
  G<int>(0x060cdc64) = 0;
  G<int>(0x060cdc68) = 0;
  G<int>(0x060cdc6c) = 0;
  G<int>(0x060cdc70) = 0;
  CodeRef{G<uint>(0x060d010c)}(6);
  int i = 0;
  uint rec = 0x060415b8;
  do {
    const int entry = i + 0x50;
    CodeRef{G<uint>(0x060d0184)}(4, entry);
    G<int>(rec + 4) = G<int>(param_1 + i * 4) - 0x6666;
    CodeRef{G<uint>(0x060d014c)}(4, 4, rec);
    i = i + 1;
    G<int>(0x060cdc5c) = G<int>(0x060cdc5c) - G<int>(0x060cd830);
    G<int>(0x060cdc60) = G<int>(0x060cdc60) - G<int>(0x060cd834);
    G<int>(0x060cdc64) = G<int>(0x060cdc64) - G<int>(0x060cd838);
    const uint off = (uint)entry * 0xc;
    G<int>(0x060cdc68) = G<int>(0x060cdc68) + G<int>(0x060cd800 + off);
    G<int>(0x060cdc6c) = G<int>(0x060cdc6c) + G<int>(0x060cd804 + off);
    G<int>(0x060cdc70) = G<int>(0x060cdc70) + G<int>(0x060cd808 + off);
    rec = rec + 0xc;
  } while (i < 4);
}

// 0x06032fa6: copy the fields of the object param_1 into the record it points to (*param_1), the four
// differences to the table at 0x060471d8 included
void f_06032fa6(Ptr<undefined4> param_1)
{
  const uint o = param_1.addr;
  const uint d = G<uint>(o);
  const uint t = G<uint>(0x060471d8);
  G<uint>(d + 0x58) = G<uint>(o + 0x90);
  G<uint>(d + 0x00) = G<uint>(o + 0x10);
  G<uint>(d + 0x04) = G<uint>(o + 0x14);
  G<uint>(d + 0x08) = G<uint>(o + 0x18);
  G<uint>(d + 0x0c) = G<uint>(o + 0x1c);
  G<uint>(d + 0x10) = G<uint>(o + 0x20);
  G<uint>(d + 0x14) = G<uint>(o + 0x24);
  G<uint>(d + 0x18) = G<uint>(o + 0x28);
  G<uint>(d + 0x1c) = G<uint>(o + 0x2c);
  G<uint>(d + 0x20) = G<uint>(o + 0x30);
  G<uint>(d + 0x24) = G<uint>(o + 0x74);
  G<uint>(d + 0x28) = G<uint>(o + 0x80);
  G<uint>(d + 0x2c) = G<uint>(o + 0x64);
  G<uint>(d + 0x30) = G<uint>(o + 0x68);
  G<uint>(d + 0x34) = G<uint>(o + 0x6c);
  G<uint>(d + 0x38) = G<uint>(o + 0x70);
  G<int>(d + 0x3c) = G<int>(t + 0) - G<int>(o + 0x14);
  G<int>(d + 0x40) = G<int>(t + 4) - G<int>(o + 0x14);
  G<int>(d + 0x44) = G<int>(t + 8) - G<int>(o + 0x14);
  G<int>(d + 0x48) = G<int>(t + 12) - G<int>(o + 0x14);
  G<uint>(d + 0x4c) = G<uint>(o + 4);
  G<uint>(d + 0x50) = G<uint>(o + 8);
  G<uint>(d + 0x54) = G<uint>(o + 12);
  G<uint>(d + 0x5c) = G<uint>(o + 0x44);
}

}  // namespace spe::game
