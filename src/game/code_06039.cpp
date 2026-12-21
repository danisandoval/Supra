// Ported from the decompiled main program (docs/porting.md): functions at 0x06039000-0x06039FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The compiler runtime's 32-bit divides the SCL code calls with r0 = divisor, r1 = dividend (0x06018d9c unsigned,
// 0x06019664 signed; ported inline as the native operation, docs/porting.md rule 8). A divide by zero stores the
// error code 0x44e at 0x060418c4 and gives 0, as they do.
uint rt_udiv(uint dividend, uint divisor)
{
  if (divisor == 0) {
    G<uint>(0x060418c4) = 0x44e;
    return 0;
  }
  return dividend / divisor;
}

int rt_sdiv(int dividend, int divisor)
{
  if (divisor == 0) {
    G<uint>(0x060418c4) = 0x44e;
    return 0;
  }
  return dividend / divisor;
}

}  // namespace

// 0x060390be: high byte of the halfword at 0x25a0407a
ushort f_060390be()
{
  return G<ushort>(0x25a0407a) >> 8;
}

// 0x060390f4: copy param_2 halfwords from param_3 into VDP2 VRAM at offset param_1 (19 bits), remember the offset
// (halved, with bit 31 set unless param_2 is 1) at 0x060472e4, and mark the display state dirty
void f_060390f4(uint param_1, ushort param_2, undefined4 param_3)
{
  if ((param_2 == 1) || (param_2 == G<ushort>(0x06041858))) {
    G<uint>(0x060472e4) = param_1 & 0x0007ffff;
    f_0603a7a8(as<Ptr<undefined2>>(G<uint>(0x060472e4) | 0x25e00000), as<Ptr<undefined2>>(param_3), (uint)param_2 << 1);
    G<uint>(0x060472e4) = G<uint>(0x060472e4) >> 1;
    if (param_2 != 1) {
      G<uint>(0x060472e4) = G<uint>(0x060472e4) | 0x80000000;
    }
    if (G<short>(0x06041854) == 0) {
      G<short>(0x06041854) = 1;
    }
  }
}

// 0x06039174: set the screen mode shadow at 0x06047238 and the screen width/height (0x06041856 / 0x06041858) from
// the interlace (param_1), vertical (param_2) and horizontal (param_3) mode, and tell the hook at 0x06000320 the
// resolution class (0 or 1); mark the display state dirty
uint f_06039174(char param_1, char param_2, byte param_3)
{
  uint uVar1;

  G<ushort>(0x06047238) = G<ushort>(0x06047238) & 0xffcf;
  if (param_2 == 0) {
    G<short>(0x06041858) = 0xe0;
  } else if (param_2 == 1) {
    G<short>(0x06041858) = 0xf0;
    G<ushort>(0x06047238) = G<ushort>(0x06047238) | 0x10;
  } else if (param_2 == 2) {
    G<short>(0x06041858) = 0x100;
    G<ushort>(0x06047238) = G<ushort>(0x06047238) | 0x20;
  }
  G<ushort>(0x06047238) = G<ushort>(0x06047238) & 0xff3f;
  if (param_1 != 0) {
    if (param_1 == 2) {
      G<ushort>(0x06047238) = G<ushort>(0x06047238) | 0x80;
    } else if (param_1 == 3) {
      G<short>(0x06041858) = G<short>(0x06041858) * 2;
      G<ushort>(0x06047238) = G<ushort>(0x06047238) | 0xc0;
    }
  }
  uVar1 = (uint)param_3;
  G<ushort>(0x06047238) = G<ushort>(0x06047238) & 0xfff0;
  if (uVar1 == 0) {
    if (G<int>(0x06000324) != 0) {
      uVar1 = CodeRef{G<uint>(0x06000320)}(0);
    }
    G<undefined2>(0x06041856) = 0x140;
  } else {
    if (uVar1 == 1) {
      if (G<int>(0x06000324) != 1) {
        CodeRef{G<uint>(0x06000320)}(1);
      }
      G<undefined2>(0x06041856) = 0x160;
    } else if (uVar1 == 2) {
      if (G<int>(0x06000324) != 0) {
        CodeRef{G<uint>(0x06000320)}(0);
      }
      G<undefined2>(0x06041856) = 0x280;
    } else if (uVar1 == 3) {
      if (G<int>(0x06000324) != 1) {
        CodeRef{G<uint>(0x06000320)}(1);
      }
      G<undefined2>(0x06041856) = 0x2c0;
    } else if (uVar1 == 4) {
      if (G<int>(0x06000324) != 0) {
        CodeRef{G<uint>(0x06000320)}(0);
      }
      G<undefined2>(0x06041856) = 0x140;
      G<short>(0x06041858) = 0x1e0;
    } else if (uVar1 == 5) {
      if (G<int>(0x06000324) != 1) {
        CodeRef{G<uint>(0x06000320)}(1);
      }
      G<undefined2>(0x06041856) = 0x160;
      G<short>(0x06041858) = 0x1e0;
    } else if (uVar1 == 6) {
      if (G<int>(0x06000324) != 0) {
        CodeRef{G<uint>(0x06000320)}(0);
      }
      G<undefined2>(0x06041856) = 0x280;
      G<short>(0x06041858) = 0x1e0;
    } else {
      if (uVar1 != 7) {
        goto done;
      }
      if (G<int>(0x06000324) != 1) {
        CodeRef{G<uint>(0x06000320)}(1);
      }
      G<undefined2>(0x06041856) = 0x2c0;
      G<short>(0x06041858) = 0x1e0;
    }
    uVar1 = (int)(short)G<ushort>(0x06047238) | uVar1;
    G<ushort>(0x06047238) = (ushort)uVar1;
  }
done:
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
  return uVar1;
}

