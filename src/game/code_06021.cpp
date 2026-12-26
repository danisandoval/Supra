// Ported from the decompiled main program (docs/porting.md): functions at 0x06021000-0x06021FFF, in address order.
// The main loop and scene 0 (D0002).
#include "game/extras.h"
#include "game/functions.h"
#include "game/lib.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06021118: analogue pad for slot param_4 (mode 2): steering byte from the stick (param_1 + slot*8 +4) through the
// dead zone and divide by 4 of the config param_3, edge pushes and limits, the two trigger bytes from +6/+7 when the
// mapped buttons (param_2+0x20/+0x22) carry bit 7/3, else the button ramps; then the other button maps
void f_06021118(int param_1, int param_2, int param_3, int param_4)
{
  int pad = param_1 + param_4 * 8;
  uint pressed = ~(uint)(int)G<short>(pad + 2);
  int map = param_2 + 0x20;
  int stick = G<uchar>(pad + 4);
  int dead = G<uchar>(param_3 + 2);
  if ((short)stick < dead + 0x80 && (short)stick > 0x80 - dead) {
    stick = 0x80;
  }
  int d = (short)stick - 0x80;
  int sign;
  if (d < 0) {
    d = d + G<uchar>(param_3 + 2);
    sign = -1;
  }
  else if (d > 0) {
    d = d - G<uchar>(param_3 + 2);
    sign = 1;
  }
  else {
    sign = 0;
  }
  int q = f_06018d60(4, sign * d);
  int off = (sbyte)(short)(param_4 * 44);
  uint rec = 0x060425d8 + off;
  G<uchar>(rec) = (uchar)(q * sign + 0x80);
  if (G<uchar>(rec) > 0x80) {
    G<uint>(rec + 12) = G<uint>(rec + 12) | 0x4000;
  }
  else if (G<uchar>(rec) < 0x80) {
    G<uint>(rec + 12) = G<uint>(rec + 12) | 0x8000;
  }
  uint last = 0x06006bd4 + param_4 * 2;
  if ((short)stick < 16 && G<short>(last) < 16) {
    G<uchar>(rec) = (uchar)(G<uchar>(rec) - 16);
  }
  if ((short)stick > 0xf0 && G<short>(last) > 0xf0) {
    G<uchar>(rec) = (uchar)(G<uchar>(rec) + 16);
  }
  int range = G<uchar>(param_3 + 3);
  if ((int)G<uchar>(rec) < 0x80 - range) {
    G<uchar>(rec) = (uchar)(0x80 - G<uchar>(param_3 + 3));
  }
  else if ((int)G<uchar>(rec) > G<uchar>(param_3 + 3) + 0x80) {
    G<uchar>(rec) = (uchar)(G<uchar>(param_3 + 3) + 0x80);
  }
  if (G<uchar>(rec) < 0x30) {
    G<uchar>(rec) = 0x30;
  }
  else if (G<uchar>(rec) > 0xd0) {
    G<uchar>(rec) = 0xd0;
  }
  G<short>(last) = (short)stick;
  if ((G<ushort>(map) & 0x88) == 0) {
    f_06020c3c((ushort)pressed, (char)param_4, G<ushort>(map), G<ushort>(map + 4));
  }
  else {
    G<uchar>(rec + 1) = (G<ushort>(map) & 0x80) != 0 ? G<uchar>(pad + 6) : G<uchar>(pad + 7);
    if (G<uchar>(rec + 1) > G<uchar>(param_3 + 5) || G<uchar>(rec + 1) > 0xc0) {
      G<uchar>(rec + 1) = 0xc0;
    }
    else if (G<uchar>(rec + 1) < G<uchar>(param_3 + 4) || G<uchar>(rec + 1) < 0x30) {
      G<uchar>(rec + 1) = 0x30;
    }
  }
  if ((G<ushort>(map + 2) & 0x88) == 0) {
    f_06020cb8((ushort)pressed, (char)param_4, G<ushort>(map + 2), G<ushort>(map + 6));
  }
  else {
    G<uchar>(rec + 2) = (G<ushort>(map + 2) & 8) != 0 ? G<uchar>(pad + 7) : G<uchar>(pad + 6);
    if (G<uchar>(rec + 2) > G<uchar>(param_3 + 7) || G<uchar>(rec + 2) > 0xc0) {
      G<uchar>(rec + 2) = 0xc0;
    }
    else if (G<uchar>(rec + 2) < G<uchar>(param_3 + 6) || G<uchar>(rec + 2) < 0x30) {
      G<uchar>(rec + 2) = 0x30;
    }
  }
  f_06020d52((ushort)pressed, (char)param_4, G<ushort>(map + 0xc));
  f_06020d84((ushort)pressed, (char)param_4, G<ushort>(map + 8), G<ushort>(map + 0xa));
  // tail call 0x06020dbc: the start button sets flag bit 4
  if ((pressed & 0x800) != 0) {
    G<uint>(rec + 12) = G<uint>(rec + 12) | 0x10;
  }
}

