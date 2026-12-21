// Ported from the decompiled main program (docs/porting.md): functions at 0x06022000-0x06022FFF, in address order.
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

// 0x060220e0: record a new best value for the current mode's table slot when it beats the stored one
void f_060220e0(int param_1)
{
  uint slot;
  int idx;

  if (G<char>(0x06004e39) == 2) {
    slot = 0x06006c0c;
  }
  else if ((G<char>(0x06004e39) == 7) || (G<char>(0x06004e39) == 4) || (G<char>(0x06004e39) == 6)) {
    if (G<char>(0x06004e39) == 7) {
      idx = 0;
    }
    else if (G<char>(0x06004e39) == 4) {
      idx = 1;
    }
    else {
      idx = 2;
    }
    slot = 0x06002460 + idx * 4;
  }
  else if (G<char>(0x06004e39) == 5) {
    idx = f_06026a42();
    slot = 0x0600246c + (idx - 1) * 4;
  }
  else {
    if (G<char>(0x06004e5b) == 1) {
      idx = 2;
    }
    else if (G<int>(0x0600663c) == 3) {
      idx = 1;
    }
    else {
      idx = 0;
    }
    slot = 0x06002400 + G<int>(0x0600673c) * 4 + idx * 0x20;
  }
  if (param_1 < G<int>(slot)) {
    G<int>(slot) = param_1;
    G<uint>(0x06006428) = CodeRef{G<uint>(0x060d01e4)}(param_1);
    if (G<char>(0x06004e39) == 2) {
      G<undefined1>(0x06006be9) = 1;
      G<uint>(0x06006bf4) = G<uint>(0x060066a0);
    }
  }
}

// 0x060221e6: find the nearest of the other cars (list at 0x06046c8c) and, when close enough, start the two
// proximity effects (0x1a, 0x1b) with levels from its distance, else stop them
void f_060221e6()
{
  int best = 0x7fff0000;
  int best_idx = 0;

  if ((G<int>(0x06006b5c) < 1) || (G<int>(0x06006948) == 1) || (G<char>(0x06004e39) == 2) ||
      (10 < G<int>(0x06006228))) {
    G<int>(0x0604266c) = 0;
    return;
  }
  uint self = G<uint>(0x06046c8c);
  G<int>(0x060cd830) = G<int>(self);
  G<int>(0x060cd834) = G<int>(self + 4);
  G<int>(0x060cd838) = G<int>(self + 8);
  for (int i = 1; i < G<int>(0x06006b5c); i = i + 1) {
    uint other = G<uint>(0x06046c8c + i * 4);
    G<int>(0x060cd83c) = G<int>(0x060cd830) - G<int>(other);
    G<int>(0x060cd840) = G<int>(0x060cd834) - G<int>(other + 4);
    G<int>(0x060cd844) = G<int>(0x060cd838) - G<int>(other + 8);
    int dist = (int)CodeRef{G<uint>(0x060d013c)}(5);
    if (dist < best) {
      G<int>(0x060cd854) = G<int>(0x060cd83c);
      G<int>(0x060cd858) = G<int>(0x060cd840);
      G<int>(0x060cd85c) = G<int>(0x060cd844);
      best = dist;
      best_idx = i;
    }
  }
  if ((best_idx == 0) || (0x45ffff < best)) {
    if (G<int>(0x0604266c) != 0) {
      f_060254ba(0x1a, 0);
      G<int>(0x0604266c) = 0;
    }
  }
  else {
    uint nearest = G<uint>(0x06046c8c + best_idx * 4);
    G<int>(0x060cd83c) = G<int>(self + 0xc) - G<int>(nearest + 0xc);
    G<int>(0x060cd840) = G<int>(self + 0x10) - G<int>(nearest + 0x10);
    G<int>(0x060cd844) = G<int>(self + 0x14) - G<int>(nearest + 0x14);
    int v = (int)CodeRef{G<uint>(0x060d015c)}(5, 7, 5);  // r6 = 5, r4 = r6
    int rest = f_06018b94(best, 0x460000);
    uint t = CodeRef{G<uint>(0x060d0098)}(-v, 0x10000);
    uint hi = f_06018b08((int)t, 0x200000);
    f_060254ba(0x1a, (uint)((short)(hi >> 16) + 0x48));
    uint lo = f_06018b08(0x10000 - rest, 0x3f0000);
    f_060254ba(0x1b, (uint)((short)(lo >> 16) + 0x40));
    G<int>(0x0604266c) = 1;
  }
}

