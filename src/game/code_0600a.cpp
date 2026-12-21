// Ported from the decompiled main program (docs/porting.md): functions at 0x0600A000-0x0600AFFF, in address order.
// Compiler runtime (hardware divide, strncmp, strncpy) and small timer helpers.
#include "game/functions.h"

#include <cstdint>

namespace spe::game {

// 0x0600a300: signed 32-bit remainder on the SH-2 divide unit: r1 (dividend) % r0 (divisor), read from DVDNTH
// (0x060093d4 reads the quotient from DVDNTL); by zero the dividend is returned, by -1 the remainder is 0
int f_0600a300(int divisor, int dividend)
{
    if (divisor == 0) return dividend;
    if (divisor == -1) return 0;
    return dividend % divisor;
}

// 0x0600a4ec: strncmp(a, b, n): compares up to n characters, stopping after a difference or a terminator; returns
// the difference of the last two characters read (0 when n is 0)
int f_0600a4ec(Ptr<char> a, Ptr<char> b, uint n)
{
    if (n == 0) return 0;
    uint i = 0;
    uint ca, cb;
    do {
        ca = mem().r8(a.addr);
        cb = mem().r8(b.addr);
        ++a.addr;
        ++b.addr;
        if (ca != cb || ca == 0) break;
        ++i;
    } while (i < n);
    return int(ca) - int(cb);
}

// 0x0600a52c: strncpy(dst, src, n): copies up to n characters and pads the rest of n with zeros; returns dst
Ptr<char> f_0600a52c(Ptr<char> dst, Ptr<char> src, uint n)
{
    uint i = 0;
    for (; i < n; ++i) {
        const std::uint8_t c = mem().r8(src.addr + i);
        if (c == 0) break;
        mem().w8(dst.addr + i, c);
    }
    for (; i < n; ++i) mem().w8(dst.addr + i, 0);
    return dst;
}

// 0x0600ab78: the CD block's disc-change check (HIRQ bit 0x20): the hook at 0x06014ad8, the HIRQ mask cleared, then
// the BIOS's reset through slot 0x26C. Never taken in the port (no disc change).
void f_0600ab78()
{
  if ((f_0600c456() & 0x20) != 0) {
    const uint hook = G<uint>(0x06014ad8);
    if (hook != 0) CodeRef{hook}();
    f_0600c49a(0);
    CodeRef{G<uint>(0x0600026c)}();
  }
}

// 0x0600abb6: the CD block interrupt's handler (vector 0x50): the disc-change check, then the SCU's A-bus interrupt
// acknowledged.
void f_0600abb6()
{
  f_0600ab78();
  G<uint>(0x25fe00a8) = 1;
}

// 0x0600abc6: rts, a handler that does nothing
void f_0600abc6() {}

// 0x0600abca: count one tick of the wait counter (called from a handler)
void f_0600abca()
{
    G<int>(0x06014abc) = G<int>(0x06014abc) + 1;
}

// 0x0600abd4: wait until the tick counter reaches `ticks`, then clear it; returns the count read on entry
int f_0600abd4(int ticks)
{
    const int first = G<int>(0x06014abc);
    while (G<int>(0x06014abc) < ticks) wait_field();
    G<int>(0x06014abc) = 0;
    return first;
}

// 0x0600abea: the vblank-in, vblank-out and sprite-draw-end handlers installed (vectors 0x40, 0x41, 0x4D), their SCU
// interrupts unmasked (IMS bits 0, 1 and 13), the tick counter cleared, then three ticks waited.
void f_0600abea(undefined4 vblank_in, undefined4 vblank_out, undefined4 sprite_end)
{
  f_0600f1c8(0x40, int(vblank_in));
  f_0600f1c8(0x41, int(vblank_out));
  f_0600f1c8(0x4d, int(sprite_end));
  CodeRef{G<uint>(0x06000344)}(0xffffdffc, 0);
  G<int>(0x06014abc) = 0;
  f_0600abd4(3);
}

// 0x0600ac36: the peripheral library started: a status-only INTBACK (mode 0) tried up to 10 times a tick apart, the
// cartridge record kept (0x06014AC8, from the SMPC status at 0x06017A54 when its flag 0x06017A60 is set), then the
// pads' INTBACK set up (mode 2) the same way.
void f_0600ac36()
{
  int tries = 0;
  do {
    G<int>(0x06014abc) = 0;
    f_0600abd4(1);
    if (f_0600f220(0, 0, 0, 0, 0) == 0) break;
    tries = tries + 1;
  } while (tries < 10);
  G<int>(0x06014abc) = 0;
  f_0600abd4(1);
  G<uint>(0x06014ac8) = G<char>(0x06017a60) == 0 ? 0u : 0x06017a54u;
  tries = 0;
  do {
    G<int>(0x06014abc) = 0;
    f_0600abd4(1);
    if (f_0600f220(2, ushort(G<uint>(0x06014a98)), 6, 0x060178a8, undefined1(G<int>(0x06014a9c) + 0xff)) == 0) break;
    tries = tries + 1;
  } while (tries < 10);
  G<int>(0x06014abc) = 0;
  f_0600abd4(3);
}

// 0x0600acfc: the vblank-in handler: the game's hook at 0x06014ACC, then a tick.
void f_0600acfc()
{
  const uint hook = G<uint>(0x06014acc);
  if (hook != 0) CodeRef{hook}();
  f_0600abca();
}

// 0x0600ad12: the vblank-out handler: the pads read (PER, into 0x06014AC4 / 0x06014AC0), the game's hook at
// 0x06014AD0, then the disc-change check.
void f_0600ad12()
{
  f_0600f3e4(P<undefined4>(0x06014ac4), P<int>(0x06014ac0));
  const uint hook = G<uint>(0x06014ad0);
  if (hook != 0) CodeRef{hook}();
  f_0600ab78();
}

// 0x0600ad32: call the callback stored at 0x06014ad4, if there is one
void f_0600ad32()
{
    const std::uint32_t cb = mem().r32(0x06014ad4);
    if (cb != 0) CodeRef{cb}();
}

// 0x0600ad48 (service +0x1C8; Ghidra made no function of these five): the game's three interrupt hooks (vblank-in,
// vblank-out, timer 1), set with interrupts masked.
void f_0600ad48(undefined4 vblank_in, undefined4 vblank_out, undefined4 timer1)
{
  G<uint>(0x06014acc) = vblank_in;
  G<uint>(0x06014ad0) = vblank_out;
  G<uint>(0x06014ad4) = timer1;
}

// 0x0600ad6a (service +0x1CC): the pads' completed records (PER, 0x06014AC4).
uint f_0600ad6a() { return G<uint>(0x06014ac4); }

// 0x0600ad70 (service +0x1D0): the port table (PER, 0x06014AC0).
uint f_0600ad70() { return G<uint>(0x06014ac0); }

// 0x0600ad76 (service +0x1D4): the clock record (PER, 0x06017A50).
uint f_0600ad76() { return G<uint>(0x06017a50); }

// 0x0600ad7c (service +0x1D8): the SMPC status record (0x06014AC8; 0 when it was never read).
uint f_0600ad7c() { return G<uint>(0x06014ac8); }

// 0x0600adfc: interrupts set up: every SCU vector (0x40-0x4D, 0x50-0x5F) cleared through BIOS slot 0x300, the CD
// block's handler on vector 0x50 and its A-bus interrupt acknowledged, the SCU mask (all but A-bus) set, the CD
// block's HIRQ mask 0x20 (disc change), the game's three hooks cleared, the tick handlers installed, the peripheral
// library started, then the vblank and timer handlers that run from then on.
void f_0600adfc()
{
  for (uint v = 0x40; v < 0x4e; ++v) CodeRef{G<uint>(0x06000300)}(v, 0);
  for (uint v = 0x50; v < 0x60; ++v) CodeRef{G<uint>(0x06000300)}(v, 0);
  G<uint>(0x06014ad8) = 0;
  f_0600f1c8(0x50, 0x0600abb6);
  G<uint>(0x25fe00a8) = 1;
  CodeRef{G<uint>(0x06000344)}(0xffff7fff, 0);
  f_0600c49a(0x20);
  G<uint>(0x06014acc) = 0;
  G<uint>(0x06014ad0) = 0;
  G<uint>(0x06014ad4) = 0;
  f_0600abea(0x0600abc6, 0x0600abca, 0x0600abc6);  // 0x0600abc6: rts, a handler that does nothing (game.cpp)
  f_0600ac36();
  f_0600abea(0x0600acfc, 0x0600ad12, 0x0600ad32);
}

// 0x0600ae88: set the game's disc-change hook at 0x06014ad8
void f_0600ae88(undefined4 param_1)
{
  G<undefined4>(0x06014ad8) = param_1;
}

// 0x0600ae8e: busy delay of `count` rounds of 30000 empty iterations (nothing to wait for in the port; porting.md rule 3)
void f_0600ae8e(int count) { (void)count; }

// 0x0600af14: GFS started (open files 0x06014A84, work 0x06016724, directory table 0x06014AB0, 0x06014A88).
int f_0600af14()
{
  return f_0600c664(G<int>(0x06014a84), 0x06016724, P<int>(0x06014ab0), G<uint>(0x06014a88));
}

// 0x0600af24: a restart before a load (the 0x10 flag of 0x0600AFB8's mode): the clock change through BIOS slot
// 0x320, 0x0600AE8E(30), interrupts set up again, GFS's files closed.
void f_0600af24()
{
  CodeRef{G<uint>(0x06000320)}(0);
  f_0600ae8e(0x1e);
  f_0600adfc();
  f_0600c878();
}

// 0x0600af3c: jump through the code pointer stored at 0x0600026c (a tail call)
void f_0600af3c()
{
    CodeRef{mem().r32(0x0600026c)}();
}

// 0x0600af44: load mode 1: the file through 0x0600AFFC, then a jump to `entry` when it loaded (0).
int f_0600af44(undefined4 name, Ptr<code> entry)
{
  const int r = f_0600affc(name);
  if (r == 0) return int(call(entry));
  return r;
}

// 0x0600af64: load mode 0: the file by name into `entry` (GFS_Load, tried 0x06014A94 times, the BIOS reset after
// that), then a jump to it. 0.BIN enters 1.BIN this way (0x06018000).
void f_0600af64(undefined4 name, Ptr<code> entry)
{
  const int fid = f_0600c808(name);
  if (fid < 0) return;
  int tries = 0;
  while (tries < G<int>(0x06014a94) && f_0600cb4c(undefined4(fid), 0, entry.addr, -1) < 0) tries = tries + 1;
  if (tries == G<int>(0x06014a94)) f_0600af3c();
  call(entry);
}

// 0x0600afb8: loads a program file and jumps to it; mode low nibble 0 (GFS_Load) or 1 (0x0600AFFC), 0x10 a restart
// first. Returns the mode when it is neither.
uint f_0600afb8(undefined4 name, undefined4 entry, uint mode)
{
  if ((mode & 0x10) == 0x10) f_0600af24();
  mode = mode & 0xf;
  if (mode == 0) {
    f_0600af64(name, Ptr<code>(entry));
    return 0;
  }
  if (mode == 1) return uint(f_0600af44(name, Ptr<code>(entry)));
  return mode;
}

// 0x0600affc: the service +0x1A4: 0x06010B96's result (-100 becomes -1), the BIOS reset on a disc change.
int f_0600affc(undefined4 name)
{
  int r = f_06010b96(name);
  if ((f_0600c456() & 0x20) != 0) f_0600af3c();
  if (r == -100) r = -1;
  return r;
}

}  // namespace spe::game