// 0x060213b4: send peripheral command 3 (a one-word block) through the +0xd4 routine of the table at 0x06002000
undefined4 f_060213b4()
{
  SatStack frame;
  Ptr<int> block = frame.alloc<int>(2);
  block[0] = 3;
  return CodeRef{G<uint>(G<uint>(0x06002000) + 0xd4)}(block);
}

// 0x060213d4: send peripheral command 3 with its second word 3 and byte 0xff (a 20-byte block) through the +0xd0
// routine of the table at 0x06002000
undefined4 f_060213d4()
{
  SatStack frame;
  Ptr<int> block = frame.alloc<int>(5);
  block[0] = 3;
  block[2] = 3;
  G<uchar>(block.addr + 16) = 0xff;
  return CodeRef{G<uint>(G<uint>(0x06002000) + 0xd0)}(block);
}

// 0x06021400: wait for the sound side (0x06025418 reads 1), send the pause (param_1 1: 0x060213b4) or resume
// (0x060213d4) command, sound request 3, and wait for the sound side again; returns 1
undefined4 f_06021400(int param_1)
{
  if (param_1 == 1) {
    while (f_06025418() != 1) {
    }
    f_060213b4();
    f_060254fe(3);
    while (f_06025418() != 1) {
    }
  }
  else {
    while (f_06025418() != 1) {
    }
    f_060213d4();
    f_060254fe(3);
    while (f_06025418() != 1) {
    }
  }
  return 1;
}

// 0x0602144a: leave the game from the pause menu: stop the sound (0x0602a49a, +0x54 of 0x060d0000) and the +0x1a0
// routine; without 0x06006be4 call +0x204 (1) of the table at 0x06002000, else back to scene 0 (un-pausing the sound
// when paused), restore the colours, clear the pending entry and reset (0x06020b32); returns 0
undefined4 f_0602144a()
{
  f_0602a49a(0);
  // (Host: the round set-up that releases a held standings or map picture is never reached from here. After the
  // display off, which may take the map's hold.)
  sat::machine().round_transition = {};
  CodeRef{G<uint>(0x060d0054)}(0);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a0)}();
  if (G<int>(0x06006be4) == 0) {
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x204)}(1);
    return 0;
  }
  G<int>(0x06006200) = 0;
  G<int>(0x06006204) = 0;
  if (G<char>(0x06006208) == 1) {
    f_060254fe(3);
    f_060254fe(0);
    while (f_06025418() != 1) {
    }
  }
  G<char>(0x06006208) = 0;
  G<sbyte>(0x0600620a) = -1;
  f_0601c9c6();
  f_0601ca44();
  f_06020b32();
  return 0;
}

// 0x060214f0: the pause menu for pad param_1: start pauses (0x06006208, owner 0x0600620a); while paused run the menu
// (0x06034e06, 0x060223c2) for the owner and act on 0x0602eeb8's choice (1 continue, 2 retry, 3 quit); a change of
// the pause flag pauses or resumes the sound (0x06021400). Returns the pause flag, or 1 for the other pad while paused
int f_060214f0(int param_1)
{
  if (G<int>(0x06042630) == 0 && G<char>(0x06006208) == 0) {
    return G<char>(0x06006208);
  }
  char was = G<char>(0x06006208);
  if (was == 0 && (G<ushort>(0x06006614 + param_1 * 2) & 0x800) != 0) {
    G<char>(0x06006208) = 1;
    G<char>(0x0600620a) = (char)param_1;
  }
  if (G<char>(0x06006208) == 1) {
    f_06034e06();
    f_060223c2();
    if (G<char>(0x0600620a) != param_1) {
      return 1;
    }
  }
  int choice = f_0602eeb8(param_1);
  if (choice >= 0) {
    G<char>(0x06006208) = 0;
    G<sbyte>(0x0600620a) = -1;
    if (choice == 1) {
      G<int>(0x06042630) = 0;
      f_06023c9a(0, 0, 1);
      f_06023c9a(1, 0, 1);
      f_0601c9c6();
      if (G<uchar>(0x06004e39) == 2 && G<char>(0x06006be9) != 0 && (G<uint>(0x06006b58) & 0xff) != 2) {
        G<int>(0x06006204) = 6;
      }
      else {
        if (G<uchar>(0x06004e39) == 2 && G<char>(0x06004e61) == 0 && (G<uint>(0x06006b58) & 0xff) == 2) {
          f_0601e694();
        }
        G<int>(0x06006204) = 0;
      }
      G<int>(0x06006b58) = 0;
    }
    else if (choice == 2) {
      f_0602a49a(0);
      f_0601c9c6();
      f_0601aa64();
      G<uint>(0x06006b58) = G<uint>(0x06006b58) & 0xfffffeff;
      if (G<int>(0x06006b58) != 2) {
        G<int>(0x06006b58) = 0;
      }
      f_0601c624();
      G<int>(0x06042630) = 0;
      G<int>(0x06006204) = 4;
    }
    else if (choice == 3) {
      G<int>(0x06042630) = 0;
      if (G<uchar>(0x06004e39) == 2 && G<char>(0x06004e61) == 0 && (G<uint>(0x06006b58) & 0xff) == 2) {
        f_0601e694();
      }
      f_0602144a();
      G<char>(0x06002004) = 1;
      G<int>(0x06006724) = 1;
    }
  }
  if (was != G<char>(0x06006208)) {
    f_06021400(G<char>(0x06006208));
  }
  return G<char>(0x06006208);
}

