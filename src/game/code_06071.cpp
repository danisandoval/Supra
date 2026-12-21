// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06071000-0x06071FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06071010: run the character-entry menu block param_1: the cursor (index at +0x32, character bytes from +4) is
// redrawn; a changed character (cursor record +0x20, value at +0x26) plays 0x7a and is stored and redrawn; moving to
// another column (record +0x14, column at +0x1a) either ends (column 8: phase +1) or plays 0x79 and updates the
// fields through f_06070fe6; at the cursor's own column a cancel (byte at +0x1c is 2) plays 0x62 and steps the phase
// at +0x30 back by 3. Ends with f_060718da(1) when the phase is unchanged, else 2.
void f_06071010(int param_1)
{
  const short phase = *(Ptr<short>)(param_1 + 0x30);
  const Ptr<char> character((uint)((int)*(Ptr<short>)(param_1 + 0x32) + param_1 + 4));
  f_06072408(*(Ptr<short>)(param_1 + 0x32) - 2, 10);
  if ((int)*character == (int)*(Ptr<short>)(param_1 + 0x26)) {
    if (*(Ptr<short>)(param_1 + 0x32) == *(Ptr<short>)(param_1 + 0x1a)) {
      if (G<uchar>(param_1 + 0x1c) == 2) {
        CodeRef{G<uint>(0x06006078)}(0x62);
        *(Ptr<short>)(param_1 + 0x30) = *(Ptr<short>)(param_1 + 0x30) - 3;
        f_060708b0(param_1);
      }
    } else {
      f_06072408(*(Ptr<short>)(param_1 + 0x32) - 2, 9);
      if (*(Ptr<short>)(param_1 + 0x1a) == 8) {
        f_060727b6(-1);
        *(Ptr<short>)(param_1 + 0x30) = *(Ptr<short>)(param_1 + 0x30) + 1;
      } else {
        CodeRef{G<uint>(0x06006078)}(0x79);
        f_06070fe6(param_1, param_1 + 4, param_1 + 0x14, param_1 + 0x20);
        f_060727b6(*(Ptr<short>)(param_1 + 0x32) - 2);
      }
    }
  } else {
    CodeRef{G<uint>(0x06006078)}(0x7a);
    *character = (char)*(Ptr<short>)(param_1 + 0x26);
    f_06070560(*(Ptr<short>)(param_1 + 0x32) - 2, (int)*character, 1);
  }
  f_060718da(phase == *(Ptr<short>)(param_1 + 0x30) ? 1 : 2);
}

// 0x06071100: reset a menu block (two cursor records at +0x14 and +0x20, the counter at +0x34), step its phase
// counter at +0x30 and set it to state (0, 5) through 0x0607058e.
void f_06071100(int param_1)
{
  f_06070670();
  G<ushort>(param_1 + 0x14) = 1;
  G<ushort>(param_1 + 0x1a) = 1;
  G<uchar>(param_1 + 0x1c) = 0;
  G<ushort>(param_1 + 0x16) = 1;
  G<ushort>(param_1 + 0x18) = 2;
  G<ushort>(param_1 + 0x20) = 0;
  G<ushort>(param_1 + 0x26) = 1;
  G<uchar>(param_1 + 0x28) = 0;
  G<ushort>(param_1 + 0x22) = 0;
  G<ushort>(param_1 + 0x24) = 1;
  G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) + 1);
  G<int>(param_1 + 0x34) = 0;
  f_0607058e(param_1, 0, 5);
}

