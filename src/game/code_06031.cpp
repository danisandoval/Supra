// Ported from the decompiled main program (docs/porting.md): functions at 0x06031000-0x06031FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06031058 (a task handler only, so the export has no function there; ported from the disassembly): the first
// step of a pit crew member's task (0x06030A24 starts four, slots 2-5): from the record at *0x06084008, the
// animation base +8 plus entry +4 times 0xEE * 12 bytes; the task's two halfword vectors at base + 0x24 (+0x58) and
// base + 0x48 (+0x5C), its timer +0x48 = 0xA9, then on to 0x06030E48
void f_06031058(int param_1)
{
  const uint rec = G<uint>(0x06084008);
  const uint base = G<uint>(rec + 8) + uint(G<int>(rec + 4) * 0xee * 12);
  G<uint>(param_1 + 0x58) = base + 0x24;
  G<uint>(param_1 + 0x5c) = base + 0x48;
  G<uint>(param_1 + 0x48) = 0xa9;
  G<uint>(param_1 + 8) = 0x06030e48;
}

// 0x060310a8: draw the object of a slot (param_1): the model of its table entry, placed between two halfword
// vectors (slot +0x58, +0x5c, in 8.8 fixed point): their mean and difference, then the second draw call; then
// count down the slot's timer (+0x48) and clear its handler (+8) when it ends or when 0x060460e8 is 0
void f_060310a8(int param_1)
{
  if (G<int>(0x060461b0) != 1 || 0xca < G<int>(0x06046184)) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(G<int>(param_1 + 0x3c) * 0x10 + G<int>(0x060461b8));
    G<int>(0x060cd83c) = (int)G<short>(G<uint>(param_1 + 0x58)) * 0x100;
    G<int>(0x060cd840) = (int)G<short>(G<uint>(param_1 + 0x58) + 2) * 0x100;
    G<int>(0x060cd844) = (int)G<short>(G<uint>(param_1 + 0x58) + 4) * 0x100;
    G<int>(0x060cd848) = (int)G<short>(G<uint>(param_1 + 0x5c)) * 0x100;
    G<int>(0x060cd84c) = (int)G<short>(G<uint>(param_1 + 0x5c) + 2) * 0x100;
    G<int>(0x060cd850) = (int)G<short>(G<uint>(param_1 + 0x5c) + 4) * 0x100;
    G<int>(0x060cd830) = G<int>(0x060cd83c) + G<int>(0x060cd848);
    G<int>(0x060cd834) = G<int>(0x060cd840) + G<int>(0x060cd84c);
    G<int>(0x060cd838) = G<int>(0x060cd844) + G<int>(0x060cd850);
    G<uint>(0x060cd854) = f_06018b08(G<int>(0x060cd830), 0x8000);
    G<uint>(0x060cd858) = f_06018b08(G<int>(0x060cd834), 0x8000);
    G<uint>(0x060cd85c) = f_06018b08(G<int>(0x060cd838), 0x8000);
    G<int>(0x060cd830) = G<int>(0x060cd848) - G<int>(0x060cd83c);
    G<int>(0x060cd834) = G<int>(0x060cd84c) - G<int>(0x060cd840);
    G<int>(0x060cd838) = G<int>(0x060cd850) - G<int>(0x060cd844);
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00ec)}(G<uint>(G<int>(param_1 + 0x3c) * 0x10 + G<int>(0x060461b8) + 0xc));
    if (G<int>(0x060461b0) == 1) {
      CodeRef{G<uint>(0x060d00e0)}(0x0603f188);
    } else {
      CodeRef{G<uint>(0x060d00e0)}(0x0603f194);
    }
    CodeRef{G<uint>(0x060d0198)}(7);
    CodeRef{G<uint>(0x060d0100)}(G<int>(0x060cd830), G<int>(0x060cd834), G<int>(0x060cd838));
    CodeRef{G<uint>(0x060d00f0)}(0x0001921f);
    CodeRef{G<uint>(0x060d00e4)}(0x0000b333, 0x00010000, 0x00010000);  // r5 = r6
    const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
    CodeRef{draw}(G<uint>(param_1 + 0x50), 0x200);
    CodeRef{G<uint>(0x060d00cc)}();
    CodeRef{G<uint>(0x060d00cc)}();
  }
  if (!rate::full()) {  // (60 Hz: the timer counts ticks; the odd pass's redraw only draws, game/rate.h)
    if (G<int>(0x060460e8) == 0) G<uint>(param_1 + 8) = 0;  // (the scene ended on this pass)
    return;
  }
  if (G<int>(param_1 + 0x48) == 0) {
    G<uint>(param_1 + 8) = 0;
  } else {
    G<int>(param_1 + 0x48) = G<int>(param_1 + 0x48) - 1;
  }
  if (G<int>(0x060460e8) == 0) {
    G<uint>(param_1 + 8) = 0;
  }
}

