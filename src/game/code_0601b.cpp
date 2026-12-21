// Ported from the decompiled main program (docs/porting.md): functions at 0x0601b000-0x0601bfff, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

// 0x0601b0c4: run 0x06028fea (0x0606e000 -> 0x0607e000, 16-byte work area), then 0x06029684 when 0x060291ec accepts 0x06002400
// (the caller ignores the result; r0 is 0 when 0x060291ec returned 0)
undefined4 f_0601b0c4()
{
  SatStack frame;
  Ptr<undefined4> work = frame.alloc<undefined4>(3);
  f_06028fea(0x0606e000, 0x0607e000, (int)work.addr);
  if (f_060291ec(0x06002400) != 0) {
    f_06029684();
  }
  return 0;
}

// 0x0601b0f0: state machine on 0x06006658 (wait for 0x06025610(0x31), 15-field delay, 30-field delay, then wait for a
// 0x06084004 job to report 2) that ends by arming the next scene (0x06006724 = 1); r0 is a scratch offset at each rts
int f_0601b0f0()
{
  int ret;
  int state = G<int>(0x06006658);
  if (state == 0) {
    int ready;
    do {
      ready = f_06025610(0x31);
    } while (ready != 1);
    f_060254fe(0x31);
    f_0602a49a(1);
    G<int>(0x06006658) = G<int>(0x06006658) + 1;
    G<int>(0x06006648) = 0xf;
    ret = 0x448;
  } else if (state == 1) {
    G<int>(0x06006648) = G<int>(0x06006648) - 1;
    ret = 0x448;
    if (G<int>(0x06006648) < 1) {
      G<int>(0x06006658) = 2;
      ret = 0x458;
    }
  } else if (state == 2) {
    G<int>(0x06006648) = 0x1e;
    G<int>(0x06006658) = 3;
    ret = 0x458;
  } else {
    ret = state;
    if (state == 3) {
      f_06026760();
      CodeRef{G<uint>(0x06084004)}(0x10000);
      ret = (int)G<short>(G<uint>(0x06084008));
      if (ret == 2) {
        int wait = G<int>(0x06006648);
        ret = 0x448;
        G<int>(0x06006648) = wait - 1;
        if (wait < 1) {
          G<undefined4>(0x0600684c) = 0;
          char mode = G<char>(0x06004e39);
          if (mode == 2 || mode == 1 || mode == 8) {
            G<undefined4>(0x06006200) = 1;
          } else {
            G<undefined4>(0x06006200) = 0;
          }
          G<undefined4>(0x06006204) = 0;
          f_0602a49a(0);
          f_060256ba();
          G<undefined4>(0x06006724) = 1;
          ret = 0x524;
        }
      }
    }
  }
  return ret;
}

// 0x0601b218 (from the disassembly; no Ghidra function): scene 1, the game: 0x06006778 = 1, then a jump through its
// step table 0x06040900 by the step word 0x06006204 (D0002).
void f_0601b218()
{
  G<int>(0x06006778) = 1;
  call(G<uint>(0x06040900 + uint(G<int>(0x06006204)) * 4));
}

// 0x0601b25c: 1 when the key 0x06018d60(5, param_1) is among the 0x06042794 bytes at 0x0604279c, else 0
undefined4 f_0601b25c(undefined4 param_1)
{
  int key = f_06018d60(5, param_1);
  Ptr<char> p = P<char>(0x0604279c);
  for (int i = 0; i < G<int>(0x06042794); i = i + 1, p = p + 1) {
    if (*p == key) {
      return 1;
    }
  }
  return 0;
}

// 0x0601b28e: copy the word at *param_1 to param_1[4] and the word 8 bytes after it to param_1[6]
void f_0601b28e(Ptr<int> param_1)
{
  int src = param_1[0].get();
  param_1[4] = G<int>(src);
  param_1[6] = G<int>(src + 8);
}