// 0x060223c2: stop the two proximity effects (0x1a, 0x1b)
void f_060223c2()
{
  f_060254ba(0x1a, 0);
  f_060254ba(0x1b, 0);
}

// 0x06022408: set up the table state for entry param_1 of the current course
void f_06022408(int param_1)
{
  G<uint>(0x06006540) = 0;
  G<int>(0x06006518) = G<int>(0x060066ac) - 1;
  G<int>(0x06006514) = G<int>(0x060066b0) - 2;
  G<uint>(0x06006510) = G<uint>(0x060066bc + param_1 * 4);
  for (int i = 0; i < G<int>(0x060066ac); i = i + 1) {
    G<uint>(0x0600651c + (i + 1) * 4) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006674 + i * 4));
  }
  G<uint>(0x0600653c) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(0x06006688 + param_1 * 4));
}

// 0x06022492: the signed byte at 0x0603daa4 + the word at 0x06006228 + (char)(param_1 * 36)
int f_06022492(char param_1)
{
  int idx = (char)(param_1 * 36);
  return (int)G<char>(0x0603daa4 + G<int>(0x06006228 + idx));
}

// 0x060224aa: set up player param_2's car record (0xf8 bytes at *0x06006848) and its 0x60-byte slot at 0x060461cc;
// slot type 12 takes the plain set-up and the 0x06077010 hook, the others the full car set-up (0x06033718)
void f_060224aa(int param_1, int param_2)
{
  SatStack frame;
  Ptr<undefined4> out_a = frame.alloc<undefined4>();
  Ptr<undefined4> out_b = frame.alloc<undefined4>();
  Ptr<undefined4> saved_id = frame.alloc<undefined4>();  // local_9c
  Ptr<undefined1> saved_block = frame.alloc<undefined1>(100);
  *saved_id = (undefined4)-1;
  int block = 0;  // the copied 0x60 bytes, passed on to 0x06033718 (0 for player 1)

  if (param_2 == 0) {
    G<int>(0x0600684c) = 0;
    G<int>(0x06006b88) = 0;
    if (G<char>(0x06004e39) == 2 && G<char>(0x06004e62) != 0 && 9 < G<int>(0x0600624c) && G<int>(0x06006228) < 10) {
      G<char>(G<int>(0x06006848) + 0xb) = (char)f_06022492(0);
    }
    else {
      G<char>(G<int>(0x06006848) + 0xb) = 9;
    }
  }
  else if (param_2 == 1) {
    G<char>(G<int>(0x06006848) + 0x103) = 10;
  }
  else {
    param_2 = 1;
    if (G<int>(0x0600624c) < 10) {
      G<char>(G<int>(0x06006848) + 0x103) = (char)f_06022492(1);
    }
    else {
      G<char>(G<int>(0x06006848) + 0x103) = 9;
    }
    f_0602808c(0x002e8a00, out_a, out_b, saved_id, saved_block.addr);
    block = (int)saved_block.addr;
  }
  int rec_off = param_2 * 0xf8;
  int slot = (int)(short)((short)param_2 * 0x60);
  char player = (char)param_2;
  if (f_06022492(player) == 0xc) {
    block = 0x060461cc + slot;
    f_060269d0(Ptr<undefined4>(0x060461cc + slot), Ptr<undefined4>(0x060461e4 + slot), G<int>(0x060066bc + param_2 * 4));
    G<int>(0x060461e0 + slot) = 0;
    G<int>(0x060461dc + slot) = 0;
    G<int>(0x060461d8 + slot) = 0;
    G<int>(0x060461d0 + slot) = G<int>(0x060461d0 + slot) + 0x50000;
    G<char>(0x06046218 + slot) = 0xc;
    G<char>(0x0604621f + slot) = (char)(player + 9);
    G<char>(0x0604621b + slot) = player;
    G<char>(0x0604621c + slot) = player;
    G<char>(0x0604621a + slot) = 0;
    G<int>(G<int>(0x06006848) + rec_off) = 0x060461cc + slot;
    G<char>(G<int>(0x06006848) + rec_off + 4) = 0xc;
    G<char>(G<int>(0x06006848) + rec_off + 7) = player;
    G<char>(G<int>(0x06006848) + rec_off + 8) = player;
    CodeRef{G<uint>(0x06077010)}(param_2, G<int>(0x06006848) + rec_off, 0);
  }
  else {
    G<char>(G<int>(0x06006848) + rec_off + 4) = (char)f_06022492(player);
    G<char>(G<int>(0x06006848) + rec_off + 7) = player;
    G<char>(G<int>(0x06006848) + rec_off + 9) = (char)G<int>(0x06006224 + (int)(char)(player * 36));
    G<char>(G<int>(0x06006848) + rec_off + 8) = player;
    G<int>(G<int>(0x06006848) + rec_off) = 0x060461cc + slot;
    int rec = G<int>(0x06006848) + rec_off;
    f_060269d0(Ptr<undefined4>(rec + 0x10), Ptr<undefined4>(rec + 0x28), G<int>(0x060066bc + param_2 * 4));
    G<int>(G<int>(0x06006848) + rec_off + 0x14) = G<int>(G<int>(0x06006848) + rec_off + 0x14) + 0x50000;
    if (G<char>(0x06004e39) == 6) {
      G<int>(G<int>(0x06006848) + rec_off + 0x2c) = G<int>(G<int>(0x06006848) + rec_off + 0x2c) + 0x3243f;
    }
    f_06033718(G<int>(0x06006848) + rec_off, (undefined4)(0x060425d8 + (char)(player * 44)), (undefined4)block);
    if (-1 < (int)*saved_id) {
      Ptr<undefined> car = f_06038666(G<byte>(G<int>(0x06006848) + rec_off + 7));
      G<char>(car.addr + 0x29) = (char)*saved_id;
    }
  }
  if (param_1 != 0) {
    f_06024f74(Ptr<undefined4>(G<int>(0x06006848) + rec_off));
  }
  G<int>(0x0600684c) = G<int>(0x0600684c) + 1;
  G<int>(0x06006b88) = G<int>(0x06006b88) + 1;
  f_06029f68(G<int>(0x06006848) + rec_off);
}