// 0x060216d4: mirror slot param_1's steering byte about the centre 0x80
void f_060216d4(char param_1)
{
  uint rec = 0x060425d8 + (int)(sbyte)(param_1 * 44);
  G<uchar>(rec) = (uchar)(0x80 - (G<uchar>(rec) - 0x80));
}

// 0x060216f0: read slot param_4's controls by its pad mode (0x06006954: 0 digital, 1 0x06020f74, 2 analogue, else
// none), mirrored when 0x06006b80 is 1, and work out the newly pressed / released flags at +0x14/+0x18
void f_060216f0(undefined4 param_1, undefined4 param_2, undefined4 param_3, int param_4)
{
  uint rec = 0x060425d8 + (int)(sbyte)(short)(param_4 * 44);
  // (pads every step at 60, game/rate.h pads_split: the odd pass reads the controls too but its presses count once a
  // tick, on the even pass, as at 30: the odd pass leaves the even pass's flags at +0x10 and no presses or releases,
  // and the even pass after it takes them as the tick's previous flags)
  const bool split = rate::pads_split && rate::halves();
  OddPadTick& tick = odd_pad_tick();
  const int s = param_4 & 1;
  if (!(split && rate::full() && tick.odd_read[s])) G<uint>(rec + 0x10) = G<uint>(rec + 0xc);
  tick.odd_read[s] = split && !rate::full();
  G<uint>(rec + 0xc) = 0;
  if (G<int>(0x06006b80) == 1) {
    f_060216d4((char)param_4);
  }
  int mode = G<int>(0x06006954 + param_4 * 4);
  if (mode == 0) {
    f_06020dda((int)param_1, P<short>(param_2), param_4);
  }
  else if (mode == 1) {
    f_06020f74((int)param_1, (int)param_2, P<byte>(param_3), param_4);
  }
  else if (mode == 2) {
    f_06021118((int)param_1, (int)param_2, (int)param_3, param_4);
  }
  else {
    f_06020b70(param_4);
  }
  if (G<int>(0x06006b80) == 1) {
    f_060216d4((char)param_4);
  }
  if (tick.odd_read[s]) {
    G<uint>(rec + 0x14) = 0;
    G<uint>(rec + 0x18) = 0;
    return;
  }
  G<uint>(rec + 0x14) = ~G<uint>(rec + 0x10) & G<uint>(rec + 0xc);
  G<uint>(rec + 0x18) = ~G<uint>(rec + 0xc) & G<uint>(rec + 0x10);
}

// 0x060217ac: pad mode of port param_2 from its peripheral id bytes: 0 digital (0x00, 0x02), 1 (0x10, 0x03),
// 2 analogue (0x10, 0x06), -1 none
undefined4 f_060217ac(int param_1, int param_2)
{
  int port = param_1 + param_2 * 8;
  if (G<char>(port) == 0 && G<uchar>(port + 1) == 2) {
    return 0;
  }
  if (G<uchar>(port) != 0x10) {
    return 0xffffffff;
  }
  if (G<uchar>(port + 1) == 3) {
    return 1;
  }
  if (G<uchar>(port + 1) == 6) {
    return 2;
  }
  return 0xffffffff;
}