// 0x060312b0 (a task handler only, as 0x06031058; ported from the disassembly): the first step of the object the pit
// stop spawns for code 0x59 (0x06030562): as 0x06031058 with 0xC8 * 12-byte entries and the timer 0xB4, then on to
// the draw 0x060310A8
void f_060312b0(int param_1)
{
  const uint rec = G<uint>(0x06084008);
  const uint base = G<uint>(rec + 8) + uint(G<int>(rec + 4) * 0xc8 * 12);
  G<uint>(param_1 + 0x58) = base + 0x24;
  G<uint>(param_1 + 0x5c) = base + 0x48;
  G<uint>(param_1 + 0x48) = 0xb4;
  G<uint>(param_1 + 8) = 0x060310a8;
}

// 0x06031328: scene step: on the first call set the record at 0x06006790 (+4 = 0x10000) and the one at 0x06006794
// to (0, 0x1921f, 0); then turn the first by 0x33e, bring the second's angle through 0x060d00b0 (angle - 0x405),
// place a point from the block at 0x060460ec and set the matrix with it (0x0602fb24, 0x0602fb7c)
void f_06031328()
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  Ptr<int> vec = frame.alloc<int>(3);
  if (G<int>(0x06046190) == 0) {
    G<uint>(G<uint>(0x06006790) + 4) = 0x10000;
    G<uint>(G<uint>(0x06006794)) = 0;
    G<uint>(G<uint>(0x06006794) + 4) = 0x1921f;
    G<uint>(G<uint>(0x06006794) + 8) = 0;
    G<int>(0x06046190) = G<int>(0x06046190) + 1;
  }
  G<int>(G<uint>(0x06006790) + 4) = G<int>(G<uint>(0x06006790) + 4) + rate::half(0x33e);
  const uint rec = G<uint>(0x06006794);
  G<uint>(rec + 4) = CodeRef{G<uint>(0x060d00b0)}(G<int>(rec + 4) - rate::half(0x405));
  vec[0] = G<int>(0x06041540);
  vec[2] = G<int>(0x06041548);
  pos[0] = 0x13333 + G<int>(0x060460ec);
  pos[1] = 0x10000 + G<int>(0x060460f0);
  pos[2] = G<int>(0x060460f4);
  f_0602fb24(Ptr<int>(G<uint>(0x06006790)), vec, G<uint>(G<uint>(0x06006794) + 4), Ptr<undefined4>(0x0603f1d8));
  f_0602fb7c(pos);
}

// 0x060313cc: scale a value from the byte at 0x060425d8 minus param_1 and add it to the word at +4 of the
// record at 0x06006794 (through the routine at 0x060d00b0)
void f_060313cc(byte param_1)
{
  const uint a = f_06018b08(0x1333, ((uint)G<byte>(0x060425d8) - (uint)param_1) * 0x10000);
  const int b = (int)f_06018b08(a, 0x6d);
  const uint rec = G<uint>(0x06006794) + 4;
  G<uint>(rec) = CodeRef{G<uint>(0x060d00b0)}(G<int>(rec) + rate::half(b));
}