// 0x06071150: run a two-choice menu block: a moved cursor (+0x1a) plays sound 0x7a and sets state (1, 5); decide on
// choice 1 plays sound 100 and goes on (0x060703d6, 0x060708b0, phase 1); cancel, or decide on choice 2, or the
// second cursor (+0x26) off 1 plays sound 0x7a, sets the timers at +0x38/+0x3c to 20, state (0, 6), phase -3.
void f_06071150(int param_1)
{
  f_06070670();
  const int cursor = (int)G<short>(param_1 + 0x1a);
  if (G<int>(param_1 + 0x34) != cursor) {
    CodeRef{G<uint>(0x06006078)}(0x7a);
    G<int>(param_1 + 0x34) = cursor;
    f_0607058e(param_1, 1, 5);
    return;
  }
  const uchar button = G<uchar>(param_1 + 0x1c);
  if (button == 1 && G<int>(param_1 + 0x34) == 1) {
    CodeRef{G<uint>(0x06006078)}(100);
    f_060703d6(param_1);
    f_060708b0(param_1);
    G<short>(param_1 + 0x30) = 1;
  } else if (button == 2 || (button == 1 && G<int>(param_1 + 0x34) == 2) || G<short>(param_1 + 0x26) != 1) {
    CodeRef{G<uint>(0x06006078)}(0x7a);
    G<int>(param_1 + 0x3c) = 0x14;
    G<int>(param_1 + 0x38) = 0x14;
    G<int>(param_1 + 0x34) = 0;
    f_0607058e(param_1, 0, 6);
    G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) - 3);
  }
}

// 0x060711f8: call 0x060720e8 and return what it leaves in r0.
undefined4 f_060711f8()
{
  return f_060720e8();
}

// 0x0607121c: set up the front-end menu state block at 0x06076628 (its first word is the data at 0x06004ec0, the
// short at +0x2e comes from 0x0607037C, phase +0x30 = 1, +0x32 = 2, the step counter +0x38 = 15, two cursor
// records at +0x14 and +0x20 cleared except the first flag word = 1), run the screen set-up calls (0x06006000,
// 0x06006004, 0x0060601C routines of the table, 0x06071C5E, 0x060728DE(0), 0x06071CD2), draw it through
// 0x060705EA(block, 1), call 0x06006018(1) and 0x06006074(0x06070348), and step the state at 0x060630BC.
void f_0607121c()
{
  G<byte>(0x06004e39) = 0;
  f_060714e0();
  CodeRef{G<uint>(0x06006000)}();
  CodeRef{G<uint>(0x06006004)}();
  CodeRef{G<uint>(0x0600601c)}();
  f_06071c5e();
  f_060728de(0);
  f_06071cd2();
  G<uint>(0x06076628) = 0x06004ec0;
  G<short>(0x06076654) = 0;
  G<short>(0x06076656) = (short)f_0607037c(P<int>(0x06076628));
  G<short>(0x06076658) = 1;
  G<short>(0x0607665a) = 2;
  G<int>(0x06076660) = 0xf;
  G<int>(0x0607665c) = 0;
  G<int>(0x06076668) = 0;
  G<int>(0x0607666c) = 0x20;
  G<int>(0x06076670) = 0;
  G<int>(0x06076674) = 0x20;
  G<short>(0x0607663c) = 1;
  G<short>(0x06076642) = 0;
  G<byte>(0x06076644) = 0;
  G<short>(0x0607663e) = 0;
  G<short>(0x06076640) = 0;
  G<short>(0x06076648) = 0;
  G<short>(0x0607664e) = 0;
  G<byte>(0x06076650) = 0;
  G<short>(0x0607664a) = 0;
  G<short>(0x0607664c) = 0;
  f_060705ea(0x06076628, 1);
  CodeRef{G<uint>(0x06006018)}(1);
  CodeRef{G<uint>(0x06006074)}(0x06070348);
  G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
}

