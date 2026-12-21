// Ported from the decompiled main program (docs/porting.md): functions at 0x06027000-0x06027FFF, in address order.
#include "game/functions.h"
#include "game/lib.h"
#include "game/rate.h"

namespace spe::game {

// 0x06027344: set the camera matrix for the screen (library calls 0x060d00c8..0x060d01d8) and list the up to 3 slot
// indices (bytes at 0x060427a4, count at 0x06042798) next to the one the view direction points at (dot product of
// 0x060cd80c and 0x060cd830 gives the side, 1 or -1); with more than one player, draw each player's object that
// 0x060267e8 accepts; the end is a tail call of 0x060d00cc. A negative 0x06006c04 leaves at once (r0 = 0xa04)
undefined4 f_06027344()
{
  if (G<int>(0x06006c04) < 0) {
    return 0xa04;
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d0108)}(0);
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e300);
  CodeRef{G<uint>(0x060d00e4)}(0x10000, 0x10000, 0xffff0000);
  CodeRef{G<uint>(0x060d0104)}(0);
  int heading = (int)CodeRef{G<uint>(0x060d01d8)}();
  int dot = (int)f_06018c22(P<uint>(0x060cd80c), P<uint>(0x060cd830));
  int side = dot < 0 ? -1 : 1;
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e30c);
  CodeRef{G<uint>(0x060d00ec)}(0x0003243f);
  CodeRef{G<uint>(0x060d0104)}(0);
  if (dot < 0) {
    dot = -dot;
  }
  uint offset = f_06018b08(0x10000 - dot, side << 16);
  int first = f_06026a10(heading - (short)((offset & 0x7fffffff) >> 15));
  G<int>(0x06042798) = 0;
  int next = first;
  for (int i = 0; i < 3; ++i) {
    if (next < 0) {
      break;
    }
    G<uchar>(0x060427a4 + G<int>(0x06042798)) = (uchar)next;
    G<int>(0x06042798) = G<int>(0x06042798) + 1;
    next = f_06026a10(next + side);
    if (next == first) {
      next = -1;
    }
  }
  f_06036fcc(0);
  if (1 < G<int>(0x06006b5c)) {
    for (int i = 0; i < G<int>(0x06006b5c); ++i) {
      uint object = G<uint>(0x06046cac + i * 4);
      if (f_060267e8((int)G<short>(object + 0x58)) == 1) {
        f_06037924((int)object);
      }
    }
  }
  return CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06027506: copy the first 3-word vector of record [index] of the 0x18-byte table at 0x06061000 to 0x060cd818
// and the second to 0x060cd824
void f_06027506(int param_1)
{
  param_1 = param_1 * 0x18;
  G<undefined4>(0x060cd818) = *(Ptr<undefined4>)(0x06061000 + param_1);
  G<undefined4>(0x060cd81c) = *(Ptr<undefined4>)(0x06061004 + param_1);
  G<undefined4>(0x060cd820) = *(Ptr<undefined4>)(0x06061008 + param_1);
  G<undefined4>(0x060cd824) = *(Ptr<undefined4>)(0x0606100c + param_1);
  G<undefined4>(0x060cd828) = *(Ptr<undefined4>)(0x06061010 + param_1);
  G<undefined4>(0x060cd82c) = *(Ptr<undefined4>)(0x06061014 + param_1);
}

// 0x06027536: copy two 3-word vectors from record [index] of the 0x18-byte table at 0x06061000 into two out arrays
void f_06027536(int param_1, Ptr<undefined4> param_2, Ptr<undefined4> param_3)
{
  param_1 = param_1 * 0x18;
  *param_2 = *(Ptr<undefined4>)(0x06061000 + param_1);
  param_2[1] = *(Ptr<undefined4>)(0x06061004 + param_1);
  param_2[2] = *(Ptr<undefined4>)(0x06061008 + param_1);
  *param_3 = *(Ptr<undefined4>)(0x0606100c + param_1);
  param_3[1] = *(Ptr<undefined4>)(0x06061010 + param_1);
  param_3[2] = *(Ptr<undefined4>)(0x06061014 + param_1);
}

