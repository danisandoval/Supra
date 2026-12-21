// Ported from the decompiled main program (docs/porting.md): functions at 0x06025000-0x06025FFF, in address order.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x060252a4: select entry param_1 of the 0x1c-byte table at 0x0603dd38 (its word at +0xc goes to 0x06006784), or
// clear both when its flag in the table at 0x06040b54 is 0; entry 0 leaves them alone; always clears 0x06042744
void f_060252a4(int param_1)
{
  if (param_1 != 0) {
    if (G<int>(0x06040b54 + param_1 * 4) == 0) {
      G<int>(0x06042740) = 0;
      G<uint>(0x06006784) = 0;
    }
    else {
      if (G<int>(0x06006ba8) == 0) {
        f_06020078(G<uint>(0x06040b54 + param_1 * 4));
      }
      int offset = (int)(short)((short)param_1 * 0x1c);
      G<int>(0x06042740) = 0x0603dd38 + offset;
      G<uint>(0x06006784) = G<uint>(0x0603dd38 + offset + 0xc);
    }
  }
  G<uint>(0x06042744) = 0;
}

// 0x06025324: true when bit 9 of the second word of the record returned by the callback at +0x1d8 is set
undefined4 f_06025324()
{
  uint rec = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1d8)}();
  if ((G<uint>(rec + 4) & 0x200) != 0) {
    return 1;
  }
  return 0;
}

// 0x0602534a: wait until the 0x06038fc8 status reads 1, send the request with 0x06038ff4, wait for 1 again
void f_0602534a(undefined4 param_1)
{
  while (f_06038fc8() != 1) {
  }
  f_06038ff4(as<Ptr<uint>>(param_1));
  while (f_06038fc8() != 1) {
  }
}

// 0x06025374: tail call 0x06038ff4 with the same argument, returning its result
undefined4 f_06025374(Ptr<uint> param_1)
{
  return f_06038ff4(param_1);
}

// 0x0602537a: build the 4-byte request at 0x06042748 from the first two bytes of a table entry and a
// third byte, then send it
undefined4 f_0602537a(Ptr<undefined1> param_1, undefined1 param_2)
{
  G<undefined1>(0x06042748) = *param_1;
  G<undefined1>(0x06042749) = param_1[1];
  G<undefined1>(0x0604274b) = 0xff;
  G<undefined1>(0x0604274a) = param_2;
  return f_06025374(as<Ptr<uint>>(P<undefined1>(0x06042748)));
}

// 0x06025394: send the request 0xa0 0x00 (6 or 7 by the flag) 0xff
void f_06025394(int param_1)
{
  G<undefined1>(0x06042748) = 0xa0;
  G<undefined1>(0x06042749) = 0;
  if (param_1 == 0) {
    G<undefined1>(0x0604274a) = 6;
  }
  else {
    G<undefined1>(0x0604274a) = 7;
  }
  G<undefined1>(0x0604274b) = 0xff;
  f_0602534a(as<undefined4>(P<undefined1>(0x06042748)));
}

// 0x060253b6: reset the request blocks at 0x0604274c..0x0604276d to their start values, send the table at
// 0x06040ba4, and send the 0xa0 0x00 request chosen by the flag of 0x06025324
void f_060253b6(undefined4 param_1)
{
  f_06038f50(param_1);
  G<undefined4>(0x0604274c) = 2;
  G<undefined1>(0x06042750) = 2;
  G<undefined1>(0x06042751) = 1;
  G<undefined4>(0x06042754) = 2;
  G<undefined1>(0x06042758) = 2;
  G<undefined1>(0x06042759) = 99;
  G<undefined1>(0x0604275c) = 0xf;
  G<undefined4>(0x06042760) = 3;
  G<undefined4>(0x06042768) = 2;
  G<undefined1>(0x0604276c) = 1;
  G<undefined1>(0x0604276d) = 1;
  f_0602534a(as<undefined4>(P<undefined1>(0x06040ba4)));
  G<undefined4>(0x06042774) = 0;
  G<undefined4>(0x06042778) = 0x29;
  G<undefined4>(0x06042770) = f_06025324();
  f_06025394(G<undefined4>(0x06042770));
}

// 0x06025412: tail call 0x06038e9c with the same argument
void f_06025412(undefined4 param_1)
{
  f_06038e9c(param_1);
}

// 0x06025418: tail call 0x06038fc8, returning its result
undefined4 f_06025418()
{
  return f_06038fc8();
}