// 0x060712d4: one step of the menu at 0x06076628: step both cursors (0x060713E8 at +0x14 and +0x20); with no handler
// in the table at 0x06063640 for the phase at +0x30 call 0x06006018(0) and step the state at 0x060630BC; else when
// 0x060711F8 returns 1 call 0x060D0030 (0x060635D0, 0x58, 0x70) and the phase's handler with the block. The step
// counter at +0x38 is incremented; returns the last routine's result.
int f_060712d4()
{
  int result;
  f_060713e8(P<ushort>(0x0607663c));
  f_060713e8(P<ushort>(0x06076648));
  if (G<uint>(0x06063640 + G<short>(0x06076658) * 4) == 0) {
    result = (int)CodeRef{G<uint>(0x06006018)}(0);
    G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
  } else {
    result = (int)f_060711f8();
    if (result == 1) {
      CodeRef{G<uint>(0x060d0030)}(0x060635d0, 0x58, 0x70);
      result = (int)CodeRef{G<uint>(0x06063640 + G<short>(0x06076658) * 4)}(0x06076628);
    }
  }
  G<int>(0x06076660) = G<int>(0x06076660) + 1;
  return result;
}

// 0x0607133a: step the counter at 0x06076660; from its 31st step: 0x06006074(0), four 0x0606989A calls (4, 8, 0x10
// and 0x20 at (0, 0), 0x58 by 0x38), 0x06071C22, and the state at 0x060630BC = 7.
void f_0607133a()
{
  const int step = G<int>(0x06076660);
  G<int>(0x06076660) = step + 1;
  if (step >= 30) {
    CodeRef{G<uint>(0x06006074)}(0);
    f_0606989a(4, 0, 0, 0x58, 0x38);
    f_0606989a(8, 0, 0, 0x58, 0x38);
    f_0606989a(0x10, 0, 0, 0x58, 0x38);
    f_0606989a(0x20, 0, 0, 0x58, 0x38);
    f_06071c22();
    G<int>(0x060630bc) = 7;
  }
}

// 0x060713e8: step a menu cursor from the pad (the word at 0x06006614): bit 0 of the flags at +0 picks the
// up/down or left/right pair, the value at +6 moves by one inside [+2, +4] (bit 1: wrap to the other end, else
// clamp); the byte at +8 is set from the decide/cancel buttons (bit 2 picks which set): 1, 2 or 0.
void f_060713e8(Ptr<ushort> param_1)
{
  const ushort pad = G<ushort>(0x06006614);
  short step = 0;
  bool back = false;
  if ((*param_1 & 1) == 0) {
    if ((pad & 0x1000) != 0) {
      back = true;
    } else if ((pad & 0x2000) != 0) {
      step = 1;
    }
  } else {
    if ((pad & 0x4000) != 0) {
      back = true;
    } else if ((pad & 0x8000) != 0) {
      step = 1;
    }
  }
  if (back) {
    step = -1;
  }

  param_1[3] = (ushort)(param_1[3] + step);
  const bool wrap = (*param_1 & 2) == 2;
  if ((short)param_1[2] < (short)param_1[3]) {
    param_1[3] = wrap ? param_1[1] : param_1[2];
  } else if ((short)param_1[3] < (short)param_1[1]) {
    param_1[3] = wrap ? param_1[2] : param_1[1];
  }

  Ptr<uchar> button = (Ptr<uchar>)(param_1 + 4);
  if ((*param_1 & 4) == 0) {
    if ((pad & 0x600) != 0) {
      *button = 1;
    } else {
      *button = (pad & 0x900) != 0 ? 2 : 0;
    }
  } else {
    if ((pad & 8) != 0) {
      *button = 1;
    } else {
      *button = (pad & 0x80) != 0 ? 2 : 0;
    }
  }
}

// 0x060714e0: clear the title scene's state block at 0x06076678.
void f_060714e0()
{
  G<undefined1>(0x06076678) = 0;
  G<undefined1>(0x06076679) = 0;
  G<undefined2>(0x0607667a) = 0;
  G<undefined4>(0x0607667c) = 0;
  G<undefined4>(0x06076680) = 0;
  G<undefined4>(0x06076684) = 0;
  G<undefined4>(0x06076688) = 0;
  G<undefined4>(0x0607668c) = 0;
  G<undefined4>(0x06076690) = 0;
  G<undefined2>(0x06076694) = 0;
  G<undefined2>(0x06076696) = 0;
  G<undefined4>(0x06076698) = 0;
  G<undefined4>(0x0607669c) = 0;
  G<undefined4>(0x060766a4) = 0;
  G<undefined2>(0x060766a0) = 0;
  G<undefined2>(0x060766a2) = 0;
  G<undefined4>(0x060766b0) = 0;
}