// 0x0603931c: clear a 15-byte structure (two words, then seven bytes at +8..+0xb and +0xc..+0xe)
void f_0603931c(Ptr<undefined4> param_1)
{
  param_1[0] = 0;
  param_1[1] = 0;
  *(Ptr<undefined1>)(param_1 + 2) = 0;
  *(Ptr<undefined1>)((int)param_1 + 9) = 0;
  *(Ptr<undefined1>)((int)param_1 + 10) = 0;
  *(Ptr<undefined1>)((int)param_1 + 0xb) = 0;
  *(Ptr<undefined1>)(param_1 + 3) = 0;
  *(Ptr<undefined1>)((int)param_1 + 0xd) = 0;
  *(Ptr<undefined1>)((int)param_1 + 0xe) = 0;
}

// 0x06039334: SCL: set the VRAM bank use from the config param_1 (coefficient table / rotation parameter
// addresses at +0 and +4, partition flags at +8 and +9, the four banks' use at +10..+13, colour RAM use at +14):
// the RAMCTL shadow (0x06047246), the KTAOF shadow (0x060472ee) and the table addresses at 0x06047cc8/0x06047ccc
void f_06039334(Ptr<int> param_1)
{
  const uint cfg = param_1.addr;
  Ref<ushort> ramctl = G<ushort>(0x06047246);
  Ref<ushort> ktaof = G<ushort>(0x060472ee);
  Ref<int> tab_a = G<int>(0x06047cc8);
  Ref<int> tab_b = G<int>(0x06047ccc);
  Ref<int> addr_a = G<int>(0x06047cd0);
  Ref<int> addr_b = G<int>(0x06047cd4);
  tab_a = 0;
  tab_b = 0;
  addr_a = param_1[0];
  addr_b = param_1[1];
  ramctl &= 0x7fff;
  if (G<byte>(cfg + 8) == 1) {
    ramctl |= 0x100;
  } else {
    ramctl &= 0xfeff;
  }
  if (G<byte>(cfg + 9) == 1) {
    ramctl |= 0x200;
  } else {
    ramctl &= 0xfdff;
  }
  int used = 0;   // banks given to a table so far
  int freed = 0;  // the bank whose use was taken back (1..4), when the first table has no address

  // Bank A0.
  if (G<byte>(cfg + 10) < 4) {
    ramctl = (ushort)((ramctl & 0xfffc) | G<byte>(cfg + 10));
    if (G<byte>(cfg + 10) == 1) {
      used = 1;
      if (addr_a != 0) {
        ramctl &= 0xfffc;
      } else {
        freed = 1;
      }
      ktaof &= 0xff00;
      tab_a = (int)(0x25e00000u + (uint)(int)addr_a);
    }
  } else if (G<byte>(cfg + 10) == 4) {
    ktaof &= 0xff;
    tab_b = (int)(0x25e00000u + (uint)(int)addr_b);
  }
  // Bank A1.
  if (G<byte>(cfg + 11) < 4) {
    ramctl = (ushort)((ramctl & 0xfff3) | (G<byte>(cfg + 11) << 2));
    if (G<byte>(cfg + 11) == 1) {
      if ((used & 0xff) == 0) {
        if (addr_a != 0) {
          ramctl &= 0xfff3;
        } else {
          freed = 2;
        }
        ktaof &= 0xff00;
        ktaof |= 1;
        tab_a = (int)(0x25e20000u + (uint)(int)addr_a);
        used = 1;
      } else {
        if (addr_b != 0) {
          ramctl &= 0xfff3;
        }
        ktaof &= 0xff;
        ktaof |= 0x100;
        tab_b = (int)(0x25e20000u + (uint)(int)addr_b);
        used = used + 1;
      }
    }
  } else if (G<byte>(cfg + 11) == 4) {
    ktaof &= 0xff;
    ktaof |= 0x100;
    tab_b = (int)(0x25e20000u + (uint)(int)addr_b);
  }
  // Bank B0.
  if (G<byte>(cfg + 12) < 4) {
    ramctl = (ushort)((ramctl & 0xffcf) | (G<byte>(cfg + 12) << 4));
    if (G<byte>(cfg + 12) == 1) {
      if ((used & 0xff) == 0) {
        if (addr_a != 0) {
          ramctl &= 0xffcf;
        } else {
          freed = 3;
        }
        used = 1;
        ktaof &= 0xff00;
        ktaof |= 2;
        tab_a = (int)(0x25e40000u + (uint)(int)addr_a);
      } else {
        if (addr_b != 0) {
          ramctl &= 0xffcf;
        }
        used = used + 1;
        ktaof &= 0xff;
        ktaof |= 0x200;
        tab_b = (int)(0x25e40000u + (uint)(int)addr_b);
      }
    }
  } else if (G<byte>(cfg + 12) == 4 && addr_b != 0) {
    ktaof &= 0xff;
    ktaof |= 0x200;
    tab_b = (int)(0x25e40000u + (uint)(int)addr_b);
  }
  // Bank B1.
  if (G<byte>(cfg + 13) < 4) {
    ramctl = (ushort)((ramctl & 0xff3f) | (G<byte>(cfg + 13) << 6));
    if (G<byte>(cfg + 13) == 1) {
      if ((used & 0xff) == 0) {
        if (addr_a != 0) {
          ramctl &= 0xff3f;
        } else {
          freed = 4;
        }
        ktaof &= 0xff00;
        ktaof |= 3;
        tab_a = (int)(0x25e60000u + (uint)(int)addr_a);
      } else {
        if (addr_b != 0) {
          ramctl &= 0xff3f;
        }
        ktaof &= 0xff;
        ktaof |= 0x300;
        tab_b = (int)(0x25e60000u + (uint)(int)addr_b);
      }
    }
  } else if (G<byte>(cfg + 13) == 4 && addr_b != 0) {
    ktaof &= 0xff;
    ktaof |= 0x300;
    tab_b = (int)(0x25e60000u + (uint)(int)addr_b);
  }

  if (tab_b != 0) {
    return;
  }
  // The coefficient table in colour RAM.
  if (G<byte>(cfg + 14) == 1 && tab_a == 0 && f_0603b228() == 1) {
    ramctl |= 0x8000;
    tab_a = 0x25f00800;
    return;
  }
  if (tab_a != 0) {
    if (G<byte>(0x06047cd9) != 0) {
      // Both parameter sets in the one bank: B's table follows A's.
      if (addr_b == 0) {
        addr_b = (int)addr_a + 0x400;
      }
      if (addr_a == 0) {
        addr_a = -1;
      }
      tab_b = (int)tab_a + (int)addr_b;
      const ushort v = ktaof;
      ktaof = (ushort)((v & 0xff) | (v << 8));
      switch (freed & 0xff) {
      case 1: ramctl &= 0xfffc; break;
      case 2: ramctl &= 0xfff3; break;
      case 3: ramctl &= 0xffcf; break;
      case 4: ramctl &= 0xff3f; break;
      default: break;
      }
    }
    return;
  }
  // No bank given: the bank from the address itself.
  if (addr_a != 0 && G<byte>(0x06047cd8) != 0) {
    ktaof &= 0xff00;
    ktaof |= (ushort)rt_sdiv(addr_a, 0x40000);
    tab_a = (int)(0x25e00000u + (uint)(int)addr_a);
  }
  if (addr_b != 0 && G<byte>(0x06047cd9) != 0) {
    ktaof &= 0xff;
    ktaof |= (ushort)(((uint)rt_sdiv(addr_b, 0x40000) & 0xffff) << 8);
    tab_b = (int)(0x25e00000u + (uint)(int)addr_b);
  }
}