// 0x06027590: copy the second 3-word vector of record [index] of the 0x06061000 table to an out array
void f_06027590(int param_1, Ptr<undefined4> param_2)
{
  param_1 = param_1 * 0x18;
  *param_2 = *(Ptr<undefined4>)(0x0606100c + param_1);
  param_2[1] = *(Ptr<undefined4>)(0x06061010 + param_1);
  param_2[2] = *(Ptr<undefined4>)(0x06061014 + param_1);
}

// 0x06027624: chain 0x26 consecutive 0x100-byte nodes through their +0x14 link; the last link is 0
void f_06027624(int param_1)
{
  int iVar1;
  int iVar2;

  iVar1 = 0x26;
  do {
    iVar2 = param_1;
    iVar1 = iVar1 + -1;
    *(Ptr<int>)(iVar2 + 0x14) = iVar2 + 0x100;
    param_1 = iVar2 + 0x100;
  } while (iVar1 != 0);
  *(Ptr<undefined4>)(iVar2 + 0x14) = 0;
}

// 0x0602765a: reset the task lists: the active list's head (0x060427e0) and tail (0x06042820) sentinels linked to
// each other, the free list at 0x06042860 (0x26 nodes of 0x100 bytes from 0x06042868) and the one at 0x06042864
// (0x40 nodes of 0x40 bytes from 0x06044e68, the tail at 0x06027642 inlined)
void f_0602765a()
{
  G<int>(0x060427f0) = 0;
  G<int>(0x06042834) = 0;
  G<int>(0x060427f4) = 0x06042820;
  G<int>(0x06042830) = 0x060427e0;
  G<int>(0x06042860) = 0x06042868;
  G<int>(0x06042864) = 0x06044e68;
  f_06027624(G<int>(0x06042860));
  uint node = G<uint>(0x06042864);
  int n = 64;
  do {
    G<uint>(node + 20) = node + 64;
    node = node + 64;
  } while (--n != 0);
  G<uint>(node - 64 + 20) = 0;
}

// 0x06027688: pop a node off the free list at 0x06042860 (0 if empty)
Ptr<undefined1> f_06027688()
{
  uint uVar1 = G<uint>(0x06042860);
  if (uVar1 == 0) {
    return as<Ptr<undefined1>>(0);
  }
  G<uint>(0x06042860) = *(Ptr<uint>)(uVar1 + 0x14);
  *(Ptr<undefined1>)uVar1 = 0;
  return as<Ptr<undefined1>>(uVar1);
}

// 0x060276bc: push a node onto the free list at 0x06042860; returns 0 for a null node, else 1
undefined4 f_060276bc(int param_1)
{
  if (param_1 == 0) {
    return 0;
  }
  *(Ptr<int>)(param_1 + 0x14) = G<int>(0x06042860);
  G<int>(0x06042860) = param_1;
  return 1;
}

// 0x060276d2: push a node onto the list at 0x06042864; returns 0 for a null node, else 1
undefined4 f_060276d2(int param_1)
{
  if (param_1 == 0) {
    return 0;
  }
  *(Ptr<int>)(param_1 + 0x14) = G<int>(0x06042864);
  G<int>(0x06042864) = param_1;
  return 1;
}

// 0x060276e8: link node param_2 between param_1 and param_3 in a doubly linked list (prev at +0x10, next at +0x14)
void f_060276e8(int param_1, int param_2, int param_3)
{
  *(Ptr<int>)(param_2 + 0x10) = param_1;
  *(Ptr<int>)(param_2 + 0x14) = param_3;
  *(Ptr<int>)(param_1 + 0x14) = param_2;
  *(Ptr<int>)(param_3 + 0x10) = param_2;
}

// 0x06027716: link task node param_1 at the end of the active list (before the tail sentinel 0x06042820); returns
// it, or 0 for a null node
int f_06027716(int param_1)
{
  if (param_1 == 0) {
    return 0;
  }
  f_060276e8(G<int>(0x06042830), param_1, 0x06042820);
  return param_1;
}