// 0x06031414: scene step by the stage counter (0x06046190): stage 0 clears the record at 0x06006794; stages 0-1
// scale by the byte at 0x060425d8 (0x060313cc, clamped to 0x7a..0x85), move and rotate the camera from the block
// at 0x060460ec and call 0x060d01ec, advancing the stage at frame 0x96; stage 2 sets the records as 0x06031328
// does; stages 2-3 turn the first record by 0x19f; then (stages 2 and up) place a point as 0x06031328 does
void f_06031414()
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  Ptr<int> vec = frame.alloc<int>(3);
  const int stage = G<int>(0x06046190);
  if (stage == 0 || stage == 1) {
    if (stage == 0) {
      G<uint>(G<uint>(0x06006794)) = 0;
      G<uint>(G<uint>(0x06006794) + 4) = 0;
      G<uint>(G<uint>(0x06006794) + 8) = 0;
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
    if (G<byte>(0x060425d8) < 0x86) {
      if (G<byte>(0x060425d8) < 0x7a) {
        f_060313cc(0x7a);
      }
    } else {
      f_060313cc(0x85);
    }
    CodeRef{G<uint>(0x060d00f0)}(-G<int>(0x0604610c));
    CodeRef{G<uint>(0x060d00e8)}(-G<int>(0x06046104));
    const uint angle = CodeRef{G<uint>(0x060d00b0)}(G<int>(G<uint>(0x06006794) + 4) - G<int>(0x06046108));
    CodeRef{G<uint>(0x060d00ec)}(angle);
    CodeRef{G<uint>(0x060d01ec)}(0x060460ec, 0xffff8000);
    if (rate::last_field() && G<int>(0x06046184) == 0x96) {
      G<int>(0x06046190) = G<int>(0x06046190) + 1;
    }
    return;
  }
  if (stage == 2) {
    G<uint>(G<uint>(0x06006790) + 4) = 0x10000;
    G<uint>(G<uint>(0x06006794)) = 0;
    G<uint>(G<uint>(0x06006794) + 4) = 0x1921f;
    G<uint>(G<uint>(0x06006794) + 8) = 0;
    G<int>(0x06046190) = G<int>(0x06046190) + 1;
  }
  if (stage == 2 || stage == 3) {
    G<int>(G<uint>(0x06006790) + 4) = G<int>(G<uint>(0x06006790) + 4) + rate::half(0x19f);
  }
  const uint rec = G<uint>(0x06006794);
  G<uint>(rec + 4) = CodeRef{G<uint>(0x060d00b0)}(G<int>(rec + 4) - rate::half(0x202));
  vec[0] = G<int>(0x06041540);
  vec[2] = G<int>(0x06041548);
  pos[0] = 0x13333 + G<int>(0x060460ec);
  pos[1] = 0x10000 + G<int>(0x060460f0);
  pos[2] = G<int>(0x060460f4);
  f_0602fb24(Ptr<int>(G<uint>(0x06006790)), vec, G<uint>(G<uint>(0x06006794) + 4), Ptr<undefined4>(0x0603f1e0));
  f_0602fb7c(pos);
}

// 0x060315dc: draw the three bars of the scene (the first two through 0x06032be8, the third through 0x06032b26)
// with their halfword values at 0x0604616c, 0x0604616e and 0x06046170 (flag bytes 0x0604617c-e), then run 0x060d007c
void f_060315dc()
{
  if (G<int>(0x06046184) == 0x19) {
    G<byte>(0x0604617c) = 1;
  }
  CodeRef{G<uint>(0x060d0074)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0604154c);
  CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
  G<short>(0x0604616c) = f_06032be8(Ptr<int>(G<uint>(0x06084004)), G<uint>(G<uint>(0x060461b4)), G<short>(0x0604616c), G<sbyte>(0x0604617c));
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x06041558);
  G<short>(0x0604616e) = f_06032be8(Ptr<int>(G<uint>(0x0608400c)), G<uint>(G<uint>(0x060461b4)), G<short>(0x0604616e), G<sbyte>(0x0604617d));
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x06041564);
  CodeRef{G<uint>(0x060d00ec)}(0xfffe6de1);
  G<short>(0x06046170) = f_06032b26(G<uint>(0x0603e318 + G<int>(0x06046188) * 4), G<short>(0x06046170), G<sbyte>(0x0604617e));
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d007c)}();
}

