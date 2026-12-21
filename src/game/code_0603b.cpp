// Ported from the decompiled main program (docs/porting.md): functions at 0x0603B000-0x0603BFFF, in address order.
#include "game/functions.h"

namespace spe::game {

// 0x0603b094: SCL: start a fade of three halfword channels from param_4[0..2] to param_5[0..2] over param_3 steps
// (0: one step of +-1 per vblank). Fills the delta (0x06047fbc..fc0), the start/target copies (0x06047fc2..fcc) and the
// per-channel step sizes (0x06047fbc..fc0, each the delta divided by the step count, or +-1), then sets the fade state 3.
void f_0603b094(undefined4 param_1, int param_2, uint param_3, Ptr<short> param_4, Ptr<short> param_5)
{
  if (G<byte>(0x06047fd0) != 0) {
    return;
  }
  if (param_2 == 0 && param_3 == 0) {
    return;
  }
  G<uint>(0x06047fa8) = (uint)param_1;
  G<int>(0x06047fac) = param_2;
  for (int i = 0; i < 3; i++) {
    const short from = param_4[i];
    const short to = param_5[i];
    const short delta = (short)(to - from);
    G<short>(0x06047fbc + i * 2) = delta;
    G<short>(0x06047fc2 + i * 2) = delta;
    G<short>(0x06047fc8 + i * 2) = to;
  }
  for (int i = 0; i < 3; i++) {
    const uint addr = 0x06047fbc + i * 2;
    const int delta = G<short>(addr);
    const uint mag = (uint)(delta < 0 ? -delta : delta);
    if (param_3 != 0 && mag > param_3) {
      G<short>(addr) = (short)f_06019718((int)param_3, delta);
    } else {
      G<short>(addr) = delta > 0 ? 1 : -1;
    }
  }
  if (param_3 != 0) {
    G<int>(0x06047fac) = 0;
  }
  G<byte>(0x06047fd0) = 3;
  G<int>(0x06047fb0) = G<int>(0x06047fac);
}

// 0x0603b1e8: reset all the register-shadow blocks and clear the state words at 0x06047f84..0x06047fa4
void f_0603b1e8()
{
  f_0603b7c8();
  f_0603b7ee();
  f_0603b814();
  f_0603b82a();
  f_0603b842();
  f_0603b85a();
  Ptr<uint> p = P<uint>(0x06047f84);
  for (int i = 0; i < 4; i++) {
    p[0] = 0;
    p[1] = 0;
    p += 2;
  }
  G<uint>(0x06047fa4) = 0;
  G<byte>(0x06047fd0) = 0;
}

// 0x0603b228: bits 12-13 of the halfword at 0x06047246
int f_0603b228()
{
  return (G<ushort>(0x06047246) & 0x3000) >> 12;
}

// 0x0603b24c: clear a flag byte
void f_0603b24c()
{
  G<byte>(0x06047fd0) = 0;
}

// 0x0603b254: SCL: set the colour calculation ratio param_2 (0..31; 32 and up turns it off) of the screens in
// param_1 in the ratio shadows (0x06047f5a..0x06047f66) and the enable bits of CCCTL (0x06047f48)
void f_0603b254(uint param_1, uint param_2)
{
  const uint ratio = param_2 & 0xff;
  Ref<byte> dirty = G<byte>(0x06047f7c);
  Ref<ushort> ccctl = G<ushort>(0x06047f48);
  dirty |= 0x80;
  ccctl &= 0xfdff;
  dirty |= 0x80;
  ccctl &= 0xfeff;
  // The sprite bits 8..15: one ratio for all.
  for (uint bit = 0x100; bit <= 0x8000; bit <<= 1) {
    if ((bit & param_1) == 0) {
      continue;
    }
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xffbf) | 0x40);
      dirty |= 0x10;
      G<ushort>(0x06047f60) = (ushort)((G<ushort>(0x06047f60) & 0xff) | (ratio << 8));
    } else {
      dirty |= 0x80;
      ccctl &= 0xffbf;
    }
  }
  if ((param_1 & 4) != 0 || (param_1 & 2) != 0) {
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xfffe) | 1);
      dirty |= 0x08;
      G<ushort>(0x06047f62) = (ushort)((G<ushort>(0x06047f62) & 0xff00) | ratio);
    } else {
      dirty |= 0x80;
      ccctl &= 0xfffe;
    }
  }
  if ((param_1 & 8) != 0 || (param_1 & 0x80) != 0) {
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xfffd) | 2);
      dirty |= 0x08;
      G<ushort>(0x06047f62) = (ushort)((G<ushort>(0x06047f62) & 0xff) | (ratio << 8));
    } else {
      dirty |= 0x80;
      ccctl &= 0xfffd;
    }
  }
  if ((param_1 & 0x10) != 0) {
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xfffb) | 4);
      dirty |= 0x08;
      G<ushort>(0x06047f64) = (ushort)((G<ushort>(0x06047f64) & 0xff00) | ratio);
    } else {
      dirty |= 0x80;
      ccctl &= 0xfffb;
    }
  }
  if ((param_1 & 0x20) != 0) {
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xfff7) | 8);
      dirty |= 0x08;
      G<ushort>(0x06047f64) = (ushort)((G<ushort>(0x06047f64) & 0xff) | (ratio << 8));
    } else {
      dirty |= 0x80;
      ccctl &= 0xfff7;
    }
  }
  if ((param_1 & 1) != 0) {
    if (ratio < 0x20) {
      dirty |= 0x80;
      ccctl = (ushort)((ccctl & 0xffef) | 0x10);
      dirty |= 0x08;
      G<ushort>(0x06047f66) = (ushort)ratio;
    } else {
      dirty |= 0x80;
      ccctl &= 0xffef;
    }
  }
}

