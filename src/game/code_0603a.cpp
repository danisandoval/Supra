// Ported from the decompiled main program (docs/porting.md): functions at 0x0603A000-0x0603AFFF, in address order.
#include "game/functions.h"

namespace spe::game {

// 0x0603a0f2: set the mode word at 0x06041850 and clear the flag halfword at 0x06041854 if it was 1
void f_0603a0f2(undefined4 param_1)
{
  if (G<short>(0x06041854) == 1) {
    G<short>(0x06041854) = 0;
  }
  G<undefined4>(0x06041850) = param_1;
}

// 0x0603a106: set the flag halfword at 0x06041854 if it was 0
void f_0603a106()
{
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
}

// 0x0603a140: SCL: set the scroll position (param_1, param_2) of the screen selected at 0x06041850 in its register
// shadow (RBG0/RBG1: the rotation parameters, with param_3 kept at 0x06047cf0/4 when a coefficient table is set;
// NBG0/1: 16.16 words; NBG2/3: integer halfwords); returns the offset written (or the screen)
int f_0603a140(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  const int screen = G<int>(0x06041850);
  if (screen == 1) {
    G<undefined4>(0x06047400) = param_1;
    G<undefined4>(0x06047404) = param_2;
    G<undefined4>(0x06047cf0) = G<int>(0x06047cc8) != 0 ? param_3 : 0;
    return 0x48;
  }
  if (screen == 2) {
    G<undefined4>(0x06047480) = param_1;
    G<undefined4>(0x06047484) = param_2;
    G<undefined4>(0x06047cf4) = G<int>(0x06047ccc) != 0 ? param_3 : 0;
    return 0x48;
  }
  if (screen == 4) {
    G<undefined4>(0x060472a8) = param_1;
    G<undefined4>(0x060472ac) = param_2;
    return 4;
  }
  if (screen == 8) {
    G<undefined4>(0x060472b8) = param_1;
    G<undefined4>(0x060472bc) = param_2;
    return 8;
  }
  if (screen == 0x10) {
    G<short>(0x060472c8) = (short)(param_1 >> 16);
    G<short>(0x060472ca) = (short)(param_2 >> 16);
    return 0x22;
  }
  if (screen == 0x20) {
    G<short>(0x060472cc) = (short)(param_1 >> 16);
    G<short>(0x060472ce) = (short)(param_2 >> 16);
    return 0x26;
  }
  return screen;
}

// 0x0603a2c8: SCL: set the scale (param_1, param_2, 16.16) of the screen selected at 0x06041850: its reduction
// (the reciprocal) in the register shadow; NBG0/1 clamped to 1/4..255; returns the offset written (or the screen)
int f_0603a2c8(Ptr<undefined> param_1, Ptr<undefined> param_2)
{
  int x = (int)param_1.addr;
  int y = (int)param_2.addr;
  const int screen = G<int>(0x06041850);
  if (screen == 1 || screen == 2) {
    x = f_06018b94(0x200000, x);
    y = f_06018b94(0x200000, y);
  } else if (screen == 4 || screen == 8) {
    if (x > 0xff0000) {
      x = 0xff0000;
    } else if (x < 0x4000) {
      x = 0x4000;
    } else if (x == 0) {
      x = 0x10000;
    }
    if (y > 0xff0000) {
      y = 0xff0000;
    } else if (y < 0x4000) {
      y = 0x4000;
    } else if (y == 0) {
      y = 0x10000;
    }
    x = f_06018b94(0x10000, x);
    y = f_06018b94(0x10000, y);
  }
  const int sel = G<int>(0x06041850);
  if (sel == 1) {
    G<int>(0x06047408) = x;
    G<int>(0x0604740c) = y;
    G<uint>(0x06047318) = 0x200000;
    return 0x50;
  }
  if (sel == 2) {
    G<int>(0x06047488) = x;
    G<int>(0x0604748c) = y;
    G<uint>(0x0604731c) = 0x200000;
    return 0x50;
  }
  if (sel == 4) {
    G<int>(0x060472b0) = x;
    G<int>(0x060472b4) = y;
  } else if (sel == 8) {
    G<int>(0x060472c0) = x;
    G<int>(0x060472c4) = y;
  }
  return sel;
}

// 0x0603a430: SCL: send the VDP2 register shadow at 0x06047238 to the VDP2: TVMD, EXTEN and VRSIZE written, TVSTAT,
// HCNT and VCNT read back, then the rest by SCU indirect DMA (level 0) from the table it builds at 0x06047340
void f_0603a430()
{
  G<ushort>(0x25f80000) = G<ushort>(0x06047238);
  G<ushort>(0x25f80002) = G<ushort>(0x0604723a);
  G<ushort>(0x0604723c) = G<ushort>(0x25f80004);
  G<ushort>(0x25f80006) = G<ushort>(0x0604723e);
  G<ushort>(0x06047240) = G<ushort>(0x25f80008);
  G<ushort>(0x06047242) = G<ushort>(0x25f8000a);
  const uint table = 0x06047374 & 0xffffffc0u;
  G<uint>(0x06047330) = table;
  G<uint>(table) = 0x1c;
  G<uint>(table + 4) = 0x25f8000c;
  G<uint>(table + 8) = 0x06047244;
  G<uint>(table + 12) = 0x48;
  G<uint>(table + 16) = 0x25f80028;
  G<uint>(table + 20) = 0x06047260;
  G<uint>(table + 24) = 0x40;
  G<uint>(table + 28) = 0x25f80070;
  G<uint>(table + 32) = 0x060472a8;
  G<uint>(table + 36) = 0x10;
  G<uint>(table + 40) = 0x25f800b0;
  G<uint>(table + 44) = 0x060472e8;
  G<uint>(table + 48) = 0x20;
  G<uint>(table + 52) = 0x25f800c0;
  G<uint>(table + 56) = 0x060472f8u | 0x80000000u;
  G<uint>(0x25fe0050) = 0;
  G<uint>(0x25fe0044) = G<uint>(0x06047330);
  G<uint>(0x25fe004c) = 0x101;
  G<uint>(0x25fe0054) = 0x01000007;
  G<uint>(0x25fe0050) = 0x101;
  // A short delay loop on a stack counter (rule 3: nothing).
  G<uint>(0x25fe0050) = 0;
}

// 0x0603a55c: SCL: copy the rotation parameter tables to VRAM by SCU DMA (level 0) where flagged (0x06047cc4 for
// table A, 0x06047cc6 for table B), and the line colour / coefficient block for 1 or 2 screens (0x0604185a)
Ptr<undefined4> f_0603a55c()
{
  if (G<short>(0x06047cc4) != 0 && G<uint>(0x06047cc8) != 0) {
    G<uint>(0x25fe0050) = 0;
    G<uint>(0x25fe0040) = 0x060474bc;
    G<uint>(0x25fe0044) = G<uint>(0x06047cc8);
    G<uint>(0x25fe0048) = G<uint>(0x06047cbc) << 2;
    G<uint>(0x25fe004c) = 0x101;
    G<uint>(0x25fe0054) = 7;
    G<uint>(0x25fe0050) = 0x101;
    // Two delay loops (rule 3: nothing).
    G<uint>(0x25fe0050) = 0;
    G<short>(0x06047cc4) = 0;
  }
  if (G<short>(0x06047cc6) != 0 && G<uint>(0x06047ccc) != 0) {
    G<uint>(0x25fe0050) = 0;
    G<uint>(0x25fe0040) = 0x060478bc;
    G<uint>(0x25fe0044) = G<uint>(0x06047ccc);
    G<uint>(0x25fe0048) = G<uint>(0x06047cc0) << 2;
    G<uint>(0x25fe004c) = 0x101;
    G<uint>(0x25fe0054) = 7;
    G<uint>(0x25fe0050) = 0x101;
    G<uint>(0x25fe0050) = 0;
    G<short>(0x06047cc6) = 0;
  }
  const uint n = G<ushort>(0x0604185a);
  if (n == 1 || n == 2) {
    G<uint>(0x25fe0048) = n << 7;
    G<uint>(0x25fe0050) = 0;
    G<uint>(0x25fe0040) = 0x060473bc;
    G<uint>(0x25fe0044) = G<uint>(0x06047cdc);
    G<uint>(0x25fe004c) = 0x101;
    G<uint>(0x25fe0054) = 7;
    G<uint>(0x25fe0050) = 0x101;
    G<uint>(0x25fe0050) = 0;
    return P<undefined4>(0x06047cdc);
  }
  return P<undefined4>(n);
}

// 0x0603a6d8: SCL vblank work: send the register shadow when flagged (0x06041854), the rotation tables
// (0x06047cfa), run the colour fade (0x06047fd0), copy the dirty colour/priority shadow blocks (bits of 0x06047f7c)
// to the VDP2 registers, then the queued VRAM writes (0x0603aad2)
void f_0603a6d8()
{
  if (G<short>(0x06041854) != 0) {
    f_0603a430();
    G<short>(0x06041854) = 0;
  }
  if (G<byte>(0x06047cfa) != 0) {
    f_0603a55c();
    G<byte>(0x06047cfa) = 0;
  }
  if (G<byte>(0x06047fd0) != 0) {
    f_0603b4f8();
  }
  const uint flags = 0x06047f7c;
  if ((G<byte>(flags) & 0x80) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x0604187c)), P<undefined2>(0x06047f3c), 0x10);
    G<byte>(flags) = G<byte>(flags) & 0x7f;
  }
  if ((G<byte>(flags) & 0x40) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x06041880)), P<undefined2>(0x06047f4c), 8);
    G<byte>(flags) = G<byte>(flags) & 0xbf;
  }
  if ((G<byte>(flags) & 0x20) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x06041884)), P<undefined2>(0x06047f54), 6);
    G<byte>(flags) = G<byte>(flags) & 0xdf;
  }
  if ((G<byte>(flags) & 0x10) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x06041888)), P<undefined2>(0x06047f5a), 8);
    G<byte>(flags) = G<byte>(flags) & 0xef;
  }
  if ((G<byte>(flags) & 8) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x0604188c)), P<undefined2>(0x06047f62), 8);
    G<byte>(flags) = G<byte>(flags) & 0xf7;
  }
  if ((G<byte>(flags) & 4) != 0) {
    f_0603a7a8(P<undefined2>(G<uint>(0x06041890)), P<undefined2>(0x06047f6a), 0x10);
    G<byte>(flags) = G<byte>(flags) & 0xfb;
  }
  f_0603aad2();
}