// 0x0607150e: copy param_3 blocks of 16 longs from param_2 to param_1, both advancing param_4 longs a block;
// r0 is left as param_4 * 4.
int f_0607150e(Ptr<undefined4> param_1, Ptr<undefined4> param_2, int param_3, int param_4)
{
  for (; 0 < param_3; param_3--) {
    for (int i = 0; i < 16; i++) {
      param_1[i] = param_2[i];
    }
    param_1 = param_1 + param_4;
    param_2 = param_2 + param_4;
  }
  return param_4 * 4;
}

// 0x06071564: clear the first 16 longs at 0x25e20000 and at 0x25e00000 (VDP2 VRAM); r0 is left as 16.
undefined4 f_06071564()
{
  Ptr<undefined4> a = P<undefined4>(0x25e20000);
  Ptr<undefined4> b = P<undefined4>(0x25e00000);
  for (int i = 0; i < 0x10; i++) {
    a[i] = 0;
    b[i] = 0;
  }
  return 0x10;
}

// 0x06071580: copy 16 RGB555 colours from param_2 to param_1, each channel divided by 4 (bit 15 cleared).
void f_06071580(Ptr<ushort> param_1, Ptr<ushort> param_2)
{
  for (int i = 0; i < 0x10; i++) {
    const uint colour = *param_2;
    const uint red = (colour & 0x1f) >> 2;
    const uint green = ((colour & 0x3e0) >> 5) >> 2;
    const uint blue = (uint)f_0606421e((int)(colour & 0x7c00)) & 0xffff;
    *param_1 = (ushort)(red | (green << 5) | ((blue >> 2) << 10));
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x060715d8: one colour channel faded from param_1 to param_2 at step min(param_4, param_3) of param_3,
// clamped to 0..31.
int f_060715d8(int param_1, int param_2, int param_3, int param_4)
{
  if (param_3 < param_4) {
    param_4 = param_3;
  }
  int value = param_1 + f_06063b54(param_3, param_4 * (param_2 - param_1));
  if (value < 0) {
    value = 0;
  } else if (0x1f < value) {
    value = 0x1f;
  }
  return value;
}

// 0x0607161c: the RGB555 colour param_3-step fade from param_1 to param_2 at step param_4, channel by channel
// (0x060715d8); the red channel's result is or'ed in as a sign-extended word, as the SH-2 reads it back.
uint f_0607161c(ushort param_1, ushort param_2, undefined4 param_3, undefined4 param_4)
{
  const int steps = (int)param_3;
  const int step = (int)param_4;
  const int red = f_060715d8(param_1 & 0x1f, param_2 & 0x1f, steps, step);
  const int green = f_060715d8((param_1 >> 5) & 0x1f, (param_2 >> 5) & 0x1f, steps, step);
  const int blue_b = f_0606421e((int)param_2) & 0x1f;
  const int blue = f_060715d8(f_0606421e((int)param_1) & 0x1f, blue_b, steps, step);
  return (uint)((int)(short)red | green << 5 | blue << 10);
}

// 0x060716b0: copy param_3 words from param_2 to param_1.
void f_060716b0(Ptr<undefined2> param_1, Ptr<undefined2> param_2, int param_3)
{
  for (; 0 < param_3; param_3--) {
    *param_1 = *param_2;
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x060716c6: a 16-colour palette pulsing between the colours at 0x0023e580 and 0x0023e540 (15 steps, the step at
// 0x060766c1 bouncing between 0 and 15 by the direction at 0x060766c0), loaded into colour RAM offset 0x5c0 through
// the service routine at 0x06006038; param_1 0 resets the pulse, 2 loads the 0x0023e580 colours unchanged.
void f_060716c6(int param_1)
{
  const uint kFrom = 0x0023e580;
  const uint kTo = 0x0023e540;
  const uint kOut = 0x0023db80;
  if (param_1 == 0) {
    G<sbyte>(0x060766c0) = 1;
    G<sbyte>(0x060766c1) = 0;
    return;
  }
  if (param_1 == 2) {
    CodeRef{G<uint>(0x06006038)}(0x5c0, 0x10, kFrom);
    return;
  }
  const sbyte step = G<sbyte>(0x060766c1);
  if (step < 0) {
    G<sbyte>(0x060766c0) = 1;
  } else if (0xf < step) {
    G<sbyte>(0x060766c0) = -1;
  }
  G<sbyte>(0x060766c1) = (sbyte)(G<sbyte>(0x060766c1) + G<sbyte>(0x060766c0));
  for (int i = 0; i < 0x10; i++) {
    const uint colour = f_0607161c(G<ushort>(kFrom + i * 2), G<ushort>(kTo + i * 2), 0xf,
                                   (undefined4)(int)G<sbyte>(0x060766c1));
    G<ushort>(kOut + i * 2) = (ushort)colour;
  }
  CodeRef{G<uint>(0x06006038)}(0x5c0, 0x10, kOut);
}

// 0x060717ac: as 0x060716c6 for two 16-colour palettes: 0x0023e420 towards 0x0023e460 into colour RAM offset 0x510
// and 0x0023e440 towards 0x0023e480 into 0x520 (the faded copies at 0x0023da20 and 0x0023da40), sharing its pulse
// step at 0x060766c1; param_1 0 resets the pulse, 2 loads the 0x0023e420/0x0023e440 colours unchanged.
void f_060717ac(int param_1)
{
  const uint kFromA = 0x0023e420;
  const uint kToA = 0x0023e460;
  const uint kOutA = 0x0023da20;
  const uint kFromB = 0x0023e440;
  const uint kToB = 0x0023e480;
  const uint kOutB = 0x0023da40;
  if (param_1 == 0) {
    G<sbyte>(0x060766c0) = 1;
    G<sbyte>(0x060766c1) = 0;
    return;
  }
  if (param_1 == 2) {
    CodeRef{G<uint>(0x06006038)}(0x510, 0x10, kFromA);
    CodeRef{G<uint>(0x06006038)}(0x520, 0x10, kFromB);
    return;
  }
  const sbyte step = G<sbyte>(0x060766c1);
  if (step < 0) {
    G<sbyte>(0x060766c0) = 1;
  } else if (0xf < step) {
    G<sbyte>(0x060766c0) = -1;
  }
  G<sbyte>(0x060766c1) = (sbyte)(G<sbyte>(0x060766c1) + G<sbyte>(0x060766c0));
  for (int i = 0; i < 0x10; i++) {
    const uint a = f_0607161c(G<ushort>(kFromA + i * 2), G<ushort>(kToA + i * 2), 0xf,
                              (undefined4)(int)G<sbyte>(0x060766c1));
    G<ushort>(kOutA + i * 2) = (ushort)a;
    const uint b = f_0607161c(G<ushort>(kFromB + i * 2), G<ushort>(kToB + i * 2), 0xf,
                              (undefined4)(int)G<sbyte>(0x060766c1));
    G<ushort>(kOutB + i * 2) = (ushort)b;
  }
  CodeRef{G<uint>(0x06006038)}(0x510, 0x10, kOutA);
  CodeRef{G<uint>(0x06006038)}(0x520, 0x10, kOutB);
}

// 0x060718da: as 0x060716c6 for the 16 colours at 0x0023e740 pulsing towards 0x0023e720, into colour RAM offset
// 0x5a0 (the faded copy at 0x0023db40); param_1 0 resets the pulse, 2 copies the colours unchanged and loads them.
void f_060718da(int param_1)
{
  const uint kFrom = 0x0023e740;
  const uint kTo = 0x0023e720;
  const uint kOut = 0x0023db40;
  if (param_1 == 0) {
    G<sbyte>(0x060766c0) = 1;
    G<sbyte>(0x060766c1) = 0;
    return;
  }
  if (param_1 == 2) {
    for (int i = 0; i < 0x10; i++) {
      G<ushort>(kOut + i * 2) = G<ushort>(kFrom + i * 2);
    }
    CodeRef{G<uint>(0x06006038)}(0x5a0, 0x10, kFrom);
    return;
  }
  const sbyte step = G<sbyte>(0x060766c1);
  if (step < 0) {
    G<sbyte>(0x060766c0) = 1;
  } else if (0xf < step) {
    G<sbyte>(0x060766c0) = -1;
  }
  G<sbyte>(0x060766c1) = (sbyte)(G<sbyte>(0x060766c1) + G<sbyte>(0x060766c0));
  for (int i = 0; i < 0x10; i++) {
    G<ushort>(kOut + i * 2) = (ushort)f_0607161c(G<ushort>(kFrom + i * 2), G<ushort>(kTo + i * 2), 0xf,
                                                 (undefined4)(int)G<sbyte>(0x060766c1));
  }
  CodeRef{G<uint>(0x06006038)}(0x5a0, 0x10, kOut);
}

// 0x06071ad0: as 0x060716c6 for the 16 colours at 0x0023e5a0 pulsing towards white, into colour RAM offset 0x5d0.
void f_06071ad0(int param_1)
{
  const uint kFrom = 0x0023e5a0;
  const uint kOut = 0x0023dba0;
  if (param_1 == 0) {
    G<sbyte>(0x060766c0) = 1;
    G<sbyte>(0x060766c1) = 0;
    return;
  }
  if (param_1 == 2) {
    CodeRef{G<uint>(0x06006038)}(0x5d0, 0x10, kFrom);
    return;
  }
  const sbyte step = G<sbyte>(0x060766c1);
  if (step < 0) {
    G<sbyte>(0x060766c0) = 1;
  } else if (0xf < step) {
    G<sbyte>(0x060766c0) = -1;
  }
  G<sbyte>(0x060766c1) = (sbyte)(G<sbyte>(0x060766c1) + G<sbyte>(0x060766c0));
  for (int i = 0; i < 0x10; i++) {
    const uint colour = f_0607161c(G<ushort>(kFrom + i * 2), 0x7fff, 0xf, (undefined4)(int)G<sbyte>(0x060766c1));
    G<ushort>(kOut + i * 2) = (ushort)colour;
  }
  CodeRef{G<uint>(0x06006038)}(0x5d0, 0x10, kOut);
}

// 0x06071b8e: show picture param_1 (not 12; the entry of the table at 0x06063750 must be set): store it at +0x4c of
// the record param_2, draw it through 0x06006144 and, from picture 9, load its palette (table at 0x06063784) with
// 0x060060EC into 0x0023D800 and 0x06006038(0x80, 0x80); ends with a tail call of 0x060D0008.
void f_06071b8e(uint param_1, int param_2)
{
  const uint picture = G<uint>(0x06063750 + param_1 * 4);
  if (param_1 == 0xc || picture == 0) {
    return;
  }
  G<char>(param_2 + 0x4c) = (char)param_1;
  CodeRef{G<uint>(0x06006144)}(picture);
  if (param_1 >= 9) {
    CodeRef{G<uint>(0x060060ec)}(G<uint>(0x06063784 + (param_1 - 9) * 4), 0x0023d800);
    CodeRef{G<uint>(0x06006038)}(0x80, 0x80, 0x0023d800);
  }
  CodeRef{G<uint>(0x060d0008)}();
}

// 0x06071c22: save colour RAM 0x25f00800 (256 words) to 0x0023e200, print three strings (0x060060f8), and load 0x300
// colours from 0x0607f200 at colour RAM offset 0x100 (0x06006038).
void f_06071c22()
{
  f_060716b0(P<undefined2>(0x25f00800), P<undefined2>(0x0023e200), 0x100);
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x06075078));
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x06075084));
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x06075090));
  CodeRef{G<uint>(0x06006038)}(0x100, 0x300, 0x0607f200);
}

