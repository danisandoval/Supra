// Ported from the decompiled main program (docs/porting.md): functions at 0x06020000-0x06020FFF, in address order.
#include "game/functions.h"
#include "game/lib.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06020002: set up through the table at 0x06002000 (+0x1ac, +0x80 with the callback at 0x0601fff2), then poll
// until the +0x19c routine reports non-zero, counting runs of the 0x06006bdc flag after the +0x1b0 routine
void f_06020002()
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1ac)}(0, 0x7fffffff);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x80)}(Ptr<code>(0x0601fff2), 0);
  int run = 0;
  while ((int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x19c)}() == 0) {
    G<int>(0x06006bdc) = 0;
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x1b0)}();
    if (G<int>(0x06006bdc) == 1) {
      run = run + 1;
    }
    else {
      run = 0;
    }
    if (10 < run) {
      CodeRef{G<uint>(G<uint>(0x06002000) + 0x204)}(1);
    }
  }
}

// 0x06020078: when the flag at 0x06006be0 is 1 call 0x060256ba, then tail call 0x0601fef8 with the argument
void f_06020078(undefined4 param_1)
{
  if (G<int>(0x06006be0) == 1) {
    f_060256ba();
  }
  f_0601fef8(param_1);
}

// 0x060200c0: open the file named by param_1 through the table at 0x06002000, load it to param_2 (size from the +0x34
// query, rounded to 0x800-byte sectors) and return the +0x58 result word, or -1 when no handle is returned
undefined4 f_060200c0(undefined4 param_1, undefined4 param_2)
{
  SatStack frame;
  Ptr<int> buf = frame.alloc<int>(4);  // [0] size, [1] result, [3] extra out
  if (G<int>(0x06006be0) == 1) {
    f_060256ba();
    f_0601fee4();
  }
  int handle = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0xc)}(param_1);
  if (handle < 0) {
    f_0601fee0();
  }
  handle = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c)}(handle);
  if (handle == 0) {
    return 0xffffffff;
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x34)}(handle, 0, buf);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x70)}(handle, buf[0]);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x68)}(handle, 1);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x48)}(handle, buf[0], param_2, (uint)buf[0] << 11);
  f_0601fe70(handle);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x58)}(handle, buf + 3, buf + 1);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x20)}(handle);
  return (undefined4)buf[1];
}

// 0x0602016e: try the +0x130 routine (-1, 2) until it stops returning -1 (up to 0x30000 times; any result but 0 ends
// the function), then call the +0xa4 routine with 0x40 up to 0x30000 times until it returns non-zero
void f_0602016e()
{
  int tries = 0;
  int countdown = 0x30000;
  do {
    int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x130)}(0xffffffff, 2);
    if (result == 0) break;
    if (result != -1) {
      return;
    }
    tries = tries + 1;
  } while (tries < 0x30000);
  do {
    int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0xa4)}(0x40);
    if (result != 0) {
      return;
    }
    countdown = countdown - 1;
  } while (0 < countdown);
}

// 0x060201d0: send up to 0x914 bytes of the buffer at param_2 (param_3 bytes) through the +0x168 transfer port after the
// 0x2, 0x2200, 0x2200 header words, padded with zeros to 0x246 words; gives up silently when the +0xc4 poll returns -4
void f_060201d0(undefined4 param_1, int param_2, int param_3)
{
  SatStack frame;
  Ptr<uint> idx = frame.alloc<uint>(1);
  int tries = 0;
  do {
    int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x140)}(param_1, 1);
    if (result == 0) break;
    tries = tries + 1;
  } while (tries < 0x30000);
  tries = 0;
  do {
    int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0xc4)}(1);
    if (result == 0) break;
    if (result == -4) {
      return;
    }
    tries = tries + 1;
  } while (tries < 0x30000);
  Ptr<uint> port = Ptr<uint>(CodeRef{G<uint>(G<uint>(0x06002000) + 0x168)}());
  *port = 2;
  *port = 0x2200;
  *port = 0x2200;
  if (param_3 > 0x914) {
    param_3 = 0x914;
  }
  int words = (int)((uint)param_3 / 4);
  Ptr<uint> src = Ptr<uint>(param_2);
  for (idx[0] = 0; (int)idx[0] < words; idx[0] = idx[0] + 1) {
    *port = src[idx[0]];
  }
  for (; idx[0] < 0x246; idx[0] = idx[0] + 1) {
    *port = 0;
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0xc8)}(idx);
}