// 0x0603a7a8: copy param_3 / 2 halfwords from param_2 to param_1
void f_0603a7a8(Ptr<undefined2> param_1, Ptr<undefined2> param_2, uint param_3)
{
  uint count = param_3 >> 1;
  for (uint i = 0; i < count; i++) {
    *param_1 = *param_2;
    param_1 = param_1 + 1;
    param_2 = param_2 + 1;
  }
}

// 0x0603a820: set bits 12-13 of the shadow halfword at 0x06047246 (mode 0, 1 -> 0x1000, 2 -> 0x2000) and flag it dirty
int f_0603a820(int param_1)
{
  ushort base = G<ushort>(0x06047246) & 0xfff;
  int result = param_1;
  if (param_1 == 0 || param_1 == 1 || param_1 == 2) {
    ushort bits = (param_1 == 1) ? 0x1000 : (param_1 == 2) ? 0x2000 : 0;
    result = (short)(base | bits);
    G<ushort>(0x06047246) = (ushort)result;
  }
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
  return result;
}

// 0x0603a86c: update the low fields of the shadow halfword at 0x06047f3c and flag it dirty (bit 7 of 0x06047f7c)
void f_0603a86c(ushort param_1, ushort param_2, ushort param_3)
{
  G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x80;
  G<ushort>(0x06047f3c) = (G<ushort>(0x06047f3c) & 0xfff0 | param_1 & 0xff) & 0xffcf | (param_2 & 0xff) << 5 |
                          (param_3 & 0xff) << 4;
}