// 0x0602541e: tail call 0x060390be, returning its result
undefined4 f_0602541e()
{
  return f_060390be();
}

// 0x06025464: store param_1 in 0x06042774; when it is below 0xff and param_2 is 1, either call the callback at
// +0xd4 (param_1 == -0x100) or send the request with the byte at +3 of the entry 0x06042778 added; returns the
// stored value
int f_06025464(int param_1, int param_2)
{
  if (param_1 < 0xff) {
    G<int>(0x06042774) = param_1;
    if (param_2 == 1) {
      if (param_1 == -0x100) {
        CodeRef{G<uint>(G<uint>(0x06002000) + 0xd4)}(P<undefined4>(0x06042760));
      }
      else {
        f_0602537a(P<undefined1>(0x06040ba4), (undefined1)(P<byte>(0x0603deb3)[G<int>(0x06042778) * 4] + param_1));
      }
    }
  }
  return G<int>(0x06042774);
}

// 0x060254fe: send table entry param_1 (4 bytes: 0xaf 'o' <id> <value>): id 0 calls the callback at +0xd4; else,
// above the -0x100 limit, set up the request block with the value (bit 7 selects 0 or 0xf at 0x0604275c) and the
// id mapped by the callback at +0x88, and send it; a non-matching entry is sent as it is unless save-locked.
// Returns 1 when nothing was sent
undefined4 f_060254fe(int param_1)
{
  Ptr<byte> entry = P<byte>(0x0603deb0) + param_1 * 4;
  if (entry[0] == 0xaf && entry[1] == 'o') {
    if (entry[2] == 0) {
      CodeRef{G<uint>(G<uint>(0x06002000) + 0xd4)}(P<undefined4>(0x06042760));
    }
    else if (-0x100 < G<int>(0x06042774)) {
      uint value = entry[3];
      if ((value & 0x80) == 0) {
        G<undefined1>(0x0604275c) = 0xf;
      }
      else {
        value = value & 0x7f;
        G<undefined1>(0x0604275c) = 0;
      }
      value = value + G<int>(0x06042774);
      byte id = (byte)CodeRef{G<uint>(G<uint>(0x06002000) + 0x88)}(entry[2]);
      G<byte>(0x06042750) = id;
      G<byte>(0x06042758) = id;
      CodeRef{G<uint>(G<uint>(0x06002000) + 0xd0)}(P<undefined4>(0x0604274c));
      return f_0602537a(P<undefined1>(0x06040ba4), (undefined1)(value & 0x7f));
    }
  }
  else if (G<int>(0x06006ba8) == 0) {
    return f_06025374(as<Ptr<uint>>(entry));
  }
  return 1;
}

// 0x060254ba: send table entry param_1 (entry byte 2 replaces param_2 unless it is 0xff); outside the
// save-locked state only entry 0x21 is sent, otherwise returns 1
undefined4 f_060254ba(int param_1, uint param_2)
{
  if (G<int>(0x06006ba8) != 0 && param_1 != 0x21) {
    return 1;
  }
  param_1 = param_1 * 4;
  uint value = param_2;
  if (P<byte>(0x0603deb2)[param_1] != 0xff) {
    value = P<byte>(0x0603deb2)[param_1];
  }
  return f_0602537a(P<undefined1>(0x0603deb0) + param_1, (undefined1)value);
}

// 0x060256ba: send the table at 0x0603deb0 and its entry at +0x88, then call the callback at +0xd4 with 0x06042760
void f_060256ba()
{
  f_06025374(as<Ptr<uint>>(P<byte>(0x0603deb0)));
  f_06025374(as<Ptr<uint>>(P<byte>(0x0603deb0 + 0x88)));
  CodeRef{G<uint>(G<uint>(0x06002000) + 0xd4)}(P<undefined4>(0x06042760));
}

// 0x060256de (from the disassembly; no Ghidra function, export 0x06006148): a positive param_1 stored to
// 0x06042778; returns that word
int f_060256de(int param_1)
{
  if (param_1 > 0) G<int>(0x06042778) = param_1;
  return G<int>(0x06042778);
}

// 0x06025708: send the standard entries (unless mode 1); returns the result of the last, or 1
undefined4 f_06025708()
{
  if (G<int>(0x06006948) != 1) {
    f_060254fe(0xe);
    f_060254fe(0x10);
    f_060254fe(0x13);
    f_060254ba(0x14, 0xf);
    return f_060254ba(0xf, 3);
  }
  return 1;
}

