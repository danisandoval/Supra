// Ported from the decompiled main program (docs/porting.md): functions at 0x06030000-0x06030FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x06030562: per frame of the scene: set or clear the seven flag bytes at 0x0604617c-0x06046181 from the frame
// count (0x06046184) and the two halfword counters at 0x0604616c/0x0604616e; then for each of the four halfword
// entries at 0x06046170 start a sound (0x5a / 0x5b) or, for 0x59, spawn an object (handler 0x060312b0); and in
// the shifted scene variants place the four slot positions (0x06046128, 0x06046118)
void f_06030562()
{
  // (60 Hz, game/rate.h: the flags, the sounds and the spawned objects once a tick; the slot positions on both passes,
  // the block they are in being loaded again on each)
  const bool full = rate::full();
  const int frame = full ? G<int>(0x06046184) : -1;
  if (full && G<short>(0x0604616c) == 0x5a) {
    G<byte>(0x0604617c) = 0;
  }
  if (full && G<short>(0x0604616e) == 0x5f) {
    G<byte>(0x0604617d) = 0;
  }
  if (frame == 0xd ||frame == 0xd1) {
    G<byte>(0x0604617d) = 1;
  } else if (frame == 0x6b) {
    G<byte>(0x0604617e) = 1;
    G<byte>(0x0604617f) = 1;
    G<byte>(0x06046180) = 1;
    G<byte>(0x06046181) = 1;
  } else if (frame == 0x12 || frame == 0xcc) {
    G<byte>(0x0604617c) = 1;
  }

  const int mode = G<int>(0x060461b0);
  const int pos = G<int>(0x06046198);
  const bool shifted = (mode != 1 && pos >= 0x10e && pos <= 0x13a) || (mode == 1 && pos == 0x14c);
  const int state = G<int>(0x06046168);
  const bool paired = state == 2 || state == 3;

  int local_30[4];
  uint entry = 0x06046170;
  for (uint i = 0; i < 4; i++, entry += 2) {
    const short code = full ? short(G<short>(entry)) : short(0);
    if (code == 0x3c || code == 0x17c) {
      f_060254fe(0x5a);
    } else if (code == 0x50 || code == 400) {
      f_060254fe(0x5b);
    } else if (code == 0x59) {
      const int obj = f_06027788();
      if (obj != 0) {
        G<uint>(obj + 0x3c) = i + 2;
        G<uint>(obj + 0x50) = G<uint>(G<uint>(0x06041510 + (uint)G<byte>(0x060464d0) * 4));
        G<uint>(obj + 8) = 0x060312b0;
      }
    }
    if (shifted) {
      const int base = G<int>(0x060460f0);
      G<int>(0x06046128 + i * 4) = -0x1eb8 - base;
      if (paired) {
        if ((i & 1) == 0) {
          local_30[i] = -(int)CodeRef{G<uint>(0x060d009c)}(G<uint>(0x0604610c)) - base;
        } else {
          local_30[i] = (int)CodeRef{G<uint>(0x060d009c)}(G<uint>(0x0604610c)) - base;
        }
        G<int>(0x06046118 + i * 4) = G<int>(0x060460f0) + local_30[i] + 0x51f;
        if (G<int>(0x06046118 + i * 4) < 0xccc) {
          G<int>(0x06046118 + i * 4) = 0xccc;
        }
      }
    }
  }
}

// 0x06030780: one frame of the scene's drawing: copy a byte into the block at 0x060460ec (+0x4c), set +0x53 to 9,
// run 0x06030562, 0x060d00d0, 0x0602ff7c, 0x06026b4e(0), 0x06026828(0); shift the block's positions by 0x2e14
// (+4 up, +0x3c..+0x48 down), run 0x06037570 on the block, set the matrix and rotation, and unless the mode
// (0x060461b0) is 1 draw the 5 models of the table at 0x0603ef18 (each entry's first word points at the word that
// holds the model; the position at +4, the angle at +0xC); finally 0x0602fcf4 on the first word of the
// table entry chosen by the byte at 0x060464d0
void f_06030780()
{
  G<byte>(0x06046138) = G<byte>(0x060464d0);
  G<byte>(0x0604613f) = 9;
  f_06030562();
  CodeRef{G<uint>(0x060d00d0)}();
  f_0602ff7c();
  f_06026b4e(0);
  f_06026828(0);
  G<int>(0x060460f0) = G<int>(0x060460f0) + 0x2e14;
  G<int>(0x06046128) = G<int>(0x06046128) - 0x2e14;
  G<int>(0x0604612c) = G<int>(0x0604612c) - 0x2e14;
  G<int>(0x06046130) = G<int>(0x06046130) - 0x2e14;
  G<int>(0x06046134) = G<int>(0x06046134) - 0x2e14;
  f_06037570(0x060460ec);
  CodeRef{G<uint>(0x060d00e0)}(G<uint>(0x060461c4));
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(G<uint>(0x060461bc)));
  if (G<int>(0x060461b0) != 1) {
    uint entry = 0x0603ef18;
    for (int n = 5; n != 0; n--) {
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d0114)}(entry + 4);
      CodeRef{G<uint>(0x060d00ec)}((int)G<short>(entry + 0xc) << 8);
      const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
      CodeRef{draw}(G<uint>(G<uint>(entry)), 0x400);  // the entry points at the word holding the model
      CodeRef{G<uint>(0x060d00cc)}();
      entry += 0x10;
    }
  }
  f_0602fcf4(G<uint>(G<uint>(0x06041510 + (uint)G<byte>(0x060464d0) * 4)));
}

