// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606D000-0x0606DFFF, in address order. The front end's state is the handler at 0x06075804 (0x0606CDC8 sets it;
// the entry 0x0606CDCE calls it every pass).
#include "game/attract_drive.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// 1.BIN's hook table at 0x06006000: the routine at +off.
CodeRef hook(uint off)
{
  return CodeRef{G<uint>(0x06006000 + off)};
}

// The service table at *0x06002000: the routine at +off.
CodeRef service(uint off)
{
  return CodeRef{G<uint>(G<uint>(0x06002000) + off)};
}

// The matrix library's table at 0x060D0000: the routine at +off (0xC8 push, 0xCC pop, 0xD0 set identity, 0xD4 store the
// current matrix at r4, 0xE0 translate by the vector at r4, 0xFC translate by r4, r5, r6, ...).
CodeRef matrix(uint off)
{
  return CodeRef{G<uint>(0x060d0000 + off)};
}

// The step count of a scripted shot (0x06075818 to its limit 0x06075820, then the shot's state 0x0607582C = 2): per
// tick, on the even pass only at 60 (game/rate.h; the odd pass redraws the shot half a tick on).
void count_shot_step()
{
  if (!rate::full()) return;
  G<int>(0x06075818) = G<int>(0x06075818) + 1;
  if (G<int>(0x06075820) <= G<int>(0x06075818)) {
    G<int>(0x0607582c) = 2;
  }
}

}  // namespace

// 0x0606d01c (state): the front end's set-up: 0x060757EC cleared, 1.BIN's task lists reset (hook 0x06006088) and the
// 0x06006090 / 0x06006080(0x21, 0x40) hooks; then the first-run screens (0x0606D04A).
void f_0606d01c()
{
  G<int>(0x060757ec) = 0;
  CodeRef{G<uint>(0x06006088)}();
  CodeRef{G<uint>(0x06006090)}();
  CodeRef{G<uint>(0x06006080)}(0x21, 0x40);
  f_0606cdc8(0x0606d04a);
}

// 0x0606d04a (state; from the disassembly): the first-run screens (0x06064694, the screen table by 0x060630BC) until
// they end; then 0x06006648 cleared and the title (0x0606D06C).
void f_0606d04a()
{
  G<int>(0x060757ec) = 1;
  if (f_06064694() != 0) {
    G<int>(0x06006648) = 0;
    f_0606cdc8(0x0606d06c);
  }
}

// 0x0606d06c (state): the title screen's set-up: the pass counters cleared, the front end's mode 0x060757F8 (0..3, else
// reset to 0) picks the set-up 0x0606F010 / F08C / F12C / F1AA, the backdrop 0x06069DC8 is drawn (mode 3: the menu's
// scroll screens and fade, otherwise the plain scroll set-up) and the title's state (0x0606D1CE) is set.
void f_0606d06c()
{
  G<uchar>(0x06004e39) = 0;
  G<int>(0x060066c4) = 0;
  G<int>(0x06006b80) = 0;
  G<int>(0x06006b84) = 0;
  hook(0xe8)(0);
  G<int>(0x06006730) = G<int>(0x060757f8);
  G<int>(0x0600672c) = 2;
  service(0x1a4)(0x06073dfc);
  switch (G<int>(0x060757f8)) {
    case 1:
      f_0606f08c();
      break;
    case 2:
      f_0606f12c();
      break;
    case 3:
      f_0606f1aa();
      break;
    default:
      G<int>(0x060757f8) = 0;
      [[fallthrough]];
    case 0:
      f_0606f010();
      break;
  }
  f_06069dc8(G<int>(0x060757f8));
  if (G<int>(0x060757f8) != 3) {
    hook(0x6c)(0, 0, 3);
  }
  if (G<int>(0x060757f8) == 3) {
    f_0606a0fc(0);
    hook(0x3c)(4, 6);
    hook(0x3c)(0x10, 3);
    hook(0x28)(4);
    hook(0x30)(0, 0, 0);
    hook(0x64)(0x10000, 0x10000);
    hook(0x2c)();
    f_0606989a(4, 0, 0, 0x80, 0x40);
  }
  else {
    hook(0x3c)(4, 5);
  }
  hook(0x20)(8, 1);
  hook(0x20)(4, 0);
  G<int>(0x06006648) = 0x5a;
  f_0606cdc8(0x0606d1ceu);
}

