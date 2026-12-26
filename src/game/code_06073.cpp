// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06073000-0x06073FFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06073036: palette fade of the 16 colours at 0x0023e600 toward the targets at 0x0023e620. param_1 0 resets the
// fade (step +1, level 0), 2 uploads the source colours as they are; otherwise the level at 0x060766c1 bounces
// between 0 and 0x10 by the step at 0x060766c0, the blended colours go to 0x0023da40 and are uploaded through the
// routine at 0x06006038 (colour 0x520, 16 entries).
void f_06073036(int param_1)
{
  f_06072fa8(param_1);
  if (param_1 == 0) {
    G<char>(0x060766c0) = 1;
    G<char>(0x060766c1) = 0;
    return;
  }
  if (param_1 == 2) {
    CodeRef{G<uint>(0x06006038)}(0x520, 0x10, 0x0023e600);
    return;
  }
  if (G<char>(0x060766c1) < 0) {
    G<char>(0x060766c0) = 1;
  } else if (G<char>(0x060766c1) > 0xf) {
    G<char>(0x060766c0) = -1;
  }
  G<char>(0x060766c1) = (char)(G<char>(0x060766c1) + G<char>(0x060766c0));
  for (int offset = 0; offset < 0x20; offset += 2) {
    const uint colour = f_0607161c((ushort)G<short>(0x0023e600 + offset), (ushort)G<short>(0x0023e620 + offset), 0xf,
                                   (int)G<char>(0x060766c1));
    G<ushort>(0x0023da40 + offset) = (ushort)colour;
  }
  CodeRef{G<uint>(0x06006038)}(0x520, 0x10, 0x0023da40);
}

// 0x0607313a: draw the picture record at 0x00241000 (record 2) at cell 0x23, 0x37; palette 3 when param_1 is 1, else 4.
void f_0607313a(int param_1)
{
  const Ptr<ushort> record(f_06071cc6(0x00241000, 2));
  const int palette = (param_1 == 1) ? 3 : 4;
  f_06069414(0x23, 0x37, 0x25e50000, Ptr<short>(record.addr + 4), 2, palette, (int)record[0], (int)record[1]);
}

// 0x06073186: copy 0x100 shorts from 0x0023e600 to 0x25f00a00 and from 0x0023e800 to 0x25f00c00.
void f_06073186()
{
  f_060716b0(Ptr<undefined2>(0x25f00a00), Ptr<undefined2>(0x0023e600), 0x100);
  f_060716b0(Ptr<undefined2>(0x25f00c00), Ptr<undefined2>(0x0023e800), 0x100);
}

// 0x060731a0: draw the string at 0x060751b4 (int at +0x1c of param_1 zero) or 0x060751bc at the position
// (x + 0xf, y) taken from 0x06063868.
void f_060731a0(int param_1, short param_2)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  position[0] = G<short>(0x06063868) + 0xf;
  position[1] = G<short>(0x0606386a);
  const uint text = (*(Ptr<int>)(param_1 + 0x1c) == 0) ? 0x060751b4 : 0x060751bc;
  f_06072f22(position, param_2, Ptr<char>(text));
}

// 0x060731cc: draw the string whose pointer is entry (int at +0x20 of param_1) of the table at 0x06063894, at the
// position (x + 0x23, y) taken from 0x0606386c.
void f_060731cc(int param_1, short param_2)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  position[0] = G<short>(0x0606386c) + 0x23;
  position[1] = G<short>(0x0606386e);
  const uint text = G<uint>(0x06063894 + (uint) * (Ptr<int>)(param_1 + 0x20) * 4);
  f_06072f22(position, param_2, Ptr<char>(text));
}

// 0x0607323c: find record 2 of param_1's table (+0x40) numbered by the int at +0x24 and draw its three lines (+8,
// +0x1c, +0x30) at (x + 0xf, y), y + 4 and y + 8, the position taken from 0x06063870.
void f_0607323c(int param_1, short param_2)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  const Ptr<short> record = f_06072e8a(Ptr<short>(G<uint>(param_1 + 0x40)), G<int>(param_1 + 0x24), 2);
  if (record.addr != 0) {
    position[0] = G<short>(0x06063870) + 0xf;
    position[1] = G<short>(0x06063872);
    f_06072f22(position, param_2, Ptr<char>(record.addr + 8));
    position[1] = position[1] + 4;
    f_06072f22(position, param_2, Ptr<char>(record.addr + 0x1c));
    position[1] = position[1] + 4;
    f_06072f22(position, param_2, Ptr<char>(record.addr + 0x30));
  }
}