// 0x06022792: for each of the 8 entries at 0x060069cc with a car id whose state is not 2, set up the next slot
// (0x0600684c) at 0x060461cc and its 0xf8-byte record at *0x06006848, then 0x06035a60 (and 0x06024f74 with param_1)
void f_06022792(int param_1)
{
  for (int i = 0; i < 8; i = i + 1) {
    byte id = G<byte>(0x060069cd + i * 0x10);
    if (id == 0 || G<int>(0x06006a40 + id * 4) == 2) continue;
    int slot = (short)(G<short>(0x0600684e) * 0x60);
    f_060269d0(Ptr<undefined4>(0x060461cc + slot), Ptr<undefined4>(0x060461e4 + slot), i);
    slot = (short)(G<short>(0x0600684e) * 0x60);
    G<int>(0x060461e0 + slot) = 0;
    G<int>(0x060461dc + slot) = 0;
    G<int>(0x060461d8 + slot) = 0;
    G<int>(0x060461d0 + slot) = G<int>(0x060461d0 + slot) + 0x50000;
    byte kind, kind2;
    if (G<char>(0x06004e39) == 8) {
      kind2 = 10;
      kind = 0xc;
    }
    else {
      kind2 = G<byte>(0x0603dab0 + G<byte>(0x060069cf + i * 0x10));
      kind = kind2;
    }
    G<byte>(0x06046218 + slot) = kind;
    G<byte>(0x0604621f + slot) = kind2;
    G<byte>(0x0604621b + slot) = id;
    G<char>(0x0604621c + slot) = (char)G<int>(0x0600684c);
    G<byte>(0x0604621a + slot) = 0;
    int n = G<int>(0x0600684c);
    int rec = n * 0xf8 + G<int>(0x06006848);
    slot = (short)((short)n * 0x60);
    G<int>(rec) = 0x060461cc + slot;
    G<byte>(rec + 4) = G<byte>(0x06046218 + slot);
    G<byte>(rec + 0xb) = G<byte>(0x06046218 + slot);
    G<byte>(rec + 7) = G<byte>(0x0604621b + slot);
    G<byte>(rec + 8) = G<byte>(0x0604621c + slot);
    f_06035a60(Ptr<int>(rec));
    if (param_1 != 0) {
      f_06024f74(Ptr<undefined4>(G<int>(0x0600684c) * 0xf8 + G<int>(0x06006848)));
    }
    G<int>(0x0600684c) = G<int>(0x0600684c) + 1;
  }
}

// 0x06022a58: call the hook at 0x060d01b0, then the hook at 0x060d01b8 for each of the 8 slots
void f_06022a58()
{
  CodeRef{G<uint>(0x060d01b0)}();
  for (int i = 0; i < 8; i = i + 1) {
    CodeRef{G<uint>(0x060d01b8)}(i);
  }
}