// 0x06027788: take a node from the free list at 0x06042860 and append it to the active list; returns it or 0
int f_06027788()
{
  return f_06027716((int)f_06027688().addr);
}

// 0x06027794: link param_2 after param_1 (param_1 next = param_2, param_2 prev = param_1)
void f_06027794(int param_1, int param_2)
{
  *(Ptr<int>)(param_1 + 0x14) = param_2;
  *(Ptr<int>)(param_2 + 0x10) = param_1;
}

// 0x0602779a: unlink task node param_1 and return it to its free list (kind byte 0: 0x06042860, 1: 0x06042864);
// returns 1, or 0 for a null node or another kind (left unlinked)
undefined4 f_0602779a(Ptr<char> param_1)
{
  if (param_1.addr == 0) {
    return 0;
  }
  f_06027794(G<int>(param_1.addr + 16), G<int>(param_1.addr + 20));
  if (G<char>(param_1.addr) == 0) {
    f_060276bc((int)param_1.addr);
    return 1;
  }
  if (G<uchar>(param_1.addr) == 1) {
    f_060276d2((int)param_1.addr);
    return 1;
  }
  return 0;
}

// 0x060277d8: run the active task list (0x060427f4 to the tail 0x06042820): call each node's handler (+8) with the
// node; a node with none is unlinked and freed
void f_060277d8()
{
  uint node = G<uint>(0x060427f4);
  if (!rate::full()) {
    // (the odd pass's redraw: the handlers split into DRAW and UPDATE run their DRAW side, the others their draw-only
    // twin at +0xc when they have one; nothing freed)
    for (; node != 0x06042820; node = G<uint>(node + 20)) {
      const uint handler = G<uint>(node + 8);
      if (handler == 0x060278ce || handler == 0x0602784a || handler == 0x06036820 || handler == 0x060248c4 ||
          handler == 0x06032034 || handler == 0x06030e48 || handler == 0x060310a8) {
        CodeRef{handler}(node);
      } else if (handler != 0 && G<uint>(node + 0xc) != 0) {
        CodeRef{G<uint>(node + 0xc)}(node);
      }
    }
    return;
  }
  while (node != 0x06042820) {
    uint handler = G<uint>(node + 8);
    if (handler == 0) {
      node = G<uint>(node + 20);
      f_0602779a(P<char>(G<uint>(node + 16)));
    }
    else {
      CodeRef{handler}(node);
      node = G<uint>(node + 20);
    }
  }
}

// 0x06027808: call the handler at +0xc of every active node (+8 nonzero) of the list from 0x060427f4 to 0x06042820
void f_06027808()
{
  uint node = G<uint>(0x060427f4);
  while (node != 0x06042820) {
    if (*(Ptr<int>)(node + 8) != 0) {
      uint handler = *(Ptr<uint>)(node + 0xc);
      if (handler != 0) CodeRef{handler}(node);
    }
    node = *(Ptr<uint>)(node + 0x14);
  }
}

// 0x0602783c: tail-call the function pointer at 0x060d0030 with (0x060411f0, 0xb0, 0x70)
void f_0602783c()
{
  CodeRef{G<uint>(0x060d0030)}(0x060411f0, 0xb0, 0x70);
}