// 0x0603b4f8: SCL vblank step of the running fade (0x06047fd0: 1 stop, 2 colour calculation ratio towards
// 0x06047fcf, 3 colour offset by steps towards 0), one step every 0x06047fac + 1 frames
void f_0603b4f8()
{
  const uint state = G<byte>(0x06047fd0);
  if (state == 1) {
    G<byte>(0x06047fd0) = 0;
    return;
  }
  if (state == 2) {
    if (G<uint>(0x06047fac) > G<uint>(0x06047fb0)) {
      G<uint>(0x06047fb0) = G<uint>(0x06047fb0) + 1;
      return;
    }
    Ref<byte> cur = G<byte>(0x06047fce);
    const auto sx = [](byte v) { return (uint)(int)(signed char)v; };
    if (G<byte>(0x06047fd1) != 0) {
      cur = (byte)(cur + 1);
      if (sx(cur) >= sx(G<byte>(0x06047fcf))) {
        cur = G<byte>(0x06047fcf).get();
        G<byte>(0x06047fd0) = 0;
      }
    } else {
      cur = (byte)(cur - 1);
      if (sx(cur) <= sx(G<byte>(0x06047fcf))) {
        cur = G<byte>(0x06047fcf).get();
        G<byte>(0x06047fd0) = 0;
      }
    }
    for (uint bit = 1, i = 0; i < 6; i++, bit <<= 1) {
      if ((G<uint>(0x06047fa8) & bit) != 0) {
        f_0603b254(bit, sx(cur));
      }
    }
    for (uint bit = 0x80, i = 0; i < 9; i++, bit <<= 1) {
      if ((G<uint>(0x06047fa8) & bit) != 0) {
        f_0603b254(bit, sx(cur));
      }
    }
    G<uint>(0x06047fb0) = 0;
    return;
  }
  if (state == 3) {
    if (G<uint>(0x06047fac) > G<uint>(0x06047fb0)) {
      G<uint>(0x06047fb0) = G<uint>(0x06047fb0) + 1;
      return;
    }
    Ref<short> r = G<short>(0x06047fc2), g = G<short>(0x06047fc4), b = G<short>(0x06047fc6);
    Ref<short> dr = G<short>(0x06047fbc), dg = G<short>(0x06047fbe), db = G<short>(0x06047fc0);
    r = (short)(r - dr);
    g = (short)(g - dg);
    b = (short)(b - db);
    if (dr > 0) {
      if (r <= 0) {
        dr = 0;
      }
    } else if (r >= 0) {
      dr = 0;
    }
    if (dg > 0) {
      if (g <= 0) {
        dg = 0;
      }
    } else if (g >= 0) {
      dg = 0;
    }
    if (db > 0) {
      if (b <= 0) {
        db = 0;
      }
    } else if (b >= 0) {
      db = 0;
    }
    f_0603b6e6(G<int>(0x06047fa8), dr, dg, db);
    if (dr == 0 && dg == 0 && db == 0) {
      G<byte>(0x06047fd0) = 0;
      Ref<byte> dirty = G<byte>(0x06047f7c);
      if (G<int>(0x06047fa8) == 0) {
        dirty |= 4;
        G<ushort>(0x06047f6e) = G<ushort>(0x06047fc8).get();
        dirty |= 4;
        G<ushort>(0x06047f70) = G<ushort>(0x06047fca).get();
        dirty |= 4;
        G<ushort>(0x06047f72) = G<ushort>(0x06047fcc).get();
      } else {
        dirty |= 4;
        G<ushort>(0x06047f74) = G<ushort>(0x06047fc8).get();
        dirty |= 4;
        G<ushort>(0x06047f76) = G<ushort>(0x06047fca).get();
        dirty |= 4;
        G<ushort>(0x06047f78) = G<ushort>(0x06047fcc).get();
      }
    }
    G<uint>(0x06047fb0) = 0;
  }
}