// 0x060308c0: copy the 0x58-byte record param_2 of the table at 0x0604614c into the block param_1 (words 0-0x12,
// word 0x15 to 0x17, a byte and two halfwords), and reset its flag bytes (+0x50 = 0, +0x51 = +0x52 = 1) and
// word 0x15 (0x02020202)
void f_060308c0(Ptr<undefined4> param_1, int param_2)
{
  const uint src = param_2 * 0x58 + G<int>(0x0604614c);
  const uint dst = param_1.addr;
  for (uint n = 0; n <= 0x12; n++) {
    G<uint>(dst + n * 4) = G<uint>(src + n * 4);
  }
  G<uint>(dst + 0x5c) = G<uint>(src + 0x54);
  G<byte>(dst + 0x4d) = G<byte>(src + 0x4f);
  G<byte>(dst + 0x50) = 0;
  G<byte>(dst + 0x51) = 1;
  G<byte>(dst + 0x52) = 1;
  G<uint>(dst + 0x54) = 0x02020202;
  G<ushort>(dst + 0x58) = G<ushort>(src + 0x50);
  G<ushort>(dst + 0x5a) = G<ushort>(src + 0x52);
}

// 0x06030956: load the record 0x06046198 into the block at 0x060460ec, add the offsets of the record at
// 0x060461c0 to its x and z, move the word at 0x06046100 by 0x1da12, then 0x0602fbb0 on the mode (0x060461b0)
// (60 Hz: `moving`, the record counts up at the end of this tick: the odd pass takes the car half way to the next one,
// its position and wheel heights straight, its angles (+0x18..+0x28) by the short arc)
static void pit_car(bool moving)
{
  f_060308c0(Ptr<undefined4>(0x060460ec), G<uint>(0x06046198));
  if (moving && !rate::full()) {
    const uint next = (G<int>(0x06046198) + 1) * 0x58 + G<int>(0x0604614c);
    for (uint n = 0; n <= 0x12; n++) {
      const uint word = 0x060460ec + n * 4;
      int delta = int(G<uint>(next + n * 4) - G<uint>(word));
      if (n >= 6 && n <= 10) {
        delta %= 0x6487e;
        if (delta > 0x3243f) delta -= 0x6487e;
        else if (delta < -0x3243f) delta += 0x6487e;
      }
      G<int>(word) = G<int>(word) + (delta >> 1);
    }
  }
  G<int>(0x060460ec) = G<int>(0x060460ec) + G<int>(G<uint>(0x060461c0));
  G<int>(0x060460f4) = G<int>(0x060460f4) + G<int>(G<uint>(0x060461c0) + 8);
  G<int>(0x06046100) = G<int>(0x06046100) + 0x1da12;
  f_0602fbb0(G<int>(0x060461b0));
}
void f_06030956() { pit_car(false); }

// 0x06030988: one step of the intro scene's camera (reached from 0x06030a24 and as a task routine): 0x06030956, the
// start sound 0x59 at step 0, then the record 0x06046198 counts up until it reaches its limit (0x14c in mode 1, else
// 0x10e), after which the step counter and the block's three words are cleared and the phase 0x06046168 advances
// instead; then 0x06030780, and the fourth animated value 0x0604617d is cleared when 0x0604616e reaches 0x5f
void f_06030988()
{
  const int mode = G<int>(0x060461b0);
  const int limit = mode == 1 ? 0x14c : 0x10e;
  pit_car(G<int>(0x06046198) < limit);
  if (rate::full() && G<int>(0x06046184) == 0) {
    f_060254fe(0x59);
  }
  uint counter = 0x06046198;
  if (G<int>(0x06046198) >= limit) {
    G<int>(0x0604619c) = 0;
    G<int>(0x06046100) = 0;
    G<int>(0x060460fc) = 0;
    G<int>(0x060460f8) = 0;
    counter = 0x06046168;
  }
  if (rate::last_field()) G<int>(counter) = G<int>(counter) + 1;
  f_06030780();
  if (rate::last_field() && G<short>(0x0604616e) == 0x5f) {
    G<byte>(0x0604617d) = 0;
  }
}