// 0x06025732: name pointer: in mode 1 from the table at 0x06040be0 indexed by two bytes of 0x06040bf0 (at the
// indices from 0x06022492(0) and (1)), otherwise from the table at 0x06040ba8 at param_1 + 7
Ptr<undefined> f_06025732(int param_1)
{
  uint table;
  if (G<int>(0x06006948) == 1) {
    uint hi = P<byte>(0x06040bf0)[f_06022492(0)];
    uint lo = P<byte>(0x06040bf0)[f_06022492(1)];
    param_1 = hi * 2 + lo;
    table = 0x06040be0;
  }
  else {
    param_1 = param_1 + 7;
    table = 0x06040ba8;
  }
  return Ptr<undefined>(G<uint>(table + param_1 * 4));
}

// 0x06025776 (from the disassembly; no Ghidra function, export 0x06006130): unless param_1 is -1, store it to
// 0x06042770 and send the request 0x06025394 with it; returns that word
int f_06025776(int param_1)
{
  if (param_1 != -1) {
    G<int>(0x06042770) = param_1;
    f_06025394(param_1);
  }
  return G<int>(0x06042770);
}

// 0x0602578e: 1 when param_1 equals the value of 0x06038f2e
undefined4 f_0602578e(int param_1)
{
  int v = (int)f_06038f2e();
  if (param_1 == v) {
    return 1;
  }
  return 0;
}

// 0x060257b2..0x060257e8 (from the disassembly; no Ghidra functions, exports 0x06006040-0x06006060 and 0x06006110):
// each sends one entry of the sound request table (0x0603DFA0..0x0603DFF4) through 0x06025374, returning its result
undefined4 f_060257b2() { return f_06025374(P<uint>(0x0603dfa0)); }
undefined4 f_060257b8() { return f_06025374(P<uint>(0x0603dfa4)); }
undefined4 f_060257be() { return f_06025374(P<uint>(0x0603dfe8)); }
undefined4 f_060257c4() { return f_06025374(P<uint>(0x0603dff4)); }
undefined4 f_060257ca() { return f_06025374(P<uint>(0x0603dfa8)); }
undefined4 f_060257d0() { return f_06025374(P<uint>(0x0603dfb0)); }
undefined4 f_060257d6() { return f_06025374(P<uint>(0x0603dfac)); }
undefined4 f_060257dc() { return f_06025374(P<uint>(0x0603dfb4)); }
undefined4 f_060257e2() { return f_06025374(P<uint>(0x0603dfdc)); }
undefined4 f_060257e8() { return f_06025374(P<uint>(0x0603dfe4)); }

// 0x060257ee: wait for the status to read 1, then send the table at 0x0603dfb8
void f_060257ee()
{
  while (f_06025418() != 1) {
  }
  f_06025374(as<Ptr<uint>>(P<byte>(0x0603dfb8)));
}

// 0x060257fe: wait for the status to read 1, then send the table at 0x0603dfec
void f_060257fe()
{
  while (f_06025418() != 1) {
  }
  f_06025374(as<Ptr<uint>>(P<byte>(0x0603dfec)));
}

// 0x0602580e: send the table at 0x0603dfcc
void f_0602580e()
{
  f_06025374(as<Ptr<uint>>(P<byte>(0x0603dfcc)));
}

// 0x06025864: pending-count handler: with the lock word clear, move the count into 0x06006698 and return 0x498;
// with bit 4 of 0x060425d4 set, move up to 60 of it and call 0x060254fe(0x46); else return that flag word
uint f_06025864()
{
  uint result = 0;
  if (G<int>(0x0604277c) != 0) {
    if (G<int>(0x060066ac) == 0) {
      G<int>(0x06006698) = G<int>(0x0604277c);
      G<int>(0x0604277c) = 0;
      result = 0x498;
    }
    else {
      result = G<uint>(0x060425d4);
      if ((result & 0x10) != 0) {
        int n = G<int>(0x0604277c);
        if (0x3c < n) {
          n = 0x3c;
        }
        G<int>(0x06006698) = G<int>(0x06006698) + n;
        G<int>(0x0604277c) = G<int>(0x0604277c) - n;
        return f_060254fe(0x46);
      }
    }
  }
  return result;
}