// 0x06020296: send param_3 bytes at param_2 to param_1 in 0x914-byte blocks with 0x060201d0; returns param_1
undefined4 f_06020296(undefined4 param_1, int param_2, int param_3)
{
  int done = 0;
  if (0 < param_3) {
    do {
      f_060201d0(param_1, param_2, 0x914);
      done = done + 0x914;
      param_2 = param_2 + 0x914;
    } while (done < param_3);
  }
  return param_1;
}

// 0x060202f0: read block param_2 of the source param_1 (when it is below the count the +0x118 routine reports) into
// the buffer at param_3 (param_4 bytes, at most 0x914) from the +0x168 transfer port; returns the count
int f_060202f0(undefined4 param_1, int param_2, int param_3, int param_4)
{
  SatStack frame;
  Ptr<int> buf = frame.alloc<int>(3);  // [0] word index, [1] count
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x118)}(param_1, buf + 1);
  if (param_2 < buf[1]) {
    int tries = 0;
    do {
      int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x134)}(param_1, param_2, 1);
      if (result == 0) break;
      tries = tries + 1;
    } while (tries < 0x30000);
    tries = 0;
    do {
      int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0xc4)}(0);
      if (result == 0) break;
      tries = tries + 1;
    } while (tries < 0x30000);
    if (param_4 > 0x914) {
      param_4 = 0x914;
    }
    Ptr<uint> port = Ptr<uint>(CodeRef{G<uint>(G<uint>(0x06002000) + 0x168)}());
    int words = (int)((uint)param_4 / 4);
    Ptr<uint> dest = Ptr<uint>(param_3);
    for (buf[0] = 0; buf[0] < words; buf[0] = buf[0] + 1) {
      dest[buf[0]] = *port;
    }
    CodeRef{G<uint>(G<uint>(0x06002000) + 0xc8)}(buf);
  }
  return buf[1];
}

// 0x060203b4: when param_2 is positive, call the +0x138 routine (param_1, 0, param_2) until it returns 0 (up to
// 0x30000 times), then call the +0xa4 routine with 0x80 up to 0x30000 times until it returns non-zero
void f_060203b4(undefined4 param_1, int param_2)
{
  if (0 < param_2) {
    int countdown = 0x30000;
    int tries = 0;
    do {
      int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x138)}(param_1, 0, param_2);
      if (result == 0) break;
      tries = tries + 1;
    } while (tries < 0x30000);
    do {
      int result = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0xa4)}(0x80);
      if (result != 0) {
        return;
      }
      countdown = countdown - 1;
    } while (0 < countdown);
  }
}

// 0x0602042e: read param_3 bytes of the source param_1 into param_2 in 0x914-byte blocks with 0x060202f0, then finish
// with 0x060203b4 for the count the +0x118 routine reports
void f_0602042e(undefined4 param_1, int param_2, int param_3)
{
  SatStack frame;
  Ptr<int> count = frame.alloc<int>(2);
  int offset = 0;
  int block = 0;
  if (0 < param_3) {
    do {
      f_060202f0(param_1, block, param_2 + offset, 0x914);
      offset = offset + 0x914;
      block = block + 1;
    } while (offset < param_3);
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x118)}(param_1, count);
  f_060203b4(param_1, count[0]);
}

// 0x06020486: send table entry 0x21 with the argument, then wait for the status to read 1 and poll the
// 0x0602541e result (the driver's effect level, sound RAM 0x407A) until it is zero.
// Host side (game logic unchanged): on the Saturn the driver's fade runs while the SH-2 spins here; the port's spin
// passes no sound time, so a field (sound included) passes each time the level is not yet 0, as Hornet's 0x060192E8.
// The time-out (10 s) only keeps a driver that never fades from hanging the game.
void f_06020486(undefined4 param_1)
{
  f_060254ba(0x21, param_1);
  constexpr int kTimeoutFields = 600;
  for (int fields = 0;; ++fields) {
    while (f_06025418() != 1) {
    }
    if (f_0602541e() == 0 || fields == kTimeoutFields) return;
    wait_field();
  }
}