// 0x0606d1ce (state; from the disassembly, no Ghidra function): the title's start: 0x0600672C = 3, 0x060757E8 = 1,
// 0x060757EC cleared, hook 0x3c (0xff00, 4), hook 0x78 with the mode's entry of the table at 0x06073DDC,
// 0x06006648 cleared, then the state 0x0606D218 with 0x06075800 = 0xd2 and 0x06075810 = 2.
void f_0606d1ce()
{
  G<int>(0x0600672c) = 3;
  G<int>(0x060757e8) = 1;
  G<int>(0x060757ec) = 0;
  hook(0x3c)(0xff00, 4);
  hook(0x78)(G<uint>(0x06073ddc + G<uint>(0x060757f8) * 4));
  G<int>(0x06006648) = 0;
  f_0606cdc8(0x0606d218u);
  G<int>(0x06075800) = 0xd2;
  G<int>(0x06075810) = 2;
}

// 0x0606d218: the title's run state. While the counter 0x06006648 runs it falls by one a pass and the body 0x0606D2B4 runs;
// at 0 the screen is set up (hook 0x18(1), hook 0x20(4, mode == 3)) and the state becomes 0x0606d2b4. The body: 0x06075810
// counts down; the fade level 0x060752AA (a short) rises by 24 to 255 (mode 3 only, while
// the counter 0x06075800 is below 10) or falls by 24 to 0 and is set through 0x0603BA90 (service 0xD8, colour offset);
// the mode runs its step (mode 3: 0x0606F224, else 0x0606F6C8); the pulse 0x06075290 % 40 picks the cursor frame
// through 0x06069818; when the step has reached its end state 2 the mode counter 0x060757F8 advances (4 = back to the
// front end's set-up 0x0606D01C, else the next mode's fade-in 0x0606D488).
void f_0606d218()
{
  if (G<int>(0x06006648) == 0 && rate::full()) {
    hook(0x18)(1);
    hook(0x20)(4, G<int>(0x060757f8) == 3);
    f_0606cdc8(0x0606d2b4u);
    return;
  }
  if (rate::full()) G<int>(0x06006648) = G<int>(0x06006648) - 1;  // (per tick at 60, game/rate.h)
  f_0606d2b4();
}

// 0x0606d2b4 (state; from the disassembly, no Ghidra function): the body of 0x0606D218 (which jumps into it; it is also the
// state set when the counter has run out).
// (60 Hz, game/rate.h: the attract runs on both passes; the counters, the cursor, the sounds and the mode's end per
// tick, on the even pass; the fade in half steps.)
void f_0606d2b4()
{
  const bool full = rate::full();
  if (full && 0 < G<int>(0x06075810)) {
    G<int>(0x06075810) = G<int>(0x06075810) - 1;
  }
  if (G<int>(0x06075800) < 10) {
    if (G<int>(0x060757f8) == 3 && G<short>(0x060752aa) < 0xff) {
      G<short>(0x060752aa) = G<short>(0x060752aa) + rate::half(0x18);
      if (G<short>(0x060752aa) >= 0xff) {
        G<short>(0x060752aa) = 0xff;
      }
      f_0603ba90(0, 0x13c, G<short>(0x060752aa), G<short>(0x060752aa), G<short>(0x060752aa));
    }
  }
  else if ((G<int>(0x060757f8) != 3 || G<int>(0x06075810) < 1) && 0 < G<short>(0x060752aa)) {
    G<short>(0x060752aa) = G<short>(0x060752aa) - rate::half(0x18);
    if (G<short>(0x060752aa) < 1) {
      G<short>(0x060752aa) = 0;
    }
    f_0603ba90(0, 0x13c, G<short>(0x060752aa), G<short>(0x060752aa), G<short>(0x060752aa));
  }
  int cursor_mode;
  bool finished;
  int started;
  if (G<int>(0x060757f8) == 3) {
    f_0606f224();
    cursor_mode = 2;
    started = G<int>(0x06075938);
    finished = G<int>(0x0607587c) == 2;
  }
  else {
    f_0606f6c8();
    cursor_mode = 1;
    started = G<int>(0x06075874);
    finished = G<int>(0x0607581c) == 2;
  }
  if (full && started != 0) {
    const int before = G<int>(0x06075800);
    G<int>(0x06075800) = before - 1;
    if (before == 0) {
      hook(0x80)(0x21, 0x18);
    }
  }
  const int phase = f_06063c38(40, G<int>(0x06075290));
  if (full && phase == 0) {
    f_06069818(cursor_mode, 0);
  }
  else if (full && phase == 10) {
    f_06069818(cursor_mode, 1);
  }
  hook(0x8c)();
  if (full && finished && G<int>(0x06006618) == 0) {
    hook(0x74)(0);
    f_06069818(cursor_mode, 0);
    G<int>(0x060630bc) = 0;
    G<int>(0x060757f8) = G<int>(0x060757f8) + 1;
    G<int>(0x0600672c) = 0;
    if (G<int>(0x060757f8) == 4) {
      f_0606cdc8(0x0606d01cu);
      return;
    }
    if (G<int>(0x060757f8) == 2) {
      hook(0x18)(0);
    }
    hook(0x20)(0x20, 0);
    f_0606cdc8(0x0606d488u);
  }
}

