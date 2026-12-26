// Ported from the decompiled main program (docs/porting.md): functions at 0x0601E000-0x0601EFFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601e120: reset the race-end state (for mode 2 look up the course data pointer from the four indices of 0x0602848a),
// clear the score state and set the next handler (0x0601e264)
void f_0601e120()
{
  SatStack frame;
  Ptr<int> idx = frame.alloc<int>(4);  // the four values 0x0602848a returns
  G<byte>(0x06006be9) = 0;
  G<int>(0x06006bf4) = -1;
  G<int>(0x06046040) = 0;
  if (G<char>(0x06004e39) == 2) {
    f_0602848a(idx, P<int>(idx.addr + 4), P<undefined4>(idx.addr + 8), P<undefined4>(idx.addr + 12));
    G<uint>(0x06006c0c) = G<uint>(0x06002478 + (int)(short)(idx[0] * 0xf0) + (int)(idx[1] * 0x30 & 0xff) +
                                  (int)(char)(idx[2] * 0x18) + (int)(char)(idx[3] * 0xc));
  }
  G<int>(0x060066ac) = 0;
  G<int>(0x06006698) = 0;
  G<int>(0x0600668c) = 0;
  G<int>(0x06006688) = 0;
  G<int>(0x06006690) = 0x7fff0000;
  G<int>(0x06006bbc) = 0;
  G<int>(0x06006bb8) = 0;
  if (G<char>(0x06004e39) == 2) {
    G<int>(0x060066c0) = 0;
    G<int>(0x060066bc) = 0;
    if ((G<char>(0x06004e62) != 0) && (-1 < G<int>(0x0600624c))) {
      G<int>(0x06006bc8) = G<int>(0x06006bc8) + 1;
    }
  }
  f_06025cc2(G<int>(0x06006bc8));
  f_06025864();
  f_06022f70(G<uint>(G<uint>(0x060425b8)), 0x20);  // the course: *(*0x060425B8) (the jsr's delay slot loads twice)
  G<int>(0x06006658) = 0;
  G<int>(0x06006648) = 0x1e;
  G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601e264);
}

// 0x0601e264: handler of the score sequence's set-up (phase at 0x06006658): 0 loads the score screens, 1 waits for the
// table entry to be ready, 2 picks the sound, 3 counts the delay at 0x0600664c down (each count one action), 4 waits for
// the menu result at 0x06006590 and goes to handler 0x0601e560. The value the decompiler returns is left-over r0
void f_0601e264()
{
  int phase = G<int>(0x06006658);
  if (!rate::full() && phase < 3) return;
  if (phase == 0) {
    G<int>(0x06006648) = 0;
    G<undefined4>(0x06006780) = 2;
    G<undefined4>(0x0600677c) = 2;
    f_0601c786();
    if (G<char>(0x06004e39) == '\x02') {
      f_060224aa(1, 0);
      if (G<char>(0x06004e62) != '\0') {
        f_060224aa(1, 2);
      }
    }
    else {
      f_06026438();
      f_060224aa(1, 0);
      f_06022792(1);
    }
    f_06022a84();
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 1) {
    G<undefined1>(0x0600672a) = 7;
    int ready;
    do {
      ready = f_06025610(int(extras::race_music(G<uint>(G<int>(0x060066ac) * 4 + G<int>(0x060425bc)))));
    } while (ready != 1);
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 2) {
    G<undefined4>(0x06006780) = 2;
    G<undefined4>(0x0600677c) = 2;
    G<undefined4>(0x06006bc0) = f_06024c18();
    G<int>(0x0600664c) = 0x1e;
    f_06023c28(0, G<int>(0x06006bc0));
    if (((G<uint>(0x06006b58) & 0xff) == 2) || (10 < G<int>(0x06006228))) {
      CodeRef{G<uint>(0x06071000)}();
      G<undefined4>(0x06006788) = 10;
    }
    if (G<char>(0x06004e39) == '\a') {
      f_06022c56(extras::race_music_start(extras::rally_song() ? 0x7f : 0x7c));
    }
    else {
      f_06022c56(extras::race_music_start(G<uint>(G<int>(0x0600622c) * 4 + G<int>(0x060425bc))));
    }
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
  }
  else if (phase == 3) {
    f_06024eae();
    if (!rate::full()) return;
    int count = G<int>(0x0600664c);
    G<int>(0x0600664c) = count - 1;
    if (count == 0) {
      G<int>(0x06006648) = 1;
      f_06021e2c(0);
      G<int>(0x06006658) = G<int>(0x06006658) + 1;
    }
    else if (count == 2) {
      f_0602ec7e();
      G<undefined4>(0x0600678c) = 1;
    }
    else if (count == 3) {
      f_06037bdc(0);
    }
    else if (count == 4) {
      f_0603af04(0xff00, 4);
    }
  }
  else if (phase == 4) {
    if (rate::full() && G<int>(0x06006648) == 1) {
      G<int>(0x06006648) = 0;
      f_0602a49a(1);
      G<undefined4>(0x06042630) = 1;
    }
    f_06024eae();
    if (!rate::full()) return;
    G<undefined1>(0x0600672a) = 8;
    if ((G<int>(0x06006590) == 2) && ((G<int>(0x06006948) == 0 || (G<char>(0x06006752) == '\b')))) {
      f_0601b28e(Ptr<int>(G<uint>(0x06006848)));
      if ((G<char>(0x06004e39) != '\x04') && (G<char>(0x06004e39) != '\x06')) {
        f_0601b28e(Ptr<int>(G<uint>(0x06006848) + 0xf8));
      }
      G<undefined4>(0x06006780) = 0;
      G<undefined4>(0x0600677c) = 0;
      G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601e560);
      f_06022b1a();
    }
    f_06025864();
    f_0602ed06(0);
  }
}