// 0x06071c5e: print two strings (0x060060f8), dim three 16-colour palettes into their copies (0x06071580), copy the
// palettes at 0x0023e400 and 0x0023e800 into colour RAM 0x25f00a00 and 0x25f00c00 and restore 0x25f00800 from
// 0x0023e200 (256 words each).
void f_06071c5e()
{
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x0607509c));
  CodeRef{G<uint>(0x060060f8)}(P<char>(0x060750ac));
  f_06071580(P<ushort>(0x0023e460), P<ushort>(0x0023e420));
  f_06071580(P<ushort>(0x0023e480), P<ushort>(0x0023e440));
  f_06071580(P<ushort>(0x0023e720), P<ushort>(0x0023e720));
  f_060716b0(P<undefined2>(0x25f00a00), P<undefined2>(0x0023e400), 0x100);
  f_060716b0(P<undefined2>(0x25f00c00), P<undefined2>(0x0023e800), 0x100);
  f_060716b0(P<undefined2>(0x0023e200), P<undefined2>(0x25f00800), 0x100);
}

// 0x06071caa: once (flag byte at 0x06076678), draw the picture at 0x060750b8 through 0x06006144.
void f_06071caa()
{
  if (G<char>(0x06076678) == 0) {
    G<char>(0x06076678) = 1;
    CodeRef{G<uint>(0x06006144)}(0x060750b8);
  }
}