// 0x0606d488: the next mode's fade-in: at level 0xFF the screen is set up (hook 0x6c(0, 0, 3), 0x06069234, hook 0x3c(0xff00, 0),
// hook 0x20(8, 0) and (4, 1)); the level 0x060752AA falls by 24 (set through 0x0603BA90) until 0, then the front end's
// set-up 0x0606D01C runs again.
void f_0606d488()
{
  if (G<short>(0x060752aa) == 0xff) {
    hook(0x6c)(0, 0, 3);
    f_06069234();
    hook(0x3c)(0xff00, 0);
    hook(0x20)(8, 0);
    hook(0x20)(4, 1);
  }
  if (0 < G<short>(0x060752aa)) {
    G<short>(0x060752aa) = G<short>(0x060752aa) - 0x18;
    if (G<short>(0x060752aa) < 1) {
      G<short>(0x060752aa) = 0;
    }
    f_0603ba90(0, 0x13c, G<short>(0x060752aa), G<short>(0x060752aa), G<short>(0x060752aa));
    return;
  }
  f_0606cdc8(0x0606d01cu);
}

// 0x0606d502 (state; from the disassembly): nothing (rts), the state of the front end's first-pass path while
// 0x060757E4 counts on.
void f_0606d502() {}

// 0x0606d520: the sound-area sizes: 0x060067A8 0x9D8000 when byte 0x06004E35 is 1, else 0x780000; 0x060067A4 0x900000;
// 0x060067B0 and 0x060067AC cleared.
void f_0606d520()
{
  G<int>(0x060067a8) = G<uchar>(0x06004e35) == 1 ? 0x9d8000 : 0x780000;
  G<int>(0x060067a4) = 0x900000;
  G<int>(0x060067b0) = 0;
  G<int>(0x060067ac) = 0;
}

// 0x0606d54c: the colour offset (1.BIN's 0x0603BA90, bank 0, 0x108) with param_1..3 as the red, green and blue offsets
void f_0606d54c(short param_1, short param_2, short param_3)
{
  f_0603ba90(0, 0x108, (undefined2)param_1, (undefined2)param_2, (undefined2)param_3);
}

// 0x0606d57a: colour offset (0, -128, -128)
void f_0606d57a()
{
  f_0606d54c(0, -128, -128);
}

// 0x0606d582: colour offset (-128, 0, -128)
void f_0606d582()
{
  f_0606d54c(-128, 0, -128);
}

// 0x0606d58a: colour offset (-128, -128, 0)
void f_0606d58a()
{
  f_0606d54c(-128, -128, 0);
}