// 0x060316ac: as 0x060315dc with more bars: the frame 0x19 sets 0x0604617c, 0xaf sets 0x06046180; before frame
// 0x96 the third bar and (below 0x43) a fourth at 0x06046172 are drawn, from there a bar at 0x06046174
void f_060316ac()
{
  if (G<int>(0x06046184) == 0x19) {
    G<byte>(0x0604617c) = 1;
  } else if (G<int>(0x06046184) == 0xaf) {
    G<byte>(0x06046180) = 1;
  }
  CodeRef{G<uint>(0x060d0074)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x06041570);
  CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
  G<short>(0x0604616c) = f_06032be8(Ptr<int>(G<uint>(0x06084004)), G<uint>(G<uint>(0x060461b4) + 8), G<short>(0x0604616c), G<sbyte>(0x0604617c));
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00e0)}(0x0604157c);
  G<short>(0x0604616e) = f_06032be8(Ptr<int>(G<uint>(0x0608400c)), G<uint>(G<uint>(0x060461b4)), G<short>(0x0604616e), G<sbyte>(0x0604617d));
  CodeRef{G<uint>(0x060d00cc)}();
  if (G<int>(0x06046184) < 0x96) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x06041588);
    G<short>(0x06046170) = f_06032b26(G<uint>(0x0603e318 + G<int>(0x06046188) * 4), G<short>(0x06046170), G<sbyte>(0x0604617e));
    CodeRef{G<uint>(0x060d00cc)}();
    if (G<short>(0x06046172) < 0x43) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d00e0)}(0x0603f1e8);
      CodeRef{G<uint>(0x060d00ec)}(0xffff36f1);
      G<short>(0x06046172) = f_06032be8(Ptr<int>(G<uint>(0x06084010)), G<uint>(G<uint>(0x060461b4)), G<short>(0x06046172), 1);
      CodeRef{G<uint>(0x060d00cc)}();
    }
  } else {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d00e0)}(0x0603f1f4);
    CodeRef{G<uint>(0x060d00ec)}(0xfffda4d1);
    G<short>(0x06046174) = f_06032be8(Ptr<int>(G<uint>(0x06084004)), G<uint>(G<uint>(0x060461b4) + 12), G<short>(0x06046174), G<sbyte>(0x0604617c));
    CodeRef{G<uint>(0x060d00cc)}();
  }
  CodeRef{G<uint>(0x060d007c)}();
}

// 0x060318b8: draw the 9 pictures of the table at 0x0603f0d0 (16-byte entries: picture pointer, position,
// halfword angle at +0xc, in 8 bits more): begin, set position, rotate, draw (size 0x400), end
void f_060318b8()
{
  uint entry = 0x0603f0d0;
  for (int n = 9; n != 0; n--) {
    CodeRef{G<uint>(0x060d00c8)}();
    CodeRef{G<uint>(0x060d0114)}(entry + 4);
    CodeRef{G<uint>(0x060d00ec)}((int)G<short>(entry + 0xc) << 8);
    const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
    CodeRef{draw}(G<uint>(G<uint>(entry)), 0x400);  // the entry holds a pointer to the model's pointer (0x060318FC)
    CodeRef{G<uint>(0x060d00cc)}();
    entry += 0x10;
  }
}

// 0x06031934: at frame 1 of the scene set sound parameters 0x14, 0x1e and 0x1f; at frame 1 and 0x3c start sound
// 0x55; returns its result, or the frame count at other frames
int f_06031934()
{
  if (G<int>(0x06046184) == 1) {
    G<uint>(0x0604618c) = 0x18;
    f_060254ba(0x14, 0x18);
    f_060254ba(0x1e, 0x7f);
    f_060254ba(0x1f, 0x7f);
  } else if (G<int>(0x06046184) != 0x3c) {
    return G<int>(0x06046184);
  }
  return (int)f_060254fe(0x55);
}

// 0x0603197a: at frame 1 set sound parameters 0x1e and 0x1f to 0x76 and start sound 0x55 (also at frame 0x1e);
// at frame 0x96 set them to 0x7f
void f_0603197a()
{
  if (G<int>(0x06046184) == 1) {
    f_060254ba(0x1e, 0x76);
    f_060254ba(0x1f, 0x76);
  } else if (G<int>(0x06046184) != 0x1e) {
    if (G<int>(0x06046184) != 0x96) {
      return;
    }
    f_060254ba(0x1e, 0x7f);
    f_060254ba(0x1f, 0x7f);
    return;
  }
  f_060254fe(0x55);
}

// 0x060319f4: run one frame of the scene: 0x060d00d0, 0x06031328, 0x06026b4e(0), 0x06026828(0), the picture
// list, 0x0602783c, 0x06037570, 0x060315dc and the sound script
void f_060319f4(undefined4 param_1)
{
  CodeRef{G<uint>(0x060d00d0)}();
  f_06031328();
  f_06026b4e(0);
  f_06026828(0);
  f_060318b8();
  f_0602783c();
  f_06037570(0x060460ec);
  f_060315dc();
  if (rate::full()) f_06031934();
}