// 0x0602784a: advance a task's frame counter (+0x48): without the 0x060425d4 bit 2 step it by +0x44, otherwise
// draw through the library (matrix at +0x18, value at +0x28) and let 0x06032be8 pick the next frame from the
// table at 0x0603e318 by the entry at +0x3c; past 0x8b the task's handler (+8) is cleared
void f_0602784a(int param_1)
{
  if ((G<uint>(0x060425d4) & 2) == 0) {
    if (!rate::last_field()) return;
    *(Ptr<int>)(param_1 + 0x48) = *(Ptr<int>)(param_1 + 0x48) + *(Ptr<int>)(param_1 + 0x44);
  }
  else {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
    CodeRef{G<uint>(0x060d00ec)}(*(Ptr<uint>)(param_1 + 0x28));
    CodeRef{G<uint>(0x060d0074)}();
    const int frame = f_06032be8(as<Ptr<int>>(G<undefined4>(0x06084000)),
                                 G<undefined4>(0x0603e318 + *(Ptr<int>)(param_1 + 0x3c) * 4),
                                 *(Ptr<int>)(param_1 + 0x48), *(Ptr<int>)(param_1 + 0x44));
    *(Ptr<int>)(param_1 + 0x48) = frame;
    CodeRef{G<uint>(0x060d007c)}();
    CodeRef{G<uint>(0x060d00cc)}();
  }
  if (rate::last_field() && 0x8b < *(Ptr<int>)(param_1 + 0x48)) {
    *(Ptr<undefined4>)(param_1 + 8) = 0;
  }
}

// 0x060278ce: object state: step the counters at +0x4c (down) / +0x44 (set to 1 when +0x4c is 0), place the object
// (0x060d00c8, 0x060d00e0 on obj+0x18, 0x060d00ec with +0x28, 0x060d0074), advance its value at +0x48 with 0x06032be8
// from the table entry at 0x0603e318 (index in +0x3c), draw (0x060d007c, 0x060d00cc), and switch to the state
// 0x0602784a once +0x48 is above 0x7c
void f_060278ce(int param_1)
{
  int frame = G<int>(param_1 + 0x48);
  if (rate::full()) {
    if (G<int>(param_1 + 0x4c) == 0) G<int>(param_1 + 0x44) = 1;
    else G<int>(param_1 + 0x4c) = G<int>(param_1 + 0x4c) - 1;
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(param_1 + 0x18);
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x28));
  CodeRef{G<uint>(0x060d0074)}();
  frame = f_06032be8(Ptr<int>(G<uint>(0x06084000)), G<uint>(0x0603e318 + G<int>(param_1 + 0x3c) * 4), frame,
                     G<int>(param_1 + 0x44));
  CodeRef{G<uint>(0x060d007c)}();
  CodeRef{G<uint>(0x060d00cc)}();
  if (!rate::last_field()) return;
  G<int>(param_1 + 0x48) = frame;
  if (0x7c < G<int>(param_1 + 0x48)) {
    G<uint>(param_1 + 8) = 0x0602784a;
  }
}

// 0x06027984: copy 0x20 halfwords from entry [index] (0x40 bytes each) of the table pointed to by 0x060b6118
void f_06027984(int param_1, Ptr<undefined2> param_2)
{
  int iVar1;
  Ptr<undefined2> puVar2;

  puVar2 = (Ptr<undefined2>)(G<int>(0x060b6118) + param_1 * 0x40);
  iVar1 = 0x20;
  do {
    iVar1 = iVar1 + -1;
    *param_2 = *puVar2;
    param_2 = param_2 + 1;
    puVar2 = puVar2 + 1;
  } while (iVar1 != 0);
}

// 0x060279a4: reset state words at 0x06045e8c/90/94, call f_060266d0, clear 0x06045e74
void f_060279a4()
{
  G<undefined4>(0x06045e8c) = 0;
  G<undefined4>(0x06045e90) = 0x1f;
  G<undefined4>(0x06045e94) = 0;
  f_060266d0();
  G<undefined4>(0x06045e74) = 0;
}