// 0x0606d592: colour offset (0, 0, 0) unless the halfword at 0x060752AA is set
void f_0606d592()
{
  if (G<short>(0x060752aa) == 0) {
    f_0606d54c(0, 0, 0);
  }
}

// 0x0606d5a6: draws the object record param_1 when hook 0x170 accepts its model (the halfword at +0x58 is 1): its byte at
// +0x4c is copied to +0x53 and the record handed to hook 0x94.
void f_0606d5a6(int param_1)
{
  if (hook(0x170)(G<short>(param_1 + 0x58)) == 1) {
    G<uchar>(param_1 + 0x53) = G<uchar>(param_1 + 0x4c);
    hook(0x94)(param_1);
  }
}

// 0x0606d600: the eight players' objects (0x60 bytes from 0x06075b50) and their slots (0xF8 bytes from 0x06075e50):
// each initialised (hook +0xA0), its byte +0x4C taken from the table at 0x060744E8, its ids set and registered
// (hooks +0xD0, +0xC4); then the mode word 0x0600677C is 2.
void f_0606d600()
{
  G<uint>(0x06006784) = 0x1999;
  G<int>(0x0600678c) = 1;
  G<int>(0x060066ac) = -1;
  hook(0xbc)(9);
  hook(0xc0)();
  for (uint i = 0; (int)i < 8; i++) {
    const uint obj = 0x06075b50 + (uint)(int)(short)((short)i * 0x60);
    const uint slot = 0x06075e50 + (uint)(int)(short)((short)i * 0xf8);
    hook(0xa0)(obj, obj + 0x18, i);
    G<int>(obj + 0x14) = 0;
    G<int>(obj + 0x10) = 0;
    G<int>(obj + 0xc) = 0;
    G<uchar>(obj + 0x4c) = (uchar)G<uint>(0x060744e8 + (i & 3) * 4);
    G<uchar>(obj + 0x50) = (uchar)i;
    G<uchar>(obj + 0x4f) = (uchar)i;
    G<uint>(slot) = obj;
    G<uchar>(slot + 8) = (uchar)i;
    G<uchar>(slot + 7) = (uchar)i;
    hook(0xd0)(slot);
    hook(0xc4)(slot);
  }
  G<int>(0x0600677c) = 2;
}

// 0x0606d6e8: draws the eight objects of 0x06075e50 (0xF8 bytes each) far to near: the depth of each (the third word of its
// position vector, rotated by matrix routine 0xF4) is sorted ascending with the object numbers; the objects with a
// depth >= 0 go to 0x0606D5A6 in that order (the first two with 0x06006778 = 1, the rest with 0), and every object
// is then handed to hook 0xCC.
void f_0606d6e8()
{
  hook(0xc8)();
  SatStack frame;
  const Ptr<int> vec = frame.alloc<int>(3);
  const Ptr<int> depth = frame.alloc<int>(8);
  const Ptr<int> order = frame.alloc<int>(8);
  for (int i = 0; i < 8; i++) {
    f_06063d38(12, vec.addr, G<uint>(0x06075e50 + short(i * 0xf8)));
    matrix(0xf4)(vec.addr, vec.addr);
    depth[i] = vec[2];
    order[i] = i;
  }
  for (int i = 0; i < 7; i++) {
    for (int j = i + 1; j < 8; j++) {
      if (depth[i] > depth[j]) {
        const int d = depth[i];
        depth[i] = depth[j];
        depth[j] = d;
        const int o = order[i];
        order[i] = order[j];
        order[j] = o;
      }
    }
  }
  int drawn = 0;
  for (int k = 0; k < 8; k++) {
    if (depth[k] >= 0) {
      const uint object = G<uint>(0x06075e50 + short(order[k] * 0xf8));
      if (drawn < 2) {
        G<int>(0x06006778) = 1;
        f_0606d5a6(int(object));
        drawn++;
      }
      else {
        G<int>(0x06006778) = 0;
        f_0606d5a6(int(object));
      }
    }
  }
  for (uint object = 0x06075e50; object < 0x06076610; object += 0xf8) {
    hook(0xcc)(object);
  }
}