// 0x0601e560: handler: advance the score countdown (outside mode 2), then go to 0x0601ed00 when it is done or to
// 0x0601e73c when the step finished
void f_0601e560()
{
  if (G<char>(0x06004e39) != 2) {
    if (rate::full()) f_06022b1a();
    G<int>(0x060066bc) = G<int>(0x06046cf0 + G<byte>(G<int>(0x06046c8c) + 0x50) * 4);
    if (rate::full() && 0 < G<int>(0x06006698)) {
      G<int>(0x06006698) = G<int>(0x06006698) - 1;
    }
  }
  if (rate::full()) f_06037a70(0);
  if (G<int>(0x06006698) < 1) {
    G<int>(0x06006658) = 0;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601ed00);
  } else if (f_06025d1e(0) != 0) {
    G<int>(0x06006688) = G<int>(0x06006688) + G<int>(0x06006674 + G<int>(0x060066ac) * 4);
    G<int>(0x06006658) = 0;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601e73c);
  }
  if (rate::full()) f_0602ed06(0);
}

// 0x0601e5f2: when 0x06006b58 is 1, build a record in a 100-byte buffer from the entry at 0x06006848 and write it to
// the save file at 0x002d2000
void f_0601e5f2()
{
  SatStack frame;
  Ptr<byte> buf = frame.alloc<byte>(100);
  uint arg = G<uint>(0x0600622c);
  if (G<int>(0x06006b58) == 1) {
    Ptr<undefined> rec = f_06038666(G<byte>(G<int>(0x06006848) + 7));
    f_06038a52(G<byte>(G<int>(0x06006848) + 7), (int)buf.addr);
    f_0602806c(0x002d2000, arg, G<uint>(0x06006688), G<byte>(rec.addr + 0x29), buf.addr);
  }
}

// 0x0601e694: look up the two save files (0x002e8a00 and 0x002d2000) in backup memory; when the first has a slot and
// either the slot's flag at 0x06006b94 is clear or the second is older, copy one onto the other (0x0602802c), unpack
// it (0x06028fea), apply it to the slot (0x06029284; on success the 20-byte flag table is cleared) and flag the slot
void f_0601e694()
{
  SatStack frame;
  Ptr<int> local = frame.alloc<int>(31);  // the SH-2 frame: [0] slot, [1]/[2] dates, [3], [4..6], [7..30] work
  f_0602808c(0x002e8a00, P<undefined4>(local.addr), P<undefined4>(local.addr + 8), P<undefined4>(local.addr + 12),
             local.addr + 28);
  f_0602808c(0x002d2000, P<undefined4>(local.addr), P<undefined4>(local.addr + 4), P<undefined4>(local.addr + 12),
             local.addr + 28);
  int slot = local[0];
  if (slot < 0) {
    return;
  }
  if (G<int>(0x06006b94 + slot * 4) != 0 && !(local[1] < local[2])) {
    return;
  }
  f_0602802c(0x002e8a00, 0x002d2000, 0x002e8ae4);
  f_06028fea(0x0606e000, 0x0607e000, (int)(local.addr + 16));
  if (f_06029284(P<undefined2>(0x002e8a00), local[0]) != 0) {
    f_0601932c(P<undefined1>(0x06006b94), 0, 0x14);
  }
  G<int>(0x06006b94 + local[0] * 4) = 1;
}

