// Ported from the decompiled main program (docs/porting.md): functions at 0x0601a000-0x0601afff, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601a35c: draw a hook object: push its matrix, then (when its state is above 1 and 0x0601b25c does not return 1)
// apply the hook calls and run the callback at 0x060418dc with the object's pointer at +0x48
void f_0601a35c(int param_1)
{
  CodeRef{G<uint>(0x060d00c8)}(param_1);
  CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
  if (G<int>(param_1 + 0x50) > 1 && f_0601b25c(G<uint>(param_1 + 0x54)) != 1) {
    CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x28));
    CodeRef{G<uint>(0x060d00e8)}(G<uint>(param_1 + 0x24));
    CodeRef{G<uint>(0x060d00e4)}(0x18000, 0x18000, 0x18000);
    CodeRef{G<uint>(0x060418dc)}(G<uint>(param_1 + 0x48), 0x400);
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x0601a3ce: set up the trackside object slots for course param_1 (negative: the list loaded at 0x0605d000, slots at
// 0x06077000; else the course table at 0x0603c664, slots at 0x06041a28): reset the eight records at 0x06041944, then
// one slot per entry (position, model from 0x0604086c, draw callbacks), each dropped onto the ground by the +0x1d0
// routine of the table at 0x060d0000 (a miss keeps the last height offset)
void f_0601a3ce(int param_1)
{
  SatStack frame;
  Ptr<int> hit = frame.alloc<int>(1);
  Ptr<int> extra = frame.alloc<int>(1);
  int last = 0;
  int count;
  uint rec;
  int slots;
  if (param_1 < 0) {
    count = G<int>(0x0605d000);
    rec = 0x0605d008;
    slots = 0x06077000;
  }
  else {
    uint course = 0x0603c664 + (uint)param_1 * 8;
    count = G<int>(course + 4);
    rec = G<uint>(course);
    slots = 0x06041a28;
  }
  G<int>(0x060418e0) = 0;
  G<int>(0x06041a24) = 0;
  f_0601979c(count, slots);
  uint flag = 0x06041a04;
  for (uint r = 0x06041944; r < 0x06041944 + 0xc0; r += 24) {
    f_0601988c(P<undefined4>(r), P<undefined4>(0x0603c6ac));
    G<int>(flag) = 0;
    flag += 4;
  }
  for (int i = 0; i < count; ++i, rec += 16) {
    int slot = f_060197fc();
    if (slot == 0) {
      continue;
    }
    G<int>(0x060418e0) = G<int>(0x060418e0) + 1;
    G<uint>(slot + 8) = 0x06019a7a;
    G<uint>(slot + 0xc) = 0x0601a35c;
    G<uint>(slot + 0x18) = G<uint>(rec);
    G<uint>(slot + 0x1c) = G<uint>(rec + 4);
    G<uint>(slot + 0x20) = G<uint>(rec + 8);
    G<int>(slot + 0x2c) = 0;
    G<int>(slot + 0x28) = 0;
    G<int>(slot + 0x24) = 0;
    G<int>(slot + 0x38) = 0;
    G<int>(slot + 0x34) = 0;
    G<int>(slot + 0x30) = 0;
    G<int>(slot + 0x44) = 0;
    G<int>(slot + 0x40) = 0;
    G<int>(slot + 0x3c) = 0;
    G<uint>(slot + 0x48) = G<uint>(G<uint>(0x0604086c + G<uint>(rec + 0xc) * 4));
    G<int>(slot + 0x4c) = i;
    G<int>(slot + 0x50) = 5;
    G<int>(slot + 0x54) = 0;
    G<int>(slot + 0x58) = 0;
    G<short>(slot + 0x5c) = 0;
    G<short>(slot + 0x5e) = (short)G<uint>(rec + 0xc);
    CodeRef{G<uint>(0x060d01cc)}(8, 0);
    G<uint>(0x060cd83c) = G<uint>(slot + 0x18);
    G<uint>(0x060cd840) = G<uint>(slot + 0x1c);
    G<uint>(0x060cd844) = G<uint>(slot + 0x20);
    G<uint>(0x060cd848) = G<uint>(slot + 0x18);
    G<uint>(0x060cd84c) = G<uint>(slot + 0x1c);
    G<uint>(0x060cd850) = G<uint>(slot + 0x20);
    CodeRef{G<uint>(0x060d01c8)}(5, 6, 7, 8);
    CodeRef{G<uint>(0x060d01d0)}(8, hit, extra, slot + 0x54);
    if (hit[0] == 0) {
      G<int>(slot + 0x1c) = G<int>(slot + 0x1c) + last;
    }
    else {
      G<int>(slot + 0x1c) = G<int>(slot + 0x1c) + hit[0];
      last = hit[0];
    }
  }
}

// 0x0601a5c0: read the two state words at 0x0604256a (short) and 0x06042570 into the out pointers
void f_0601a5c0(Ptr<int> param_1, Ptr<undefined4> param_2)
{
  *param_2 = G<undefined4>(0x06042570);
  *param_1 = (int)G<short>(0x0604256a);
}

// 0x0601a5cc: sum the table entries of the objects at 0x06042574 (count at 0x0604256a, 0x60 bytes each), then tail call 0x06018b08
uint f_0601a5cc()
{
  int sum = 0;
  int obj = G<int>(0x06042574);
  for (int n = (int)G<short>(0x0604256a); 0 < n; n--) {
    uint entry;
    if (G<short>(obj + 0x5c) == 0) {
      entry = G<uint>(0x06040884 + (uint)G<ushort>(obj + 0x5e) * 4);
    } else {
      entry = G<uint>(0x06040878 + (uint)G<ushort>(obj + 0x5e) * 4);
    }
    sum += (int)entry;
    obj += 0x60;
  }
  return f_06018b08(sum, 0xeff0);
}

// 0x0601a612: choose the callback at 0x060418dc, then either draw the slot's object (counting its timer at +0x48 down)
// or, when the timer has run out, drop the slot's count at 0x06042578 and clear +8
uint f_0601a612(int param_1)
{
  uint result;
  SatStack frame;
  Ptr<int> buf = frame.alloc<int>(3);  // buf[2] is read back as the third word

  G<uint>(0x060418dc) = G<uint>(G<int>(0x06006b80) == 0 ? 0x060d0064 : 0x060d006c);
  const bool full = rate::full();  // (the timer and the expiry: UPDATE; the odd pass's redraw draws the stored timer)
  if (full && G<int>(param_1 + 0x48) < 1) {
    uint slot = 0x06042578 + (uint)G<int>(param_1 + 0x50) * 8;
    G<int>(slot) = G<int>(slot) - 1;
    G<uint>(param_1 + 8) = 0;
    result = 0x06042578;
  } else {
    if (full) G<int>(param_1 + 0x48) = G<int>(param_1 + 0x48) - 1;
    CodeRef{G<uint>(0x060d00c8)}(param_1);
    CodeRef{G<uint>(0x060d00dc)}(param_1 + 0x18);
    CodeRef{G<uint>(0x060d01a0)}(buf);
    int z = buf[2];
    if (0 < z && z < 0x280000) {
      CodeRef{G<uint>(0x060d00e4)}(0x10000, G<uint>(0x0603c724 + (uint)(9 - G<int>(param_1 + 0x48)) * 8), 0x10000);
      if (G<int>(param_1 + 0x4c) != 0) {
        CodeRef{G<uint>(0x060418dc)}(G<uint>(param_1 + 0x4c), 0x400);
      }
    }
    result = CodeRef{G<uint>(0x060d00cc)}();
  }
  return result;
}

// 0x0601a702: as 0x0601a612 for a live object only: draw it when its timer at +0x48 is above 0 (the timer is not counted down)
void f_0601a702(int param_1)
{
  SatStack frame;
  Ptr<int> buf = frame.alloc<int>(3);

  G<uint>(0x060418dc) = G<uint>(G<int>(0x06006b80) == 0 ? 0x060d0064 : 0x060d006c);
  if (0 < G<int>(param_1 + 0x48)) {
    CodeRef{G<uint>(0x060d00c8)}(param_1);
    CodeRef{G<uint>(0x060d00dc)}(param_1 + 0x18);
    CodeRef{G<uint>(0x060d01a0)}(buf);
    int z = buf[2];
    if (0 < z && z < 0x280000) {
      CodeRef{G<uint>(0x060d00e4)}(0x10000, G<uint>(0x0603c724 + (uint)(9 - G<int>(param_1 + 0x48)) * 8), 0x10000);
      if (G<int>(param_1 + 0x4c) != 0) {
        CodeRef{G<uint>(0x060418dc)}(G<uint>(param_1 + 0x4c), 0x400);
      }
    }
    CodeRef{G<uint>(0x060d00cc)}();
  }
}

// 0x0601a790: set a slot's timer (+0x48) to 10 and its two callbacks (+8, +0xc) to 0x0601a612 / 0x0601a702, then tail call
// 0x0601a612 for the slot
void f_0601a790(int param_1)
{
  if (!rate::full()) {  // (the set-up: UPDATE; a slot not yet started has nothing to redraw)
    return;
  }
  G<undefined4>(param_1 + 0x48) = 10;
  G<undefined4>(param_1 + 8) = 0x0601a612;
  G<undefined4>(param_1 + 0xc) = 0x0601a702;
  f_0601a612(param_1);
}

// 0x0601a7a0: clear the eight two-word entries at 0x06042578
void f_0601a7a0()
{
  for (uint i = 0; i < 8; i++) {
    G<undefined4>(0x06042578 + i * 8) = 0;
    G<undefined4>(0x0604257c + i * 8) = 0;
  }
}

// 0x0601a7f4: when the object's kind (+0x50, below 8) has fewer than 10 effects live (0x06042578) and the +0x140
// routine of the table at 0x060d0000 reports at least 0x7684, spawn an effect object (0x06027788) for each of its four
// wheels (from the last) whose value at +0x2c is set and whose type (+0x54 nibbles, table 0x06040890) is not 0;
// returns r0 (0x50 when skipped, the +0x140 result, or that of the closing +0xcc call)
uint f_0601a7f4(int param_1)
{
  uint kind = G<uchar>(param_1 + 0x50);
  if (kind >= 8) {
    return 0x50;
  }
  uint live = 0x06042578 + kind * 8;
  if (G<int>(live) >= 10) {
    return 0x50;
  }
  int strength = (int)CodeRef{G<uint>(0x060d0140)}(G<uint>(param_1 + 0xc), 0, G<uint>(param_1 + 0x14));
  if (strength < 0x7684) {
    return (uint)strength;
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  G<uint>(0x060cd830) = G<uint>(param_1 + 0x18);
  G<uint>(0x060cd834) = G<uint>(param_1 + 0x1c);
  G<uint>(0x060cd838) = G<uint>(param_1 + 0x20);
  CodeRef{G<uint>(0x060d00e0)}(param_1);
  CodeRef{G<uint>(0x060d0194)}(4);
  for (int i = 3; i >= 0; --i) {
    uint shift = (uint)f_06018e44(2, i) * 8 + 16;
    uint type = G<uint>(0x06040890 + (f_060190fc(G<uint>(param_1 + 0x54), shift) & 0xf) * 4);
    if (type == 0) {
      continue;
    }
    int wheel = G<int>(param_1 + 0x2c + i * 4);
    if (wheel == 0) {
      continue;
    }
    if (strength > 0x1da12) {
      strength = 0x1da12;
    }
    uint scale = f_06018b08(wheel, 0x28000);
    strength = (int)f_06018b08(strength, (int)(scale + 0x8000));
    G<int>(0x060408d0 + (int)(sbyte)(i * 12) + 4) = G<int>(param_1 + 0x2c + i * 4) - 0x8000;
    CodeRef{G<uint>(0x060d018c)}(5, 0x060408d0 + (int)(sbyte)(i * 12));  // r5: this wheel's vector
    CodeRef{G<uint>(0x060d00c8)}();
    uint size = f_06018b08(strength, 0xcf5c);
    CodeRef{G<uint>(0x060d00e4)}(0x10000, size, 0x10000);
    CodeRef{G<uint>(0x060d01a4)}(5);
    int effect = f_06027788();
    if (effect != 0) {
      G<uint>(effect + 8) = 0x0601a790;
      G<uint>(effect + 0x50) = kind;
      G<uint>(effect + 0x4c) = G<uint>(type);
      CodeRef{G<uint>(0x060d00d4)}(effect + 0x18);
      G<int>(live) = G<int>(live) + 1;
    }
    CodeRef{G<uint>(0x060d00cc)}();
  }
  return CodeRef{G<uint>(0x060d00cc)}();
}

// 0x0601a9f8 (from the disassembly; no Ghidra function): scene 1's step 2, the step word 0x06006204 += 2.
void f_0601a9f8()
{
  G<int>(0x06006204) = G<int>(0x06006204) + 2;
}

// 0x0601aa02 (from the disassembly; no Ghidra function): scene 1's step 3, nothing (rts).
void f_0601aa02() {}

// 0x0601aa06: set up eight 0xf8-byte slots at 0x060464cc: index bytes, and each one's object pointer (0x60 bytes apart from
// 0x060461cc) with the index in its bytes +0x4f and +0x50; returns 0x50 (r0 at the rts)
undefined4 f_0601aa06()
{
  for (int i = 0; i < 8; i++) {
    int slot = (int)(short)((short)i * 0xf8);
    G<undefined1>(0x060464d3 + slot) = (undefined1)i;
    G<undefined1>(0x060464d4 + slot) = (undefined1)i;
    uint obj = 0x060461cc + (int)(short)((short)i * 0x60);
    G<uint>(0x060464cc + slot) = obj;
    G<undefined1>(obj + 0x4f) = (undefined1)i;
    G<undefined1>(obj + 0x50) = (undefined1)i;
  }
  return 0x50;
}

// 0x0601aa64: load two files (names at 0x0603c774 and 0x0603c780) around a call to 0x0603aa30/0x0603ac04
void f_0601aa64()
{
  f_06020078(0x0603c774);
  f_0603aa30(0x400, 0x100, 0x0607f000);
  f_0603ac04();
  f_06020078(0x0603c780);
}

// 0x0601aa88: once (flag 0x06006b8c), run 0x06027fc8 on 0x002e8a00 and clear the five words at 0x06006b94; run 0x06028fea
// (0x0606e000 -> 0x0607e000, 12-byte work area), then for each of five entries ask 0x06029446 about it: result 0 sets
// bit 0 of the entry's word, 8 clears the word. Returns the last result (r0 at the rts)
int f_0601aa88()
{
  SatStack frame;
  if (G<int>(0x06006b8c) == 0) {
    f_06027fc8(0x002e8a00, 0x002e8ae4, 0x1d4c);
    f_0601932c(P<undefined1>(0x06006b94), 0, 0x14);
    G<int>(0x06006b8c) = 1;
  }
  Ptr<undefined4> work = frame.alloc<undefined4>(3);
  f_06028fea(0x0606e000, 0x0607e000, (int)work.addr);
  int result = 0;
  for (int i = 0; i < 5; ++i) {
    result = f_06029446(P<short>(0x002d2000), i);
    if (result == 0) {
      G<uint>(0x06006b94 + i * 4) = G<uint>(0x06006b94 + i * 4).get() | 1;
    }
    else if (result == 8) {
      G<uint>(0x06006b94 + i * 4) = 0;
    }
  }
  return result;
}

// 0x0601ab78: set up a screen: load the files (0x0603c78c unless the 0x0602578e check says 1, then 0x0603c798 or
// 0x0603c7a8 by the mode), seed the counters at 0x06006230 / 0x0600620c from 0x060425d4 and advance the counter at 0x06006204
void f_0601ab78()
{
  f_0602a352();
  f_0602a7e4(1);
  G<undefined4>(0x06006be4) = 1;
  G<undefined4>(0x06006618) = 1;
  f_0601aa64();
  f_0603ba90(0, 0x11c, 0, 0, 0);
  f_06020486(0x20);
  if (f_0602578e(0) != 1) {
    f_060200c0(0x0603c78c, 0x0024d000);
    f_06025412(0x0024d000);
  }
  if (G<char>(0x06004e39) == 8) {
    G<int>(0x06006948) = 1;
  }
  if (G<int>(0x06006b58) != 2) {
    uint name;
    if (G<int>(0x06006948) == 0 && G<char>(0x06004e39) != 2) {
      name = 0x0603c7a8;
    } else {
      if (G<char>(0x06004e39) == 2) {
        f_0601aa88();
      }
      name = 0x0603c798;
    }
    f_060200c0(name, 0x0606e000);
    G<undefined4>(0x060065c4) = 0;
  }
  f_060266d0();
  G<uint>(0x06006230) = G<uint>(0x060425d4) & 7;
  G<uint>(0x0600620c) = G<uint>(0x060425d4) & 7;
  G<undefined4>(0x06006240) = 0;
  G<undefined4>(0x0600621c) = 0;
  G<undefined4>(0x06006234) = 0;
  G<undefined4>(0x06006210) = 0;
  G<undefined4>(0x06006840) = 2;
  G<int>(0x06006204) = G<int>(0x06006204) + 1;
}

// 0x0601ac5a: tail call 0x060200c0 with the name at 0x0603c7b8 and the buffer 0x06071000
void f_0601ac5a()
{
  f_060200c0(0x0603c7b8, 0x06071000);
}

// 0x0601acc0: step of a screen: with 0x06006948 clear, run 0x0601c624 and the screen's callback (0x0606e008 in mode 2, else
// 0x0606e000); with it set, run the callback at 0x0606e000 and leave at once unless the state at 0x0600621c is 2. When
// finished (state 2) clear the two-player flag in mode 8; in mode 2 with a saved flag ask 0x06029446 about the entry at
// 0x0600622c; then set up the 0x06006744 / 0x0600676c records and advance the counter at 0x06006204
void f_0601acc0()
{
  SatStack frame;
  Ptr<undefined4> local_8c = frame.alloc<undefined4>(1);
  Ptr<undefined4> out_88 = frame.alloc<undefined4>(1);
  Ptr<undefined4> out_84 = frame.alloc<undefined4>(1);
  Ptr<undefined4> work = frame.alloc<undefined4>(3);
  Ptr<undefined4> buf = frame.alloc<undefined4>(25);

  if (G<int>(0x06006948) == 0) {
    if (rate::full()) f_0601c624();  // (once a tick: the car select's odd pass at 60 skips it, game/rate.h)
    if (G<int>(0x0600621c) != 2) {
      if (G<char>(0x06004e39) == 2) {
        CodeRef{G<uint>(0x0606e008)}();
      } else {
        CodeRef{G<uint>(0x0606e000)}();
      }
    }
    if (G<int>(0x0600621c) != 2) {
      return;
    }
  } else {
    CodeRef{G<uint>(0x0606e000)}();
    G<int>(0x06006240) = G<int>(0x0600621c);
    if (G<int>(0x0600621c) != 2) {
      if (G<int>(0x06006200) == 0) {
        G<undefined4>(0x06006b88) = 1;
      }
      return;
    }
  }
  if (G<char>(0x06004e39) == 8) {
    G<int>(0x06006948) = 0;
  }
  if (G<char>(0x06004e39) == 2 && G<char>(0x06004e62) != 0) {
    f_0602808c(0x002e8a00, local_8c, out_88, out_84, buf.addr);
    f_06028fea(0x0606e000, 0x0607e000, (int)work.addr);
    int result = f_06029446(P<short>(0x002e8a00), G<int>(0x0600622c));
    int index = (int)(uint)local_8c[0];
    if (result == 0 && index != G<int>(0x0600622c) && -1 < index) {
      G<undefined4>(0x06006b94 + index * 4) = 0;
    }
  }
  f_06020486(0x20);
  f_0602a49a(0);
  if (G<int>(0x06006b58) == 2 || G<int>(0x06006228) == 0xb) {
    f_0601ac5a();
  }
  f_0601aa06();
  G<undefined1>(0x0600674d) = 0;
  G<undefined1>(0x0600674e) = (undefined1)G<undefined4>(0x06006224);
  G<undefined1>(0x0600674f) = (undefined1)G<int>(0x06006228);
  G<undefined4>(0x06006740) = 0;
  f_06026792(P<char>(0x06006744), Ptr<char>(0));
  if (G<int>(0x06006948) == 1) {
    G<undefined1>(0x06006775) = 1;
    // The words' low bytes (mov.b @(75,r14) / @(79,r14) with r14 = 0x06006200; Ghidra: (undefined1)DAT_x).
    G<undefined1>(0x06006776) = G<undefined1>(0x0600624b);
    G<undefined1>(0x06006777) = G<undefined1>(0x0600624f);
    G<undefined4>(0x06006768) = 0;
    f_06026792(P<char>(0x0600676c), Ptr<char>(0));
  }
  G<int>(0x06006204) = G<int>(0x06006204) + 1;
}

// 0x0601ae68: in game mode 2 with state 10 and a different previous state, load the file for state 0x06006228; then
// call 0x06028ae0 with the word at 0x06006690 and advance the counter at 0x06006204
void f_0601ae68()
{
  if (G<uchar>(0x06004e39) == 2 && G<int>(0x0600624c) == 10 && G<int>(0x06006228) != 10) {
    f_06020078(G<uint>(0x06040928 + (uint)G<int>(0x06006228) * 4));
  }
  f_06028ae0(G<undefined4>(0x06006690));
  G<int>(0x06006204) = G<int>(0x06006204) + 1;
}

// 0x0601aea8: run the hook at 0x060d0020 twice (after the 0x1c4 call of the table at 0x06002000), load files, and call
// 0x06025412 / 0x06029cc2 as the mode asks; tail call 0x060200c0
void f_0601aea8()
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  CodeRef{G<uint>(0x060d0020)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  CodeRef{G<uint>(0x060d0020)}();
  if (f_0602578e(0) != 1) {
    f_060200c0(0x0603c78c, 0x0024d000);
    f_06025412(0x0024d000);
  }
  uchar mode = G<uchar>(0x06004e39);
  if ((mode == 7 || mode == 0) && G<int>(0x06006228) == 10 && G<int>(0x06006b58) != 2) {
    f_06029cc2();
  }
  f_060200c0(0x0603c7a8, 0x0606e000);
}

// 0x0601af6c: restart the counter at 0x06006204 when 0x06028b34 returns 2 and 0x06006948 is set; when the counter is 8 in
// mode 2 with the byte at 0x06004e61 clear, tail call 0x0601e694
void f_0601af6c()
{
  if (f_06028b34() == 2 && G<int>(0x06006948) != 0) {
    G<int>(0x06006204) = 0;
  }
  if (G<int>(0x06006204) == 8 && G<uchar>(0x06004e39) == 2 && G<uchar>(0x06004e61) == 0) {
    f_0601e694();
  }
}

// 0x0601afb0: loading sequence stepped by the counter at 0x06006658: 0 runs 0x0601b0c4 first, then sets up the screen and
// the hook at 0x060d0020 twice; 1 waits for 0x0602541e to finish; 2 loads the files, runs the loaded code at 0x06084000
// and advances the counter at 0x06006204
void f_0601afb0()
{
  if (G<int>(0x06006658) == 0) {
    f_0601b0c4();
  }
  if (G<int>(0x06006658) == 0) {
    G<undefined4>(0x06006840) = 2;
    G<undefined1>(0x0600672a) = 0xb;
    f_06020486(0x20);
    f_0602a49a(0);
    f_0601fdc8(1);
    CodeRef{G<uint>(0x060d0020)}();
    f_06025418();
    f_0601fdc8(1);
    CodeRef{G<uint>(0x060d0020)}();
    f_06025418();
    f_0602a4bc();
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  } else if (G<int>(0x06006658) == 1) {
    if (f_0602541e() == 0) {
      f_060256ba();
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
  } else {
    f_06020078(0x0603c774);
    f_0603aa30(0x400, 0x100, 0x0607f000);
    f_06020078(0x0603c780);
    f_0602a49a(1);
    f_060200c0(0x0603c7c4, 0x06084000);
    CodeRef{G<uint>(0x06084000)}();
    G<int>(0x06006658) = 0;
    G<int>(0x06006204) = G<int>(0x06006204) + 1;
  }
  G<undefined4>(0x06006840) = 1;
}

}  // namespace spe::game