// 0x0606d85a: the camera matrix for a scripted record param_1 (position x, y, z): the matrix stack pushed and set to
// identity; the heading to the record's position from the camera at 0x0607599C (the angle routine +0x140) turned about
// the third axis by the 16.16 product of its negation and the roll 0x060759B4; the record's offset from the camera
// translated; the camera's negated position translated; the matrix stored at 0x0607596C, the stack popped and the 48
// bytes of that matrix copied to param_2 (the caller passes it on the stack).
void f_0606d85a(Ptr<int> param_1, uint param_2)
{
  SatStack frame;
  const Ptr<int> vec = frame.alloc<int>(3);
  matrix(0xc8)();
  matrix(0xd0)();
  const int dx = param_1[0] - G<int>(0x0607599c);
  const int dy = param_1[1] - G<int>(0x060759a0);
  const int dz = param_1[2] - G<int>(0x060759a4);
  const int angle = (int)matrix(0x140)(dx, dy, dz);
  vec[0] = 0;
  vec[1] = 0;
  vec[2] = (int)f_060638fc(-angle, G<int>(0x060759b4));
  matrix(0xe0)(vec);
  matrix(0xfc)(dx, dy, dz);
  vec[0] = -G<int>(0x0607599c);
  vec[1] = -G<int>(0x060759a0);
  vec[2] = -G<int>(0x060759a4);
  matrix(0xe0)(vec);
  matrix(0xd4)(0x0607596c);
  matrix(0xcc)();
  f_06063d2c(48, param_2, 0x0607596c);
}

// 0x0606d90a: store the four parameters at 0x0607599C, 0x060759A0, 0x060759A4 and 0x060759B4
void f_0606d90a(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  G<undefined4>(0x0607599c) = param_1;
  G<undefined4>(0x060759a0) = param_2;
  G<undefined4>(0x060759a4) = param_3;
  G<undefined4>(0x060759b4) = param_4;
}

// 0x0606d918: one step of a scripted sequence: the record of entry 0x06075824 is fetched into a frame (hook +0xA8),
// the step counter 0x06075818 advanced (state 0x0607582C is 2 once it reaches 0x06075820) and the frame run by
// 0x0606d85a.
void f_0606d918()
{
  SatStack frame;
  const Ptr<int> rec = frame.alloc<int>(24);
  hook(0xa8)(rec, G<uint>(0x06075824));
  attract::aim(G<int>(0x06075824), rec.addr);  // (60 Hz: the driven car as drawn, attract_drive.h)
  count_shot_step();
  f_0606d85a(rec, 0x06075834);
}

// 0x0606d984: start a scripted sequence from entry param_1 of the table at 0x002D000C (0x14 bytes each), as 0x0606DAA8
// but with the records at 0x002D0000 (0x0606D90A gets the record's position plus 0x33333 and the entry's word 3 as is).
void f_0606d984(int param_1)
{
  const int records = G<int>(0x002d0000);
  const uint entry = uint(param_1 * 0x14 + G<int>(0x002d000c));
  G<int>(0x06075824) = G<int>(entry + 0x10);
  G<int>(0x06075818) = G<int>(entry + 4);
  G<int>(0x06075820) = G<int>(entry + 8);
  G<int>(0x06075830) = 1;
  G<int>(0x0607582c) = 1;
  for (int i = 0; i < 5; i++) {
    hook(0xb0)(i, G<int>(0x06075818));
  }
  const uint rec = uint(G<int>(entry) * 0xc + records);
  f_0606d90a(G<uint>(rec), G<int>(rec + 4) + 0x33333, G<uint>(rec + 8), G<uint>(entry + 0xc));
  f_0606d918();
  G<int>(0x06075814) = G<int>(0x06075814) + 1;
}