// 0x060217fa: ghost / record playback input for player param_1 (state 0x06006b58): player 0 replays (0x102) or records
// (0x101) the save file 0x002d2000; player 1 replays 0x002e8a00 in the ghost race; *param_2 is the pad pointer, moved
// to the replayed record (returns 1 when player 1's input was replaced)
undefined4 f_060217fa(int param_1, Ptr<int> param_2, Ptr<undefined4> param_3, undefined4 param_4)
{
  // (this tick's pad sources, for the odd pass at 60 (lib.h OddPadTick): the entry played back, the entry recorded;
  // a recording clears the odd step's entry of each entry it writes, as one made at 30 has none)
  OddPadTick& tick = odd_pad_tick();
  tick.played[param_1 & 1] = 0;
  if (param_1 == 0) {
    tick.recorded = 0;
    if (G<int>(0x06006b58) == 0x102) {
      const uint entry = G<uint>(0x002d2018) + uint(G<int>(0x002d2010)) * 8;
      int r = (int)f_06028192(0x002d2000, *param_2, G<int>(0x06006ba8) == 0 ? 1 : 0).addr;
      *param_2 = r;
      if (r == 0) {
        G<int>(0x06006698) = 0;
        return 0;
      }
      tick.played[0] = entry;
      G<uint>(0x06006954 + param_1 * 4) = f_060217ac(*param_2, param_1);
      *param_3 = (undefined4)f_06028020(0x002d2000, P<int>(param_4));
    }
    else if (G<int>(0x06006b58) == 0x101) {
      const int count = f_060280ba(0x002d2000, (undefined4)*param_2);
      if (count > 0) {
        tick.recorded = G<uint>(0x002d2018) + uint(count - 1) * 8;
        odd_pad_clear(tick.recorded, 8);
      }
    }
    return 0;
  }
  if (G<uchar>(0x06004e39) != 2 || (G<uint>(0x06006b58) & 0x100) == 0 || G<char>(0x06004e62) == 0) {
    return 0;
  }
  const uint entry = G<uint>(0x002e8a18) + uint(G<int>(0x002e8a10)) * 8;
  int r = (int)f_06028192(0x002e8a00, *param_2, 0).addr;
  *param_2 = r;
  if (r == 0) {
    G<int>(0x06006780) = 1;
    return 0;
  }
  tick.played[1] = entry;
  *param_3 = (undefined4)f_06028020(0x002e8a00, P<int>(param_4));
  G<uint>(0x06006954 + param_1 * 4) = f_060217ac(*param_2, 0);
  *param_2 = *param_2 - 8;
  return 1;
}

// 0x06021928: read the pad status through the +0x1d0 routine of the table at 0x06002000; unless it reads 0xf0 (none)
// copy 8 bytes from param_1+0x30 to param_1+8 and return 1, else 0
undefined4 f_06021928(int param_1)
{
  uint status = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1d0)}(param_1);
  if (G<uchar>(status) == 0xf0) {
    return 0;
  }
  f_060192e8(P<undefined1>(param_1 + 8), P<undefined1>(param_1 + 0x30), 8);
  return 1;
}

// 0x06021966: add direction bits to param_2 from the analogue axes of pad param_3 (+4: right 0x8000 / left 0x4000,
// +5: 0x2000 / 0x1000) beyond 0x40 from the centre
uint f_06021966(int param_1, uint param_2, int param_3)
{
  int pad = param_1 + param_3 * 8;
  uint x = G<uchar>(pad + 4);
  if (x > 0xc0) {
    param_2 = param_2 | 0x8000;
  }
  else if (x < 0x40) {
    param_2 = param_2 | 0x4000;
  }
  uint y = G<uchar>(pad + 5);
  if (y > 0xc0) {
    param_2 = param_2 | 0x2000;
  }
  else if (y < 0x40) {
    param_2 = param_2 | 0x1000;
  }
  return param_2;
}