// 0x060732a0: find record 0 of param_1's table (+0x40) numbered by the int at +0x28 and draw its name (+8) at
// (x + 0xf, y) taken from 0x06063874.
void f_060732a0(int param_1, short param_2)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  const Ptr<short> record = f_06072e8a(Ptr<short>(G<uint>(param_1 + 0x40)), G<int>(param_1 + 0x28), 0);
  if (record.addr != 0) {
    position[0] = G<short>(0x06063874) + 0xf;
    position[1] = G<short>(0x06063876);
    f_06072f22(position, param_2, Ptr<char>(record.addr + 8));
  }
}

// 0x060732e2: clear the 5 bytes at 0x0606387c.
void f_060732e2()
{
  for (uint address = 0x0606387c; address < 0x06063881; address++) {
    G<undefined1>(address) = 0;
  }
}

// 0x060732f8: highlight the menu row selected by the int at +0x18 of param_1 and un-highlight the others: a row
// whose state (bytes at 0x0606387c) changes is redrawn, its string (table 0x06063884) at its position (table
// 0x06063868) in palette 2 when selected, 1 when not; row 4 is the picture f_0607313a. A newly selected row also
// runs its handler from the table at 0x060638c0 with (param_1, 0).
void f_060732f8(int param_1)
{
  for (int i = 0; i < 5; i++) {
    const int selected = G<int>(param_1 + 0x18);
    if (i == selected && G<uchar>(0x0606387c + i) == 0) {
      if (i == 4) {
        f_0607313a(1);
      } else {
        f_06072f22(Ptr<short>(0x06063868 + i * 4), 2, Ptr<char>(G<uint>(0x06063884 + i * 4)));
        CodeRef{G<uint>(0x060638c0 + i * 4)}((uint)param_1, 0);
      }
      G<uchar>(0x0606387c + i) = 1;
    } else if (i != G<int>(param_1 + 0x18) && G<uchar>(0x0606387c + i) == 1) {
      if (i == 4) {
        f_0607313a(0);
      } else {
        f_06072f22(Ptr<short>(0x06063868 + i * 4), 1, Ptr<char>(G<uint>(0x06063884 + i * 4)));
      }
      G<uchar>(0x0606387c + i) = 0;
    }
  }
}

// 0x060733a0: draw the screen's background (f_06071cd2), clear the 5 bytes at 0x0606387c, then draw the strings
// of the table at 0x06063884 at the positions of the table at 0x06063868 (palette 1), entry 4 as f_0607313a(0).
void f_060733a0()
{
  f_06071cd2();
  f_060732e2();
  for (int i = 0; i < 5; i++) {
    if (i == 4) {
      f_0607313a(0);
    } else {
      f_06072f22(P<short>(0x06063868 + i * 4), 1, P<char>(G<uint>(0x06063884 + i * 4)));
    }
  }
}

// 0x06073410: when the routine at 0x06006134 accepts param_1[1] (returns 0), run the routines at 0x060060ec and
// 0x06006160 on the buffer 0x0024d000 between f_06072f78(1) and f_06072f78(0).
void f_06073410(Ptr<undefined4> param_1)
{
  const uint accepted = CodeRef{G<uint>(0x06006134)}((uint)param_1[1]);
  if (accepted == 0) {
    f_06072f78(1);
    CodeRef{G<uint>(0x060060ec)}((uint)param_1[0], 0x0024d000);
    CodeRef{G<uint>(0x06006160)}(0x0024d000);
    f_06072f78(0);
  }
}

// 0x06073452: when the int at +0x18 of param_1 differs from the short at +6, copy the short at +0x1e+4*index to
// +0x12, clear the byte at +0x14, store the short at +6 into +0x18, call the routine at 0x06006078 with 0x79 and
// return 0; else return 1.
undefined4 f_06073452(int param_1)
{
  if (*(Ptr<int>)(param_1 + 0x18) != (int)*(Ptr<short>)(param_1 + 6)) {
    *(Ptr<undefined2>)(param_1 + 0x12) = *(Ptr<undefined2>)(*(Ptr<int>)(param_1 + 0x18) * 4 + param_1 + 0x1e);
    *(Ptr<undefined1>)(param_1 + 0x14) = 0;
    *(Ptr<int>)(param_1 + 0x18) = (int)*(Ptr<short>)(param_1 + 6);
    CodeRef{G<uint>(0x06006078)}(0x79);
    return 0;
  }
  return 1;
}