// 0x06071cc6: the address of entry param_2 of the offset table at param_1 (offsets from param_1, from +4).
int f_06071cc6(int param_1, int param_2)
{
  return *(Ptr<int>)(uint)(param_2 * 4 + param_1 + 4) + param_1;
}

// 0x06071cd2: draw picture 0 of the set at 0x00241000 into the map at 0x25e48000 at (0, 0), palette 6.
void f_06071cd2()
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, 0));
  f_06069414(0, 0, 0x25e48000, (Ptr<short>)(picture + 2), 2, 6, picture[0], picture[1]);
}

// 0x06071d6c: draw picture 5 of the set at 0x00241000 into the map at 0x25e50000 at (31, 17), palette 9.
void f_06071d6c()
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, 5));
  f_06069414(0x1f, 0x11, 0x25e50000, (Ptr<short>)(picture + 2), 2, 9, picture[0], picture[1]);
}

// 0x06071da2: draw cell param_1 of picture 3 (a strip of width x 3 cells) of the set at 0x00241000 into the map at
// 0x25e50000 at the position of entry param_1 of the table at 0x06063790, palette param_2.
void f_06071da2(int param_1, undefined4 param_2)
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, 3));
  const uint width = picture[0];
  const uint position = 0x06063790 + param_1 * 4;
  f_06069414((int)G<short>(position), (int)G<short>(position + 2), 0x25e50000,
             (Ptr<short>)(picture + 2 + param_1 * width * 3), 2, (int)param_2, (int)width, 3);
}