// 0x060219cc: one pass of player param_1's input: read the pads, keep or restore its port byte (0x0604263c/0x06042644),
// the pad mode, the held / newly pressed words (0x06006610/0x06006614), the record or ghost replay (0x060217fa), the
// all-buttons reset (0x0602144a), the controls (0x060216f0) and the pause menu (0x060214f0). param_2: input enabled.
// Returns the pause flag as it was before this pass, or 0
int f_060219cc(int param_1, int param_2)
{
  SatStack frame;
  Ptr<int> local = frame.alloc<int>(3);  // [0] the pad table pointer, [1] and [2] the record pointers
  int slot = param_1;
  int enabled = param_2;
  local[2] = 0x0600695c + (sbyte)(slot * 48);
  int eight = slot * 8;
  local[1] = 0x06004e49 + eight;
  int multi = 0;
  local[0] = (int)CodeRef{G<uint>(G<uint>(0x06002000) + 0x1cc)}();
  if (slot == 1) {
    multi = (int)f_06021928(local[0]);
  }
  uint saved = 0x0604263c + slot * 4;
  if (G<int>(saved) == 0) {
    G<uchar>(local[0] + eight) = G<uchar>(0x06042644 + slot);
  }
  G<uint>(0x06006954 + slot * 4) = f_060217ac(local[0], slot);
  sbyte was_paused = G<sbyte>(0x06006208);
  uint held;
  if (G<int>(0x06006954 + slot * 4) == -1) {
    held = 0;
  }
  else {
    held = ~(uint)(int)G<short>(local[0] + eight + 2);
    if (G<int>(0x06006954 + slot * 4) == 2) {
      held = f_06021966(local[0], held, slot);
    }
  }
  G<ushort>(0x06006614 + slot * 2) = (ushort)(~(uint)G<ushort>(0x06006610 + slot * 2) & held);
  G<ushort>(0x06006610 + slot * 2) = (ushort)held;
  int replaced;
  if (G<char>(0x06006209) != 0) {
    replaced = 0;
  }
  else {
    replaced = (int)f_060217fa(slot, local, P<undefined4>(local.addr + 8), (undefined4)(local.addr + 4));
    if (local[0] == 0) {
      return 0;
    }
    if (replaced == 1) {
      enabled = 1;
    }
  }
  auto restore_port = [&]() {
    if (multi != 0) {
      G<uchar>(0x06042645) = G<uchar>(local[0] + 0x30);
      G<uchar>(local[0] + 0x30) = 0xf0;
    }
    else {
      G<uchar>(0x06042644 + slot) = G<uchar>(local[0] + eight);
      G<uchar>(local[0] + eight) = 0xf0;
    }
    G<int>(saved) = 0;
  };
  if (enabled == 0) {
    if (G<int>(saved) != 0) {
      restore_port();
    }
    return 0;
  }
  if ((G<ushort>(0x06006610 + slot * 2) & 0xf00) == 0xf00 && replaced == 0) {
    if (G<int>(0x06006bb4) == 1) {
      return 0;
    }
    G<int>(0x06006bb4) = 1;
    G<char>(0x06002005) = 1;
    return (int)f_0602144a();
  }
  G<int>(0x06006bb4) = 0;
  if (G<char>(0x06006209) != 0 && G<sbyte>(0x0600620a) != slot) {
    return 0;
  }
  f_060216f0((undefined4)local[0], (undefined4)local[2], (undefined4)local[1], slot);
  f_060214f0(slot);
  if (replaced == 0 && G<int>(saved) != 0) {
    restore_port();
  }
  return was_paused;
}

// 0x06021bec: scene 0 step 0: TITLE.DAT to 0x0024D000 (unless 0x0602578E(0) says 1) and handed to the sound side
// (0x06025412), TITLEUSA.BIN to 0x06063000, the frame wait set to 2 fields, then step 1.
void f_06021bec()
{
  if (int(f_0602578e(0)) != 1) {
    f_060200c0(0x0603da88, 0x0024d000);  // "TITLE.DAT"
    f_06025412(0x0024d000);
  }
  f_060200c0(0x0603da94, 0x06063000);  // "TITLEUSA.BIN"
  G<int>(0x06006840) = 2;
  G<int>(0x0600684c) = 0;
  G<int>(0x06006204) = G<int>(0x06006204) + 1;
}

// 0x06021c2c: scene 0 step 1: a jump to TITLEUSA's entry (the word at 0x06063000), every pass. Not a Ghidra function
// (a jump stub; D0002).
void f_06021c2c()
{
  call(G<uint>(0x06063000));
}

// 0x06021c34: scene 0: a jump through its step table 0x06040A34 by the step word 0x06006204 (a stub, as above).
void f_06021c34()
{
  call(G<uint>(0x06040a34 + uint(G<int>(0x06006204)) * 4));
}