// 0x0603b6e6: SCL: add (param_2, param_3, param_4) to the colour offset set A (param_1 == 0) or B, each kept as a
// 9-bit signed value before the add, and flag the shadows dirty
void f_0603b6e6(int param_1, short param_2, short param_3, short param_4)
{
  const uint base = param_1 == 0 ? 0x06047f6e : 0x06047f74;
  const short add[3] = {param_2, param_3, param_4};
  for (int i = 0; i < 3; i++) {
    int v = G<ushort>(base + i * 2) & 0x1ff;
    if (v > 0xff) {
      v -= 0x200;
    }
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 4;
    G<ushort>(base + i * 2) = (ushort)(v + add[i]);
  }
}

// 0x0603b7c8: reset the first register-shadow block (0x06047f3c..) and flag it dirty (bit 7 of 0x06047f7c)
void f_0603b7c8()
{
  G<ushort>(0x06047f3c) = 0x3027;
  G<ushort>(0x06047f40) = 0;
  G<ushort>(0x06047f42) = 0;
  G<ushort>(0x06047f44) = 0;
  G<ushort>(0x06047f46) = 0;
  G<ushort>(0x06047f48) = 0x100;
  G<ushort>(0x06047f4a) = 0;
  G<ushort>(0x06047f3e) = 0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x80;
}

// 0x0603b7ee: mask four shadow halfwords to 0xf0f0 and flag them dirty (bit 6)
void f_0603b7ee()
{
  G<ushort>(0x06047f4c) = G<ushort>(0x06047f4c) & 0xf0f0;
  G<ushort>(0x06047f4e) = G<ushort>(0x06047f4e) & 0xf0f0;
  G<ushort>(0x06047f50) = G<ushort>(0x06047f50) & 0xf0f0;
  G<ushort>(0x06047f52) = G<ushort>(0x06047f52) & 0xf0f0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
}

// 0x0603b814: clear three shadow halfwords and flag them dirty (bit 5)
void f_0603b814()
{
  G<ushort>(0x06047f54) = 0;
  G<ushort>(0x06047f56) = 0;
  G<ushort>(0x06047f58) = 0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
}

// 0x0603b82a: clear four shadow halfwords and flag them dirty (bit 4)
void f_0603b82a()
{
  G<ushort>(0x06047f5a) = 0;
  G<ushort>(0x06047f5c) = 0;
  G<ushort>(0x06047f5e) = 0;
  G<ushort>(0x06047f60) = 0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x10;
}