// 0x0603a8cc: SCL: write param_3 colours from param_4 into colour RAM at entry param_2 of the palette for screen
// param_1 (longwords in colour RAM mode 2, halfwords otherwise)
void f_0603a8cc(undefined4 param_1, int param_2, int param_3, Ptr<undefined4> param_4)
{
  if (f_0603b228() == 2) {
    const uint bank = f_0603bff0(P<undefined>(param_1));
    const uint dst = 0x25f00000 + bank * 0x400 + (uint)param_2 * 4;
    if (param_3 != 1) {
      f_0603a7a8(P<undefined2>(dst), P<undefined2>(param_4.addr), (uint)param_3 << 2);
      return;
    }
    G<undefined4>(dst) = param_4[0];
  } else {
    const uint bank = f_0603bff0(P<undefined>(param_1));
    const uint dst = 0x25f00000 + bank * 0x200 + (uint)param_2 * 2;
    if (param_3 != 1) {
      f_0603a7a8(P<undefined2>(dst), P<undefined2>(param_4.addr), (uint)param_3 << 1);
      return;
    }
    G<undefined2>(dst) = G<undefined2>(param_4.addr);
  }
}

// 0x0603a95e: queue a VRAM write for the next vblank (size param_2 * 2 bytes to 0x25f00000 + param_1 * 2 from
// param_3) in the current indirect-DMA table (0x0604185c/0x06041860, set up on first use); -1 when it is full
undefined4 f_0603a95e(int param_1, int param_2, undefined4 param_3)
{
  if (G<uint>(0x0604185c) == 0) {
    G<uint>(0x0604185c) = 0x06047d7c & 0xffffff80u;
    G<uint>(0x06041860) = G<uint>(0x0604185c) + 0x80;
    G<int>(0x06041874) = 0;
    G<int>(0x06041878) = 0;
    G<int>(0x06041868) = 0;
    G<int>(0x06041864) = 0;
  } else if (G<int>(0x06041864 + G<int>(0x06041874) * 4) > 7) {
    return 0xffffffff;
  }
  const auto entry = [](int word) {
    const int buf = G<int>(0x06041874);
    const int n = G<int>(0x06041864 + buf * 4);
    return G<uint>(G<uint>(0x0604185c + buf * 4) + (uint)(n * 3 + word) * 4);
  };
  entry(0) = (uint)(param_2 << 1);
  entry(1) = 0x25f00000 + (uint)param_1 * 2;
  entry(2) = param_3;
  const uint count = 0x06041864 + (uint)G<int>(0x06041874) * 4;
  G<int>(count) = G<int>(count) + 1;
  return 0;
}