// The race's odd pass at tick 60 reads the players' pads too (Stratos D0007 point 4): their controls (0x060425D8:
// steering, gas, brake and their flags, 0x060216F0) from this field's pad, or, in a replay or against a ghost, from
// the entry the even pass played back: its odd step's (lib.h), else the even step's again (a recording made at 30).
// The odd pass makes no presses (0x060216F0), and leaves the held and press words 0x06006610 / 0x06006614, the pad
// modes' port bytes, the pause and the record's own buffer to the even pass, as at 30; a recording keeps this field's
// entry beside the even step's (lib.h).
static void odd_pass_pads()
{
  if (G<char>(0x06006208) != 0 || G<char>(0x06006209) != 0) {
    return;
  }
  const OddPadTick tick = odd_pad_tick();
  const uint table = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1cc)}();
  if (table == 0) {
    return;
  }
  for (int slot = 0; slot < 2; slot++) {
    SatStack frame;
    const uint scratch = frame.alloc<undefined1>(16).addr;  // (a played entry at its player's place, +slot * 8)
    uint pads = table;
    uint config = 0x0600695c + (sbyte)(slot * 48);
    uint layout = 0x06004e49 + slot * 8;
    if (tick.played[slot] != 0) {
      const uint rec = slot == 0 ? 0x002d2000 : 0x002e8a00;
      OddPadEntry e;
      if (!odd_pad_find(tick.played[slot], e)) {
        for (uint i = 0; i < 8; i++) e[i] = G<byte>(tick.played[slot] + i);
      }
      const uint entry = scratch + uint(slot) * 8;
      copy_to_saturn(entry, e.data(), 8);
      // (0x06028192's filter: the button the recording's mapping (rec + 0x48) gives its pad and Start taken out;
      // the first player's replay takes Start from the live pad, as 0x060217FA asks)
      uint pressed = ~(uint)(int)G<short>(entry + 2);
      const int mapped = (int)f_060217ac(entry, 0);
      const uint bits = mapped != -1 ? (uint)(int)G<short>(uint(mapped) * 0x10 + rec + 0x48 + 0xc) : 0;
      pressed &= ~(bits | 0x800);
      if (slot == 0 && G<int>(0x06006ba8) == 0) {
        pressed |= ~(uint)(int)G<short>(table + 2) & 0x800;
      }
      G<ushort>(entry + 2) = (ushort)~pressed;
      pads = scratch;
      config = rec + 0x48;
      layout = rec + 0x78;
    }
    else if (slot == 1) {
      if (G<int>(0x06006948) == 0) {
        continue;  // (player 2's pad drives no car)
      }
      f_06021928(table);
    }
    const int mode = (int)f_060217ac(pads, slot);
    if (mode == -1) {
      continue;  // (no pad this field: the even pass's controls stand)
    }
    G<uint>(0x06006954 + slot * 4) = (uint)mode;
    f_060216f0(pads, config, layout, slot);
    if (slot == 0 && tick.recorded != 0) {
      OddPadEntry e;
      for (uint i = 0; i < 8; i++) e[i] = G<byte>(table + i);
      odd_pad_set(tick.recorded, e);
    }
  }
}

// 0x06021c70: the main loop (D0002): init, then every pass the frame wait (+0x1C4, 0x06006840 fields), the sound
// side (0x06025418), M2E_STCF's first hook (the word at 0x060D00C4), the pads of both players (0x060219CC; the pad
// records are saved / restored when the pause flag 0x06006208 changes), 0x0603AC04, and, unless paused with input,
// the pass counter 0x060425D4, the scene (the table 0x06040A2C by 0x06006200), and M2E_STCF's second hook (0x060D0020)
// between sound calls.
void f_06021c70()
{
  f_06020ade();
  f_06020bf4();
  f_06020b32();
  int scene = -1, step = -1;  // (the logic rate's: a step takes the host's tick when it starts, game/rate.h)
  bool drew = false;          // (the even pass ran the scene and started its draw: the odd pass may redraw it)
  uint key = 0;               // (the screen the even pass started on, rate::screen_key: the odd pass runs only on it)
  bool odd = false;           // (rate::odd_draws as the even pass started: its odd pass and its frame change agree)
  for (;;) {
    if (G<int>(0x06006200) != scene || G<int>(0x06006204) != step) {
      scene = G<int>(0x06006200), step = G<int>(0x06006204);
      if (rate::enter_step(scene, step)) drew = false;  // (entered the one-field loop: its odd field first, idle)
      rate::field_frames = rate::one_field() && rate::odd_draws(scene, step);
      rate::pads_split = rate::one_field() && scene == 1 && step == 5;  // (the race frame: pads every step)
    }
    if (!rate::odd_next()) {  // (a keyed step: its screen, and whether its odd pass draws, at each even pass)
      key = rate::screen_key(scene, step);
      odd = rate::odd_draws(scene, step);
      rate::field_frames = rate::one_field() && odd;
    }
    // (the one-field loop splits the 30 Hz wait of two fields, which counts from the last wait's end (0x0600ABD4's
    // counter 0x06014ABC), in two: a pass that already took two fields or more leaves the odd field nothing to wait,
    // and the even pass's wait then ends at once, as the 30 Hz one does)
    if (!(rate::odd_idle() && G<int>(0x06014abc) >= 2)) {
      CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(rate::wait_fields(G<int>(0x06006840)));
    }
    if (rate::odd_idle()) {  // (the one-field loop's odd sub-step: its field waited; pads, sound and the pass counter
                             // stay on the even pass)
      // (the scene's converted work in half steps and its DRAW side, rate::redraw(); not when the even pass changed
      // the step or the screen)
      if (drew && G<int>(0x06006200) == scene && G<int>(0x06006204) == step && rate::screen_key(scene, step) == key &&
          odd && rate::odd_draws(scene, step)) {
        // (a keyed step's menus: no pads are read on the odd pass, so no new presses (both players' words); the repeat
        // routines 0x060647A8 / 0x1606EE06 give none there)
        // (and the VDP2 write queue flips before the scene, as on the even pass (0x0603AC04), so the odd pass's colour
        // RAM and VRAM writes go out at the next vblank on their own rather than with the next even pass's)
        const uint presses = G<uint>(0x06006614);
        if (key != 0) {
          G<uint>(0x06006614) = 0;
          f_0603ac04();
        }
        if (rate::pads_split) {  // (the race: the players' controls from this field's pads)
          odd_pass_pads();
        }
        CodeRef{G<uint>(0x060d00c4)}();
        call(G<uint>(0x06040a2c + uint(G<int>(0x06006200)) * 4));
        CodeRef{G<uint>(0x060d0020)}();
        if (key != 0) G<uint>(0x06006614) = presses;
      }
      rate::end_step();
      continue;
    }
    drew = false;
    f_06025418();
    CodeRef{G<uint>(0x060d00c4)}();
    char paused = G<char>(0x06006208);
    if (G<char>(0x06006209) != 0 && G<char>(0x06006208) == 0) {
      f_060192e8(P<undefined1>(0x060425d8), P<undefined1>(0x060066cc), 0x58);
      f_060192e8(P<undefined1>(0x06006bd4), P<undefined1>(0x06006bec), 4);
      paused = 0;
    }
    G<char>(0x06006209) = G<char>(0x06006208);
    const int pad0 = f_060219cc(0, 1);
    const int pad1 = f_060219cc(1, G<int>(0x06006948));
    if (G<char>(0x06006209) == 0 && G<char>(0x06006208) != 0) {
      f_060192e8(P<undefined1>(0x060066cc), P<undefined1>(0x060425d8), 0x58);
      f_060192e8(P<undefined1>(0x06006bec), P<undefined1>(0x06006bd4), 4);
      paused = 0;
    }
    f_0603ac04();
    if (paused == 0 || (pad0 == 0 && pad1 == 0)) {
      G<int>(0x060425d4) = G<int>(0x060425d4) + 1;
      if (odd) {
        call(G<uint>(0x06040a2c + uint(G<int>(0x06006200)) * 4));
      } else {  // (a step whose odd pass waits (the race's start): its even pass takes whole ticks, game/rate.h)
        rate::WholeTicks whole;
        call(G<uint>(0x06040a2c + uint(G<int>(0x06006200)) * 4));
      }
      f_06025418();
      f_06025418();
      CodeRef{G<uint>(0x060d0020)}();
      f_06025418();
      extras::race_music_poll();  // (the player chose another song in the settings menu, D0010)
      drew = true;
    }
    rate::end_step();
  }
}