// 0x0607348e: store param_2..param_4 as the three shorts at param_1, then run f_060713e8 on param_1.
void f_0607348e(Ptr<undefined2> param_1, undefined2 param_2, undefined2 param_3, undefined2 param_4)
{
  *param_1 = param_2;
  param_1[1] = param_3;
  param_1[2] = param_4;
  f_060713e8(Ptr<ushort>(param_1.addr));
}

// 0x0607349c: draw two strings at the position 0x06063878 and at (x + 4, y + 4) of it: param_1 == 1 chooses the
// strings 0x060751c4 / 0x060751d4, else 0x060751e4 for both.
void f_0607349c(int param_1)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  position[0] = G<short>(0x06063878) + 4;
  position[1] = G<short>(0x0606387a) + 4;
  if (param_1 == 1) {
    f_06072f22(Ptr<short>(0x06063878), 0, Ptr<char>(0x060751c4));
    f_06072f22(position, 0, Ptr<char>(0x060751d4));
    return;
  }
  f_06072f22(Ptr<short>(0x06063878), 0, Ptr<char>(0x060751e4));
  f_06072f22(position, 0, Ptr<char>(0x060751e4));
}

// 0x060734ee: draw the yes/no choice at (x + 0x2e, y + 4) of the position 0x06063878: param_1 -1 clears it with
// the string 0x060751f4; 0 highlights the first option (0x0607520c in palette 2, 0x06075214 in 1), else the second
// (palettes 1 and 2), with the separator 0x06075210 between them.
void f_060734ee(int param_1)
{
  SatStack frame;
  const Ptr<short> position = frame.alloc<short>(2);
  position[0] = G<short>(0x06063878) + 0x2e;
  position[1] = G<short>(0x0606387a) + 4;
  if (param_1 == -1) {
    f_06072f22(position, 0, Ptr<char>(0x060751f4));
    return;
  }
  short last;
  if (param_1 == 0) {
    f_06072f22(position, 2, Ptr<char>(0x0607520c));
    position[0] = position[0] + 9;
    f_06072f22(position, 0, Ptr<char>(0x06075210));
    last = 1;
  } else {
    f_06072f22(position, 1, Ptr<char>(0x0607520c));
    position[0] = position[0] + 9;
    f_06072f22(position, 0, Ptr<char>(0x06075210));
    last = 2;
  }
  position[0] = position[0] + 3;
  f_06072f22(position, last, Ptr<char>(0x06075214));
}

// 0x06073598: the yes/no row of the menu (selection copied from the int at +0x30 of param_1). On confirm (byte at
// +0x14 is 1) with YES, play sound 100, step the short at +6 back, clear the 0xc20 bytes at 0x06004f04 and set the
// five pairs of ints at 0x06005ae8 to 1, then run f_060672e0; with NO play 0x62 and step back. Moving plays 0x7a;
// leaving the row clears the choice. Returns 1.
undefined4 f_06073598(int param_1)
{
  *(Ptr<short>)(param_1 + 0x12) = (short)G<int>(param_1 + 0x30);
  f_0607348e(Ptr<undefined2>(param_1 + 0xc), 3, 0, 1);
  f_0607349c(1);
  f_060734ee((int)*(Ptr<short>)(param_1 + 0x12));
  if (f_06073452(param_1) == 0) {
    f_0607349c(0);
    f_060734ee(-1);
  } else if (G<int>(param_1 + 0x30) == (int)*(Ptr<short>)(param_1 + 0x12)) {
    if (G<char>(param_1 + 0x14) == 1) {
      if (*(Ptr<short>)(param_1 + 0x12) == 0) {
        CodeRef{G<uint>(0x06006078)}(100);
        *(Ptr<short>)(param_1 + 6) = *(Ptr<short>)(param_1 + 6) - 1;
        f_060642b8(Ptr<undefined1>(0x06004f04), 0, 0xc20);
        for (int i = 0; i < 5; i++) {
          G<int>(0x06005ae8 + i * 8) = 1;
          G<int>(0x06005aec + i * 8) = 1;
        }
      } else {
        CodeRef{G<uint>(0x06006078)}(0x62);
        *(Ptr<short>)(param_1 + 6) = *(Ptr<short>)(param_1 + 6) - 1;
      }
      f_060672e0();
    }
  } else {
    G<int>(param_1 + 0x30) = (int)*(Ptr<short>)(param_1 + 0x12);
    CodeRef{G<uint>(0x06006078)}(0x7a);
  }
  return 1;
}