// 0x060279c4: restart the sequence: clear the step (0x06045e68), pick the three screens' frame indices
// (0x06045e80/84/88) and palettes from the byte tables at 0x060411f8 / 0x06041204 by the selection bytes at
// 0x060069cf/df/ef, copy the palettes to colour RAM and reset the task lists
void f_060279c4()
{
  G<undefined4>(0x06045e68) = 0;
  if (7 < G<byte>(0x060464d0)) {
    G<byte>(0x060464d0) = 0;
  }
  const uint sel0 = G<byte>(0x060069cf);
  const uint sel1 = G<byte>(0x060069df);
  const uint sel2 = G<byte>(0x060069ef);
  G<int>(0x06045e80) = ((int)G<byte>(0x060411f8 + sel0) + 8) * 4 + 3;
  G<int>(0x06045e84) = ((int)G<byte>(0x060411f8 + sel1) + 8) * 4 + 1;
  G<int>(0x06045e88) = ((int)G<byte>(0x060411f8 + sel2) + 8) * 4 + 3;
  f_060279a4();
  const uint pal0 = G<byte>(0x06041204 + sel0);
  const uint pal1 = G<byte>(0x06041204 + sel1);
  const uint pal2 = G<byte>(0x06041204 + sel2);
  f_06027984(pal0, Ptr<undefined2>(0x25f008c0u));
  f_06027984(pal1, Ptr<undefined2>(0x25f00900u));
  f_06027984(pal2, Ptr<undefined2>(0x25f00940u));
  f_0602765a();
}

// 0x06027a70: three-step move of the objects at 0x06006790 / 0x06006794 (state 0x06045e74): step 0 sets the speed
// 0x06045e7c to 0x1e666 and the targets, then (with step 1) the second object's word at +4 is wrapped
// (0x060d00b0 of it + 0x98) and the pair placed by 0x0602fb24 / 0x0602fb7c with twice the speed; at the count
// 0x06045e6c == 0x4b the speed and targets are reset and the step goes on to 2, which moves them by 0x48000 * speed
void f_06027a70()
{
  SatStack frame;
  Ptr<int> from = frame.alloc<int>(3);  // x, (unused), z
  Ptr<undefined4> push = frame.alloc<undefined4>(2);
  Ptr<int> mark = frame.alloc<int>(3);
  int step = G<int>(0x06045e74);
  if (step == 0) {
    G<uint>(0x06045e7c) = 0x1e666;
    G<uint>(G<uint>(0x06006794) + 4) = 0xfffe578a;
    G<uint>(G<uint>(0x06006790) + 4) = 0x2d999;
    G<int>(0x06045e74) = G<int>(0x06045e74) + 1;
  }
  if (step == 0 || step == 1) {
    uint block = G<uint>(0x06006794);
    G<uint>(block + 4) = CodeRef{G<uint>(0x060d00b0)}(G<int>(block + 4) + 0x98);
    from[0] = 0;
    from[2] = 0;
    push[0] = G<int>(0x06045e7c) << 1;
    push[1] = G<uint>(0x06045e7c);
    f_0602fb24(P<int>(G<uint>(0x06006790)), from, G<uint>(G<uint>(0x06006794) + 4), push);
    mark[0] = 0;
    mark[1] = 0x3d999;
    mark[2] = 0;
    f_0602fb7c(mark);
    if (G<int>(0x06045e6c) == 0x4b) {
      G<uint>(0x06045e7c) = 0x13333;
      G<uint>(G<uint>(0x06006790) + 4) = 0x3b333;
      G<uint>(G<uint>(0x06006794) + 4) = 0xfffe578a;
      G<uint>(0x06045e90) = 0;
      G<uint>(0x06045e94) = 0;
      G<int>(0x06045e74) = G<int>(0x06045e74) + 1;
    }
  }
  else if (step == 2) {
    uint block = G<uint>(0x06006794);
    G<uint>(block + 4) = CodeRef{G<uint>(0x060d00b0)}(G<int>(block + 4) + 0x98);
    from[0] = 0;
    from[2] = 0;
    push[0] = f_06018b08(0x48000, G<int>(0x06045e7c));
    push[1] = G<uint>(0x06045e7c);
    f_0602fb24(P<int>(G<uint>(0x06006790)), from, G<uint>(G<uint>(0x06006794) + 4), push);
    mark[0] = 0;
    mark[1] = 0x3cccc;
    mark[2] = 0;
    f_0602fb7c(mark);
  }
  CodeRef{G<uint>(0x060d00e0)}(0x0603e438);
}