// 0x06039774: clear a structure: nine bytes and a halfword, then 16 words from +0xc; returns 16
undefined4 f_06039774(Ptr<undefined1> param_1)
{
  for (int i = 0; i < 9; i++) {
    param_1[i] = 0;
  }
  *(Ptr<undefined2>)(param_1 + 10) = 0;
  for (int i = 0; i < 16; i++) {
    *(Ptr<undefined4>)(param_1 + 0xc + i * 4) = 0;
  }
  return 0x10;
}

// 0x060397b2: SCL: configure a scroll screen from the config param_2 (on flag +0, character size +1, pattern
// name size +2, plane size +3, bitmap size +4, colours +5, bitmap flag +6, over mode +7, flip +8, pattern name
// word +10, plane addresses from +12 in pairs): param_1 is the screen (1 RBG0, 2 RBG1, 4/8/0x10/0x20 NBG0..3).
// Fills the VDP2 register shadows (BGON, CHCTLA/B, PNC, PLSZ, MPOF, MPAB) and flags them for the next frame.
void f_060397b2(uint param_1, Ptr<byte> param_2)
{
  const uint cfg = param_2.addr;
  const uint mode = param_1 & 0xffff;
  constexpr uint base = 0x06047260;  // CHCTLA in the register shadow at 0x06047238
  const auto reg = [](uint off) { return G<ushort>(base + off); };
  Ref<ushort> bgon = G<ushort>(0x06047258);
  const auto b = [cfg](uint off) { return (uint)G<byte>(cfg + off); };
  const uint pnc14 = (b(8) << 14) & 0x4000;

  uint mpof = 0;        // the map offset register to fill (0: none)
  uint mpab = 0;        // the first plane address register
  uint mpab2 = 0;       // RBG0's parameter B plane address registers (both parameter sets in use)
  uint mpof_shift = 4;  // the field of the map offset register
  uint planes = 0;      // plane address registers to fill
  uint div = base;      // the page size the plane addresses are divided by (set whenever mpof is)

  const uint ka = G<byte>(0x06047cd8);
  const uint kb = G<byte>(0x06047cd9);
  int index = 0;
  uint shift2 = 0;
  uint chshift = 0;
  if (mode == 1) {
    bgon &= 0xffef;
    bgon |= (b(0) << 4) & 0x10;
    reg(2) &= 0xfeff;
    reg(2) |= (b(1) << 8) & 0x100;
    reg(16) = G<ushort>(cfg + 10);
    reg(16) &= 0x7fff;
    reg(16) |= (b(2) << 15) & 0x8000;
    reg(16) &= 0xbfff;
    reg(16) |= pnc14;
    reg(2) &= 0xfbff;
    reg(2) |= (b(4) << 10) & 0x400;
    reg(2) &= 0x8fff;
    reg(2) |= (b(5) << 12) & 0x7000;
    reg(2) &= 0xfdff;
    reg(2) |= (b(6) << 9) & 0x200;
    planes = 8;
    if (ka == 1 && kb == 1) {
      mpof = base + 22;
      mpab = base + 40;
      reg(22) &= 0xfff0;
      mpab2 = base + 56;
      reg(18) &= 0xfcff;
      reg(18) |= ((b(3) << 8) & 0x300) | ((b(3) << 12) & 0x3000);
      mpof_shift = 0;
      reg(18) &= 0x33ff;
      reg(18) |= ((b(7) << 10) & 0xc00) | ((b(7) << 14) & 0xc000);
    } else if (ka == 1) {
      mpof = base + 22;
      mpof_shift = 0;
      reg(22) &= 0xfff0;
      mpab = base + 40;
      reg(18) &= 0xfcff;
      reg(18) |= (b(3) << 8) & 0x300;
      reg(18) &= 0xf3ff;
      reg(18) |= (b(7) << 10) & 0xc00;
    } else if (kb == 1) {
      mpof = base + 22;
      mpab = base + 56;
      reg(22) &= 0xff0f;
      reg(18) &= 0xcfff;
      reg(18) |= (b(3) << 12) & 0x3000;
      reg(18) &= 0x3fff;
      reg(18) |= (b(7) << 14) & 0xc000;
    }
  } else if (mode == 2) {
    if (ka == 1 && kb == 2) {
      bgon &= 0xffdf;
      if (b(0) != 0) {
        bgon |= 0x20;
      }
      reg(0) &= 0xfffe;
      reg(0) |= b(1) & 1;
      reg(8) = G<ushort>(cfg + 10);
      reg(8) &= 0x7fff;
      reg(8) |= (b(2) << 15) & 0x8000;
      reg(8) &= 0xbfff;
      reg(8) |= pnc14;
      reg(18) &= 0xcfff;
      reg(18) |= (b(3) << 12) & 0x3000;
      reg(0) &= 0xff8f;
      reg(0) |= (b(5) << 4) & 0x70;
      reg(0) &= 0xfffd;
    }
    mpof = base + 22;
    mpab = base + 56;
    reg(18) &= 0x3fff;
    reg(18) |= (b(7) << 14) & 0xc000;
    planes = 8;
    reg(22) &= 0xff0f;
  } else if (mode == 4 || mode == 8 || mode == 0x10 || mode == 0x20) {
    index = mode == 4 ? 0 : mode == 8 ? 1 : mode == 0x10 ? 2 : 3;
    shift2 = (uint)index * 2;
    chshift = mode == 8 ? 8 : mode == 0x20 ? 4 : 0;
    const uint bit = f_0601903c(1, (uint)index);
    mpof_shift = shift2 << 1;
    const uint cshift = (shift2 & 3) << 1;
    const uint on = b(0) != 0 ? bit : 0;
    bgon &= ~bit;
    bgon |= on & 0xffff;
    const uint chsz = f_0601903c(b(1) & 1, chshift);
    const uint chmask = ~f_0601903c(1, chshift);
    if (index < 2) {
      reg(0) &= chmask;
      reg(0) |= chsz;
    } else {
      reg(2) &= chmask;
      reg(2) |= chsz;
    }
    const uint pnc = base + 8 + (uint)index * 2;
    G<ushort>(pnc) = G<ushort>(cfg + 10);
    G<ushort>(pnc) &= 0x7fff;
    G<ushort>(pnc) |= (b(2) << 15) & 0x8000;
    G<ushort>(pnc) &= 0xbfff;
    G<ushort>(pnc) |= pnc14;
    const uint plsz = f_0601903c(b(3) & 3, shift2) & 0xffff;
    const uint plmask = ~f_0601903c(3, shift2);
    reg(18) &= plmask;
    reg(18) |= plsz;
    if (index < 2) {
      uint v = ((b(5) & 7) << 4) | ((b(6) & 1) << 1) | ((b(4) & 3) << 2);
      v = f_0601903c(v, cshift * 2);
      const uint m = f_0601903c(63, cshift * 2 + 1);
      reg(0) &= ~m;
      reg(0) |= v;
    } else {
      const uint v = f_0601903c(b(5) & 1, cshift + 1) & 0xffff;
      const uint m = f_0601903c(1, cshift + 1);
      reg(2) &= ~m;
      reg(2) |= v;
    }
    reg(20) &= ~f_0601903c(15, mpof_shift & 0xffff);
    mpof = base + 20;
    mpab = base + 24 + (uint)index * 4;
    planes = 2;
  }

  if (mpof != 0) {
    if (b(6) == 1) {
      div = 7 & ((G<uint>(cfg + 12) + 0xda200000u) >> 17);
      G<ushort>(mpof) |= f_0601903c(div & 0xffff, mpof_shift & 0xffff);
    } else {
      if (b(2) == 1) {
        div = b(1) == 0 ? 0x2000 : 0x800;
      } else {
        div = b(1) == 0 ? 0x4000 : 0x1000;
      }
      const uint q = rt_udiv(G<uint>(cfg + 12) + 0xda200000u, div & 0xffff);
      G<ushort>(mpof) |= f_0601903c(((q & 0x1c0) >> 6) & 0xffff, mpof_shift & 0xffff);
    }
  }
  const uint n = planes & 0xffff;
  if (mpab != 0 && n > 0) {
    for (uint i = 0; i < n; i++) {
      const uint lo = rt_udiv(G<uint>(cfg + 12 + i * 8) + 0xda200000u, div & 0xffff) & 0x3f;
      G<ushort>(mpab + i * 2) = (ushort)lo;
      const uint hi = rt_udiv(G<uint>(cfg + 16 + i * 8) + 0xda200000u, div & 0xffff) & 63;
      G<ushort>(mpab + i * 2) |= (hi << 8) & 0x3f00;
    }
  }
  if (mpof != 0 && mpab2 != 0) {
    G<ushort>(mpof) &= 0xf;
    G<ushort>(mpof) |= (uint)G<ushort>(mpof) << 4;
    for (uint i = 0; i < n; i++) {
      const uint lo = rt_udiv(G<uint>(cfg + 12 + i * 8) + 0xda200000u, div & 0xffff) & 0x3f;
      G<ushort>(mpab2 + i * 2) = (ushort)lo;
      const uint hi = rt_udiv(G<uint>(cfg + 16 + i * 8) + 0xda200000u, div & 0xffff) & 63;
      G<ushort>(mpab2 + i * 2) |= (hi << 8) & 0x3f00;
    }
  }
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
}