// 0x06025610: for a table entry (4 bytes: 0xaf 'o' <id> ..), query the device with the id and, when the status
// says a connected device of the other kind, store the id and send the request; returns 1 when nothing to do
undefined4 f_06025610(int param_1)
{
  SatStack frame;
  Ptr<byte> status = frame.alloc<byte>(12);
  Ptr<byte> entry = P<byte>(0x0603deb0) + param_1 * 4;

  if (entry[0] == 0xaf && entry[1] == 'o' && entry[2] != 0) {
    byte id = (byte)CodeRef{G<uint>(G<uint>(0x06002000) + 0x88)}(entry[2]);
    int iVar1 = CodeRef{G<uint>(G<uint>(0x06002000) + 0xcc)}(status);
    if (iVar1 == 0) {
      byte kind = status[0] & 0xf;
      if (kind == 6 || kind == 7 || kind == 9 || kind == 10) {
        return 1;
      }
      if (kind != 0 && (kind == 1 || kind == 2)) {
        if (id == status[6]) {
          return 1;
        }
        G<byte>(0x0604276c) = id;
        CodeRef{G<uint>(G<uint>(0x06002000) + 0xd4)}(P<undefined4>(0x06042768));
      }
    }
    return 0;
  }
  return 1;
}

// 0x060258b0: clear the 8 entries' words of the tables at 0x060069c0 (stride 0x10) and 0x06006a40
undefined4 f_060258b0()
{
  for (int i = 0; i < 8; i++) {
    (P<uint>(0x060069c0))[i * 4] = 0;
    (P<uint>(0x06006a40))[i] = 0;
  }
  return 8;
}

// 0x060258f4: bubble-sort the 8 sixteen-byte entries at 0x060069c0 by their first word (an entry with id 0 whose
// state is 2 counts as 0x23280000 higher), then record each entry's rank under its id in 0x06006ae0
void f_060258f4()
{
  SatStack frame;
  Ptr<undefined1> tmp = frame.alloc<undefined1>(20);

  for (int pass = 0; pass < 7; pass++) {
    for (int j = 0; j < 7 - pass; j++) {
      int a = (P<int>(0x060069c0))[j * 4];
      int b = (P<int>(0x060069c0))[(j + 1) * 4];
      if ((P<byte>(0x060069cd))[j * 0x10] == 0 && (P<uint>(0x06006a40))[(P<byte>(0x060069cd))[j * 0x10]] == 2) {
        a = a + 0x23280000;
      }
      if ((P<byte>(0x060069cd))[(j + 1) * 0x10] == 0 &&
          (P<uint>(0x06006a40))[(P<byte>(0x060069cd))[(j + 1) * 0x10]] == 2) {
        b = b + 0x23280000;
      }
      if (b < a) {
        Ptr<undefined1> pj = Ptr<undefined1>(0x060069c0 + j * 0x10);
        Ptr<undefined1> pj1 = Ptr<undefined1>(0x060069c0 + (j + 1) * 0x10);
        f_060192e8(tmp, pj1, 0x10);
        f_060192e8(pj1, pj, 0x10);
        f_060192e8(pj, tmp, 0x10);
      }
    }
  }
  for (int i = 0; i < 8; i++) {
    (P<uint>(0x06006ae0))[(P<byte>(0x060069cd))[i * 0x10]] = i;
  }
}

// 0x06025a2c: for each of the 8 sorted entries fill the per-slot arrays (value from the callback at 0x060d01e4,
// entry pointer, id and two bytes of the entry); remember the slot of the id-0 entry
void f_06025a2c()
{
  for (int i = 0; i < 8; i++) {
    int off = i * 0x10;
    if ((P<uint>(0x06006a40))[(P<byte>(0x060069cd))[off]] == 2 && (P<byte>(0x060069cd))[off] == 0) {
      (P<uint>(0x060063bc))[i] = 0;
    }
    else {
      (P<uint>(0x060063bc))[i] = CodeRef{G<uint>(0x060d01e4)}((P<uint>(0x060069c0))[i * 4]);
    }
    (P<uint>(0x060063dc))[i] = 0x060069c4 + off;
    (P<uint>(0x0600637c))[i] = (P<byte>(0x060069cd))[off];
    (P<uint>(0x0600639c))[i] = (P<byte>(0x060069cf))[off];
    (P<uint>(0x0600635c))[i] = (P<byte>(0x060069ce))[off];
    if ((P<byte>(0x060069cd))[off] == 0) {
      G<int>(0x060066bc) = i;
    }
  }
  G<int>(0x06006334) = G<int>(0x060066bc);
}