// 0x06027c14: draw the three screens' frames (the 0x060d00xx library calls around each): each frame index
// (0x06045e8c / 90 / 94) is advanced by 0x06032c50 over the table at 0x0603e318 and stored back
void f_06027c14()
{
  CodeRef{G<uint>(0x060d0074)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e444);
  CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
  G<int>(0x06045e8c) = f_06032c50(as<Ptr<int>>(G<undefined4>(0x06084008)),
                                  G<undefined4>(0x0603e318 + G<int>(0x06045e80) * 4), G<int>(0x06045e8c), 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e450);
  CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
  G<int>(0x06045e90) = f_06032c50(as<Ptr<int>>(G<undefined4>(0x06084000)),
                                  G<undefined4>(0x0603e318 + G<int>(0x06045e84) * 4), G<int>(0x06045e90), 0x420);
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0603e45c);
  CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
  G<int>(0x06045e94) = f_06032c50(as<Ptr<int>>(G<undefined4>(0x06084000)),
                                  G<undefined4>(0x0603e318 + G<int>(0x06045e88) * 4), G<int>(0x06045e94), 0x440);
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d007c)}();
}

// 0x06027cfc: draw one frame of the sequence: run the task lists, set up the library, and fill the areas at
// 0x060b6110 / 14 / 1c (0x400 each, through 0x060d0064, or 0x060d006c when 0x06006b80 is set) around the draw
void f_06027cfc()
{
  f_06026760();
  CodeRef{G<uint>(0x060d00d0)}();
  f_06027a70();
  f_06026828(0);
  CodeRef{G<uint>(0x060d00e0)}(0x0603e468);
  CodeRef{G<uint>(0x060d00c8)}();
  auto clear_area = [](uint area) {
    CodeRef{G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c)}(area, 0x400);
  };
  clear_area(G<uint>(0x060b6110));
  CodeRef{G<uint>(0x060d00cc)}();
  clear_area(G<uint>(0x060b6114));
  f_0602783c();
  f_06027c14();
  f_0602783c();
  clear_area(G<uint>(0x060b611c));
}

// 0x06027e1e: start a task's fade-out: pick its frame table entry (+0x3c: 0x38 or 0x3b by bit 0 of 0x06019638's
// result), the step (+0x44) and the start frame (+0x48) from its value at +0x4c, and set its handler (+8) to
// 0x060278ce
void f_06027e1e(int param_1)
{
  const uint bits = f_06019638();
  if ((bits & 1) == 0) {
    *(Ptr<undefined4>)(param_1 + 0x3c) = 0x38;
  }
  else {
    *(Ptr<undefined4>)(param_1 + 0x3c) = 0x3b;
  }
  if (*(Ptr<int>)(param_1 + 0x4c) < 1) {
    *(Ptr<undefined4>)(param_1 + 0x44) = 1;
  }
  else {
    *(Ptr<undefined4>)(param_1 + 0x44) = 0;
  }
  if (*(Ptr<int>)(param_1 + 0x4c) < 0) {
    *(Ptr<int>)(param_1 + 0x48) = -*(Ptr<int>)(param_1 + 0x4c);
  }
  else {
    *(Ptr<undefined4>)(param_1 + 0x48) = 0;
  }
  *(Ptr<undefined4>)(param_1 + 8) = 0x060278ce;
}

// 0x06027e72: step the sequence while its two record pointers (0x06006790 / 0x06006794) are cleared; after 5
// frames play the sound commands and advance to the next step (0x06045e68)
void f_06027e72()
{
  f_06027cfc();
  f_060279a4();
  uint rec = G<uint>(0x06006790);
  *(Ptr<undefined4>)(rec + 8) = 0;
  *(Ptr<undefined4>)(rec + 4) = 0;
  *(Ptr<undefined4>)rec = 0;
  rec = G<uint>(0x06006794);
  *(Ptr<undefined4>)(rec + 8) = 0;
  *(Ptr<undefined4>)(rec + 4) = 0;
  *(Ptr<undefined4>)rec = 0;
  if (5 < G<int>(0x06045e6c)) {
    f_0602a49a(1);
    f_060254ba(0x14, 0x15);
    f_060254ba(0x1e, 0x7f);
    f_060254ba(0x1f, 0x7f);
    G<int>(0x06045e6c) = 0;
    G<int>(0x06045e68) = G<int>(0x06045e68) + 1;
  }
}