// 0x060204ba: copy param_3 (24 bits) * 64 words from param_2 to param_1
void f_060204ba(Ptr<undefined4> param_1, Ptr<undefined4> param_2, uint param_3)
{
  uint count = (param_3 & 0xffffff) << 6;
  if ((param_3 & 0xffffff) != 0) {
    uint i = 0;
    do {
      i = i + 1;
      *param_1 = *param_2;
      param_2 = param_2 + 1;
      param_1 = param_1 + 1;
    } while (i < count);
  }
}

// 0x060204f0: load the two screen files (0x0603da54 to 0x200000, 0x0603da60 to 0x27a000) around the state set-up:
// sets the flag at 0x06006be0 and fades through the 0x06025464 and 0x0600612c routines for the level byte at 0x06004e42
void f_060204f0()
{
  f_060200c0(0x0603da54, 0x00200000);
  f_060253b6(0x00200000);
  G<undefined4>(0x06006be0) = 1;
  if (G<char>(0x06004e42) == -1) {
    int level = f_06025464(0xff, 0);
    G<char>(0x06004e42) = (char)(f_06018d60(5, level) + 5);
  }
  if (G<char>(0x06004e42) == 0) {
    CodeRef{G<uint>(0x0600612c)}(0xffffff00, 0);
  }
  else {
    f_06025464((G<char>(0x06004e42) - 5) * 5, 0);
  }
  f_060200c0(0x0603da60, 0x0027a000);
}

// 0x0602055e: 1 when 0x060280b2 returns non-zero for 0x2d2000, else 0
undefined4 f_0602055e()
{
  return f_060280b2(0x002d2000) != 0 ? 1 : 0;
}

// 0x060205b4: clear 0x06002400-0x06005fff and the service table at 0x06006000, fill the table with the main program's
// routines (in the game's store order), then set the work pointers at 0x06006848-0x06006c00 and three state words
void f_060205b4()
{
  f_0601932c(P<undefined1>(0x06002400), 0, 0x3c00);
  f_0601932c(P<undefined1>(0x06006000), 0, 0x2000);
  // {offset in the table at 0x06006000, code address}: code addresses, not game data
  static constexpr uint kTable[][2] = {
      {0x000, 0x060266d0}, {0x004, 0x06026760}, {0x008, 0x060265ac}, {0x00c, 0x0602aa54}, {0x010, 0x0602aa74},
      {0x014, 0x0602ac24}, {0x018, 0x0602a49a}, {0x01c, 0x0602a4bc}, {0x020, 0x0602a750}, {0x024, 0x0603ac04},
      {0x028, 0x0603a0f2}, {0x02c, 0x0603a106}, {0x030, 0x0603a140}, {0x034, 0x0603a8cc}, {0x038, 0x0603aa30},
      {0x03c, 0x0603af04}, {0x040, 0x060257b2}, {0x044, 0x060257b8}, {0x048, 0x060257c4}, {0x04c, 0x060257ca},
      {0x050, 0x060257d0}, {0x054, 0x060257d6}, {0x058, 0x060257dc}, {0x05c, 0x060257e2}, {0x060, 0x060257e8},
      {0x064, 0x0603a2c8}, {0x068, 0x060397b2}, {0x06c, 0x06039174}, {0x070, 0x0603ad5c}, {0x074, 0x0601fda6},
      {0x078, 0x060254fe}, {0x07c, 0x0601fdc8}, {0x080, 0x060254ba}, {0x084, 0x060256ba}, {0x088, 0x0602765a},
      {0x08c, 0x060277d8}, {0x090, 0x060369da}, {0x094, 0x06037570}, {0x098, 0x06026a84}, {0x09c, 0x06026b4e},
      {0x0a0, 0x060269d0}, {0x0a4, 0x06024198}, {0x0a8, 0x0602446c}, {0x0ac, 0x060241fe}, {0x0b0, 0x0602427a},
      {0x0b4, 0x06024328}, {0x0b8, 0x060265ca}, {0x0bc, 0x060252a4}, {0x0c0, 0x06024c18}, {0x0c4, 0x06024f74},
      {0x0c8, 0x06024eae}, {0x0cc, 0x06035bdc}, {0x0d0, 0x06035a60}, {0x0d8, 0x0603ba90}, {0x0dc, 0x0602b77e},
      {0x0e0, 0x06022f70}, {0x0e4, 0x0602ac4c}, {0x0e8, 0x0601bb84}, {0x0ec, 0x060200c0}, {0x0f0, 0x0603a95e},
      {0x0f4, 0x06020486}, {0x0f8, 0x06020078}, {0x0fc, 0x06028fea}, {0x100, 0x060291ec}, {0x104, 0x06029684},
      {0x16c, 0x060297aa}, {0x108, 0x06039f40}, {0x10c, 0x06022492}, {0x110, 0x060257be}, {0x114, 0x0603b960},
      {0x118, 0x06026828}, {0x11c, 0x0602a544}, {0x120, 0x06029c40}, {0x124, 0x06029bd4}, {0x138, 0x06029b34},
      {0x128, 0x06022c78}, {0x13c, 0x0602bdf8}, {0x140, 0x06038b26}, {0x144, 0x0601fef8}, {0x148, 0x060256de},
      {0x14c, 0x0602a7e4}, {0x168, 0x0602055e}, {0x170, 0x0601b25c}, {0x174, 0x0602b00c}, {0x12c, 0x06025464},
      {0x130, 0x06025776}, {0x134, 0x0602578e}, {0x160, 0x06025412}, {0x164, 0x060336a4},
  };
  for (const auto& e : kTable) {
    G<uint>(0x06006000 + e[0]) = e[1];
  }
  G<uint>(0x06006848) = 0x060464cc;
  G<uint>(0x06006850) = 0x060472a8;
  G<uint>(0x06006854) = 0x06041854;
  G<uint>(0x06006c00) = 0x060461cc;
  G<int>(0x06006408) = 1;
  G<int>(0x06006be0) = 0;
  G<sbyte>(0x06006bea) = -1;
}