// 0x0601b29c: draw object param_1 of the table at 0x06046c8c with the hook calls; mark it in 0x060418d4 when the
// result of 0x06018c22 on 0x060cd824/0x060cd830 has the sign selected by 0x06006b84
void f_0601b29c(int param_1)
{
  int obj = G<int>(0x06046c8c + param_1 * 4);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(obj + 0x1c));
  CodeRef{G<uint>(0x060d018c)}(4, 0x0603d6fc);
  int diff = (int)f_06018c22(P<uint>(0x060cd824), P<uint>(0x060cd830));
  int flag = G<int>(0x06006b84);
  if (rate::full() && ((flag == 0 && diff < 0) || (flag != 0 && diff > 0))) {  // (the mark: UPDATE)
    G<int>(0x060418d4 + param_1 * 4) = 1;
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

// The other cars of 0x0601b524's views: count them (from first) and draw those 0x0601b25c accepts; past two drawn,
// 0x06006778 is cleared
static void draw_other_cars_0601b524(uint count)
{
  for (int i = 1; i < G<int>(0x06006b5c); i = i + 1) {
    count = count + 1;
    int car = P<int>(0x06046cac)[i];
    if ((G<uint>(car + 0x54) & 0x80808080) != 0x80808080) {
      if (2 < (int)count) {
        G<int>(0x06006778) = 0;
      }
      if (f_0601b25c((int)G<short>(P<int>(0x06046cac)[i] + 0x58)) == 1) {
        f_06037570(P<int>(0x06046cac)[i]);
      }
    }
  }
}

// (60 Hz: the odd pass between the car's entry into the pit lane (0x060320A8, which ends the race's view) and the pit
// scene's first tick, the next even pass: the race is drawn once more, as the 30 Hz picture stays on for both fields)
static bool pit_starting()
{
  if (rate::full() || G<int>(0x06006660) != 1 || G<int>(0x06046168) != 0) {
    return false;
  }
  for (uint node = G<uint>(0x060427f4); node != 0x06042820; node = G<uint>(node + 20)) {
    if (G<uint>(node + 8) == 0x06032034) {
      return true;
    }
  }
  return false;
}

// 0x0601b302: draw the one-player view as the first view of 0x0601b524 does (without its view set-up hooks), then run
// 0x060198c8 and the tail call 0x060277d8; nothing when the byte at 0x06006bfa is set (r0 holds that byte then)
void f_0601b302()
{
  if (G<char>(0x06006bfa) != 0) {
    return;
  }
  if (G<int>(0x06006bb8) == 0) {
    if ((G<int>(0x0600678c) != 0 || pit_starting()) && G<int>(0x0600684c) != 0) {
      f_06023b5e(0);
      f_06036fcc(0);
      f_06027506((int)G<short>(G<int>(0x06046c8c) + 0x58));
      f_06026b4e((G<uint>(G<int>(0x06046c8c) + 0x54) & 0x8080808) == 0);
      f_06026828(0);
      G<int>(0x06006778) = 1;
      bool own = 1 < G<int>(0x06006788);
      if (own) {
        G<char>(G<int>(G<int>(0x06006848)) + 0x50) = 0;
        f_06037570(G<int>(0x06046c8c));
      }
      draw_other_cars_0601b524((uint)own);
      if (rate::full() && (G<uint>(0x060425d4) & 3) == 0 && G<int>(0x06006b5c) != 0 && G<int>(0x0600677c) != 4 &&
          G<int>(0x0600677c) != 2) {
        f_060221e6();
      }
      f_0601b29c(0);
    }
  }
  else if (G<int>(0x0600678c) == 0 || G<int>(0x0600684c) == 0) {
    if (rate::full()) {  // (the tilt state's set-up: UPDATE)
      f_06023078(0);
      G<int>(0x06006bb8) = 0;
    }
  }
  else {
    f_060230f4(0);
  }
  CodeRef{G<uint>(0x060d0074)}();
  f_060198c8();
  CodeRef{G<uint>(0x060d007c)}();
  f_060277d8();
}

// 0x0601b524: draw the two-player split screen: for each player's view (0x0603d708 / 0x0603d710) the course, its own
// car and the others, the HUD parts; or the view's other state (0x06006bb8 / 0x06006bbc) through 0x06023078 / 0x060230f4
void f_0601b524()
{
  CodeRef{G<uint>(0x060d0030)}(0x0603d708, 0xb0, 0x38);
  CodeRef{G<uint>(0x060d00d0)}();
  if (G<int>(0x06006bb8) == 0) {
    if (G<int>(0x0600678c) != 0 && G<int>(0x0600684c) != 0) {
      f_06023b5e(0);
      f_06036fcc(0);
      f_06027506((int)G<short>(G<int>(0x06046c8c) + 0x58));
      f_06026b4e((G<uint>(G<int>(0x06046c8c) + 0x54) & 0x8080808) == 0);
      f_06026828(0);
      G<int>(0x06006778) = 1;
      bool own = 1 < G<int>(0x06006788);
      if (own) {
        G<char>(G<int>(G<int>(0x06006848)) + 0x50) = 0;
        f_06037570(G<int>(0x06046c8c));
      }
      draw_other_cars_0601b524((uint)own);
      if (rate::full() && (G<uint>(0x060425d4) & 3) == 0 && G<int>(0x06006b5c) != 0 && G<int>(0x0600677c) != 4 &&
          G<int>(0x0600677c) != 2) {
        f_060221e6();
      }
      f_0601b29c(0);
    }
  }
  else if (G<int>(0x0600678c) == 0 || G<int>(0x0600684c) == 0) {
    if (rate::full()) {
      f_06023078(0);
      G<int>(0x06006bb8) = 0;
    }
  }
  else {
    f_060230f4(0);
  }
  CodeRef{G<uint>(0x060d0074)}();
  f_06019986();
  CodeRef{G<uint>(0x060d007c)}();
  f_06027808();
  if (G<int>(0x0600677c) == 0) {
    f_06027344();
  }
  CodeRef{G<uint>(0x060d0030)}(0x0603d710, 0xb0, 0xa8);
  CodeRef{G<uint>(0x060d00d0)}();
  if (G<int>(0x06006bbc) == 0) {
    if (G<int>(0x060067b8) != 0 && G<int>(0x0600684c) != 0) {
      f_06023b5e(1);
      f_06036fcc(1);
      f_06027506((int)G<short>(G<int>(0x06046c90) + 0x58));
      f_06026b4e((G<uint>(G<int>(0x06046c90) + 0x54) & 0x8080808) == 0);
      f_06026828(1);
      G<int>(0x06006778) = 1;
      bool own = 1 < G<int>(0x060067b4);
      if (own) {
        G<char>(G<int>(G<int>(0x06006848) + 0xf8) + 0x50) = 1;
        f_06037570(G<int>(0x06046c90));
      }
      draw_other_cars_0601b524((uint)own);
      if (rate::full() && (G<uint>(0x060425d4) & 3) == 0 && G<int>(0x06006b5c) != 0 && G<int>(0x06006780) == 0) {
        f_060221e6();
      }
      f_0601b29c(1);
    }
  }
  else if (G<int>(0x060067b8) == 0 || G<int>(0x0600684c) == 0) {
    if (rate::full()) {
      f_06023078(1);
      G<int>(0x06006bbc) = 0;
    }
  }
  else {
    f_060230f4(1);
  }
  CodeRef{G<uint>(0x060d0074)}();
  f_060198c8();
  CodeRef{G<uint>(0x060d007c)}();
  f_060277d8();
  if (G<int>(0x06006780) == 0) {
    f_06027344();
  }
}

// Continuous phases sample motion and checkpoint crossings every field. The other scripts own
// discrete events (loads, UI, countdowns) and still run in whole ticks.
static void race_phase(uint handler, int player)
{
  const auto dispatch = [=] {
    if (player < 0) CodeRef{handler}();
    else CodeRef{handler}(player);
  };
  switch (handler) {
    case 0x0601cc78:  // qualifying
    case 0x0601cea2:  // pit cameras
    case 0x0601d26c:  // rolling starts
    case 0x0601e264:
    case 0x0601d504:  // races
    case 0x0601e560:
    case 0x0601eb60:
    case 0x0601f3b8:  // separate player slots
    case 0x0601f47c:
      dispatch();
      break;
    default:
      if (rate::full()) {
        rate::WholeTicks whole;
        dispatch();
      }
  }
}

// 0x0601b920: per-field update of the race: run the hooks (0x060d00d0, 0x06036d5c), the screen's update (by mode and
// two-player flag), then for each of the cars at 0x06006848 (0xf8 bytes each) update it; a car that finished and is not
// yet marked sends the game back to phase 8; the second pass runs the cars past the player count; the third draws them.
// Finally, in a one-player race with every flag clear, tail call 0x06026ed0
void f_0601b920()
{
  int i = 0;

  if (G<int>(0x0600678c) != 0 || pit_starting()) {
    f_06026760();
  }
  CodeRef{G<uint>(0x060d00d0)}();
  f_06036d5c();
  const bool full = rate::full();
  const bool linked_view = G<char>(0x06004e39) == 8;
  const bool split = !linked_view && G<int>(0x06006948) != 0;
  if (split) f_0601b524();
  else f_0601b302();

  // Phase scripts enable contacts on the first field. Solve again from the new poses on the second,
  // even when a phase changed. Never replay a phase's start or finish events.
  if (full) rate::state().contacts = false;
  else if (rate::state().contacts) f_06022b1a();
  if (linked_view || split) {
    race_phase(G<uint>(0x06006154), 0);
    race_phase(G<uint>(0x06006158), 1);
    f_0602a1aa(rate::half(0x7ff));
  } else {
    race_phase(G<uint>(0x06006150), -1);
  }
  if (G<int>(0x0600684c) != 0) {
    for (i = 0; i < G<int>(0x06006b88); i++) {
      f_06027506((int)G<short>(G<uint>(0x06046c8c + i * 4) + 0x58));
      // (60 Hz: in the rolling start (phase 2) the phase handler's path follower moves the car half a step on each
      // pass, so its physics step takes half steps as in the race)
      f_06033948(P<int>(G<int>(0x06006848) + i * 0xf8));
      if (full && G<uint>(0x0600677c + i * 4) == 0 &&
          (G<uint>(G<uint>(G<int>(0x06006848) + i * 0xf8) + 0x54) & 0x80808080) == 0x80808080) {
        rate::WholeTicks whole;
        G<undefined4>(0x06042630) = 0;
        G<undefined4>(0x06006780) = 4;
        G<undefined4>(0x0600677c) = 4;
        f_06023c9a(0, 0, 1);
        f_06023c9a(1, 0, 1);
        G<undefined4>(0x06006658) = 0;
        f_06019768();
        G<undefined4>(0x06006204) = 8;
      }
    }
  }
  if (G<int>(0x0600684c) != 0) {
    // (60 Hz, game/rate.h: the computer cars' step 0x06035580 takes a half step on both passes; the network-linked
    // program 0x06077014 (0x06046DA0 = 1, not converted) a whole tick on the even one. A car whose four wheels all
    // drop out (+0x54) on either step is reported to M2E then, once: the next step skips it)
    const bool linked = G<int>(0x06046da0) == 1;
    for (; i < G<int>(0x0600684c); i++) {
      uint car = G<uint>(G<int>(0x06006848) + i * 0xf8);
      if ((G<uint>(car + 0x54) & 0x80808080) != 0x80808080) {
        if (!linked) {
          f_06035bdc(P<int>(G<int>(0x06006848) + i * 0xf8));
        } else if (full) {
          rate::WholeTicks whole;
          f_06035bdc(P<int>(G<int>(0x06006848) + i * 0xf8));
        }
        if ((G<uint>(G<uint>(G<int>(0x06006848) + i * 0xf8) + 0x54) & 0x80808080) == 0x80808080) {
          CodeRef{G<uint>(0x060d01b8)}(G<byte>(G<uint>(G<int>(0x06006848) + i * 0xf8) + 0x4f));
        }
      }
    }
  }
  if (full && G<int>(0x0600684c) != 0) {
    rate::WholeTicks whole;
    for (i = 0; i < G<int>(0x06006b88); i++) {
      f_0602a090(i * 0xf8 + G<int>(0x06006848));
    }
  }
  if (G<int>(0x06006948) == 0 && G<int>(0x06006bb8) == 0 && G<int>(0x0600678c) != 0 && G<int>(0x0600684c) != 0 &&
      G<int>(0x06006788) < 2 && G<uint>(0x0600677c) == 0 && -1 < G<int>(0x060066ac)) {
    f_06026ed0();
  }
}

// 0x0601bb84: start the VDP2 job 0x06020486(0x20), and with 0x06006200 set load the file 0x06025732(param_1) to
// 0x0024d000 and run 0x06025412 / 0x06025708 on it; then set 0x06006488 (cleared first)
void f_0601bb84(undefined4 param_1)
{
  f_06020486(0x20);
  f_060256ba();
  if (G<int>(0x06006200) != 0) {
    undefined4 name = (undefined4)f_06025732(param_1).addr;
    f_060200c0(name, 0x0024d000);
    f_06025412(0x0024d000);
    f_06025708();
  }
  G<undefined4>(0x06006488) = 0;
  G<undefined4>(0x06006488) = 1;
}

// 0x0601bc0c: load the pictures for ids param_1 / param_2 (10 and above) from the name table at 0x060409ec to
// 0x0607f000 / 0x0607f100, upload them with 0x0603aa30, then tail call the 0x0600607c hook with 2
void f_0601bc0c(int param_1, int param_2)
{
  int first = param_1 - 10;
  if (first >= 0) {
    G<undefined1>(0x06006bea) = 7;
    f_060200c0(G<uint>(0x060409ec + first * 4), 0x0607f000);
    f_0603aa30(0x180, 0x80, 0x0607f000);
  }
  int second = param_2 - 10;
  if (second >= 0) {
    if (G<int>(0x0600694c) == 0) {
      second = second + 1;
    }
    f_060200c0(G<uint>(0x060409ec + second * 4), 0x0607f100);
    f_0603aa30(0x80, 0x80, 0x0607f100);
  }
  f_0603ac04();
  CodeRef{G<uint>(0x0600607c)}(2);
}

// 0x0601bc7c: load the name 0x060409b8[param_1] with 0x06020078, and for ids 6-8 the extra picture; upload the picture
// slot (0-3) of the id from 0x0607f000 with 0x0603aa30 and tail call the 0x0600607c hook with 2; clear 0x06006b00
void f_0601bc7c(int param_1)
{
  f_06020078(G<uint>(0x060409b8 + param_1 * 4));
  int slot = -1;
  switch (param_1) {
    case 0:
    case 4:
    case 5:
      slot = 3;
      break;
    case 1:
      slot = 1;
      break;
    case 2:
      slot = 2;
      break;
    case 3:
    case 9:
      slot = 0;
      break;
    case 6:
      f_060200c0(0x0603d718, 0x0607f600);
      slot = 3;
      break;
    case 7:
      f_060200c0(0x0603d724, 0x0607f200);
      slot = 1;
      break;
    case 8:
      f_060200c0(0x0603d734, 0x0607f400);
      slot = 2;
      break;
    default:
      break;
  }
  if (slot != -1) {
    f_0603aa30(slot << 8, 0x100, 0x0607f000 + slot * 0x200);
    f_0603ac04();
    CodeRef{G<uint>(0x0600607c)}(2);
  }
  G<undefined1>(0x06006b00) = 0;
}

// 0x0601bd62: when 0x06004e39 is 1 and 0x06006b00 is not 2: load three names, set 0x06006b00 = 2, upload to
// 0x0607f000 and tail call the 0x0600607c hook with 2
void f_0601bd62()
{
  if (G<char>(0x06004e39) == 1 && G<char>(0x06006b00) != 2) {
    f_06020078(0x0603d740);
    f_06020078(0x0603d74c);
    f_06020078(0x0603d758);
    f_06020078(0x0603d764);
    G<char>(0x06006b00) = 2;
    f_0603aa30(0, 0x400, 0x0607f000);
    f_0603ac04();
    CodeRef{G<uint>(0x0600607c)}(2);
  }
}

// 0x0601bdba: load 0x0603d734 to 0x0607f400, upload it (0x200, 0x100) and tail call the 0x0600607c hook with 2
void f_0601bdba()
{
  f_060200c0(0x0603d734, 0x0607f400);
  f_0603aa30(0x200, 0x100, 0x0607f400);
  f_0603ac04();
  CodeRef{G<uint>(0x0600607c)}(2);
}

// 0x0601be20: load the pictures of the screen state 0x06006228 (previous/selected entry 0x0600624c) and upload them to
// 0x0607f000 (0x0603aa30(0x400, 0x100)): by mode 0x06004e39 (8: names from 0x060409b8 and the picture ids; 2: the state
// read back from backup memory by 0x06028062 when 0x06004e62 is set; else the name 0x06040928[state]); with 0x06006948
// set the two files of table 0x06040958 to 0x00230000 / 0x0023d800 instead. Ends by loading the name at 0x0603d780
void f_0601be20()
{
  SatStack frame;
  if (G<int>(0x06006948) == 0) {
    f_0601bdba();
    f_0601ca44();
  }
  const int state = G<int>(0x06006228);
  G<char>(0x06006bea) = -1;
  int entry = G<int>(0x0600624c);
  if (G<int>(0x06006948) == 0) {
    const char pending = (char)state;
    if (G<char>(0x06004e39) == 8) {
      f_0601bc7c(state);
      G<char>(0x06006bea) = pending;
      f_06020078(0x0603d770);
      f_0601bc0c(state, entry);
    }
    else if (G<char>(0x06004e39) == 2) {
      if (state == 10) {
        f_060200c0(0x0603da0c, 0x25f00100);
      }
      Ptr<undefined4> saved = frame.alloc<undefined4>(2);
      uint saved_aux;
      if (G<char>(0x06004e62) == 0) {
        entry = -1;
        saved_aux = 0;
      }
      else {
        f_06028062(0x002e8a00, saved, saved + 1);
        entry = (int)saved[0].get();
        saved_aux = saved[1].get();
      }
      G<int>(0x0600624c) = entry;
      G<uint>(0x06006248) = saved_aux;
      if (entry == 10) {
        if (5 < state) {
          G<char>(0x06006bea) = pending;
          f_0601bc7c((int)pending);
        }
        f_06020078(0x0603d888);
        f_060200c0(0x0603da0c, 0x25f00100);
      }
      else {
        if (entry < 6) {
          if (entry < 0 && G<char>(0x06004e62) != 0) {
            G<uint>(0x06006b94 + G<int>(0x0600622c) * 4) = 0;
          }
        }
        else {
          G<char>(0x06006bea) = (char)entry;
          f_0601bc7c((int)G<char>(0x06006bea));
        }
        f_06020078(G<uint>(0x06040928 + state * 4));
      }
      G<undefined1>(0x06006b00) = 0;
    }
    else {
      f_06020078(G<uint>(0x06040928 + state * 4));
    }
  }
  else {
    f_0601bd62();
    f_060200c0(G<uint>(0x06040958 + state * 4), 0x00230000);
    f_060200c0(G<uint>(0x06040958 + entry * 4 + 0x30), 0x0023d800);
  }
  f_06020078(0x0603d780);
  f_0603aa30(0x400, 0x100, 0x0607f000);
}

// 0x0601bfb8: with 0x0600694c clear, call 0x06029c40(1, 0x06049000, 0x0604a000) and return its result; with
// 0x0600624c == 11 copy 0xc20 bytes from 0x06004f04 to 0x06049000 (0x060192e8); else 0
undefined4 f_0601bfb8()
{
  undefined4 result = 0;
  if (G<int>(0x0600694c) == 0) {
    result = f_06029c40(1, 0x06049000, 0x0604a000, 0);
  } else if (G<int>(0x0600624c) == 0xb) {
    f_060192e8(P<undefined1>(0x06049000), P<undefined1>(0x06004f04), 0xc20);
  }
  return result;
}

// 0x0601bff2: store the three arguments to 0x06006b80, 0x06006b84 and 0x0600663c
void f_0601bff2(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  G<undefined4>(0x06006b80) = param_1;
  G<undefined4>(0x06006b84) = param_2;
  G<undefined4>(0x0600663c) = param_3;
}

}  // namespace spe::game