// 0x0607367c: menu row 0 (selection copied from the short at +0x1e of param_1): leaving it redraws f_060731a0 in
// palette 1; a change plays 0x7a, stores the new value at +0x1c, redraws it, passes it to the routine at 0x06006130
// and runs f_06072e54. Returns 1.
undefined4 f_0607367c(int param_1)
{
  *(Ptr<undefined2>)(param_1 + 0x12) = *(Ptr<undefined2>)(param_1 + 0x1e);
  f_0607348e(Ptr<undefined2>(param_1 + 0xc), 3, 0, 1);
  if (f_06073452(param_1) == 0) {
    f_060731a0(param_1, 1);
  } else if (G<int>(param_1 + 0x1c) != (int)*(Ptr<short>)(param_1 + 0x12)) {
    CodeRef{G<uint>(0x06006078)}(0x7a);
    G<int>(param_1 + 0x1c) = (int)*(Ptr<short>)(param_1 + 0x12);
    f_060731a0(param_1, 0);
    CodeRef{G<uint>(0x06006130)}(G<uint>(param_1 + 0x1c));
    f_06072e54(param_1);
  }
  return 1;
}

// 0x060736d8: menu row 1 (selection 0..8 from the int at +0x20 of param_1): leaving it redraws f_060731cc in palette
// 1; a change plays 0x7a, stores it, redraws it, keeps it in the byte at 0x06004e42 and passes the level (-0x100 for
// 0, else (value - 5) * 5) to the routine at 0x0600612c. Returns 1.
undefined4 f_060736d8(int param_1)
{
  *(Ptr<short>)(param_1 + 0x12) = (short)G<int>(param_1 + 0x20);
  f_0607348e(Ptr<undefined2>(param_1 + 0xc), 3, 0, 8);
  if (f_06073452(param_1) == 0) {
    f_060731cc(param_1, 1);
  } else if (G<int>(param_1 + 0x20) != (int)*(Ptr<short>)(param_1 + 0x12)) {
    CodeRef{G<uint>(0x06006078)}(0x7a);
    G<int>(param_1 + 0x20) = (int)*(Ptr<short>)(param_1 + 0x12);
    f_060731cc(param_1, 0);
    G<undefined1>(0x06004e42) = (undefined1)G<int>(param_1 + 0x20);
    if (G<int>(param_1 + 0x20) == 0) {
      CodeRef{G<uint>(0x0600612c)}(0xffffff00, 1);
    } else {
      CodeRef{G<uint>(0x0600612c)}((uint)((G<int>(param_1 + 0x20) - 5) * 5), 1);
    }
  }
  return 1;
}

// 0x0607375a: the record numbered by the int at +0x24 of param_1 (class 2) in its table at +0x40.
Ptr<short> f_0607375a(int param_1)
{
  return f_06072e8a(Ptr<short>(G<uint>(param_1 + 0x40)), G<int>(param_1 + 0x24), 2);
}

// 0x0607378c: menu row 2 (selection from the int at +0x24 of param_1, limit the short at +0x3c): leaving it redraws
// f_0607323c in palette 1; a change plays 0x7a, stores it and redraws in palette 0; confirming (byte at +0x14 is 1)
// sets the int at +0x38 and plays the sound numbered by the selected record's short at +2. Returns 1.
undefined4 f_0607378c(int param_1)
{
  *(Ptr<short>)(param_1 + 0x12) = (short)G<int>(param_1 + 0x24);
  f_0607348e(Ptr<undefined2>(param_1 + 0xc), 3, 0, (undefined2)*(Ptr<short>)(param_1 + 0x3c));
  short palette;
  if (f_06073452(param_1) == 0) {
    palette = 1;
  } else {
    if (G<int>(param_1 + 0x24) == (int)*(Ptr<short>)(param_1 + 0x12)) {
      if (G<uchar>(param_1 + 0x14) == 1) {
        G<int>(param_1 + 0x38) = 1;
        const uint play = G<uint>(0x06006078);
        const Ptr<short> record = f_0607375a(param_1);
        CodeRef{play}((uint)(ushort)record[1]);
      }
      return 1;
    }
    CodeRef{G<uint>(0x06006078)}(0x7a);
    palette = 0;
    G<int>(param_1 + 0x24) = (int)*(Ptr<short>)(param_1 + 0x12);
  }
  f_0607323c(param_1, palette);
  return 1;
}