// 0x06022a84: call the hook at 0x060d01b0, then for each of the 8 slots not in state 2 call the hook at
// 0x060d01b4 with the slot's packed texture-set numbers, and in mode 2 also the hook at 0x060d01b8
void f_06022a84()
{
  CodeRef{G<uint>(0x060d01b0)}();
  uint base = 9;
  for (int i = 0; i < 8; i = i + 1) {
    if (G<int>(0x06006a40 + i * 4) != 2) {
      CodeRef{G<uint>(0x060d01b4)}(i, 0x0603dac4, (base + 1) * 0x1000000 | (base + 3) * 0x10000 | base << 8 | (base + 2),
                                   (base + 5) * 0x1000000 | (base + 4) * 0x10000);
      if (G<char>(0x06004e39) == 2) {
        CodeRef{G<uint>(0x060d01b8)}(i);
      }
    }
    base = base + 6;
  }
}

// 0x06022b1a: for each car in the list at 0x06046c8c fill four 12-byte vector records (position pairs) in the
// table at 0x060cd800, then call the hook at 0x060d01bc
void f_06022b1a()
{
  rate::state().contacts = true;
  for (int i = 0; i < G<int>(0x06006b5c); i = i + 1) {
    uint car = G<uint>(0x06046c8c + i * 4);
    uint v3 = G<uint>(car + 0xc);
    uint rec = (uint)G<byte>(car + 0x4f) * 6;
    uint v5 = G<uint>(car + 0x14);
    uint v2 = G<uint>(car + 8);
    int v23 = G<int>(car + 0x5c);
    G<int>(0x06040ae8) = G<int>(car + 0x1c) + v23;
    uint a = 0x060cd800 + (rec + 9) * 0xc;
    G<uint>(a) = G<uint>(car);
    G<uint>(a + 4) = 0;
    G<uint>(a + 8) = v2;
    a = 0x060cd800 + (rec + 0xb) * 0xc;
    G<uint>(a) = v3;
    G<uint>(a + 4) = 0;
    G<uint>(a + 8) = v5;
    a = 0x060cd800 + (rec + 10) * 0xc;
    G<uint>(a) = G<uint>(0x06040ae4);
    G<int>(a + 4) = G<int>(0x06040ae8);
    G<uint>(a + 8) = G<uint>(0x06040aec);
    a = 0x060cd800 + (rec + 0xc) * 0xc;
    G<int>(0x06040ae8) = v23;
    G<uint>(a) = G<uint>(0x06040ae4);
    G<int>(a + 4) = G<int>(0x06040ae8);
    G<uint>(a + 8) = G<uint>(0x06040aec);
  }
  CodeRef{G<uint>(0x060d01bc)}();
}

// 0x06022c34: count down the effect object's timer at +0x28; when it runs out free the handle at +0x38 and
// clear the object's callback at +8
void f_06022c34(int param_1)
{
  int t = G<int>(param_1 + 0x28);
  G<int>(param_1 + 0x28) = t - 1;
  if (t < 0) {
    f_060254fe(G<int>(param_1 + 0x38));
    G<uint>(param_1 + 8) = 0;
  }
}

// 0x06022c56: allocate an effect object (0x06027788), give it a 15-field timer, the handle param_1 and the
// countdown callback 0x06022c34; returns the object
int f_06022c56(undefined4 param_1)
{
  int obj = f_06027788();
  G<uint>(obj + 0x28) = 0xf;
  G<uint>(obj + 0x38) = param_1;
  G<uint>(obj + 8) = 0x06022c34;
  return obj;
}

// 0x06022c78: map the player/slot number 0..7 to a 0..5 class (1 and 4 -> 1, 2 and 5 -> 2, 3 and 6 -> 3, 7 -> 4)
undefined4 f_06022c78(int param_1)
{
  if (param_1 == 0) {
    return 0;
  }
  if ((param_1 != 1) && (param_1 != 4)) {
    if ((param_1 != 2) && (param_1 != 5)) {
      if ((param_1 != 3) && (param_1 != 6)) {
        if (param_1 == 7) {
          return 4;
        }
        return 5;
      }
      return 3;
    }
    return 2;
  }
  return 1;
}