// 0x06030a24: start the intro scene's camera: the flags 0x06006778 = 1, 0x06046184 / 0x06046168 / 0x06046190 = 0,
// the toggle 0x06046194, the curve table 0x060461b4 from the course byte 0x060464d0 (16 bytes an entry; the byte
// less 9 from 9 on), the animated values at 0x0604616c (the last four shorts random 0-15, steps cleared), the record
// 0x06046198 (0xfe in mode 1, else 0xc0), four child tasks (0x06027788, slots 2-5, routine 0x06031058, value from
// the table at 0x06041510), sounds 0x15/0x7f for the first cars, the pointer 0x0604614c, then 0x06030988
void f_06030a24()
{
  G<int>(0x06006778) = 1;
  G<int>(0x06046184) = 0;
  G<int>(0x06046168) = 0;
  G<int>(0x06046190) = 0;
  G<uint>(0x06046194) = (G<uint>(0x06046194) + 1) & 1;
  const uint course = G<byte>(0x060464d0);
  const uint curve = course < 9 ? course : course - 9;
  G<uint>(0x060461b4) = 0x0603e318 + curve * 16;
  G<int>(0x060461a4) = 0;
  G<int>(0x060461a0) = 0;
  f_0602fb6c();
  G<short>(0x0604616c) = 0x35;
  G<sbyte>(0x0604617c) = 0;
  G<short>(0x0604616e) = 0x1e;
  G<sbyte>(0x0604617d) = 0;
  uint value = 0x06046170;
  uint step = 0x0604617e;
  do {
    const int random = (int)f_06019638();
    G<short>(value) = (short)((random >> 1 & 0x1f) >> 1);
    G<sbyte>(step) = 0;
    value += 2;
    step += 1;
  } while (value < 0x06046178);
  G<int>(0x06046198) = G<int>(0x060461b0) == 1 ? 0xfe : 0xc0;
  for (int slot = 2; slot < 6; ++slot) {
    const int task = f_06027788();
    if (task != 0) {
      G<int>(task + 0x3c) = slot;
      G<uint>(task + 0x50) = G<uint>(G<uint>(0x06041510 + G<byte>(0x060464d0) * 4));
      G<uint>(task + 8) = 0x06031058;
    }
  }
  const int car = G<int>(0x060461ac);
  if ((0 < car && car < 4) || car == 6) {
    f_060254ba(0x14, 0x15);
    f_060254ba(0x1e, 0x7f);
    f_060254ba(0x1f, 0x7f);
  }
  G<int>(0x0604614c) = 0x06063000 + G<int>(0x06063004);
  G<int>(0x060460e8) = 1;
  G<int>(0x06046168) = G<int>(0x06046168) + 1;
  f_06030988();
}

// 0x06030baa: one step of the scene by its step counter (0x0604619c): the first 5 steps, the next 2, steps 7-26, 27-31,
// 32-39, 40-59, 60-64, 67-71 move the two speeds (0x060461a0, 0x060461a4) and start sound 0x5c at steps 0, 7 and 40;
// 0x06030956 first, then the block (0x060460f0, 0x0604610c) moves by the speeds, the counter advances and
// 0x06030780 runs; when 0x0604616e reaches 0xb9 the counter restarts and the phase 0x06046168 advances
void f_06030baa()
{
  f_06030956();
  const int step = G<int>(0x0604619c);
  const bool full = rate::full();  // (60 Hz: the lift and the tilt move half a step a pass; sounds and counts per tick)
  if (step < 5) {
    if (full && step == 0) {
      f_060254fe(0x5c);
    }
    G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(0x28f);
  }
  else if (step < 7 || 0x1a < step) {
    if (step < 0x20) {
      G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(0x1c9);
      G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(-0x83);
    }
    else if (step < 0x28 || 0x3b < step) {
      if (step < 0x41) {
        G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(-0x2ae);
        G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(-0x83);
      }
      else if (0x42 < step && step < 0x48) {
        G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(0x1c9);
        G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(0x106);
      }
    }
    else {
      if (full && step == 0x28) {
        f_060254fe(0x5c);
      }
      G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(400);
      G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(0x1eb);
    }
  }
  else {
    if (full && step == 7) {
      f_060254fe(0x5c);
    }
    G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(-0x1c9);
    G<int>(0x060461a0) = G<int>(0x060461a0) + rate::half(0x20c);
  }
  G<int>(0x060460f0) = G<int>(0x060460f0) + G<int>(0x060461a0);
  G<int>(0x0604610c) = G<int>(0x0604610c) + G<int>(0x060461a4);
  if (rate::last_field()) G<int>(0x0604619c) = G<int>(0x0604619c) + 1;
  f_06030780();
  if (rate::last_field() && G<short>(0x0604616e) == 0xb9) {
    G<int>(0x0604619c) = 0;
    G<int>(0x06046168) = G<int>(0x06046168) + 1;
  }
}