// 0x0601e73c: handler: stage 0 starts the score display, 1 waits out the timer and leaves, 2/3 the save prompt; exits
// through the routine at 0x06006018
void f_0601e73c()
{
  G<int>(0x06042630) = 0;
  f_0601c808();
  if (G<int>(0x06006658) == 0) {
    G<int>(0x0600677c) = 1;
    f_0601cd2c(0, G<int>(0x06006674 + G<int>(0x060066ac) * 4), G<uint>(0x0600622c));
    G<int>(0x06006bb8) = 1;
    f_06023078(0);
    G<int>(0x06006690) = G<int>(0x06006688);
    G<int>(0x06006648) = 0x5a;
  } else if (G<int>(0x06006658) == 1) {
    f_0602e17e(0);
    int timer = G<int>(0x06006648) - 1;
    bool expired = G<int>(0x06006648) < 0;
    G<int>(0x06006648) = timer;
    if (expired) {
      f_06023c9a(0, 0, 1);
      if (G<char>(0x06004e39) == 7 && G<int>(0x060066bc) == 0 && G<char>(0x06004e17) < 2) {
        G<char>(0x06004e17) = 2;
        G<int>(0x06006658) = 2;
        CodeRef{G<uint>(0x06006018)}(0);
        return;
      }
      if (G<char>(0x06004e39) == 2 && G<char>(0x06004e61) == 0) {
        f_0601e5f2();
        if (G<char>(0x06004e62) != 0) {
          f_0601ca44();
        }
      }
      G<int>(0x06006780) = 4;
      G<int>(0x0600677c) = 4;
      G<int>(0x06006204) = G<int>(0x06006204) + 1;
    }
  } else {
    if (G<int>(0x06006658) == 2) {
      f_06028ef0();
      G<int>(0x06006658) = 3;
      f_060254fe(0x7e);
      f_0602a1c0(0x13c);
      return;
    }
    if (G<int>(0x06006658) == 3 && f_0602a292() == 0 && (G<ushort>(0x06006614) & 0xe00) != 0) {
      G<int>(0x06006204) = G<int>(0x06006204) + 1;
      CodeRef{G<uint>(0x06006018)}(0);
      return;
    }
  }
}

// 0x0601e908: set up the second score sequence: clear the score state, start the timer and go to handler 0x0601e960
void f_0601e908()
{
  G<int>(0x06006bb8) = 0;
  G<int>(0x060066ac) = 0;
  G<int>(0x06006698) = 0;
  G<int>(0x06006688) = 0;
  G<int>(0x06006690) = 0x7fff0000;
  G<int>(0x060066bc) = G<int>(0x06006bc8) - 1;
  f_06025cc2(G<int>(0x06006bc8));
  f_06025864();
  f_06022f70(G<uint>(G<uint>(0x060425b8)), 0x20);  // the course: *(*0x060425B8) (the jsr's delay slot loads twice)
  G<int>(0x06006648) = 0x1e;
  G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601e960);
  f_06032ca4(G<int>(0x06006228));
}

// 0x0601e960: handler: when the timer runs out, shut the display down (calling the hook whose address is at 0x06071000
// in mode 2 or past stage 10) and go to handler 0x0601ea18
void f_0601e960()
{
  if (G<int>(0x06006648) == 0) {
    G<int>(0x0600677c) = 4;
    f_0601c786();
    f_06026438();
    f_060224aa(0, 0);
    f_06022792(0);
    if ((G<uint>(0x06006b58) & 0xff) == 2 || 10 < G<int>(0x06006228)) {
      CodeRef{G<uint>(0x06071000)}();
    }
    G<int>(0x06006658) = 0;
    G<int>(0x06006648) = 0x1e;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601ea18);
  } else {
    G<int>(0x06006648) = G<int>(0x06006648) - 1;
  }
}