// 0x0603aa30: queue a VDP2 write (size param_2 * 2, target 0x25f00000 + param_1 * 2, value param_3) in the
// current buffer; returns 0, or -1 when the buffer already holds 8 entries
undefined4 f_0603aa30(int param_1, int param_2, undefined4 param_3)
{
  int buf = G<int>(0x06041874);
  int n = G<int>(0x0604186c + buf * 4);
  if (n >= 8) {
    return 0xffffffff;
  }
  uint base = 0x06047e7c + ((uint)(buf * 0x60) & 0xff) + n * 12;
  G<int>(base) = param_2 << 1;
  G<uint>(base + 4) = 0x25f00000 + (uint)param_1 * 2;
  G<undefined4>(base + 8) = param_3;
  G<int>(0x0604186c + buf * 4) = n + 1;
  return 0;
}

// 0x0603aad2: run the other buffer's queued VRAM writes once per frame (until 0x0603ac04 flips the buffers): the
// indirect-DMA table (0x0603a95e) by SCU DMA level 0, then the halfword copies queued by 0x0603aa30
void f_0603aad2()
{
  if (G<int>(0x06041878) != 0) {
    return;
  }
  const int other = 1 - G<int>(0x06041874);
  const uint count = 0x06041864 + (uint)other * 4;
  if (G<int>(count) != 0) {
    const uint table = G<uint>(0x0604185c + (uint)other * 4);
    const uint last = table + (uint)(G<int>(count) * 3 - 1) * 4;
    G<uint>(last) = G<uint>(last) | 0x80000000u;
    G<uint>(0x25fe0050) = 0;
    G<uint>(0x25fe0044) = G<uint>(0x0604185c + (uint)other * 4);
    G<uint>(0x25fe004c) = 0x101;
    G<uint>(0x25fe0054) = 0x01000007;
    G<uint>(0x25fe0050) = 0x101;
    // A short delay loop on a stack counter (rule 3: nothing).
    G<uint>(0x25fe0050) = 0;
    G<int>(count) = 0;
  }
  const uint copies = 0x0604186c + (uint)other * 4;
  if (G<int>(copies) != 0) {
    const uint list = 0x06047e7c + ((uint)(other * 0x60) & 0xff);
    for (int i = 0; i < G<int>(copies); i++) {
      const uint e = list + (uint)i * 12;
      for (uint j = 0; j < G<uint>(e) >> 1; j++) {
        G<ushort>(G<uint>(e + 4) + j * 2) = G<ushort>(G<uint>(e + 8) + j * 2);
      }
    }
    G<int>(copies) = 0;
  }
  G<int>(0x06041878) = 1;
}