// 0x0602097e: check the backup memory (0x06029024 on the work area at 0x06002400; result 2 also calls the BIOS routine
// at 0x0600026c), load the saved settings when present (0x06029276, 0x060200c0 of the name at 0x0603da6c), set up the
// save state and look the game's save file up (0x06029b34), reporting a missing or bad one (0x060297aa)
void f_0602097e()
{
  int r = (int)f_06029024(0x00200000, 0x00210000, 0x06002400);
  G<char>(0x06042638) = 1;
  if (r != 0) {
    if (r == 2) {
      f_060297aa(1);
      CodeRef{G<uint>(0x0600026c)}();
    }
    else {
      f_060297aa(0);
    }
    G<char>(0x06042638) = 0;
  }
  if (G<char>(0x06042638) != 0 && f_06029276(0x06002400) != 0) {
    f_06029680();
    f_060200c0(0x0603da6c, 0x06002400);
    G<sbyte>(0x06004e42) = -1;
  }
  f_060293cc();
  f_060299de();
  G<char>(0x06004e39) = 0;
  G<char>(0x06004e3a) = 0;
  f_0602a49a(0);
  G<int>(0x0600694c) = f_06029b34(1, 0x0604a000);
  if (G<int>(0x0600694c) == -4) {
    f_060297aa(1);
  }
  else if (G<int>(0x0600694c) == -2 && G<sbyte>(0x06004e17) >= 2) {
    f_060297aa(7);
  }
}

// 0x06020aa0: run the program loaded from param_1 at 0x060d0000: register the handler triple (0x0601fd6c, 0x0601fdac,
// 0x0601fd5c) through the +0x1c8 routine around it, then tail call 0x0601fd04
void f_06020aa0(undefined4 param_1)
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c8)}(0, 0);
  f_060200c0(param_1, 0x060d0000);
  CodeRef{G<uint>(0x060d0000)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c8)}(0x0601fd6c, 0x0601fdac, 0x0601fd5c);
  f_0601fd04();
}

// 0x06020ade: boot-time set-up: file system, the 0x0603da78 program, the two screen files, then the +0x1cc buffer's
// bytes 0 and 8 set to 0xf0, the +0x1c4 routine with 2 and the flag at 0x06042634 cleared
void f_06020ade()
{
  f_060205b4();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x18)}();
  f_0602016e();
  f_0602a2c4();
  f_06020aa0(0x0603da78);
  f_0602097e();
  f_060204f0();
  Ptr<undefined1> buf = Ptr<undefined1>(CodeRef{G<uint>(G<uint>(0x06002000) + 0x1cc)}());
  buf[0] = 0xf0;
  buf[8] = 0xf0;
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  G<undefined4>(0x06042634) = 0;
}