// 0x0601ea18: handler: stage 0 counts the timer down and starts the fade (playing sound 0x22 until the table entry is
// ready); later stages wait for the menu result at 0x06006590 and go to handler 0x0601eb60
void f_0601ea18()
{
  if (G<int>(0x06006658) == 0) {
    if (G<int>(0x06006648) != 0) {
      G<int>(0x06006648) = G<int>(0x06006648) - 1;
    }
    if (G<int>(0x06006648) == 2) {
      f_060254fe(0x22);
      int ready;
      do {
        ready = f_06025610(int(extras::race_music(G<uint>(0x0603d6c8 + G<char>(0x06004e67) * 4))));
      } while (ready != 1);
      G<int>(0x0600677c) = 3;
      f_06037bdc(0);
      f_0602ec7e();
      f_06023c9a(0, 1, 0);
      return;
    }
    if (G<int>(0x06006648) == 0) {
      f_06023c9a(0, 1, 1);
      f_06021e2c(0);
      G<int>(0x06006658) = 1;
    }
  } else {
    f_0602ed06(0);
    G<byte>(0x0600672a) = 8;
    if (G<int>(0x06006590) != 0 && (G<int>(0x06006948) == 0 || G<char>(0x06006752) == 8)) {
      G<int>(0x06042630) = 1;
      f_06037a70(0);
      if (G<int>(0x06006590) == 2) {
        G<int>(0x0600677c) = 0;
        f_06022a84();
        f_060254fe(int(extras::race_music_start(G<uint>(0x0603d6c8 + G<char>(0x06004e67) * 4))));
        G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601eb60);
      }
    }
  }
}

// 0x0601eb60: handler: like 0x0601e560 for the second sequence, then (when 0x06006660 is 0) update and maybe call
// 0x060320e4
void f_0601eb60()
{
  if (rate::full()) f_06022b1a();
  G<int>(0x060066bc) = G<int>(0x06046cf0 + G<byte>(G<int>(0x06046c8c) + 0x50) * 4);
  if (rate::full()) f_06037a70(0);
  if (rate::full() && 0 < G<int>(0x06006698)) {
    G<int>(0x06006698) = G<int>(0x06006698) - 1;
  }
  if (G<int>(0x06006698) < 1) {
    G<int>(0x06006658) = 0;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601ed00);
  } else if (f_06025d1e(0) != 0) {
    G<int>(0x06006688) = G<int>(0x06006688) + G<int>(0x06006674 + G<int>(0x060066ac) * 4);
    G<int>(0x06006658) = 0;
    G<Ptr<undefined>>(0x06006150) = Ptr<code>(0x0601ec08);
  }
  if (rate::full() && G<int>(0x06006660) == 0) {
    f_0602ed06(0);
    if (G<int>(0x060066a0) < G<int>(0x060066a8) - 1) {
      f_060320e4();
    }
  }
}

// 0x0601ec08: handler: show the score step (stage 0), then wait out the timer and leave (stage 1)
void f_0601ec08()
{
  G<int>(0x06042630) = 0;
  f_0601c808();
  if (G<int>(0x06006658) == 0) {
    f_0601cd2c(0, G<int>(0x06006674 + G<int>(0x060066ac) * 4), G<uint>(0x0600622c));
    G<byte>(0x0600672a) = 0xb;
    G<int>(0x06006690) = G<int>(0x06006688);
    G<int>(0x06006bb8) = 1;
    f_06023078(0);
    G<int>(0x06006648) = 0x5a;
  } else if (G<int>(0x06006658) == 1) {
    f_0602e17e(0);
    int timer = G<int>(0x06006648) - 1;
    bool expired = G<int>(0x06006648) < 0;
    G<int>(0x06006648) = timer;
    if (expired) {
      f_06023c9a(0, 0, 1);
      if (G<char>(0x06004e39) == 3 && G<char>(0x06004e16) < 2) {
        G<char>(0x06004e16) = 2;
      }
      G<int>(0x0600677c) = 4;
      G<int>(0x06006204) = G<int>(0x06006204) + 1;
    }
  }
}

// 0x0601ed00: handler: end of the score sequence: wait out the timer, then leave
void f_0601ed00()
{
  G<int>(0x06042630) = 0;
  f_0601c808();
  if (G<int>(0x06006658) == 0) {
    f_0601cdfc(0);
    G<byte>(0x0600672a) = 0xb;
  }
  f_0602dce4();
  int timer = G<int>(0x06006648) - 1;
  bool expired = G<int>(0x06006648) < 0;
  G<int>(0x06006648) = timer;
  if (expired) {
    f_06023c9a(0, 0, 1);
    G<int>(0x0600677c) = 4;
    G<int>(0x06006204) = G<int>(0x06006204) + 1;
  }
}

// 0x0601ed54: in mode 8 past stage 10, turn the pad bits at 0x06006614 into a command at 0x06006788 (0x70: 10,
// 0x700: 1, 0x1000: 7, 0x2000: call 0x0602371c, 0x4000: 9, 0x8000: 8); no result is used
void f_0601ed54()
{
  if (G<byte>(0x06004e39) != 8 || G<int>(0x06006228) < 0xb) {
    return;
  }
  uint pad = G<ushort>(0x06006614);
  if (pad & 0x70) {
    G<int>(0x06006788) = 10;
  } else if (pad & 0x700) {
    G<int>(0x06006788) = 1;
  } else if (pad & 0x1000) {
    G<int>(0x06006788) = 7;
  } else if (pad & 0x2000) {
    f_0602371c(0);
  } else if (pad & 0x4000) {
    G<int>(0x06006788) = 9;
  } else if (pad & 0x8000) {
    G<int>(0x06006788) = 8;
  }
}