// 0x06021d52: take the counter at 0x06042634 (clearing it) and return it divided by 3600
undefined4 f_06021d52()
{
  uint count = G<uint>(0x06042634);
  G<uint>(0x06042634) = 0;
  return f_06018d9c(0xe10, count);
}

// 0x06021db4: object state: run 0x0602e740 for the object's slot (+0x70), count the finish at 0x06042668 on course 2
// while the slot's state (0x06006590, 16 bytes a slot) is below 2, and clear the object's state (+8) at state 3
void f_06021db4(int param_1)
{
  int slot = G<int>(param_1 + 0x70);
  f_0602e740(slot);
  if ((G<int>(0x060066ac) == 2) && (G<int>(0x06006590 + G<int>(param_1 + 0x70) * 16) < 2)) {
    G<int>(0x06042668) = G<int>(0x06042668) + 1;
  }
  if (G<int>(0x06006590 + G<int>(param_1 + 0x70) * 16) == 3) {
    G<uint>(param_1 + 8) = 0;
  }
}

// 0x06021e08: object state: count 0x06042668 down; below 0 set the object's slot (+0x70) state in the table at
// 0x06006590 (16 bytes a slot) to 2 and clear the object's state (+8)
void f_06021e08(int param_1)
{
  G<int>(0x06042668) = G<int>(0x06042668) - 1;
  if (G<int>(0x06042668) < 0) {
    G<int>(0x06006590 + G<int>(param_1 + 0x70) * 16) = 2;
    G<uint>(param_1 + 8) = 0;
  }
}

// 0x06021e2c: set up slot param_1 of the table at 0x06006584 (16 bytes a slot: state 0 at +4, the course or class
// number + 1 at +0) and give a new object (0x06027788) the state 0x06021db4, or 0x06021e08 when 0x06006ba8 is set
void f_06021e2c(int param_1)
{
  int obj = f_06027788();
  G<undefined4>(0x06006588 + param_1 * 0x10) = 0;
  int course = G<int>(0x060066ac);
  if (G<char>(0x06004e39) == '\x02') {
    course = (int)G<char>(0x06004e60);
  }
  G<int>(0x06006584 + param_1 * 0x10) = course + 1;
  if (G<int>(0x06006ba8) == 0) {
    if (G<int>(0x060066ac) == 2) {
      G<undefined4>(0x06042668) = 0;
    }
    f_0602e740(param_1);
    G<uint>(obj + 8) = 0x06021db4;
  }
  else {
    G<uint>(obj + 8) = 0x06021e08;
  }
  G<int>(obj + 0x70) = param_1;
}