// 0x0606da0a: as 0x0606D984 with the records at 0x002D0004 and the table at 0x002D0010; the position's offset is 0x3B333.
void f_0606da0a(int param_1)
{
  const int records = G<int>(0x002d0004);
  const uint entry = uint(param_1 * 0x14 + G<int>(0x002d0010));
  G<int>(0x06075824) = G<int>(entry + 0x10);
  G<int>(0x06075818) = G<int>(entry + 4);
  G<int>(0x06075820) = G<int>(entry + 8);
  G<int>(0x06075830) = 1;
  G<int>(0x0607582c) = 1;
  for (int i = 0; i < 5; i++) {
    hook(0xb0)(i, G<int>(0x06075818));
  }
  const uint rec = uint(G<int>(entry) * 0xc + records);
  f_0606d90a(G<uint>(rec), G<int>(rec + 4) + 0x3b333, G<uint>(rec + 8), G<uint>(entry + 0xc));
  f_0606d918();
  G<int>(0x06075814) = G<int>(0x06075814) + 1;
}

// 0x0606daa8: start a scripted sequence from entry param_1 of the table at 0x002D0014 (20 bytes each): the entry's
// words 4, 1 and 2 are stored at 0x06075824, 0x06075818 and 0x06075820, 0x06075830 and 0x0607582C set to 1, the hook
// +0xB0 of 0x06006000 run for 0-4 with the step, the camera (0x0607599C...) set from the entry's record of the table at
// 0x002D0008 (12 bytes each, indexed by its word 0, x offset by 0x33333, roll from its word 3 less 0x1999) and the first
// step run (0x0606D918); the sequence count 0x06075814 is counted.
void f_0606daa8(int param_1)
{
  const int records = G<int>(0x002d0008);
  const uint entry = uint(param_1 * 0x14 + G<int>(0x002d0014));
  G<int>(0x06075824) = G<int>(entry + 0x10);
  G<int>(0x06075818) = G<int>(entry + 4);
  G<int>(0x06075820) = G<int>(entry + 8);
  G<int>(0x06075830) = 1;
  G<int>(0x0607582c) = 1;
  for (int i = 0; i < 5; i++) {
    hook(0xb0)(i, G<int>(0x06075818));
  }
  const uint rec = uint(G<int>(entry) * 0xc + records);
  f_0606d90a(G<uint>(rec), G<int>(rec + 4) + 0x33333, G<uint>(rec + 8), G<int>(entry + 0xc) - 0x1999);
  f_0606d918();
  G<int>(0x06075814) = G<int>(0x06075814) + 1;
}

// 0x0606db30: set the two-record blend: the vectors param_3 and param_4 (12 bytes each, passed on the stack) copied to
// 0x06075A68 and 0x06075A74, the words 0x06075A34 = param_1 (the limit) and 0x06075A30 = param_2.
void f_0606db30(undefined4 param_1, undefined4 param_2, uint param_3, uint param_4)
{
  const uint blend = 0x06075a30;
  f_06063d38(12, blend + 56, param_3);
  f_06063d38(12, blend + 68, param_4);
  G<undefined4>(blend + 4) = param_1;
  G<undefined4>(blend) = param_2;
}