// 0x0603ac04: if a buffer is pending (0x06041878), flip the buffer index at 0x06041874 and clear it;
// returns the address 0x06041878 when it flipped, else 0
Ptr<undefined4> f_0603ac04()
{
  Ptr<undefined4> result = (Ptr<undefined4>)0x0;
  if (G<undefined4>(0x06041878) != 0) {
    G<int>(0x06041874) = 1 - G<int>(0x06041874);
    result = P<undefined4>(0x06041878);
    G<undefined4>(0x06041878) = 0;
  }
  return result;
}

// 0x0603ac38: clear the bits of param_1 in the nine words at 0x06047f84..0x06047fa4
void f_0603ac38(uint param_1)
{
  param_1 = ~param_1;
  Ptr<uint> p = P<undefined4>(0x06047f84);
  for (uint i = 0; i < 8; i += 2) {
    *p = *p & param_1;
    p[1] = p[1] & param_1;
    p = p + 2;
  }
  G<uint>(0x06047fa4) = G<uint>(0x06047fa4) & param_1;
}

// 0x0603ac62: SCL: allocate a colour RAM palette bank for the screens param_1 (param_2 colours; more than 256
// takes the whole of colour RAM) and assign it (0x0603ad5c, with the transparency flag param_3); returns its
// address in colour RAM, 0 when none is free or too many colours are asked for
Ptr<undefined> f_0603ac62(uint param_1, uint param_2, undefined4 param_3)
{
  f_0603ac38(param_1);
  if (G<uint>(0x06047fa4) != 0) {
    return P<undefined>(0);
  }
  const int ramode = f_0603b228();
  uint banks;
  uint stride;
  if (ramode == 0) {
    if (param_2 > 0x400) {
      return P<undefined>(0);
    }
    banks = 4;
    stride = 0x200;
  } else if (ramode == 1) {
    if (param_2 > 0x800) {
      return P<undefined>(0);
    }
    banks = 8;
    stride = 0x200;
  } else if (ramode == 2) {
    if (param_2 > 0x400) {
      return P<undefined>(0);
    }
    banks = 4;
    stride = 0x400;
  } else {
    // Mode 3 is not a colour RAM mode: the SH-2 code goes on with r4 as 0x0603ac38 left it (0x06047fa4) and r12
    // as its caller's.
    banks = 0x06047fa4;
    stride = 0;
  }
  banks &= 0xff;
  if (param_2 <= 0x100) {
    if (banks == 0) {
      return P<undefined>((uint)ramode);
    }
    uint i = 0;
    do {
      if (G<uint>(0x06047f84 + i * 4) == 0) {
        G<uint>(0x06047f84 + i * 4) = param_1;
        f_0603ad5c(param_1, (int)i, (char)param_3);
        return P<undefined>(0x25f00000 + i * stride);
      }
      i++;
    } while (i < banks);
    return P<undefined>((i - 1) * 4);
  }
  for (uint i = 0; i < banks; i++) {
    if (G<uint>(0x06047f84 + i * 4) != 0) {
      return P<undefined>(0);
    }
  }
  G<uint>(0x06047fa4) = param_1;
  f_0603ad5c(param_1, 0, (char)param_3);
  return P<undefined>(0x25f00000);
}