// 0x0603b842: clear four shadow halfwords and flag them dirty (bit 3)
void f_0603b842()
{
  G<ushort>(0x06047f62) = 0;
  G<ushort>(0x06047f64) = 0;
  G<ushort>(0x06047f66) = 0;
  G<ushort>(0x06047f68) = 0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 8;
}

// 0x0603b85a: mask two shadow halfwords to 0xff80, clear six more and flag them dirty (bit 2)
void f_0603b85a()
{
  G<ushort>(0x06047f6a) = G<ushort>(0x06047f6a) & 0xff80;
  G<ushort>(0x06047f6c) = G<ushort>(0x06047f6c) & 0xff80;
  G<ushort>(0x06047f6e) = 0;
  G<ushort>(0x06047f70) = 0;
  G<ushort>(0x06047f72) = 0;
  G<ushort>(0x06047f74) = 0;
  G<ushort>(0x06047f76) = 0;
  G<ushort>(0x06047f78) = 0;
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 4;
}

// 0x0603b8e4: reset a block of library state words (a halfword, then words; 0x06041898 is set to 1)
void f_0603b8e4()
{
  G<ushort>(0x06041894) = 0;
  G<int>(0x06041898) = 1;
  G<int>(0x0604189c) = 0;
  G<int>(0x060418a0) = 0;
  G<int>(0x060418a4) = 0;
  G<int>(0x060418a8) = 0;
  G<int>(0x060418b0) = 0;
  G<int>(0x06047fd8) = 0;
}

// 0x0603b90a: reset library state (f_0603a6d8), then clear 0x060418a4 and set 0x060418ac to 1
void f_0603b90a()
{
  f_0603a6d8();
  G<int>(0x060418a4) = 0;
  G<int>(0x060418ac) = 1;
}

// 0x0603b922: clear two library state words
void f_0603b922()
{
  G<int>(0x060418ac) = 0;
  G<int>(0x060418a8) = 0;
}

// 0x0603b960: SCL: set up line/window parameter set param_1 (0 or 1): its start and end points (param_5..8; x
// doubled below 352-dot width), the window enable bits for the screens in param_2/param_4 and the sprite window
// param_3 in the window control shadow (0x06047308), and the window mode word (0x060472e8)
uint f_0603b960(uint param_1, int param_2, uint param_3, int param_4, short param_5, short param_6, short param_7,
                short param_8)
{
  const uint set = param_1 & 0xff;
  uint start, end;
  byte in_or, out_and, mode_or, mode_and;
  if (set == 0) {
    G<uint>(0x06047310) = 0;
    start = 0x060472f8;
    end = 0x060472fc;
    in_or = 1;
    out_and = 0xfe;
    mode_or = 2;
    mode_and = 0xfd;
  } else if (set == 1) {
    G<uint>(0x06047314) = 0;
    start = 0x06047300;
    end = 0x06047304;
    in_or = 4;
    out_and = 0xfb;
    mode_or = 8;
    mode_and = 0xf7;
  } else {
    return set;
  }
  if (G<ushort>(0x06041856) > 0x160) {
    G<short>(start) = param_5;
    G<short>(end) = param_7;
  } else {
    G<short>(start) = (short)(param_5 << 1);
    G<short>(end) = (short)(param_7 << 1);
  }
  G<short>(start + 2) = param_6;
  G<short>(end + 2) = param_8;
  if ((param_2 | (int)param_3) != 0) {
    f_0603c090((uint)param_2, param_3, P<byte>(0x06047308), 0x80, 0x7f);
  }
  if ((param_4 | (int)param_3) != 0) {
    f_0603c090((uint)param_4, param_3, P<byte>(0x06047308), in_or, out_and);
  }
  f_0603c090(param_3, 0xffffffff, P<byte>(0x06047308), mode_or, mode_and);
  uint r = 0;
  if ((param_3 & 0x10000) != 0) {
    G<ushort>(0x060472e8) = 3;
  } else {
    r = G<ushort>(0x06047cf8);
    G<ushort>(0x060472e8) = G<ushort>(0x06047cf8).get();
  }
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
  return r;
}