// 0x06071df4: draw cell param_1 of picture 7 (param_2 == 11) or 6 (a strip of width x 4 cells) into the map at
// 0x25e50000 at (12, param_1 * 5 + 23), palette param_2.
void f_06071df4(int param_1, int param_2)
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, param_2 == 0xb ? 7 : 6));
  const uint width = picture[0];
  f_06069414(0xc, param_1 * 5 + 0x17, 0x25e50000, (Ptr<short>)(picture + 2 + param_1 * width * 4), 2, param_2,
             (int)width, 4);
}

// 0x06071e50: draw cell param_1 of picture 4 (width x 4 cells) into the map at 0x25e50000 at the position of entry
// param_1 of the table at 0x0606379c, palette param_2; a negative param_2 clears that area instead (0x06069680).
void f_06071e50(int param_1, int param_2)
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, 4));
  const uint width = picture[0];
  const uint position = 0x0606379c + param_1 * 4;
  if (param_2 < 0) {
    f_06069680((int)G<short>(position), (int)G<short>(position + 2), 0x25e50000, 0, (int)width, 4);
  } else {
    f_06069414((int)G<short>(position), (int)G<short>(position + 2), 0x25e50000,
               (Ptr<short>)(picture + 2 + param_1 * width * 4), 2, param_2, (int)width, 4);
  }
}