// 0x0603ad5c: SCL: give the screens param_1 the palette bank param_2 in the colour RAM address shadows
// (0x06047f40/42) and set or clear their transparency bits in BGON (0x06047258) by param_3
void f_0603ad5c(uint param_1, int param_2, char param_3)
{
  const ushort hi4 = (ushort)(param_2 << 4);
  Ref<byte> dirty = G<byte>(0x06047f7c);
  Ref<ushort> bgon = G<ushort>(0x06047258);
  if ((param_1 & 0x100) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f42) = (ushort)((G<ushort>(0x06047f42) & 0xff0f) | hi4);
  }
  if ((param_1 & 4) != 0 || (param_1 & 2) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f40) = (ushort)((G<ushort>(0x06047f40) & 0xfff0) | (uint)param_2);
    if ((byte)param_3 != 0) {
      bgon |= 0x100;
    } else {
      bgon &= 0xfeff;
    }
  }
  if ((param_1 & 8) != 0 || (param_1 & 0x80) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f40) = (ushort)((G<ushort>(0x06047f40) & 0xff0f) | hi4);
    if ((byte)param_3 != 0) {
      bgon |= 0x200;
    } else {
      bgon &= 0xfdff;
    }
  }
  if ((param_1 & 0x10) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f40) = (ushort)((G<ushort>(0x06047f40) & 0xf0ff) | (uint)(param_2 << 8));
    if ((byte)param_3 != 0) {
      bgon |= 0x400;
    } else {
      bgon &= 0xfbff;
    }
  }
  if ((param_1 & 0x20) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f40) = (ushort)((G<ushort>(0x06047f40) & 0xfff) | (uint)(param_2 << 12));
    if ((byte)param_3 != 0) {
      bgon |= 0x800;
    } else {
      bgon &= 0xf7ff;
    }
  }
  if ((param_1 & 1) != 0) {
    dirty |= 0x80;
    G<ushort>(0x06047f42) = (ushort)((G<ushort>(0x06047f42) & 0xfff0) | (uint)param_2);
    if ((byte)param_3 != 0) {
      bgon |= 0x1000;
    } else {
      bgon &= 0xefff;
    }
  }
  if ((param_1 & 0x40000) != 0) {
    G<int>(0x06047f80) = param_2;
  }
}

// 0x0603af04: set nibble/byte fields of the shadow halfwords at 0x06047f4c.. from param_2, selected by the bits of param_1
void f_0603af04(uint param_1, uint param_2)
{
  param_2 = param_2 & 0xff;
  ushort uVar1 = (ushort)param_2;
  if ((param_1 & 0x100) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f4c) = G<ushort>(0x06047f4c) & 0xfff0 | uVar1;
  }
  if ((param_1 & 0x200) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f4c) = G<ushort>(0x06047f4c) & 0xf0ff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 0x400) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f4e) = G<ushort>(0x06047f4e) & 0xfff0 | uVar1;
  }
  if ((param_1 & 0x800) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f4e) = G<ushort>(0x06047f4e) & 0xf0ff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 0x1000) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f50) = G<ushort>(0x06047f50) & 0xfff0 | uVar1;
  }
  if ((param_1 & 0x2000) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f50) = G<ushort>(0x06047f50) & 0xf0ff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 0x4000) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f52) = G<ushort>(0x06047f52) & 0xfff0 | uVar1;
  }
  if ((param_1 & 0x8000) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x40;
    G<ushort>(0x06047f52) = G<ushort>(0x06047f52) & 0xf0ff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 4) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f54) = G<ushort>(0x06047f54) & 0xff00 | uVar1;
  }
  if ((param_1 & 2) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f54) = G<ushort>(0x06047f54) & 0xff00 | uVar1;
  }
  if ((param_1 & 8) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f54) = G<ushort>(0x06047f54) & 0xff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 0x80) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f54) = G<ushort>(0x06047f54) & 0xff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 0x10) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f56) = G<ushort>(0x06047f56) & 0xff00 | uVar1;
  }
  if ((param_1 & 0x20) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f56) = G<ushort>(0x06047f56) & 0xff | (ushort)(param_2 << 8);
  }
  if ((param_1 & 1) != 0) {
    G<byte>(0x06047f7c) = G<byte>(0x06047f7c) | 0x20;
    G<ushort>(0x06047f58) = uVar1;
  }
}

}  // namespace spe::game