// 0x06020b32: reset the screen state: clear the 0x06026a28/0x060256ba state, send table entry 0x20 with the byte
// at 0x06004e42, and zero or set the state words
void f_06020b32()
{
  f_06026a28();
  f_060256ba();
  f_060254ba(0x20, (int)G<char>(0x06004e42));
  G<undefined4>(0x06006b58) = 0;
  G<undefined4>(0x06042630) = 0;
  G<undefined4>(0x06006bd8) = 0;
  G<undefined4>(0x0600615c) = 0;
  G<undefined4>(0x06006b88) = 1;
  G<undefined4>(0x06006ba8) = 0;
  G<undefined1>(0x06006bfa) = 0;
}

// 0x06020b70: clear the 44-byte pad record of slot param_1 (record base 0x060425d8, index wrapped to a signed byte)
// and set its first three bytes to 0x80, 0x30, 0x30
void f_06020b70(int param_1)
{
  int offset = (signed char)(param_1 * 44);
  Ptr<undefined1> rec = P<undefined1>(0x060425d8) + offset;
  f_0601932c(rec, 0, 0x2c);
  rec[0] = 0x80;
  rec[1] = 0x30;
  rec[2] = 0x30;
}

// 0x06020bf4: clear the pad state words and the 0x50-byte block at 0x06006728, then reset both pad records
void f_06020bf4()
{
  G<undefined4>(0x06006200) = 0;
  G<undefined4>(0x06006204) = 0;
  G<undefined1>(0x06006208) = 0;
  G<undefined1>(0x0600620a) = 0xff;
  G<undefined4>(0x06006840) = 2;
  f_0601932c(P<undefined1>(0x06006728), 0, 0x50);
  f_06037e08();
  f_06025708();
  f_060266d0();
  f_06020b70(0);
  f_06020b70(1);
}

// The control ramps (0x06020c3c, 0x06020cb8, the steering of 0x06020dda) as one tick's step of a byte: `step(v, cls)`
// gives the byte after the tick's step from v under input class cls (0: none, 1 and 2: the two presses or
// directions), exactly as the game computes it.
using RampStep = uint (*)(uint v, int cls);

// One tick's ramp step of control `ctl` (0 steering, 1 and 2 the button bytes) of slot `slot`'s record byte at `at`.
// At 30 (and wherever the pads are not read every step) the step is taken as the game takes it. While the pads are
// read every step (game/rate.h pads_split; Stratos D0007 point 4) each tick owes one step per control, its band
// chosen from the byte at the tick's start: the even pass pays it whole for the input it sees (so the byte is the one
// 30 has on the same field); the odd pass pays nothing more unless the input's class changed, and then the tick's
// step becomes the new input's, taken from the tick's start at once (a press first seen on the odd field acts a field
// before it would at 30). The odd pass leaves the byte alone if something else wrote it after the even pass.
static void pay_ramp(uint at, int slot, int ctl, int cls, RampStep step)
{
  const uint cur = G<byte>(at);
  if (!(rate::pads_split && rate::halves())) {
    G<byte>(at) = (byte)step(cur, cls);
    return;
  }
  OwedRamp& o = odd_pad_tick().owed[slot & 1][ctl];
  if (rate::full()) {
    o.start = (std::uint8_t)cur;
    o.cls = (std::int8_t)cls;
    o.paid = (std::uint8_t)step(cur, cls);
    o.open = true;
    G<byte>(at) = o.paid;
    return;
  }
  if (o.open && cls != o.cls && cur == o.paid) {
    o.cls = (std::int8_t)cls;
    o.paid = (std::uint8_t)step(o.start, cls);
    G<byte>(at) = o.paid;
  }
  o.open = false;
}

// The input class of a button ramp: 2 when param_4's buttons are held, else 1 when param_3's, else 0.
static int button_class(ushort pressed, ushort on3, ushort on4)
{
  return (pressed & on4) != 0 ? 2 : (on3 & pressed) != 0 ? 1 : 0;
}

// 0x06020c3c's step: +12 (to 0x60) under class 2, +24 (to 0xc0) under class 1, otherwise decay by 0x30 toward 0x30
static uint ramp_c3c(uint v, int cls)
{
  if (cls == 2) {
    return v < 0x60 ? (byte)(v + 0x0c) : 0x60;
  }
  if (cls == 1) {
    return v < 0xc0 ? (byte)(v + 0x18) : v;
  }
  if (0x30 < v) {
    v = (byte)(v - 0x30);
  }
  return v < 0x30 ? 0x30 : v;
}