// 0x06022cdc: load course param_1's files from its 28-byte row of the table at 0x06040a3c (class by 0x06022c78): the
// sound data (+0x10, unless 0x06006ba8), the scene program (param_1 0) or the pit file (+0xc), then the course model
// (+0, or +4 with 0x060066c4), the ghost-race (+8) or mode 4 file, or the replay picture straight to VDP2 RAM
void f_06022cdc(int param_1)
{
  uint cls = f_06022c78(param_1);
  uint row = 0x06040a3c + ((cls & 0xffff) * 28 & 0xff);
  if (G<int>(0x06006ba8) == 0) {
    f_060256ba();
    f_06020078(G<uint>(row + 16));
  }
  if (param_1 == 0) {
    f_060200c0(0x0603dad4, 0x06063000);
  }
  else if (G<int>(0x06006618) != 0 && G<int>(row + 12) != 0) {
    f_06020078(G<uint>(row + 12));
  }
  if (G<int>(0x06006948) != 0) {
    f_06020078(G<uint>(row + 8));
  }
  else if (G<uchar>(0x06004e39) == 4) {
    f_06020078(0x0603dae0);
  }
  else if (G<int>(0x06006ba8) != 0) {
    f_0602042e(20, 0x25c47000, 0x00039000);
  }
  else if (G<int>(0x060066c4) != 0) {
    f_06020078(G<uint>(row + 4));
  }
  else {
    f_06020078(G<uint>(row));
  }
}

// 0x06022e02: load the course's car colour file (mode 4: the name at 0x0603daf0; else row +0x14, or +0x18 with
// 0x060066c4, of the table at 0x06040a3c) to 0x0607f200 and hand it to 0x0603aa30 (0x500, 0x180)
void f_06022e02(undefined4 param_1)
{
  f_060256ba();
  if (G<uchar>(0x06004e39) == 4) {
    f_060200c0(0x0603daf0, 0x0607f200);
  }
  else {
    uint cls = f_06022c78((int)param_1);
    uint row = 0x06040a3c + ((cls & 0xffff) * 28 & 0xff);
    f_060200c0(G<int>(0x060066c4) != 0 ? G<uint>(row + 24) : G<uint>(row + 20), 0x0607f200);
  }
  f_0603aa30(0x500, 0x180, 0x0607f200);
}

// 0x06022e6a: tail call 0x060200c0 with (0x0603dafc, 0x25f008c0), returning its result
undefined4 f_06022e6a()
{
  return f_060200c0(0x0603dafc, 0x25f008c0);
}

// 0x06022e74: set up the object of the state at 0x06027788 for car slot param_1: position (+0x18..+0x20) from
// 0x060cd830, state 0x06027e1e, counter 0x14, with the matrix helpers (0x060d00c8/d0/e0/ec/18c/cc) given the slot's
// row of 0xf8 bytes at 0x060464dc
void f_06022e74(short param_1)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  uint obj = (uint)f_06027788();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  int row = (short)(param_1 * 0xf8);
  pos[0] = G<int>(0x060464dc + row);
  pos[1] = 0;
  pos[2] = G<int>(0x060464e4 + row);
  CodeRef{G<uint>(0x060d00e0)}(pos);
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(0x060464f8 + row));
  CodeRef{G<uint>(0x060d018c)}(4, 0x0603db08);
  G<uint>(obj + 0x18) = G<uint>(0x060cd830);
  G<uint>(obj + 0x1c) = G<uint>(0x060cd834);
  G<uint>(obj + 0x20) = G<uint>(0x060cd838);
  G<uint>(obj + 0x28) = 0x0003243f;
  CodeRef{G<uint>(0x060d00cc)}();
  G<uint>(obj + 0x4c) = 0x14;
  G<uint>(obj + 8) = 0x06027e1e;
}

// 0x06022f70: set up a race on course param_1 (param_2 to 0x06020486): the players' sound state, the car tables
// (0x06026734 for two players, else 0x060266d0), the course files and the race's sound and replay set-up
void f_06022f70(undefined4 param_1, undefined4 param_2)
{
  G<int>(0x0600684c) = 0;
  if (G<int>(0x06006618) == 1) {
    f_06023c9a(0, 0, 0);
    if (G<int>(0x06006948) == 1) {
      f_06023c9a(1, 0, 0);
    }
  }
  if (G<int>(0x06006948) == 1) {
    f_06026734();
  }
  else {
    f_060266d0();
  }
  f_0602765a();
  if (G<int>(0x06006618) == 1 && G<int>(0x06006ba8) == 0) {
    f_06020486(param_2);
    f_06022e02(param_1);
    if (G<int>(0x06006bd0) == 0) {
      f_0602a4bc();
      f_0602acc4(param_1, G<undefined4>(0x060066a8));
    }
    else {
      G<int>(0x06006bd0) = 0;
    }
  }
  f_06022cdc((int)param_1);
  f_06026a84(param_1);
  if (G<int>(0x06006ba8) == 0) {
    f_0602b084((int)param_1);
  }
  if (G<int>(0x06006618) != 1) {
    f_0602a750(8, 1);
    f_06022e02(param_1);
  }
  f_06037e22();
}

}  // namespace spe::game