// 0x06031a30: one frame of the scene: 0x060d00d0, 0x06031414, 0x06026b4e(0), 0x06026828(0), the picture list,
// 0x0602783c and 0x06037570 after frame 0x96, the flag byte 0x06046139 (frame above 0x10e), 0x060316ac and the
// sound script (param_1, param_2 unused)
void f_06031a30(undefined4 param_1, int param_2)
{
  CodeRef{G<uint>(0x060d00d0)}();
  f_06031414();
  f_06026b4e(0);
  f_06026828(0);
  f_060318b8();
  if (0x96 < G<int>(0x06046184)) {
    f_0602783c();
  }
  G<byte>(0x06046139) = 0x10e < G<int>(0x06046184);
  if (0x96 < G<int>(0x06046184)) {
    f_06037570(0x060460ec);
  }
  f_060316ac();
  if (rate::full()) f_0603197a();
}

// 0x06031a9c: start the next part of the scene: reset the frame counter 0x06046184 and 0x06046190, start the data at
// 0x06063000 + its first word (0x060242ba) and 0x0602427a(0, 12), pick the table row (0x0603e318, 16 bytes a row,
// by the byte at 0x060464d0, rows from 9 on counted from 0) for 0x060461b4, set the delay 0x06046188 (0x3c + a random
// 0..3) and clear the five picture slots 0x0604616c.. (flags 0x0604617c.. = 1), then count the step 0x06046168
void f_06031a9c()
{
  G<undefined4>(0x06006778) = 1;
  G<undefined4>(0x06046184) = 0;
  G<undefined4>(0x06046190) = 0;
  f_060242ba(0x06063000 + G<uint>(0x06063000));
  f_0602427a(0, 0xc);
  const uint row = G<byte>(0x060464d0);
  G<uint>(0x060461b4) = 0x0603e318 + (row < 9 ? row : row - 9) * 16;
  const uint rnd = f_06019638();
  G<int>(0x06046188) = (rnd & 3) + 0x3c;
  f_0602fb6c();
  uint flag = 0x0604617c;
  for (uint slot = 0x0604616c; slot < 0x06046176; slot += 2) {
    G<undefined2>(slot) = 0;
    G<undefined1>(flag) = 1;
    flag++;
  }
  G<undefined1>(0x0604617c) = 0;
  G<undefined2>(0x0604616e) = 0x3c;
  G<undefined4>(0x060460e8) = 1;
  G<int>(0x06046168) = G<int>(0x06046168) + 1;
}

// 0x06031b80: one frame of the scene (0x06031a30's sibling): poll 0x0602424a; when it ends clear 0x060460e8, else run
// 0x060241fe(0); copy the byte 0x060464d0 to 0x06046138, set 9 at 0x0604613f, run a frame (0x060319f4); at frame 0x8e
// go on with 0x06031bd0 (a tail jump), otherwise it returns nothing
void f_06031b80()
{
  if (f_0602424a(0x060460ec, 0) == 0) {
    G<undefined4>(0x060460e8) = 0;
  } else if (rate::last_field()) {
    f_060241fe(0);
  }
  G<byte>(0x06046138) = G<byte>(0x060464d0);
  G<undefined1>(0x0604613f) = 9;
  f_060319f4(0);
  if (rate::last_field() && G<int>(0x06046184) == 0x8e) {
    G<int>(0x06046168) = G<int>(0x06046168) + 1;
    f_06031bd0();
  }
}

// 0x06031bd0: as 0x06031a9c with the second start word (0x06063004), 0x0602427a(0, 0), four picture slots and the
// extra flag byte 0x06046180 cleared
void f_06031bd0()
{
  G<undefined4>(0x06006778) = 1;
  G<undefined4>(0x06046184) = 0;
  G<undefined4>(0x06046190) = 0;
  f_060242ba(0x06063000 + G<uint>(0x06063004));
  f_0602427a(0, 0);
  const uint row = G<byte>(0x060464d0);
  G<uint>(0x060461b4) = 0x0603e318 + (row < 9 ? row : row - 9) * 16;
  const uint rnd = f_06019638();
  G<int>(0x06046188) = (rnd & 3) + 0x3c;
  f_0602fb6c();
  uint flag = 0x0604617c;
  for (uint slot = 0x0604616c; slot < 0x06046174; slot += 2) {
    G<undefined2>(slot) = 0;
    G<undefined1>(flag) = 1;
    flag++;
  }
  G<undefined1>(0x0604617c) = 0;
  G<undefined1>(0x06046180) = 0;
  G<undefined2>(0x0604616e) = 0x3c;
  G<undefined4>(0x060460e8) = 1;
  G<int>(0x06046168) = G<int>(0x06046168) + 1;
}