// 0x06020cb8's step: +24 (to 0x60) under class 2, +48 (to 0xc0) under class 1, otherwise decay by 0x20 toward 0x30
static uint ramp_cb8(uint v, int cls)
{
  if (cls == 2) {
    return v < 0x60 ? (byte)(v + 0x18) : 0x60;
  }
  if (cls == 1) {
    return v < 0xc0 ? (byte)(v + 0x30) : v;
  }
  if (0x30 < v) {
    v = (byte)(v - 0x20);
  }
  return v < 0x30 ? 0x30 : v;
}

// 0x06020c3c: ramp the second byte of slot param_2's record: +12 (to 0x60) when param_4 matches the mask,
// +24 (to 0xc0) when param_3 matches, otherwise decay by 0x30 toward 0x30 (a tick's step, pay_ramp)
void f_06020c3c(ushort param_1, char param_2, ushort param_3, ushort param_4)
{
  const uint rec = 0x060425d8 + (int)(signed char)(param_2 * 44);
  pay_ramp(rec + 1, param_2, 1, button_class(param_1, param_3, param_4), ramp_c3c);
}

// 0x06020cb8: as 0x06020c3c for the third byte of the record, with steps +24 / +48 and decay 0x20
void f_06020cb8(ushort param_1, char param_2, ushort param_3, ushort param_4)
{
  const uint rec = 0x060425d8 + (int)(signed char)(param_2 * 44);
  pay_ramp(rec + 2, param_2, 2, button_class(param_1, param_3, param_4), ramp_cb8);
}

// 0x06020d52: when the mask matches and the counter at 0x06006228 is below 11, set bits 8 and 9 of the flags word
// (offset 12) of slot param_2's record
void f_06020d52(ushort param_1, char param_2, ushort param_3)
{
  if ((param_3 & param_1) != 0 && G<int>(0x06006228) < 0xb) {
    Ptr<uint> flags = as<Ptr<uint>>(P<undefined1>(0x060425e4) + (int)(signed char)(param_2 * 44));
    *flags = *flags | 0x100;
    *flags = *flags | 0x200;
  }
}

// 0x06020d84: set flag bit 12 of slot param_2's record when param_3 matches param_1, bit 13 when param_4 matches
void f_06020d84(ushort param_1, char param_2, ushort param_3, ushort param_4)
{
  Ptr<uint> flags = as<Ptr<uint>>(P<undefined1>(0x060425e4) + (int)(signed char)(param_2 * 44));
  if ((param_1 & param_3) != 0) {
    *flags = *flags | 0x1000;
  }
  if ((param_4 & param_1) != 0) {
    *flags = *flags | 0x2000;
  }
}

// 0x06020dbc (tail shared by the two stick handlers, no Ghidra function): set flag bit 4 of slot param_2's record
// when bit 11 of the pressed mask param_1 is set
static void set_slot_start_flag(uint pressed, int slot)
{
  if ((pressed & 0x800) != 0) {
    uint flags = 0x060425e4 + (int)(signed char)(slot * 44);
    G<uint>(flags) = G<uint>(flags) | 0x10;
  }
}

// 0x06020dda's steering step: class 1 (0x8000) speeds the byte up by 0x14 below 0x80, 4 below 0x90, else 3; class 2
// (0x4000) slows it by 0x14 above 0x80, 4 above 0x70, else 3; class 0 eases it back to 0x80 by 12; then 0x30..0xd0
static uint steer_step(uint v, int cls)
{
  if (cls == 1) {
    v = (byte)(v + (v < 0x80 ? 0x14 : v < 0x90 ? 4 : 3));
  }
  else if (cls == 2) {
    v = (byte)(v - (v > 0x80 ? 0x14 : v > 0x70 ? 4 : 3));
  }
  else if (v > 0x80) {
    v = (byte)(v - 12);
    if (v < 0x80) {
      v = 0x80;
    }
  }
  else if (v < 0x80) {
    v = (byte)(v + 12);
    if (v > 0x80) {
      v = 0x80;
    }
  }
  return v < 0x30 ? 0x30 : v > 0xd0 ? 0xd0 : v;
}