// 0x0606db74: the camera matrix for two scripted records param_1 and param_2 (position 0-2, offset 3-5, the three
// angles 6-8) blended: both records' matrices built (translate, the angles by 0xEC, 0xE8, 0xF0, then the routine +0xF4
// reads the 3 axes into 0x06075A68 and 0x06075A74), the blend step 0x06075A30 (counted up to its limit 0x06075A34)
// as a 16.16 fraction, the offsets and the axes blended, the matrix stored at 0x06075A38, and its 48 bytes copied to
// param_3 (the caller passes it on the stack).
void f_0606db74(Ptr<int> param_1, Ptr<int> param_2, uint param_3)
{
  SatStack frame;
  const Ptr<int> pos = frame.alloc<int>(3);
  const Ptr<int> axes_b = frame.alloc<int>(3);
  const Ptr<int> axes_a = frame.alloc<int>(3);
  matrix(0xc8)();
  matrix(0xd0)();
  pos[0] = param_1[0];
  pos[1] = param_1[1];
  pos[2] = param_1[2];
  matrix(0xe0)(pos);
  matrix(0xec)(param_1[7]);
  matrix(0xe8)(param_1[6]);
  matrix(0xf0)(param_1[8]);
  matrix(0xf4)(0x06075a68, axes_a);
  matrix(0xd0)();
  pos[0] = param_2[0];
  pos[1] = param_2[1];
  pos[2] = param_2[2];
  matrix(0xe0)(pos);
  matrix(0xec)(param_2[7]);
  matrix(0xe8)(param_2[6]);
  matrix(0xf0)(param_2[8]);
  matrix(0xf4)(0x06075a74, axes_b);
  static rate::HalfCount blend_step;  // (60 Hz: counted per tick, read half a tick on by the odd pass)
  const int fraction =
      f_06063988(blend_step.time(G<int>(0x06075a30), G<int>(0x06075a34)), G<int>(0x06075a34) << 16);
  if (rate::full()) {
    G<int>(0x06075a30) = G<int>(0x06075a30) + 1;
    if (G<int>(0x06075a34) < G<int>(0x06075a30)) {
      G<int>(0x06075a30) = G<int>(0x06075a34);
    }
  }
  int offset[3];
  for (int k = 0; k < 3; k++) {
    offset[k] = (int)f_060638fc(fraction, param_1[3 + k] - param_2[3 + k]) - param_1[3 + k];
  }
  matrix(0xd0)();
  matrix(0xfc)(offset[0], offset[1], offset[2]);
  int blend[3];
  for (int k = 0; k < 3; k++) {
    blend[k] = (int)f_060638fc(axes_b[k] - axes_a[k], fraction) + axes_a[k];
  }
  pos[0] = -blend[0];
  pos[1] = -blend[1];
  pos[2] = -blend[2];
  matrix(0xe0)(pos);
  matrix(0xd4)(0x06075a38);
  matrix(0xcc)();
  f_06063d2c(48, param_3, 0x06075a38);
}

// 0x0606dd68: as 0x0606d918 with two records (entries 0x06075824 and 0x06075828) run by 0x0606db74
void f_0606dd68()
{
  SatStack frame;
  const Ptr<int> rec_b = frame.alloc<int>(24);
  const Ptr<int> rec_a = frame.alloc<int>(24);
  hook(0xa8)(rec_b, G<uint>(0x06075824));
  hook(0xa8)(rec_a, G<uint>(0x06075828));
  attract::aim(G<int>(0x06075824), rec_b.addr);  // (60 Hz: the driven cars as drawn, attract_drive.h)
  attract::aim(G<int>(0x06075828), rec_a.addr);
  count_shot_step();
  f_0606db74(rec_b, rec_a, 0x06075834);
}

// 0x0606ddb2: start a scripted two-record sequence from entry param_1 of the table at 0x002D0018 (0x30 bytes each): its
// words 2 and 3 are the entries 0x06075824 and 0x06075828, word 0 the step 0x06075818, word 1 the limit 0x06075820;
// 0x0607582c and 0x06075830 set to 1, hook 0xB0 run for 0-4 with the step, then 0x0606DB30 gets words 4 and 5 and the
// vectors at +24 and +36, and 0x0606DD68 runs the first step; the sequence count 0x06075814 is counted.
void f_0606ddb2(int param_1)
{
  const uint entry = uint(param_1 * 0x30 + G<int>(0x002d0018));
  G<int>(0x06075824) = G<int>(entry + 8);
  G<int>(0x06075828) = G<int>(entry + 12);
  G<int>(0x06075818) = G<int>(entry);
  G<int>(0x06075820) = G<int>(entry + 4);
  G<int>(0x06075830) = 1;
  G<int>(0x0607582c) = 1;
  for (int i = 0; i < 5; i++) {
    hook(0xb0)(i, G<int>(0x06075818));
  }
  f_0606db30(G<uint>(entry + 16), G<uint>(entry + 20), entry + 24, entry + 36);
  f_0606dd68();
  G<int>(0x06075814) = G<int>(0x06075814) + 1;
}