// 0x06031cce: end-of-frame step: at frame 300 clear sound parameter 0x1e and the counter 0x06046168; poll
// 0x0602424a and end the scene (0x060460e8 = 0) or run 0x060241fe(0); copy a byte, set 9, run 0x06031a30(0, 0x5dc)
void f_06031cce()
{
  if (rate::last_field() && G<int>(0x06046184) == 300) {
    f_060254ba(0x1e, 0);
    G<uint>(0x06046168) = 0;
  }
  const int r = (int)f_0602424a(0x060460ec, 0);  // the block's address, as at 0x06031978
  if (r == 0) {
    G<uint>(0x060460e8) = 0;
  } else if (rate::last_field()) {
    f_060241fe(0);
  }
  G<byte>(0x06046138) = G<byte>(0x060464d0);
  G<byte>(0x0604613f) = 9;
  f_06031a30(0, 0x5dc);
}

// 0x06031d1c: run 0x06031a30(0, 0x5dc) and end the scene (0x060460e8 = 0)
void f_06031d1c()
{
  f_06031a30(0, 0x5dc);
  G<uint>(0x060460e8) = 0;
}

// 0x06031d2e: run the scene's step from the table at 0x0603f1a0 (index = low 5 bits of 0x06046168) if there is
// one, count the frame (0x06046184) and return 0x060460e8; else 0
undefined4 f_06031d2e()
{
  const uint step = G<uint>(0x0603f1a0 + (G<uint>(0x06046168) & 0x1f) * 4);
  if (step != 0) {
    // Setup installs the first shot and resets its frame to zero. Finish that tick before
    // sampling the new shot, so its first sound and camera key both start on frame one.
    if (!rate::full() && G<uint>(0x06046168) == 0) return G<uint>(0x060460e8);
    if (rate::full() || G<int>(0x06046184) != 0) CodeRef{step}();
    if (rate::last_field()) G<int>(0x06046184) = G<int>(0x06046184) + 1;
    return G<uint>(0x060460e8);
  }
  return 0;
}

// 0x06031da4: param_1 - param_2, wrapped by 0x6487e when negative
int f_06031da4(int param_1, int param_2)
{
  if (param_1 < param_2) {
    param_1 = param_1 + 0x6487e;
  }
  return param_1 - param_2;
}

// 0x06031db2: reset a slot's animation: counter 0 (+0x18), start (+0x24) from the entry's word +0x8c shifted
// up 16, the cursor (+0x28) into the table at 0x06063000, and the two table entries (+0x20, +0x1c) of the
// index at 0x0600673c from 0x0603f200 and 0x0603f220
void f_06031db2(int param_1)
{
  G<uint>(param_1 + 0x18) = 0;
  G<int>(param_1 + 0x24) = G<int>(G<uint>(param_1 + 0x2c) + 0x8c) << 0x10;
  const int index = G<int>(0x0600673c);
  G<uint>(param_1 + 0x28) = 0x06063000 + G<uint>(0x06063000) * 8;
  G<uint>(param_1 + 0x20) = G<uint>(0x0603f200 + index * 4);
  G<uint>(param_1 + 0x1c) = G<uint>(0x0603f220 + index * 4);
}

// 0x06031de2: copy two words
void f_06031de2(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  param_1[0] = param_2[0];
  param_1[1] = param_2[1];
}