// 0x06020dda: digital pad into the slot's analog record: steer byte of the record moves by the d-pad bits (0x8000
// speeds it up with steps 0x14/4/3, 0x4000 slows it with 0x14/4/3, neither eases it back to 0x80 by 12), clamped to
// 0x30..0xd0, then the button ramps (0x06020c3c, 0x06020cb8, 0x06020d52, 0x06020d84) from the table at param_2
void f_06020dda(int param_1, Ptr<short> param_2, int param_3)
{
  uint pressed = ~(uint)(int)G<short>(param_1 + param_3 * 8 + 2);
  uint bits = pressed & 0xffff;
  uint rec = 0x060425d8 + (int)(signed char)(param_3 * 44);
  uint flags = 0x060425e4 + (int)(signed char)(param_3 * 44);
  // (a tick's step of the steering byte, pay_ramp)
  const int cls = (bits & 0x8000) != 0 ? 1 : (bits & 0x4000) != 0 ? 2 : 0;
  pay_ramp(rec, param_3, 0, cls, steer_step);
  if (cls == 1) {
    G<uint>(flags) = G<uint>(flags) | 0x4000;
  }
  else if (cls == 2) {
    G<uint>(flags) = G<uint>(flags) | 0x8000;
  }
  f_06020c3c((ushort)pressed, (char)param_3, (ushort)param_2[0], (ushort)param_2[2]);
  f_06020cb8((ushort)pressed, (char)param_3, (ushort)param_2[1], (ushort)param_2[3]);
  f_06020d52((ushort)pressed, (char)param_3, (ushort)param_2[6]);
  f_06020d84((ushort)pressed, (char)param_3, (ushort)param_2[4], (ushort)param_2[5]);
  set_slot_start_flag(pressed, param_3);
}

// 0x06020f74: analogue stick into the slot's record: the stick byte (entry byte +4 of the slot's 8-byte pad entry)
// inside the dead zone param_3[0] gives 0x80, otherwise it is scaled by 6/5 steps, limited by param_3[1] and to
// 0x30..0xd0, with flag bit 14 (right) or 15 (left); then the button ramps from the table at param_2 + 0x10
void f_06020f74(int param_1, int param_2, Ptr<byte> param_3, int param_4)
{
  uint entry = param_1 + param_4 * 8;
  uint pressed = ~(uint)(int)G<short>(entry + 2);
  uint stick = G<byte>(entry + 4);
  uint rec = 0x060425d8 + (int)(signed char)(param_4 * 44);
  uint flags = rec + 12;
  uint dead = param_3[0];
  uint limit = param_3[1];
  if ((int)stick < (int)(dead + 0x80) && (int)(0x80 - dead) < (int)stick) {
    G<byte>(rec) = 0x80;
  }
  else if (stick > 0x80) {
    uint x = (byte)(stick - dead - 0x80);
    if (x > 0x69) {
      x = 0x69;
    }
    G<byte>(rec) = (byte)(f_06018d60(5, (int)x) * 6 + 0x80);
    if ((int)(uint)G<byte>(rec) > (int)(limit + 0x80)) {
      G<byte>(rec) = (byte)(limit + 0x80);
    }
    if ((uint)G<byte>(rec) > 0xd0) {
      G<byte>(rec) = 0xd0;
    }
    G<uint>(flags) = G<uint>(flags) | 0x4000;
  }
  else if (stick < 0x80) {
    uint x = (byte)(0x80 - dead - stick);
    if (x > 0x69) {
      x = 0x69;
    }
    G<byte>(rec) = (byte)(0x80 - f_06018d60(5, (int)x) * 6);
    if ((int)(uint)G<byte>(rec) < (int)(0x80 - limit)) {
      G<byte>(rec) = (byte)(0x80 - limit);
    }
    if ((uint)G<byte>(rec) < 0x30) {
      G<byte>(rec) = 0x30;
    }
    G<uint>(flags) = G<uint>(flags) | 0x8000;
  }
  else {
    G<byte>(rec) = 0x80;
  }
  f_06020c3c((ushort)pressed, (char)param_4, G<ushort>(param_2 + 0x10), G<ushort>(param_2 + 0x14));
  f_06020cb8((ushort)pressed, (char)param_4, G<ushort>(param_2 + 0x12), G<ushort>(param_2 + 0x16));
  f_06020d52((ushort)pressed, (char)param_4, G<ushort>(param_2 + 0x1c));
  f_06020d84((ushort)pressed, (char)param_4, G<ushort>(param_2 + 0x18), G<ushort>(param_2 + 0x1a));
  set_slot_start_flag(pressed, param_4);
}

}  // namespace spe::game