// 0x0606de54: the camera matrix for a record param_1 seen from an orbiting viewpoint: each of the three angles at
// 0x060759B8 + 0x6C, 0x70, 0x74 advanced by its step (+0x60, 0x64, 0x68) through the routine +0xB0 of the matrix table
// (0x060D0000), the viewpoint = the centre (+0x3C, 0x40, 0x44) plus the routines +0xA4, +0xA4, +0xA8 of each angle and
// its radius (+0x54, 0x58, 0x5C); the matrix built (translate by the negated viewpoint, the record's three angles
// negated through 0xF0, 0xE8, 0xEC, translate by the negated record position), stored at 0x060759C4 and its 48 bytes
// copied to param_2 (the caller passes it on the stack).
void f_0606de54(Ptr<int> param_1, uint param_2)
{
  SatStack frame;
  const Ptr<int> neg = frame.alloc<int>(3);
  const Ptr<int> pos = frame.alloc<int>(3);
  const uint base = 0x060759b8;
  // (the angles' steps are per tick: half steps at 60, game/rate.h)
  G<int>(base + 0x6c) = (int)matrix(0xb0)(G<int>(base + 0x6c) + rate::half(G<int>(base + 0x60)));
  G<int>(base + 0x70) = (int)matrix(0xb0)(G<int>(base + 0x70) + rate::half(G<int>(base + 0x64)));
  G<int>(base + 0x74) = (int)matrix(0xb0)(G<int>(base + 0x74) + rate::half(G<int>(base + 0x68)));
  pos[0] = (int)matrix(0xa4)(G<int>(base + 0x6c), G<int>(base + 0x54)) + G<int>(base + 0x3c);
  pos[1] = (int)matrix(0xa4)(G<int>(base + 0x70), G<int>(base + 0x58)) + G<int>(base + 0x40);
  pos[2] = (int)matrix(0xa8)(G<int>(base + 0x74), G<int>(base + 0x5c)) + G<int>(base + 0x44);
  matrix(0xc8)();
  matrix(0xd0)();
  matrix(0xfc)(-pos[0], -pos[1], -pos[2]);
  neg[0] = -pos[0];
  neg[1] = -pos[1];
  neg[2] = -pos[2];
  matrix(0xe0)(neg);
  matrix(0xf0)(-param_1[8]);
  matrix(0xe8)(-param_1[6]);
  matrix(0xec)(-param_1[7]);
  neg[0] = -param_1[0];
  neg[1] = -param_1[1];
  neg[2] = -param_1[2];
  matrix(0xe0)(neg);
  matrix(0xd4)(base + 0xc);
  matrix(0xcc)();
  f_06063d2c(48, param_2, base + 0xc);
}

// 0x0606df8a: as 0x0606d918, run by 0x0606de54
void f_0606df8a()
{
  SatStack frame;
  const Ptr<int> rec = frame.alloc<int>(24);
  hook(0xa8)(rec, G<uint>(0x06075824));
  attract::aim(G<int>(0x06075824), rec.addr);  // (60 Hz: the driven car as drawn, attract_drive.h)
  count_shot_step();
  f_0606de54(rec, 0x06075834);
}

// 0x0606dfc0: the orbiting viewpoint's set-up: 0x060759B8 and 0x060759C0 cleared, 0x060759BC = 1, and four 3-word
// vectors passed on the SH-2 stack (param_1-3 first in memory) copied to 0x060759F4, 0x06075A0C, 0x06075A18 and
// 0x06075A24 (the centre, the radii, the steps and the start angles).
void f_0606dfc0(int param_1, int param_2, int param_3, int param_4, int param_5, int param_6, int param_7,
                int param_8, int param_9, int param_10, int param_11, int param_12)
{
  const uint base = 0x060759b8;
  G<int>(base + 8) = 0;
  G<int>(base) = 0;
  G<int>(base + 4) = 1;
  const int vectors[4][3] = {{param_1, param_2, param_3},
                             {param_4, param_5, param_6},
                             {param_7, param_8, param_9},
                             {param_10, param_11, param_12}};
  const uint dst[4] = {base + 60, base + 84, base + 96, base + 108};
  for (int v = 0; v < 4; v++) {
    for (int k = 0; k < 3; k++) {
      G<int>(dst[v] + uint(k) * 4) = vectors[v][k];
    }
  }
}

}  // namespace spe::game