// 0x06027efc: start the sequence: point the two record pointers (0x06006790 / 0x06006794) at the records 0x06045e98 /
// 0x06045ea4, clear both records (3 words each), set the volume 0x06045e78 to 0x7f, the frame counter 0x06045e6c to 0
// and the step state 0x06045e70 to 1, then go to the next step (0x06045e68)
void f_06027efc()
{
  G<uint>(0x06006790) = 0x06045e98;
  G<uint>(0x06006794) = 0x06045ea4;
  G<int>(0x06045ea0) = 0;
  G<int>(0x06045e9c) = 0;
  G<int>(0x06045e98) = 0;
  G<int>(0x06045eac) = 0;
  G<int>(0x06045ea8) = 0;
  G<int>(0x06045ea4) = 0;
  G<int>(0x06045e78) = 0x7f;
  G<int>(0x06045e6c) = 0;
  G<int>(0x06045e70) = 1;
  G<int>(0x06045e68) = G<int>(0x06045e68) + 1;
}

// 0x06027f38: step of the sequence: draw a frame; at frame 0x95 stop (sound commands, step state 0x06045e70
// cleared); after frame 0x55 fade the volume (0x06045e78 down by 1 each frame)
void f_06027f38()
{
  f_06027cfc();
  if (G<int>(0x06045e6c) == 0x95) {
    f_060254ba(0x1e, 0);
    f_0602a49a(0);
    G<undefined4>(0x06045e70) = 0;
    return;
  }
  if (0x55 < G<int>(0x06045e6c)) {
    G<int>(0x06045e78) = G<int>(0x06045e78) + -1;
    f_060254ba(0x1e, G<int>(0x06045e78));
  }
}

// 0x06027f80: run the step handler at index (0x06045e68 & 3) of the table at 0x0603e474 and count a frame
// (0x06045e6c); returns the state word 0x06045e70, or 0 when the entry is null
undefined4 f_06027f80()
{
  const uint handler = G<uint>(0x0603e474 + (G<uint>(0x06045e68) & 3) * 4);
  if (handler == 0) {
    return 0;
  }
  CodeRef{handler}();
  G<int>(0x06045e6c) = G<int>(0x06045e6c) + 1;
  return G<undefined4>(0x06045e70);
}

// 0x06027fc8: initialise a 0xe4-byte record: clear it, set its fields (+4/+8 = -1, +0x14 = param_3, +0x18 =
// param_2, +0x3c = 8, +0x40 = -1) and copy 0x30 bytes from 0x0600695c to +0x48 and 8 bytes from 0x06004e49 to +0x78
void f_06027fc8(int param_1, undefined4 param_2, undefined4 param_3)
{
  f_0601932c(Ptr<undefined1>(param_1), 0, 0xe4);
  odd_pad_clear(uint(param_2), uint(param_3) * 8);  // (a new recording: none of its entries has an odd step's yet)
  *(Ptr<undefined4>)(param_1 + 4) = 0xffffffff;
  *(Ptr<undefined4>)(param_1 + 8) = 0xffffffff;
  *(Ptr<undefined4>)(param_1 + 0xc) = 0;
  *(Ptr<undefined4>)(param_1 + 0x10) = 0;
  *(Ptr<undefined4>)(param_1 + 0x14) = param_3;
  *(Ptr<undefined4>)(param_1 + 0x18) = param_2;
  *(Ptr<undefined4>)(param_1 + 0x3c) = 8;
  f_060192e8(Ptr<undefined1>(param_1 + 0x48), P<undefined1>(0x0600695c), 0x30);
  f_060192e8(Ptr<undefined1>(param_1 + 0x78), P<undefined1>(0x06004e49), 8);
  *(Ptr<undefined4>)(param_1 + 0x40) = 0xffffffff;
}

}  // namespace spe::game