// 0x0603ba90: set one of two sets of three halfwords (param_1 = 0 or not) and update the enable/select bits of the
// shadow pair 0x06047f6a/0x06047f6c for each flag set in param_2
void f_0603ba90(int param_1, uint param_2, undefined2 param_3, undefined2 param_4, undefined2 param_5)
{
  if (param_1 == 0) {
    G<undefined2>(0x06047f72) = param_5;
    G<undefined2>(0x06047f6e) = param_3;
    G<undefined2>(0x06047f70) = param_4;
  }
  else {
    G<undefined2>(0x06047f78) = param_5;
    G<undefined2>(0x06047f74) = param_3;
    G<undefined2>(0x06047f76) = param_4;
  }
  // flag in param_2 -> bit in the shadows
  static const struct { uint flag; ushort bit; int shift; } kMap[] = {
    {0x100, 0x40, 6}, {4, 1, 0}, {8, 2, 1}, {0x10, 4, 2}, {0x20, 8, 3}, {1, 0x10, 4}, {0x80000, 0x20, 5},
  };
  for (const auto& m : kMap) {
    if ((param_2 & m.flag) == 0) {
      G<ushort>(0x06047f6a) = G<ushort>(0x06047f6a) & ~m.bit;
    }
    else {
      G<ushort>(0x06047f6a) = G<ushort>(0x06047f6a) & ~m.bit | m.bit;
      G<ushort>(0x06047f6c) = G<ushort>(0x06047f6c) & ~m.bit | (ushort)(param_1 << m.shift);
    }
  }
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 4;
}

// 0x0603bc98: initialise the backup library through the BIOS (BUP_Init, slot 0x06000358) with the reset button
// held off, then the BUP_Stat check (0x0603bdcc): when it fails, halfword +8 of param_3 = 3; returns the check's
// result
int f_0603bc98(undefined4 param_1, undefined4 param_2, int param_3)
{
  G<int>(0x06047fec) = 0;
  const uint mask = f_0603bcd8();
  CodeRef{G<uint>(0x06000358)}(param_1, param_2, param_3);
  f_0603bd28(mask);
  const int r = (int)f_0603bdcc();
  if (r != 0) {
    G<ushort>(param_3 + 8) = 3;
  }
  return r;
}