// 0x06039f40: copy four pairs of halfwords from param_1 into the shadow table at 0x06047248
void f_06039f40(int param_1)
{
  for (int i = 0; i < 4; i++) {
    G<ushort>(0x06047248 + i * 4) = *(Ptr<ushort>)(param_1 + i * 4);
    G<ushort>(0x0604724a + i * 4) = *(Ptr<ushort>)(param_1 + i * 4 + 2);
  }
}

// 0x06039f7c: reset the VDP shadow state in work RAM (slot tables at 0x06047cc4.., 0x06047248 filled with 0xffff,
// the byte tables at 0x06047260 / 0x060472a8 / 0x060472e8 / 0x060472f8 cleared) and mark the display state dirty
Ptr<undefined2> f_06039f7c()
{
  f_0603b8e4();
  Ptr<undefined2> puVar4 = P<undefined2>(0x06047cc4);
  for (uint off = 0; off < 8; off += 8) {
    G<uint>(0x06047ce0 + off) = 0;
    G<uint>(0x06047ce8 + off) = 0;
    G<uint>(0x06047cf0 + off) = 0;
    *puVar4 = 0;
    G<uint>(0x06047cc8 + off) = 0;
    G<uint>(0x06047cd0 + off) = 0;
    G<uint>(0x06047318 + off) = 0x00200000;
    G<uint>(0x06047ce4 + off) = 0;
    G<uint>(0x06047cec + off) = 0;
    G<uint>(0x06047cf4 + off) = 0;
    puVar4[1] = 0;
    G<uint>(0x06047ccc + off) = 0;
    G<uint>(0x06047cd4 + off) = 0;
    G<uint>(0x0604731c + off) = 0x00200000;
    puVar4 = puVar4 + 2;
  }
  f_0603b1e8();
  G<undefined2>(0x06047238) = 0x8000;
  G<undefined2>(0x0604723a) = 0;
  G<undefined2>(0x0604723e) = 0;
  G<undefined2>(0x06047244) = 0;
  G<undefined2>(0x06047246) = 0x2000;
  for (int i = 0; i < 4; i++) {
    G<undefined2>(0x06047248 + i * 4) = 0xffff;
    G<undefined2>(0x0604724a + i * 4) = 0xffff;
  }
  G<undefined2>(0x06047258) = 0;
  G<undefined2>(0x0604725a) = 0;
  G<undefined2>(0x0604725c) = 0;
  G<undefined2>(0x0604725e) = 0;
  for (uint i = 0; i < 0x48; i++) {
    G<undefined1>(0x06047260 + i) = 0;
  }
  for (uint i = 0; i < 0x40; i++) {
    G<undefined1>(0x060472a8 + i) = 0;
  }
  G<uint>(0x060472b0) = 0x00010000;
  G<uint>(0x060472b4) = 0x00010000;
  G<uint>(0x060472c0) = 0x00010000;
  G<uint>(0x060472c4) = 0x00010000;
  for (uint i = 0; i < 0x10; i++) {
    G<undefined1>(0x060472e8 + i) = 0;
  }
  for (uint i = 0; i < 0x20; i++) {
    G<undefined1>(0x060472f8 + i) = 0;
  }
  if (G<short>(0x06041854) == 0) {
    G<short>(0x06041854) = 1;
  }
  return P<undefined2>(0x060472f8);
}

}  // namespace spe::game
