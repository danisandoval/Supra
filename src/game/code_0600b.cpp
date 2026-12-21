// Ported from the decompiled main program (docs/porting.md): functions at 0x0600B000-0x0600BFFF, in address order.
#include "game/functions.h"

namespace spe::game {

// 0x0600b024: the address of the directory table word at 0x06014ab0
Ptr<undefined4> f_0600b024()
{
  return P<undefined4>(0x06014ab0);
}

// 0x0600b060: 0.BIN's system start: its parameters (literal words 0x06014A6C-0x06014A9C), IP.BIN's first 0x100 bytes
// cleared, the BIOS's CD parameters at 0x06000CCC (boot folder id 0x06014A74: 3, 0STC), GFS started (tried
// 0x06014A94 times, the BIOS reset after that), 0x06010B28, the service table's address at 0x06002000, interrupts,
// then 1.BIN loaded and entered (0x0600AFB8, which does not return). 0x06000678 after it is never reached.
void f_0600b060()
{
  G<uint>(0x060179b8) = G<uint>(0x06014a6c);
  f_06009174(P<undefined1>(0x06002000), 0, 0x100);
  G<uint>(0x06014ab4) = G<uint>(0x06014a70);
  G<uint>(0x06014ab0) = 1;
  G<uint>(0x06014ab8) = 0x06014b04;
  if (-1 < G<int>(0x06014a74)) {
    G<byte>(0x06000ccc) = 1;
    G<byte>(0x06000ccd) = 0;
    G<ushort>(0x06000cce) = ushort(G<int>(0x06014a74));
  }
  int tries = 0;
  while (tries < G<int>(0x06014a94) && f_0600af14() < 0) tries = tries + 1;
  if (tries == G<int>(0x06014a94)) f_0600af3c();
  f_06010b28(G<uint>(0x06014a8c), G<uint>(0x06014a90));
  G<uint>(0x06002000) = 0x06014838;  // the service table (0x06014810 + 10 words)
  f_0600adfc();
  if (G<uint>(0x06014a7c) != 0) f_0600afb8(G<uint>(0x06014a78), G<uint>(0x06014a7c), G<uint>(0x06014a80));
  f_06000678();
  for (;;) wait_field();
}

// 0x0600b140: set up the 28-byte entry table (param_1, param_2 entries): mark every entry free (state 3), clear the
// current-entry words and select the on-chip timer clock; returns 0
undefined4 f_0600b140(int param_1, int param_2)
{
  G<undefined4>(0x06014ae0) = 0;
  G<undefined4>(0x06014adc) = 0;
  for (int i = 0; i < param_2; ++i) {
    *(Ptr<undefined1>)(param_1 + i * 0x1c + 0x1a) = 3;
  }
  G<int>(0x06014ae8) = param_1;
  G<int>(0x06014aec) = param_2;
  byte tcr = G<undefined1>(0xfffffe16);
  G<undefined1>(0xfffffe16) = tcr & 0xfc | 2;
  return 0;
}

// 0x0600b180: address of the first entry of the table whose state byte is 3 (free), or 0 when there is none
int f_0600b180()
{
  int offset = 0;
  for (int i = 0; i < G<int>(0x06014aec); ++i, offset += 0x1c) {
    if (*(Ptr<char>)(offset + G<int>(0x06014ae8) + 0x1a) == '\x03') return offset + G<int>(0x06014ae8);
  }
  return 0;
}

// 0x0600b1bc: initialise an entry: two parameters at +4 and +8, zero the rest, state 0, then hand it to 0x0600b274
void f_0600b1bc(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  *(Ptr<undefined4>)(param_1 + 4) = param_2;
  *(Ptr<undefined1>)(param_1 + 0x1a) = 0;
  *(Ptr<undefined4>)(param_1 + 8) = param_3;
  *(Ptr<undefined4>)(param_1 + 0xc) = 0;
  *(Ptr<undefined4>)(param_1 + 0x10) = 0;
  *(Ptr<undefined1>)(param_1 + 0x1b) = 0;
  f_0600b274(param_1, param_4);
}

// 0x0600b1d8: take a free entry and make it the only one in the ring (the ring's head 0x06014adc, the current entry
// 0x06014ae0, its next pointer itself); returns it, or 0 when there is none or a ring exists already
undefined4 f_0600b1d8(undefined4 param_1, undefined4 param_2)
{
  const uint entry = uint(f_0600b180());
  if (G<int>(0x06014adc) == 0) {
    G<uint>(0x06014adc) = entry;
    G<uint>(0x06014ae0) = entry;
    *Ptr<uint>(entry) = entry;
    f_0600b1bc(int(entry), param_1, 0, param_2);
    return entry;
  }
  return 0;
}

// 0x0600b218: take a free entry and link it into the ring after its last entry (the one whose next pointer is the
// head); returns it, or 0 when there is no ring
Ptr<int> f_0600b218(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  const uint entry = uint(f_0600b180());
  uint last = G<uint>(0x06014adc);
  if (last != 0) {
    while ((*Ptr<uint>(last)).get() != G<uint>(0x06014adc)) last = (*Ptr<uint>(last)).get();
    *Ptr<uint>(entry) = (*Ptr<uint>(last)).get();
    *Ptr<uint>(last) = entry;
    f_0600b1bc(int(entry), param_1, param_2, param_3);
    return Ptr<int>(entry);
  }
  return Ptr<int>(0u);
}

// 0x0600b274: store the period param_2 at +0x14 of the entry param_1 and the timer count for it at +0x18: 0xffff for
// 0x7fffffff (never), else param_2 as a float divided by a clock constant (one of four: the video standard in
// TVSTAT bit 0 and the word at 0x06000324 choose) and then by the on-chip timer's divider (8 << 2 * the clock bits
// of 0xfffffe16), truncated to 16 bits
void f_0600b274(int param_1, int param_2)
{
  *Ptr<int>(param_1 + 0x14) = param_2;
  ushort count;
  if (param_2 == 0x7fffffff) {
    count = 0xffff;
  } else {
    const uint period = f_06009324(uint(param_2));
    const bool pal = (G<ushort>(0x25f80004) & 1) == 1;
    const bool alt = G<uint>(0x06000324) != 0;
    uint clock;
    if (pal) clock = alt ? 0x3d100901 : 0x3d197ae7;
    else clock = alt ? 0x3d0f08e5 : 0x3d186a16;
    const uint per_tick = f_060091e4(clock, period);
    const uint divider = f_060090d4(8, int((G<byte>(0xfffffe16) & 3) << 1));
    count = ushort(f_0600937c(f_060091e4(f_06009324(divider), per_tick)));
  }
  *Ptr<ushort>(param_1 + 0x18) = count;
}

// 0x0600b2f8: take an entry out of the ring (the ring is reset when it was the only one) and mark it free (state 3);
// returns 0, or -1 when the entry is not in the ring
undefined4 f_0600b2f8(Ptr<undefined4> param_1)
{
  const uint entry = uint(param_1.addr);
  uint prev = G<uint>(0x06014adc);
  if (prev == entry) {
    G<uint>(0x06014adc) = (*Ptr<uint>(entry)).get();
    if (G<uint>(0x06014adc) == entry) f_0600b5a4();
  } else {
    while ((*Ptr<uint>(prev)).get() != entry) {
      prev = (*Ptr<uint>(prev)).get();
      if (prev == G<uint>(0x06014adc)) return 0xffffffff;
    }
    *Ptr<uint>(prev) = (*Ptr<uint>(entry)).get();
  }
  *Ptr<byte>(entry + 0x1a) = 3;
  return 0;
}

// 0x0600b342: set the flag byte +0x1b of an entry; returns 0
undefined4 f_0600b342(int param_1)
{
  *(Ptr<undefined1>)(param_1 + 0x1b) = 1;
  return 0;
}

// 0x0600b34c: clear the flag byte +0x1b of an entry; returns 0
undefined4 f_0600b34c(int param_1)
{
  *(Ptr<undefined1>)(param_1 + 0x1b) = 0;
  return 0;
}

// 0x0600b38c: wait for the on-chip timer flag (bit 3), set bit 0 and clear bit 4 of the next register, then write the
// 16-bit value at +0x18 of the current entry into the timer's two data bytes
void f_0600b38c()
{
  byte status;
  do {
    status = G<undefined1>(0xfffffe11);
  } while ((status & 8) == 0);
  G<undefined1>(0xfffffe11) = status & 0xf7 | 1;
  byte control = G<undefined1>(0xfffffe17);
  G<undefined1>(0xfffffe17) = control & 0xef;
  G<undefined1>(0xfffffe14) = (char)((ushort)*(Ptr<undefined2>)(G<int>(0x06014ae0) + 0x18) >> 8);
  G<undefined1>(0xfffffe15) = (char)*(Ptr<undefined2>)(G<int>(0x06014ae0) + 0x18);
}

// 0x0600b3c2: the timer scheduler. The timer words 0x06014af0/af4/af8 are saved into the current entry (0x06014ae0;
// state 2) and, unless the stop flag 0x06014b00 is set, the ring of entries (next pointer at +0) is searched from it
// for the first with flag +0x1b clear and state +0x1a of 0 (its +4 value is returned) or 2 (the current one again, 0
// returned). That entry becomes current (state 1), its saved words go back to the timer words and its tick count is
// loaded by 0x0600b38c. The timer's compare-match interrupt (bit 3 of 0xfffffe10) is enabled and the stop flag
// cleared when the entry has a period, else the interrupt is disabled and the flag set.
uint f_0600b3c2()
{
  uint cur = G<uint>(0x06014ae0);
  *Ptr<uint>(cur + 0x10) = G<uint>(0x06014af8);
  *Ptr<uint>(cur + 8) = G<uint>(0x06014af0);
  *Ptr<uint>(cur + 0xc) = G<uint>(0x06014af4);
  *Ptr<byte>(cur + 0x1a) = 2;
  uint result = 0;
  if (G<uint>(0x06014b00) == 0) {
    uint entry = cur;
    for (;;) {
      entry = (*Ptr<uint>(entry)).get();
      if (entry == cur) break;
      if ((*Ptr<byte>(entry + 0x1b)).get() != 0) continue;
      const uint state = (*Ptr<byte>(entry + 0x1a)).get();
      if (state == 0) {
        result = (*Ptr<uint>(entry + 4)).get();
        break;
      }
      if (state == 2) break;
    }
    G<uint>(0x06014ae0) = entry;
  }
  cur = G<uint>(0x06014ae0);
  *Ptr<byte>(cur + 0x1a) = 1;
  G<uint>(0x06014af8) = (*Ptr<uint>(cur + 0x10)).get();
  G<uint>(0x06014af0) = (*Ptr<uint>(cur + 8)).get();
  G<uint>(0x06014af4) = (*Ptr<uint>(cur + 0xc)).get();
  f_0600b38c();
  byte control = G<byte>(0xfffffe10);
  const bool never = (*Ptr<uint>(G<uint>(0x06014ae0) + 0x14)).get() == 0x7fffffff;
  if (never) control = control & 0xf7;
  else control = control | 8;
  G<uint>(0x06014b00) = never ? 1 : 0;
  G<byte>(0xfffffe10) = control;
  return result;
}

// 0x0600b46a: the timer's compare-match interrupt handler: load the next tick count (0x0600b38c) and set the "fired"
// word 0x06014ae4
void f_0600b46a()
{
  f_0600b38c();
  G<uint>(0x06014ae4) = 1;
}

// 0x0600b5a4: reset the entry table: current-entry words 0x06014adc and 0x06014ae0 cleared, the hook through slot
// 0x06000310 called with (0x65, 0), the timer's interrupt disabled (bit 3 of 0xfffffe10 cleared) and every entry marked
// free (state 3); returns 0. The interrupt-mask changes and the short delay loop are not kept.
undefined4 f_0600b5a4()
{
  G<uint>(0x06014adc) = 0;
  G<uint>(0x06014ae0) = 0;
  CodeRef{G<uint>(0x06000310)}(0x65, 0);
  G<byte>(0xfffffe10) = G<byte>(0xfffffe10) & 0xf7;
  for (int i = 0; i < G<int>(0x06014aec); ++i) {
    *Ptr<byte>(i * 0x1c + G<uint>(0x06014ae8) + 0x1a) = 3;
  }
  return 0;
}

// 0x0600b660: leave to the BIOS: the SCU mask routine (slot 0x340) called with 0xbfff, a negative mode hangs, modes
// other than 1 run 0x0600b6b2 (mode 2 always, others when the BIOS's CD flag at 0x06000ccc is 1), then a jump through
// the BIOS slot at 0x0600026c. The status register's interrupt mask changes are not kept.
void f_0600b660(int param_1)
{
  CodeRef{G<uint>(0x06000340)}(0xbfff);
  if (param_1 < 0) {
    for (;;) wait_field();
  }
  if (param_1 != 1) {
    if (param_1 == 2) {
      f_0600b6b2();
    } else if (G<byte>(0x06000ccc) == 1) {
      f_0600b6b2();
    }
  }
  CodeRef{G<uint>(0x0600026c)}();
}

// 0x0600b6d8: tail jump through the code pointer at 0x06000320 with r4 = 0
void f_0600b6d8()
{
  CodeRef{G<uint>(0x06000320)}(0);
}

// 0x0600b6b2 (by hand; 0x0600b660's modes other than 1, which the game never passes: its calls of service +0x204 all
// pass 1, so this runs on no path the oracle shows): the clock back to the BIOS's (0x0600b6d8), the CD block
// stopped (0x0600b6e0), then, when that and the BIOS's slot 0x29C (r4 = 0) both answer 0, the wait before the exit
// (0x0600b7f6). Returns the first non-zero answer.
int f_0600b6b2()
{
  f_0600b6d8();
  int result = (int)f_0600b6e0();
  if (result == 0) {
    result = (int)CodeRef{G<uint>(0x0600029c)}(0);
    if (result == 0) {
      f_0600b7f6();
      return 0;
    }
  }
  return result;
}

// 0x0600b6e0: stop the CD block: CDC library 0x0600ba4a(1, 0, 0), wait for HIRQ bit 0x40 (0x0600b760), check the
// drive's status (0x0600b78e), then 0x0600b7e6; -1 when any step fails, else 0
undefined4 f_0600b6e0()
{
  if (f_0600ba4a(1, 0, 0, 0) != 0) {
    return 0xffffffff;
  }
  if (f_0600b760(0x40) != 0) {
    return 0xffffffff;
  }
  if (f_0600b78e() != 0) {
    return 0xffffffff;
  }
  f_0600b7e6();
  return 0;
}

// 0x0600b760: wait for any of the HIRQ bits param_1 (0x0600b720), at most 0x002C4020 polls: 0 when seen, else -1
undefined4 f_0600b760(undefined4 param_1)
{
  for (int i = 0; i < 0x002c4020; ++i) {
    if (f_0600b720(param_1)) {
      return 0;
    }
  }
  return 0xffffffff;
}

// 0x0600b78e: the drive's status (CDC library 0x0600b860 into a 16-byte buffer): -1 when that fails or the status
// nibble is 6, 7 or 10; else -1 when HIRQ bit 0x20 is set, 0 when not
undefined4 f_0600b78e()
{
  SatStack frame;
  Ptr<byte> status = frame.alloc<byte>(16);
  if ((int)f_0600b860(status.addr) != 0) {
    return 0xffffffff;
  }
  const byte state = status[0] & 0xf;
  if (state == 6 || state == 7 || state == 10) {
    return 0xffffffff;
  }
  return f_0600b720(0x20) ? 0xffffffff : 0;
}

// 0x0600b7f6: on a stack at 0x06002000 (0x06011384 swaps r15; not modelled natively), poll the BIOS's slot 0x288
// (r4 = 0) until it answers below 0, at most 0x00E4E1C1 times, then leave through SYS_EXIT (slot 0x26C)
void f_0600b7f6()
{
  for (int i = 0; i <= 0x00e4e1c1; ++i) {
    if ((int)CodeRef{G<uint>(0x06000288)}(0) < 0) {
      break;
    }
  }
  CodeRef{G<uint>(0x0600026c)}();
}

// 0x0600b720: true when any of the bits in param_1 is set in the value returned by 0x0600c456
bool f_0600b720(uint param_1)
{
  uint bits = f_0600c456();
  return (bits & param_1) != 0;
}

// 0x0600b7e6: call 0x0600c2f8(0x17, -1), then tail-call 0x0600c412
void f_0600b7e6()
{
  f_0600c2f8(0x17, 0xffffffff);
  f_0600c412();
}

// 0x0600b89a: tail jump to 0x06011400 with the caller's r4
longlong f_0600b89a(undefined4 param_1)
{
  return f_06011400(param_1);
}

// 0x0600bab4: send command 5 (word 0x05000000, 0) to 0x06011390 with r4 = 0
void f_0600bab4()
{
  SatStack frame;
  Ptr<undefined4> cmd = frame.alloc<undefined4>(2);
  cmd[0] = 0x05000000;
  cmd[1] = 0;
  f_06011390(0, (undefined4)cmd.addr);
}

// 0x0600bc90: send command 0x30 with the byte param_1 (words 0x30000000, param_1 << 24) to 0x06011390 with r4 = 0x40
void f_0600bc90(byte param_1)
{
  SatStack frame;
  Ptr<undefined4> cmd = frame.alloc<undefined4>(2);
  cmd[0] = 0x30000000;
  cmd[1] = (uint)param_1 << 0x18;
  f_06011390(0x40, (undefined4)cmd.addr);
}

}  // namespace spe::game