// 0x0603bcd8: enter a backup library call: raise the interrupt mask and, on the outermost entry (count at
// 0x06047fec), take the BIOS handlers (0x0603bd76) and disable the reset button (SMPC RESDISA); returns the old
// interrupt mask (the port does not model the SH-2 status register: 0)
uint f_0603bcd8()
{
  G<int>(0x06047fec) = G<int>(0x06047fec) + 1;
  if (G<int>(0x06047fec) == 1) {
    f_0603bd76();
    while ((G<byte>(0x20100063) & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = 0x1a;
    while ((G<byte>(0x20100063) & 1) != 0) {
    }
  }
  return 0;
}

// 0x0603bd28: leave a backup library call: on the outermost exit re-enable the reset button (SMPC RESENAB) and
// give the BIOS handlers back (0x0603bd8e); the interrupt mask param_1 is restored (not modelled); returns the
// status register's low byte as it then is
uint f_0603bd28(uint param_1)
{
  G<int>(0x06047fec) = G<int>(0x06047fec) + -1;
  if (G<int>(0x06047fec) == 0) {
    while ((G<byte>(0x20100063) & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = 0x19;
    while ((G<byte>(0x20100063) & 1) != 0) {
    }
    f_0603bd8e();
  }
  return (param_1 & 0xf) << 4;
}

// 0x0603bd76: save the two handler pointers at 0x06000340/0x06000344 and point both at 0x0603bda0
void f_0603bd76()
{
  G<int>(0x06047fe4) = G<int>(0x06000340);
  G<int>(0x06000340) = 0x0603bda0;
  G<int>(0x06047fe8) = G<int>(0x06000344);
  G<int>(0x06000344) = 0x0603bda0;
}

// 0x0603bd8e: restore the two handler pointers saved by f_0603bd76
void f_0603bd8e()
{
  G<int>(0x06000340) = G<int>(0x06047fe4);
  G<int>(0x06000344) = G<int>(0x06047fe8);
}

// 0x0603bda0 (no Ghidra function: the empty handler 0x0603BD76 puts at 0x06000340 / 0x06000344; rts): nothing.
void f_0603bda0()
{
}

// 0x0603bdcc: 0 when BUP_Stat (0x0603be48) on device 2 returns 1, else 1
undefined4 f_0603bdcc()
{
  SatStack frame;
  Ptr<undefined4> stat = frame.alloc<undefined4>(7);
  if (f_0603be48(2, 0, stat.addr) == 1) {
    return 0;
  }
  return 1;
}

// 0x0603be48: backup library call through BIOS table slot +0x0c (BUP_Stat), reset button held off
undefined4 f_0603be48(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  const uint mask = f_0603bcd8();
  const undefined4 r = CodeRef{G<uint>(G<uint>(0x06000354) + 0xc)}(param_1, param_2, param_3);
  f_0603bd28(mask);
  return r;
}

// 0x0603be7a: backup library call through BIOS table slot +0x10 (BUP_Write), reset button held off
undefined4 f_0603be7a(undefined4 param_1, undefined4 param_2, undefined4 param_3, char param_4)
{
  const uint mask = f_0603bcd8();
  const undefined4 r = CodeRef{G<uint>(G<uint>(0x06000354) + 0x10)}(param_1, param_2, param_3, (int)param_4);
  f_0603bd28(mask);
  return r;
}

// 0x0603beb0: backup library call through BIOS table slot +0x14 (BUP_Read), reset button held off
undefined4 f_0603beb0(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  const uint mask = f_0603bcd8();
  const undefined4 r = CodeRef{G<uint>(G<uint>(0x06000354) + 0x14)}(param_1, param_2, param_3);
  f_0603bd28(mask);
  return r;
}

// 0x0603bf10: backup library call through BIOS table slot +0x1c (BUP_Dir), reset button held off
undefined4 f_0603bf10(undefined4 param_1, undefined4 param_2, short param_3, undefined4 param_4)
{
  const uint mask = f_0603bcd8();
  const undefined4 r = CodeRef{G<uint>(G<uint>(0x06000354) + 0x1c)}(param_1, param_2, (int)param_3, param_4);
  f_0603bd28(mask);
  return r;
}

// 0x0603bfc2: backup library call through BIOS table slot +0x28 (BUP_SetDate), reset button held off
undefined4 f_0603bfc2(undefined4 param_1)
{
  const uint mask = f_0603bcd8();
  const undefined4 r = CodeRef{G<uint>(G<uint>(0x06000354) + 0x28)}(param_1);
  f_0603bd28(mask);
  return r;
}

// 0x0603bff0: read a 3-bit field of the shadow halfwords 0x06047f40/0x06047f42 selected by the id in param_1
uint f_0603bff0(Ptr<undefined> param_1)
{
  uint v = G<ushort>(0x06047f40);
  if (param_1 == (Ptr<undefined>)0x1) {
    return G<ushort>(0x06047f42) & 7;
  }
  if ((param_1 == (Ptr<undefined>)0x2) || (param_1 == (Ptr<undefined>)0x4)) {
    return v & 7;
  }
  if (param_1 != (Ptr<undefined>)0x8) {
    if (param_1 == (Ptr<undefined>)0x10) {
      return (int)(v & 0x700) >> 8;
    }
    if (param_1 == (Ptr<undefined>)0x20) {
      return (int)(v & 0x7000) >> 12;
    }
    if (param_1 != (Ptr<undefined>)0x80) {
      if (param_1 != (Ptr<undefined>)0x100) {
        if (param_1 == P<undefined1>(0x00040000)) {
          return G<uint>(0x06047f80);
        }
        return 0;
      }
      return (int)(G<ushort>(0x06047f42) & 0x70) >> 4;
    }
  }
  return (int)(v & 0x70) >> 4;
}

}  // namespace spe::game