// 0x06025b28: set up a race's course position state from the course record: start position, the end position
// and the checkpoint table (spacing 300 per step, or 0x5dc steps in the 2-player-style mode 2)
void f_06025b28(int param_1)
{
  G<int>(0x060066b4) = G<int>(param_1 + 4);
  G<int>(0x06042790) = G<int>(0x060066b4);
  if (G<int>(0x0600663c) == 2) {
    G<int>(0x06042780) = 0xb9a;
    if (G<char>(0x06004e61) == '\0') {
      G<int>(0x060066a8) = 5;
      if (G<int>(0x06006b84) == 0) {
        G<int>(0x0604278c) = G<int>(0x060066b4) + 0x5dc;
      }
      else {
        G<int>(0x0604278c) = -0x5dc - G<int>(0x060066b4);
      }
    }
    else {
      G<int>(0x060066a8) = -1;
      G<int>(0x0604278c) = 0x7fffffff;
    }
  }
  else {
    Ptr<int> list = G<Ptr<int>>((uint)(P<byte>(0x06004e37))[G<char>(0x06004e5b)] * 4 + G<uint>(param_1 + 8));
    G<int>(0x06006c14) = (short)(f_06018b08(*list << 0x10, 0x111eb) >> 16);
    G<int>(0x060066a8) = 0;
    while (list = list + 1, -1 < *list) {
      int n = G<int>(0x060066a8) + 1;
      (P<int>(0x06006c14))[n] = (short)(f_06018b08(*list << 0x10, 0x111eb) >> 16);
      G<int>(0x060066a8) = G<int>(0x060066a8) + 1;
    }
    G<int>(0x06042780) = G<int>(0x06006c14);
    if (G<int>(0x06006b84) == 0) {
      G<int>(0x0604278c) = G<int>(0x060066a8) * 300 + G<int>(0x06042790);
    }
    else {
      G<int>(0x0604278c) = G<int>(0x060066a8) * -300 - G<int>(0x06042790);
    }
  }
  G<int>(0x06042788) = 1;
  G<int>(0x06042784) = 1;
  G<int>(0x06006668) = 0;
  G<int>(0x06006664) = 0;
  G<int>(0x06006670) = 0;
  G<int>(0x0600666c) = 0;
  G<int>(0x060066a4) = 0;
  G<int>(0x060066a0) = 0;
  G<int>(0x06006c14) = 0;
  G<int>(0x0604277c) = G<int>(0x06042780);
}

// 0x06025c98: clear the 8 entries of the tables at 0x06006a40 (words) and 0x06006a60 (halfwords, stride 8)
undefined4 f_06025c98()
{
  for (int i = 0; i < 8; i++) {
    (P<uint>(0x06006a40))[i] = 0;
    (P<ushort>(0x06006a60))[i * 4] = 0;
  }
  return 8;
}

// 0x06025cc2: clear the first param_1 entries of the tables at 0x06006a40 / 0x06006a60 and set the rest to state 2
void f_06025cc2(int param_1)
{
  int i = 0;
  for (; i < param_1; i++) {
    (P<uint>(0x06006a40))[i] = 0;
    (P<ushort>(0x06006a60))[i * 4] = 0;
  }
  for (; i < 8; i++) {
    (P<uint>(0x06006a40))[i] = 2;
    (P<ushort>(0x06006a60))[i * 4] = 0;
  }
}