// 0x0601ee14: set up a sequence's entry state (flags cleared, timer 0x1e) and set the handler at 0x06006154
void f_0601ee14()
{
  G<byte>(0x06006b01) = 0;
  G<int>(0x06006bb8) = 0;
  G<int>(0x060066ac) = 0;
  G<int>(0x06006688) = 0;
  G<int>(0x060066bc) = (int)G<char>(0x06006222);
  G<int>(0x06006698) = 1;
  f_06025cc2(2);
  f_06022f70(G<uint>(G<uint>(0x060425b8)), 0x20);  // the course: *(*0x060425B8) (the jsr's delay slot loads twice)
  G<int>(0x06006648) = 0x1e;
  G<Ptr<undefined1>>(0x06006154) = Ptr<code>(0x0601ee8a);
}

// 0x0601ee5e: set up a sequence's entry state (flags cleared, timer 0x1e) and set the handler at 0x06006158
void f_0601ee5e()
{
  G<undefined4>(0x06006bbc) = 0;
  G<undefined4>(0x060066ac) = 0;
  G<undefined4>(0x0600668c) = 0;
  G<int>(0x060066c0) = (int)G<char>(0x06006246);
  G<undefined4>(0x06006698) = 1;
  G<undefined4>(0x06006648) = 0x1e;
  G<uint>(0x06006158) = 0x0601ef6e;
}

// 0x0601ee8a: a player slot's first race-state step (VS RACE reaches it for both slots; ported by hand against the
// disassembly, every table a word per slot): the slot's race phase 0x0600677C becomes 4 (the grid), 0x06026438 and
// 0x060224AA(0, slot) run; with the mode byte 0x06004E39 at 8 the record at *0x06006848 keeps its byte +4 in +0xB
// while it is under 11, else from 11 entries (0x06006228) on LIVE.BIN is loaded at 0x06071000 and its entry run;
// then 0x06037BDC(slot), the stage 0x06006658 and the word +0xC of the 16-byte slot record 0x06006584 cleared, the
// countdown 0x06006648 = 30 and the slot's handler 0x06006154 = 0x0601F00C.
void f_0601ee8a(int param_1)
{
  G<int>(0x0600677c + param_1 * 4) = 4;
  f_06026438();
  f_060224aa(0, param_1);
  if (G<char>(0x06004e39) == 8) {
    const uint rec = G<uint>(0x06006848);
    if (G<byte>(rec + 4) < 0xb) {
      G<byte>(rec + 0xb) = G<byte>(rec + 4);
    }
    else if (10 < G<int>(0x06006228)) {
      f_060200c0(0x0603d7b8, 0x06071000);  // "LIVE.BIN"
      CodeRef{G<uint>(0x06071000)}();
    }
  }
  f_06037bdc(param_1);
  G<int>(0x06006658 + param_1 * 4) = 0;
  G<int>(0x06006648 + param_1 * 4) = 0x1e;
  G<int>(0x06006590 + param_1 * 16) = 0;
  G<uint>(0x06006154 + param_1 * 4) = 0x0601f00c;
}

// 0x0601ef6e: the second player slot's first race-state step (installed by 0x0601EE5E; no Ghidra function, ported by
// hand from the disassembly): the slot's race phase 0x0600677C becomes 4, 0x060224AA(0, slot) and 0x06022A84 run,
// 0x06037BDC(slot) unless the mode byte 0x06004E39 is 8, then the stage 0x06006658 and the word +0xC of the 16-byte
// slot record 0x06006584 cleared, the countdown 0x06006648 = 30 and the slot's handler 0x06006154 = 0x0601F1C2.
void f_0601ef6e(int param_1)
{
  G<int>(0x0600677c + param_1 * 4) = 4;
  f_060224aa(0, param_1);
  f_06022a84();
  if (G<char>(0x06004e39) != 8) {
    f_06037bdc(param_1);
  }
  G<int>(0x06006658 + param_1 * 4) = 0;
  G<int>(0x06006648 + param_1 * 4) = 0x1e;
  G<int>(0x06006590 + param_1 * 16) = 0;
  G<uint>(0x06006154 + param_1 * 4) = 0x0601f1c2;
}

}  // namespace spe::game