// 0x06030cec: one step of the scene by its step counter (0x0604619c): the first 5 steps, the next 5, the next 2
// and then the end step move the two speeds (0x060461a0, 0x060461a4) and pick the record (0x06046198), starting
// sound 0x5d at steps 0 and 5; the end step waits for the sound status and starts sounds 0x5f and 0x51; then
// 0x06030956, advance the block (0x060460f0, 0x0604610c) and run 0x06030780
void f_06030cec()
{
  const int step = G<int>(0x0604619c);
  const bool full = rate::full();  // (60 Hz: as 0x06030baa)
  if (step < 5) {
    if (full && step == 0) {
      f_060254fe(0x5d);
    }
    G<int>(0x060461a4) = G<int>(0x060461a4) - rate::half(0x477);
    G<int>(0x060461a0) = G<int>(0x060461a0) - rate::half(0x7ae);
    if (G<int>(0x060461b0) != 1) {
      G<uint>(0x06046198) = 300;
    }
  } else if (step < 10) {
    if (full && step == 5) {
      f_060254fe(0x5d);
    }
    G<int>(0x060461a4) = G<int>(0x060461a4) + rate::half(0x477);
    G<int>(0x060461a0) = G<int>(0x060461a0) - rate::half(0x7ae);
    if (G<int>(0x060461b0) != 1) {
      G<uint>(0x06046198) = 0x133;
    }
  } else if (step < 0xc) {
    G<int>(0x060461a4) = 0;
    G<int>(0x060461a0) = G<int>(0x060461a0) - rate::half(0x51e);
    if (G<int>(0x060461b0) != 1) {
      G<uint>(0x06046198) = 0x13b;
    }
  } else {
    if (full) {
      while (f_06025418() != 1) {
      }
      f_060254fe(0x5f);
      f_060254fe(0x51);
    }
    if (rate::last_field()) G<int>(0x06046168) = G<int>(0x06046168) + 1;
  }
  if (rate::last_field()) G<int>(0x0604619c) = G<int>(0x0604619c) + 1;
  f_06030956();
  G<int>(0x060460f0) = G<int>(0x060460f0) + G<int>(0x060461a0);
  G<int>(0x0604610c) = G<int>(0x0604610c) + G<int>(0x060461a4);
  f_06030780();
}

// 0x06030df6: 0x06030956, then count the record (0x06046198) up to 400, after which start sound parameter 0x1e = 0
// and end the scene (0x06046168 = 0, 0x060460e8 = 0); then 0x06030780
void f_06030df6()
{
  pit_car(G<int>(0x06046198) < 400);
  if (!rate::last_field()) {
  } else if (G<int>(0x06046198) < 400) {
    G<int>(0x06046198) = G<int>(0x06046198) + 1;
  } else {
    f_060254ba(0x1e, 0);
    G<uint>(0x06046168) = 0;
    G<uint>(0x060460e8) = 0;
  }
  f_06030780();
}

// 0x06030e48: draw the object of a slot (param_1): the model of its table entry, placed between two halfword
// vectors (slot +0x58, +0x5c, in 8.8 fixed point): their mean and difference, then the second draw call; then
// count down the slot's timer (+0x48) and clear its handler (+8) when it ends or when 0x060460e8 is 0
void f_06030e48(int param_1)
{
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
    CodeRef{G<uint>(0x060d00e0)}(0x0603f170);
  } else {
    CodeRef{G<uint>(0x060d00e0)}(0x0603f17c);
  }
  CodeRef{G<uint>(0x060d0198)}(7);
  CodeRef{G<uint>(0x060d0100)}(G<int>(0x060cd830), G<int>(0x060cd834), G<int>(0x060cd838));
  CodeRef{G<uint>(0x060d00f0)}(0x0001921f);
  CodeRef{G<uint>(0x060d00e4)}(0x0000b333, 0x00010000, 0x00010000);  // r5 = r6
  const uint draw = G<int>(0x06006b80) == 0 ? G<uint>(0x060d0064) : G<uint>(0x060d006c);
  CodeRef{draw}(G<uint>(param_1 + 0x50), 0x200);
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d00cc)}();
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

}  // namespace spe::game