// 0x060737fc: menu row 3 (selection from the int at +0x28 of param_1, limit the short at +0x3e). Leaving it plays
// 0x22 unless the int at +0x38 is set, redraws f_060732a0 in palette 1 and runs f_06073410 on the first entry of the
// table at 0x06063850. A change plays 0x22 likewise, then 0x52 or 0x7a as the routine at 0x06006134 answers for
// 0x06063854, stores it and redraws in palette 0. Confirming (byte at +0x14 is 1) clears +0x38 for the records
// 0x2d, 0x2e and 0x31, runs f_06073410 on the table entry the record's short at +4 names and plays the record's
// sound (short at +2). Returns 1.
undefined4 f_060737fc(int param_1)
{
  *(Ptr<short>)(param_1 + 0x12) = (short)G<int>(param_1 + 0x28);
  f_0607348e(Ptr<undefined2>(param_1 + 0xc), 3, 0, (undefined2)*(Ptr<short>)(param_1 + 0x3e));
  if (f_06073452(param_1) == 0) {
    if (G<int>(param_1 + 0x38) == 0) {
      CodeRef{G<uint>(0x06006078)}(0x22);
    }
    f_060732a0(param_1, 1);
    f_06073410(Ptr<undefined4>(0x06063850));
  } else if (G<int>(param_1 + 0x28) == (int)*(Ptr<short>)(param_1 + 0x12)) {
    if (G<uchar>(param_1 + 0x14) == 1) {
      const Ptr<short> record = f_06072e8a(Ptr<short>(G<uint>(param_1 + 0x40)), G<int>(param_1 + 0x28), 0);
      const ushort sound = (ushort)record[1];
      if (sound == 0x2d || sound == 0x2e || sound == 0x31) {
        G<int>(param_1 + 0x38) = 0;
      }
      f_06073410(Ptr<undefined4>(0x06063850 + (int)record[2] * 8));
      CodeRef{G<uint>(0x06006078)}((uint)(ushort)record[1]);
    }
  } else {
    if (G<int>(param_1 + 0x38) == 0) {
      CodeRef{G<uint>(0x06006078)}(0x22);
    }
    if (CodeRef{G<uint>(0x06006134)}(G<uint>(0x06063854)) == 0) {
      CodeRef{G<uint>(0x06006078)}(0x52);
    } else {
      CodeRef{G<uint>(0x06006078)}(0x7a);
    }
    G<int>(param_1 + 0x28) = (int)*(Ptr<short>)(param_1 + 0x12);
    f_060732a0(param_1, 0);
  }
  return 1;
}

// 0x060738ea: 0 when f_06073452 returns nonzero and the byte at +8 of param_1 is 1 or 2, else 1.
undefined4 f_060738ea(int param_1)
{
  const undefined4 result = f_06073452(param_1);
  if (result != 0) {
    const uchar mode = G<uchar>(param_1 + 8);
    if (mode == 1 || mode == 2) {
      return 0;
    }
  }
  return 1;
}

// 0x0607391c: one step of the menu of param_1: update the highlight, then, unless the byte at +8 is 2 (cancel), run
// the handler of the selected row (table at 0x060638d0) and return its result. On cancel, a pending +0x38 is cleared
// with sound 0x22 (returns 1); else the selection goes to row 4, every row is redrawn in palette 1 and 0 is returned.
undefined4 f_0607391c(int param_1)
{
  f_060732f8(param_1);
  if (G<uchar>(param_1 + 8) != 2) {
    return CodeRef{G<uint>(0x060638d0 + G<int>(param_1 + 0x18) * 4)}((uint)param_1);
  }
  if (G<int>(param_1 + 0x38) == 1) {
    CodeRef{G<uint>(0x06006078)}(0x22);
    G<int>(param_1 + 0x38) = 0;
    return 1;
  }
  G<int>(param_1 + 0x18) = 4;
  f_060732f8(param_1);
  f_060731a0(param_1, 1);
  f_060731cc(param_1, 1);
  f_060732a0(param_1, 1);
  f_0607323c(param_1, 1);
  return 0;
}