// 0x06025d1e: per-field checkpoint check for player param_1: advance its timers (0x06006664 / 0x0600666c), and when
// its car passes the next checkpoint (0x06042784 * 300 + 0x06042790, mirrored with 0x06006b84) record the split and
// lap; mark other entries that passed 0x0604278c; returns the short at 0x06006aa0[param_1 * 4]
int f_06025d1e(int param_1)
{
  Ptr<int> timer = P<int>(0x06006664);
  Ptr<int> split = P<int>(0x0600666c);
  Ptr<int> next_cp = P<int>(0x06042784);
  Ptr<int> cars = P<int>(0x06046c8c);
  bool crossed = false;
  int target;
  if (G<int>(0x06006b84) == 0) {
    target = next_cp[param_1] * 300 + G<int>(0x06042790);
  }
  else {
    target = next_cp[param_1] * -300 - G<int>(0x06042790);
  }
  // Keep the original time units. The crossing correction uses velocity in distance per whole tick.
  const int elapsed = rate::half(0x7ff);
  timer[param_1] = timer[param_1] + elapsed;
  split[param_1] = split[param_1] + elapsed;
  if (0xe0fffbf < timer[param_1]) {
    timer[param_1] = 0xe0fffbf;
  }
  if (0xe0fffbf < split[param_1]) {
    split[param_1] = 0xe0fffbf;
  }
  int rec_off = (short)((short)param_1 * 0xf8);
  for (int i = 0; i < G<int>(0x0600684c); i = i + 1) {
    if (i == param_1) {
      int pos = G<short>(cars[param_1] + 0x5a);
      if ((G<int>(0x06006b84) == 0 && target <= pos) || (G<int>(0x06006b84) != 0 && pos <= target)) {
        crossed = true;
        if (G<char>(cars[param_1] + 0x4c) == 0xb) {
          CodeRef{G<uint>(0x0607700c)}(param_1, cars[param_1]);
        }
        int extra = f_06021f38(Ptr<undefined4>(cars[param_1]), 0, G<int>(0x06042790));
        if (split[param_1] < 0xe0fffbf) {
          split[param_1] = split[param_1] + extra;
        }
        if ((G<int>(0x0600663c) == 1 || G<int>(0x0600663c) == 3 || G<int>(0x0600663c) == 2) &&
            G<char>(0x06004e39) != 8) {
          f_060220e0(split[param_1]);
        }
        f_0602a13c(G<int>(0x06006848) + param_1 * 0xf8, split[param_1]);
        int lap = P<int>(0x060066a0)[param_1];
        uint shown = CodeRef{G<uint>(0x060d01e4)}(split[param_1]);
        P<uint>(0x06006438)[param_1 * 0x20 + lap] = shown;
        if (G<int>(0x06006948) != 0 || G<char>(0x06004e39) == 8) {
          f_06026182(param_1, split[param_1]);
        }
        split[param_1] = 0;
        if (G<int>(0x0600663c) != 2) {
          P<int>(0x0604277c)[param_1] = P<int>(0x0604277c)[param_1] + P<int>(0x06006c14)[next_cp[param_1]];
          P<int>(0x06006c14)[next_cp[param_1]] = 0;
        }
        if (G<char>(0x06004e39) == 2 && G<char>(0x06004e61) == 1) {
          G<int>(0x06046040) = G<int>(0x06046040) + 1;
          G<short>(cars[param_1] + 0x5a) = (short)(G<short>(cars[param_1] + 0x5a) - 300);
          G<short>(0x0604655e + rec_off) = (short)(G<short>(0x0604655e + rec_off) - 300);
        }
        else {
          P<int>(0x060066a0)[param_1] = P<int>(0x060066a0)[param_1] + 1;
          next_cp[param_1] = next_cp[param_1] + 1;
        }
        if (target == G<int>(0x0604278c)) {
          int t = timer[param_1];
          if (t < 0xe0fffbf) {
            t = t + extra;
          }
          P<ushort>(0x06006a60)[i * 4] = 1;
          P<ushort>(0x06006a62)[i * 4] = (ushort)G<byte>(cars[param_1] + 0x4f);
          P<int>(0x06006a64)[i * 2] = t;
          P<int>(0x06006674)[G<int>(0x060066ac)] = t;
          crossed = false;
        }
        else if (P<int>(0x060066a0)[param_1] == G<int>(0x060066a8) - 1 &&
                 (G<char>(0x06004e39) != 8 || param_1 != 1)) {
          f_06021f1c();
        }
      }
    }
    else if (P<ushort>(0x06006a60)[i * 4] == 0) {
      int slot = (short)((short)i * 0x60);
      if (G<int>(0x0604278c) <= G<short>(0x06046226 + slot)) {
        int t = f_06021f38(Ptr<undefined4>(0x060461cc + slot), timer[param_1], G<int>(0x06042790));
        P<ushort>(0x06006a60)[i * 4] = 1;
        P<ushort>(0x06006a62)[i * 4] = (ushort)G<byte>(0x0604621b + slot);
        P<int>(0x06006a64)[i * 2] = t;
      }
    }
  }
  Ptr<int> bonus = P<int>(0x0604277c) + param_1;
  if (*bonus != 0 && G<char>(0x06004e39) != 8) {
    G<int>(0x06006698) = G<int>(0x06006698) + *bonus;
    G<int>(0x060418d0) = 1;
    *bonus = 0;
  }
  if (crossed && G<int>(0x06006ba8) == 0) {
    if (G<char>(0x06004e39) != 8 || param_1 == 0) {
      f_060254fe(0x44);
    }
  }
  return (int)G<short>(0x06006aa0 + param_1 * 8);
}

}  // namespace spe::game