// 0x06031dec: step a slot's pointer along the closed path (list of 8-byte points at +0x28, 300 of them): with
// +0x18 clear, steer the object at +0x2c towards the next point (heading at +0x2c turned at most 0x51e a step,
// position +0x10/+0x18 pulled towards the interpolated point, step in +0x1c/+0x24) and set +0x18 when it has
// arrived (or +0x1c ran out); with +0x18 set, follow the interpolated point directly. Then advance the path
// position (+0x24, 16.16, wraps at 0x12c0000) by +0x20 and count +0x1c down. No result is used by callers.
void f_06031dec(int param_1)
{
  SatStack frame;
  const uint pts = frame.alloc<byte>(32).addr;  // four 8-byte points
  Ptr<int> out = frame.alloc<int>(3);           // interpolated point (x, ?, z), filled by 0x060265ca
  const uint obj = G<uint>(param_1 + 0x2c);
  const uint table = G<uint>(param_1 + 0x28);
  int local_38;
  int iStack_30;

  for (int i = 0; i < 4; i++) {
    const int idx = f_06018e44(0x12c, (int)(short)(G<uint>(param_1 + 0x24) >> 16) + i + 0x12c);
    f_06031de2(Ptr<undefined4>(pts + i * 8), Ptr<undefined4>(table + idx * 8));
  }
  f_060265ca((int)pts, G<uint>(param_1 + 0x24) & 0xffff, out);
  const int out_x = G<int>(out.addr);
  const int out_z = G<int>(out.addr + 8);
  if (G<int>(param_1 + 0x18) == 0) {
    const int cur = (int)(short)(G<uint>(param_1 + 0x24) >> 16);
    const int next = f_06018e44(0x12c, cur + 1);
    const uint p_next = table + next * 8;
    const uint p_cur = table + cur * 8;
    const int heading = (int)CodeRef{G<uint>(0x060d00ac)}(G<int>(p_cur) - G<int>(p_next),
                                                          G<int>(p_next + 4) - G<int>(p_cur + 4));
    const int diff = f_06031da4(heading, G<int>(obj + 0x2c));
    if (diff < 0x51e || diff > 0x64360) {
      G<int>(obj + 0x2c) = heading;
    } else {
      const int turn = diff > 0x3243f ? -0x51e : 0x51e;
      G<uint>(obj + 0x2c) = CodeRef{G<uint>(0x060d00b0)}(G<int>(obj + 0x2c) + turn);
    }
    local_38 = G<int>(obj + 0x10);
    iStack_30 = G<int>(obj + 0x18);
    G<int>(obj + 0x10) = (int)f_06018b08(G<int>(obj + 0x10), 0xfae1) + (int)f_06018b08(out_x, 0x51e);
    G<int>(obj + 0x18) = (int)f_06018b08(G<int>(obj + 0x18), 0xfae1) + (int)f_06018b08(out_z, 0x51e);
    G<int>(obj + 0x1c) = G<int>(obj + 0x10) - local_38;
    G<int>(obj + 0x24) = G<int>(obj + 0x18) - iStack_30;
    if ((G<int>(obj + 0x2c) == heading &&
         (int)CodeRef{G<uint>(0x060d0140)}(G<int>(obj + 0x10) - out_x, 0, G<int>(obj + 0x18) - out_z) < 0x20000) ||
        G<int>(param_1 + 0x1c) < 300) {
      G<uint>(param_1 + 0x18) = 1;
    }
  } else {
    local_38 = out_x - G<int>(obj + 0x10);
    iStack_30 = out_z - G<int>(obj + 0x18);
    G<int>(obj + 0x10) = out_x;
    G<int>(obj + 0x18) = out_z;
    G<int>(obj + 0x1c) = local_38;
    G<int>(obj + 0x24) = iStack_30;
    const int a = (int)f_06018b08(local_38, local_38);
    const int b = (int)f_06018b08(iStack_30, iStack_30);
    if ((int)CodeRef{G<uint>(0x060d0094)}(a + b) > 0x10) {
      G<uint>(obj + 0x2c) = CodeRef{G<uint>(0x060d00ac)}(-local_38, iStack_30);
    }
  }
  const int pos = G<int>(param_1 + 0x24) + G<int>(param_1 + 0x20);
  G<int>(param_1 + 0x24) = pos;
  if (pos >= 0x12c0000) {
    G<int>(param_1 + 0x24) = pos - 0x12c0000;
  }
  if (G<int>(param_1 + 0x1c) < 10) {
    G<uint>(param_1 + 0x20) = 0x4ccc;
  }
  G<int>(param_1 + 0x1c) = G<int>(param_1 + 0x1c) - 1;
}

}  // namespace spe::game