// 0x06073988: set up the menu block at 0x060766e8: the routine at +0x1c4 of the table at 0x06002000 (0x1e), the four
// background masks, string 0x06075218 and f_060728de(0); the record table (pointer +0x40, count +0x3c, from the data at
// 0x0023ec00) is searched for the class-2 record whose short at +2 equals the routine 0x06006148's answer, whose
// index becomes the selection at +0x24; the rest of the block is cleared (rows at +0x1c.. from the routine
// 0x06006130), the menu drawn with f_06073186, f_060733a0 and the four rows in palette 1, f_0607313a(0) and
// f_06073036(0), the routine 0x06006018 (1) run and the state at 0x060630bc stepped.
void f_06073988()
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(0x1e);
  f_060714e0();
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_0606989a(0x20, 0, 0, 0x58, 0x40);
  CodeRef{G<uint>(0x060060f8)}(0x06075218);
  f_060728de(0);
  G<int>(0x06076700) = 0;
  G<int>(0x0607671c) = 0;
  G<uint>(0x06076728) = 0x0023ec04;
  G<ushort>(0x06076724) = G<ushort>(0x0023ec00);
  G<short>(0x06076726) = G<short>(0x0023ec02);
  G<int>(0x06076720) = 0;
  for (int i = 0; i < 6; i++) {
    G<int>(0x06076704 + i * 4) = 0;
  }
  G<uint>(0x06076704) = CodeRef{G<uint>(0x06006130)}(0xffffffff);
  const uint wanted = CodeRef{G<uint>(0x06006148)}(0xffffffff);
  for (int index = 0; index < (int)(G<ushort>(0x06076724) + 1); index++) {
    const Ptr<short> record = f_06072e8a((Ptr<short>)G<uint>(0x06076728), index, 2);
    if (wanted == (ushort)record[1]) {
      G<int>(0x0607670c) = index;
      break;
    }
  }
  G<int>(0x06076708) = (int)G<char>(0x06004e42);
  G<short>(0x060766e8) = 2;
  G<short>(0x060766ee) = 0;
  G<byte>(0x060766f0) = 0;
  G<short>(0x060766ea) = 0;
  G<short>(0x060766ec) = 4;
  if (G<char>(0x06004e5b) == 1 && extras::unlock_saturn() >= 2 && (G<ushort>(0x06006610) & 0x40) == 0x40) {
    G<short>(0x060766ec) = 5;
  }
  f_06073186();
  f_060733a0();
  f_060731a0(0x060766e8, 1);
  f_060731cc(0x060766e8, 1);
  f_0607323c(0x060766e8, 1);
  f_060732a0(0x060766e8, 1);
  f_0607313a(0);
  f_06073036(0);
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
}

// 0x06073b16: one step of the block at 0x060766e8: f_060713e8, then the routine at 0x06006148 with the short at +2
// of the record f_0607375a names; when f_0607391c does not return 1 (a row was chosen) run f_06073410 on the first
// table entry, play sounds 0x22 and 0x62, f_0607313a(1) and step the state at 0x060630bc. Then f_06073036(1).
void f_06073b16()
{
  f_060713e8(P<ushort>(0x060766e8));
  const Ptr<short> record = f_0607375a(0x060766e8);
  CodeRef{G<uint>(0x06006148)}((uint)(ushort)record[1]);
  if (f_0607391c(0x060766e8) != 1) {
    f_06073410(Ptr<undefined4>(0x06063850));
    CodeRef{G<uint>(0x06006078)}(0x22);
    CodeRef{G<uint>(0x06006078)}(0x62);
    f_0607313a(1);
    G<int>(0x060630bc) = G<int>(0x060630bc) + 1;
  }
  f_06073036(1);
}

// 0x06073b94: run f_060672e0, the routine at +0x1c4 of the table at 0x06002000 (0x19), blank the four masks and set the
// state at 0x060630bc to 9.
void f_06073b94()
{
  f_060672e0();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(0x19);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x58, 0x40);
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_0606989a(0x20, 0, 0, 0x58, 0x40);
  G<int>(0x060630bc) = 9;
}

}  // namespace spe::game