// 0x06071ec2: draw picture 31 (odd param_1) or 30 into the map at 0x25e50000 at the position param_3 points to,
// palette param_2, for param_1 below 2; from 2 up clear that area instead (0x06069680).
void f_06071ec2(uint param_1, undefined4 param_2, Ptr<short> param_3)
{
  const Ptr<ushort> picture((uint)f_06071cc6(0x00241000, (param_1 & 1) == 0 ? 0x1e : 0x1f));
  if ((int)param_1 < 2) {
    f_06069414((int)param_3[0], (int)param_3[1], 0x25e50000, (Ptr<short>)(picture + 2), 2, (int)param_2,
               picture[0], picture[1]);
  } else {
    f_06069680((int)param_3[0], (int)param_3[1], 0x25e50000, 0, picture[0], picture[1]);
  }
}

// 0x06071f40: queue picture param_1 (below 12; its number from the bytes at 0x060637bc) for 0x06071fd8: the picture
// at 0x060766bc, its position at 0x060766b8 (param_2, x moved by the word at 0x060637c8 when param_3 is 1), its
// colours (picture number + 23, from +4) at 0x060766b4, and the flag at 0x060766b0 set.
void f_06071f40(int param_1, Ptr<short> param_2, int param_3)
{
  if (param_1 >= 0xc) {
    return;
  }
  const uint number = G<uchar>(0x060637bc + param_1);
  ushort shift = 0;
  if (param_3 == 1) {
    shift = G<ushort>(0x060637c8 + (number - 0xd) * 2);
  }
  G<int>(0x060766bc) = f_06071cc6(0x00241000, (int)number);
  G<int>(0x060766b0) = 0;
  G<short>(0x060766b8) = (short)(shift + param_2[0]);
  G<short>(0x060766ba) = param_2[1];
  G<int>(0x060766b4) = f_06071cc6(0x00241000, (int)number + 0x17) + 4;
  G<int>(0x060766b0) = 1;
}

// 0x06071fd8: when the flag at 0x060766b0 is 1, draw the picture at 0x060766bc into the map at 0x25e50000 at the
// position at 0x060766b8, copy 8 longs from 0x060766b4's pointer into colour RAM at 0x25f00a00, and clear the flag.
void f_06071fd8()
{
  if (G<int>(0x060766b0) != 1) {
    return;
  }
  const Ptr<ushort> picture = G<Ptr<ushort>>(0x060766bc);
  f_06069414((int)G<short>(0x060766b8), (int)G<short>(0x060766ba), 0x25e50000, (Ptr<short>)(picture + 2), 2, 0,
             picture[0], picture[1]);
  const Ptr<undefined4> colours = G<Ptr<undefined4>>(0x060766b4);
  for (int i = 0; i < 8; i++) {
    G<undefined4>(0x25f00a00 + i * 4) = colours[i];
  }
  G<int>(0x060766b0) = 0;
}

}  // namespace spe::game