// 0x06021ed0: an object's state (its +8): while its counter +0x28 runs, blink the message 0x0602edda by the pass
// counter (on when 0x060425d4 & 0x3f is over 8) and count down; at 0 clear the message and end the state
void f_06021ed0(int param_1)
{
  if (G<int>(param_1 + 0x28) == 0) {
    f_0602edda(0);
    G<undefined4>(param_1 + 8) = 0;
  } else {
    f_0602edda(8u < (G<uint>(0x060425d4) & 0x3f) ? 1 : 0);
    G<int>(param_1 + 0x28) = G<int>(param_1 + 0x28) - 1;
  }
}

// 0x06021f0e (no Ghidra function; by hand from the disassembly): an object's first state: clear +0x18, run the
// message blink 0x06021ed0 for 45 passes (+0x28)
void f_06021f0e(int param_1)
{
  G<undefined4>(param_1 + 0x18) = 0;
  G<undefined4>(param_1 + 0x28) = 45;
  G<uint>(param_1 + 8) = 0x06021ed0;
}

// 0x06021f1c: when 0x06006ba8 is zero, take a new object from 0x06027788 and give it the state 0x06021f0e; returns
// the flag, or the object
int f_06021f1c()
{
  int flag = G<int>(0x06006ba8);
  if (flag == 0) {
    flag = f_06027788();
    G<uint>(flag + 8) = 0x06021f0e;
  }
  return flag;
}

// 0x06021f38: heading correction of a car (param_1) towards the course point of param_3: build the car's matrix
// (the +0x60 .. routines of the table at 0x060d0000), take the point in car space, and when its angle to the car's
// direction is more than 0x10 off, subtract the angle scaled by 0x7ff from param_2; returns param_2
int f_06021f38(Ptr<undefined4> param_1, int param_2, undefined4 param_3)
{
  SatStack frame;
  Ptr<int> ref = frame.alloc<int>(3);    // sp+44: first result of 0x06027536
  Ptr<int> axis = frame.alloc<int>(3);   // sp+20: second result of 0x06027536
  Ptr<int> rot = frame.alloc<int>(3);    // sp+8: the car's angles (x, 0, z)
  Ptr<int> pt = frame.alloc<int>(3);     // sp+32: the transformed point

  f_06027536(param_3, Ptr<undefined4>(ref.addr), Ptr<undefined4>(axis.addr));
  ref[1] = 0;
  axis[1] = 0;
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  rot[0] = (int)param_1[0].get();
  rot[1] = 0;
  rot[2] = (int)param_1[2].get();
  CodeRef{G<uint>(0x060d00e0)}(rot.addr);
  CodeRef{G<uint>(0x060d00ec)}(param_1[7].get());
  CodeRef{G<uint>(0x060d00f4)}(0x0603dab8, pt.addr);
  CodeRef{G<uint>(0x060d00cc)}();
  pt[1] = 0;
  G<int>(0x060cdab8) = ref[0];
  G<int>(0x060cdabc) = ref[1];
  G<int>(0x060cdac0) = ref[2];
  G<int>(0x060cdb24) = axis[0];
  G<int>(0x060cdb28) = axis[1];
  G<int>(0x060cdb2c) = axis[2];
  CodeRef{G<uint>(0x060d0150)}(0x43, 0x43);  // normalized in place (r4 = r5)
  G<int>(0x060cdac4) = pt[0];
  G<int>(0x060cdac8) = pt[1];
  G<int>(0x060cdacc) = pt[2];
  rot[0] = (int)param_1[3].get();
  rot[1] = 0;
  rot[2] = (int)param_1[5].get();
  G<int>(0x060cdb30) = rot[0];
  G<int>(0x060cdb34) = rot[1];
  G<int>(0x060cdb38) = rot[2];
  G<int>(0x060cdb3c) = G<int>(0x060cdac4) - G<int>(0x060cdab8);
  G<int>(0x060cdb40) = G<int>(0x060cdac8) - G<int>(0x060cdabc);
  G<int>(0x060cdb44) = G<int>(0x060cdacc) - G<int>(0x060cdac0);
  int dir = (int)f_06018c22(P<uint>(0x060cdb24), P<uint>(0x060cdb30));
  int toPoint = (int)f_06018c22(P<uint>(0x060cdb24), P<uint>(0x060cdb3c));
  if ((dir < 0 ? -dir : dir) > 0x10) {
    int angle = f_06018b94(toPoint, dir);
    param_2 = param_2 - (int)f_06018b08(angle, 0x7ff);
  }
  return param_2;
}

}  // namespace spe::game
