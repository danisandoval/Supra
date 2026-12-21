// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606F000-0x0606FFFF, in address order.
#include "game/attract_drive.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

// 1.BIN's hook table at 0x06006000: the routine at +off.
CodeRef hook(uint off)
{
  return CodeRef{G<uint>(0x06006000 + off)};
}

// 0x0606F010 / 0x0606F08C / 0x0606F12C: after 0x0606D520, mode `mode` set (0x06075868; 0x060066AC = -1; services
// +0xE0(mode, 0), +0xB4(mode), +0x88), the state block at 0x06075814 cleared, its script (0x0607586C) and count
// (0x06075864) set, and service +0xA4(i) for i = 0..4.
void start_mode(int mode, uint script, int count)
{
  f_0606d520();
  G<int>(0x06075868) = mode;
  G<int>(0x060066ac) = -1;
  CodeRef{G<uint>(0x060060e0)}(G<int>(0x06075868), 0);
  attract::course_loaded();
  CodeRef{G<uint>(0x060060b4)}(G<int>(0x06075868));
  CodeRef{G<uint>(0x06006088)}();
  G<int>(0x06075818) = 0;
  G<int>(0x0607581c) = 0;
  G<int>(0x06075814) = 0;
  G<int>(0x0607581c) = 1;
  G<int>(0x06075820) = 0;
  G<int>(0x06075824) = 0;
  G<int>(0x0607582c) = 0;
  G<int>(0x06075830) = 1;
  G<int>(0x06075874) = 0;
  G<uint>(0x0607586c) = script;
  G<int>(0x06075864) = count;
  for (int i = 0; i < 5; i++) {
    CodeRef{G<uint>(0x060060a4)}(i);
  }
}

}  // namespace

// 0x0606f010: mode 1, script 0x06074C78, count 74.
void f_0606f010()
{
  start_mode(1, 0x06074c78, 0x4a);
}

// 0x0606f08c: mode 2, script 0x06074E18, count 10.
void f_0606f08c()
{
  start_mode(2, 0x06074e18, 10);
}

// 0x0606f12c: mode 3, script 0x06074E60, count 64.
void f_0606f12c()
{
  start_mode(3, 0x06074e60, 0x40);
}

// 0x0606f1aa: after 0x0606D520 (0x060066AC = 0), SPIDER.MFD (name at 0x06075060) loaded (service +0xF8) and handed
// to +0x38(0x400, 0x100, 0x0607F000), +0x24, +0xE0(1, 0), +0x88, then 0x0606D600 and the state block at 0x06075878
// cleared with its script (0x060758A0) set to 0x06074FC0.
void f_0606f1aa()
{
  f_0606d520();
  G<int>(0x060066ac) = 0;
  CodeRef{G<uint>(0x060060f8)}(0x06075060);
  CodeRef{G<uint>(0x06006038)}(0x400, 0x100, 0x0607f000);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x060060e0)}(1, 0);
  CodeRef{G<uint>(0x06006088)}();
  f_0606d600();
  G<int>(0x06075880) = 0;
  G<int>(0x0607587c) = 0;
  G<int>(0x06075878) = 0;
  G<int>(0x06075888) = 0;
  G<int>(0x06075884) = 0;
  G<int>(0x0607588c) = 0;
  G<int>(0x06075894) = 0;
  G<int>(0x06075890) = 0;
  G<uint>(0x060758a0) = 0x06074fc0;
  G<int>(0x060758d4) = 0;
  G<int>(0x06075938) = 0;
}

// 0x0606f21c: hook 0x13c (0x0602BDF8) with the value in r4 (a tail jump).
void f_0606f21c(int param_1)
{
  f_0602bdf8(param_1);
}

// 0x0606f224: the menu mode's (mode 3) step. At its first pass (counter 0x0607588C = 0) the eight player slots
// 0x06006280.. are filled from the table at 0x06002AB8 (the set picked by bit 4..6 of 0x06006610) and the sound
// hook 0x78 picks the track; the counter then runs the script 0x060758A0 (one routine a pass; at the counts 0x186,
// 0x21C and 0x2B2 hook 0x13c is called with 0, 1 and 2, at 0x276 the finished flag 0x06075938 is set); with the script's
// end the mode reports state 2 (0x0607587C).
// (60 Hz, game/rate.h: the parade runs on both passes. Its counter, the script and the sounds count per tick, on the
// even pass; the odd pass runs the current shot's camera step again while the shot goes on (0x060758D4 = 1, and not
// the step the count 900 moved on from), then the course and the cars, whose path and physics take half steps.)
void f_0606f224()
{
  hook(0x04)();
  if (!rate::full()) {
    const uint step = G<uint>(G<int>(0x06075878) * 4 + G<int>(0x060758a0));
    if (step != 0) {
      if (G<int>(0x060758d4) == 1 && G<int>(0x0607588c) != 901) {
        CodeRef{step}();
      }
      CodeRef{G<uint>(0x060d00d8)}(0x060758a4);
      hook(0x9c)(0x640);
      f_0606d6e8();
      hook(0x118)(0);
    }
    return;
  }
  if (G<int>(0x0607588c) == 0) {
    const bool full = (G<ushort>(0x06006610) & 0x70) == 0x70;
    G<uint>(0x060065c8) = full ? 1 : 0;
    G<int>(0x06006324) = 0;
    G<int>(0x06006320) = -1;
    const int set = short(int(full) * 0x1e0);
    G<uint>(0x0600627c) = G<uchar>(0x06004e3e);
    for (int i = 0; i < 8; i++) {
      const uint entry = 0x06002ab8 + set + i * 0x10;
      G<uint>(0x06006280 + i * 4) = G<uchar>(entry + 14);
      G<uint>(0x060062a0 + i * 4) = G<uchar>(entry + 13);
      G<uint>(0x060062c0 + i * 4) = G<uchar>(entry + 15);
      G<uint>(0x06006300 + i * 4) = entry + 4;
      G<uint>(0x060062e0 + i * 4) = CodeRef{G<uint>(0x060d01e4)}(G<uint>(entry));
    }
    if (G<int>(0x06006618) == 0) {
      hook(0xdc)();
    }
    if (G<char>(0x06004e17) < 1) {
      hook(0x78)(G<uint>(0x06073de8));
    }
    else {
      hook(0x78)(0x7d);
    }
  }
  else if (G<int>(0x0600632c) != 2 && G<int>(0x06006618) == 0) {
    hook(0xdc)();
  }
  if (G<int>(0x06006618) == 0) {
    if (G<int>(0x0607588c) == 0x186) {
      f_0606f21c(0);
    }
    else if (G<int>(0x0607588c) == 0x21c) {
      f_0606f21c(1);
    }
    else if (G<int>(0x0607588c) == 0x2b2) {
      f_0606f21c(2);
    }
  }
  if (G<int>(0x0607588c) == 0x276) {
    G<int>(0x06075938) = 1;
  }
  const uint step = G<uint>(G<int>(0x06075878) * 4 + G<int>(0x060758a0));
  if (step == 0) {
    G<int>(0x0607588c) = 0;
    G<int>(0x06075880) = 0;
    G<int>(0x06075878) = 0;
    G<int>(0x0607587c) = 2;
  }
  else {
    CodeRef{step}();
    if (G<int>(0x0607588c) == 900 || G<int>(0x060758d4) == 2) {
      G<int>(0x06075878) = G<int>(0x06075878) + 1;
    }
    CodeRef{G<uint>(0x060d00d8)}(0x060758a4);
    hook(0x9c)(0x640);
    f_0606d6e8();
    hook(0x118)(0);
    G<int>(0x0607588c) = G<int>(0x0607588c) + 1;
  }
}

// 0x0606f4c0: the title's intro state: the scroll and fade counters 0x0607593C.. cleared, the two 16.16 scales
// 0x06075964/68 (0x1900000 * 0x9999), the camera 0x06075948.. (0, 0, 0x1570A) and 0x06075954 = -0x2A3D; when not in the
// 2-player view (0x06006618 = 0) the sweep state (0x06076610..0x06076620) is reset, 0x0606FA1E and the VDP2 colour
// fill 0x0606FA40 (10..18 = 0xFD580000) run and hook 0x74 takes 0x0606F8C2 as the next state.
void f_0606f4c0()
{
  G<int>(0x06075944) = 0;
  G<int>(0x06075940) = 0;
  G<int>(0x0607593c) = 0;
  G<uint>(0x06075964) = f_060638fc(0x1900000, 0x9999);
  G<uint>(0x06075968) = f_060638fc(0x1900000, 0x9999);
  G<int>(0x06075958) = 0;
  G<int>(0x0607595c) = 0;
  G<int>(0x0607594c) = 0;
  G<int>(0x06075948) = 0;
  G<int>(0x06075950) = 0x1570a;
  G<int>(0x06075954) = -0x2a3d;
  if (G<int>(0x06006618) == 0) {
    G<uchar>(0x0607661c) = 0;
    G<int>(0x06076620) = 0;
    f_0606fa1e();
    f_0606fa40(10, 0x13, 0xfd580000);
    G<short>(0x06076614) = 8;
    G<uchar>(0x06076616) = 0;
    G<short>(0x06076610) = 0;
    G<short>(0x06076612) = 0;
    hook(0x74)(0x0606f8c2);
  }
}

// 0x0606f536: the intro's step (the counter 0x06075940 counts frames, the phase 0x0607593C): the offset 0x06076618 is
// 0 or ramps with the counter 0xA0..0xAF, the matrix stack is pushed and set up from the scales 0x06075964/68 and the
// camera 0x06075948.., and the phase runs: 0 = the counter to 0xD2 (sound 0x20 at 1, flag 0x06076616 on), 1 = counter
// cleared, 2 = 0x0606A08C and the counter on, 3 = 0x06075944 = 2 (done); the phases 1 and 2 go on to the next.
// (60 Hz, game/rate.h: the counter, the phases and the sounds per tick, on the even pass; the odd pass draws the
// offset's ramp half a tick on: phase 0 counted the even pass's value up by one.)
void f_0606f536()
{
  const bool full = rate::full();
  if (full) {
    if (G<int>(0x06075940) < 0xa0 || G<int>(0x06075940) > 0xaf) {
      G<int>(0x06076618) = 0;
    }
    else {
      G<int>(0x06076618) = (0xaf - G<int>(0x06075940)) * -0x1a0000;
    }
  }
  else if (G<int>(0x0607593c) == 0) {
    const int t = G<int>(0x06075940) * 2 - 1;  // (half ticks)
    G<int>(0x06076618) = t < 0xa0 * 2 || t > 0xaf * 2 ? 0 : (0xaf * 2 - t) * -0xd0000;
  }
  if (full && G<int>(0x06075940) == 0xa6) {
    f_06069f0c(G<int>(0x060757f8));
  }
  if (full && G<int>(0x06075940) == 0x8a) {
    hook(0x20)(4, 1);
  }
  CodeRef{G<uint>(0x060d0018)}(G<uint>(0x06075964), G<uint>(0x06075968));
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  SatStack frame;
  const Ptr<int> camera = frame.alloc<int>(3);
  camera[0] = G<int>(0x06075948);
  camera[1] = G<int>(0x0607594c);
  camera[2] = G<int>(0x06075950);
  CodeRef{G<uint>(0x060d00e0)}(camera.addr);
  switch (full ? G<int>(0x0607593c) : -1) {
    case 0:
      if (G<int>(0x06075940) == 1) {
        hook(0x20)(0x20, 1);
      }
      G<uchar>(0x06076616) = 1;
      G<int>(0x06075940) = G<int>(0x06075940) + 1;
      if (G<int>(0x06075940) >= 0xd2) {
        G<uchar>(0x06076616) = 0;
        G<int>(0x0607593c) = G<int>(0x0607593c) + 1;
      }
      break;
    case 1:
      G<int>(0x06075940) = 0;
      G<int>(0x0607593c) = G<int>(0x0607593c) + 1;
      break;
    case 2:
      f_0606a08c();
      G<int>(0x06075940) = G<int>(0x06075940) + 1;
      G<int>(0x0607593c) = G<int>(0x0607593c) + 1;
      break;
    case 3:
      G<int>(0x06075944) = 2;
      break;
    default:
      break;
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x0606f6c8: the title's step for modes 0..2: at the script's end (0x06075814 = count 0x06075864) the intro is reset
// (hook 0x88, 0x0606F4C0, 0x06075874 = 1); the routine of the script (0x0607586C) at the index runs (the index advances
// when 0x0607582C is 2 or 4; at its end the mode reports state 2 once the intro is done); with 0x0607582C 1 or 2
// the five object records (hook 0xA8, 0x60 bytes, shifted by 0x2E14 and drawn by 0x0606D5A6, hook 0xAC after each) are
// drawn; after the script's end the intro step 0x0606F536 runs.
// (60 Hz, game/rate.h: the attract runs on both passes. The even pass is the 30 Hz tick: the script, its shot counters
// and the key times (hook 0xAC) count there only. The odd pass runs the current shot's step routine again only while
// the shot goes on (0x0607582C = 1; a shot that just ended keeps its camera for the field) and poses the cars and the
// camera's record half a tick on (rate::key_back): the game's own key blend at half a tick. The four cars (slots 0-3)
// are closed loop at 60 (game/attract_drive.h, D0009): on both passes they run the player physics steered to that
// blend and are drawn from their own records; the cameras and object 4 keep the blend.)
void f_0606f6c8()
{
  const bool full = rate::full();
  if (full && G<int>(0x06075814) == G<int>(0x06075864)) {
    hook(0x88)();
    f_0606f4c0();
    G<int>(0x06075874) = 1;
  }
  const uint step = G<uint>(G<int>(0x06075814) * 4 + G<uint>(0x0607586c));
  if (step == 0) {
    if (full && G<int>(0x06075944) == 2) {
      G<int>(0x06075870) = 0;
      G<int>(0x06075818) = 0;
      G<int>(0x06075814) = 0;
      G<int>(0x0607581c) = 2;
    }
  }
  else {
    rate::key_back = full ? 0 : 1;
    if (full) {
      CodeRef{step}();
      if (G<int>(0x0607582c) == 2 || G<int>(0x0607582c) == 4) {
        G<int>(0x06075814) = G<int>(0x06075814) + 1;
      }
    }
    else if (G<int>(0x0607582c) == 1) {
      CodeRef{step}();
    }
    if (G<int>(0x0607582c) == 1 || G<int>(0x0607582c) == 2) {
      attract::step_cars();
      SatStack frame;
      const Ptr<int> rec = frame.alloc<int>(24);
      hook(0x04)();
      CodeRef{G<uint>(0x060d00c8)}();
      CodeRef{G<uint>(0x060d00d8)}(0x06075834);
      hook(0x9c)(2000);
      hook(0x118)(0);
      // (60 Hz: the odd pass of the tick that ends a shot (0x0607582C = 2) keeps the shot's camera, so it draws the
      // even pass's poses again, the picture of that tick held as at 30; with the cars half a tick on, the camera
      // that rides along with them saw them leap towards it in the last field before the cut (the owner's attract,
      // 2026-12-18). The driven cars' physics steps on as usual.)
      static std::uint8_t held[5][0x60];
      static std::uint64_t held_field[5] = {};  // the field of the even pass that kept held[i], plus one
      const std::uint64_t field = sat::machine().field;
      const bool hold = !full && G<int>(0x0607582c) == 2;
      for (int i = 0; i < 5; i++) {
        if (G<int>(0x06075830) != 0 || i != G<int>(0x06075824)) {
          if (hold && held_field[i] == field) {
            for (uint b = 0; b < 0x60; b++) G<uchar>(rec.addr + b) = held[i][b];
          } else {
            hook(0xa8)(rec.addr, i);
            if (attract::driven(i)) {
              attract::pose(i, rec.addr);
            }
            if (full) {
              for (uint b = 0; b < 0x60; b++) held[i][b] = G<uchar>(rec.addr + b);
              held_field[i] = field + 1;
            }
          }
          const bool draw = i != 4 || G<int>(0x06075868) == 2 || G<int>(0x06075868) == 5;
          if (draw) {
            if (i == 4) {
              G<uchar>(rec.addr + 0x4c) = 6;
              G<uchar>(rec.addr + 0x50) = 6;
            }
            else {
              G<uchar>(rec.addr + 0x50) = G<uchar>(rec.addr + 0x4c);
            }
            rec[1] = rec[1] + 0x2e14;
            rec[15] = rec[15] - 0x2e14;
            rec[16] = rec[16] - 0x2e14;
            rec[17] = rec[17] - 0x2e14;
            rec[18] = rec[18] - 0x2e14;
            G<int>(0x06006778) = 1;
            f_0606d5a6(int(rec.addr));
          }
        }
        if (full) hook(0xac)(i);
      }
      CodeRef{G<uint>(0x060d00cc)}();
    }
    rate::key_back = 0;
  }
  if (G<int>(0x06075864) < G<int>(0x06075814)) {
    hook(0x04)();
    f_0606f536();
  }
}

// 0x0606f8c2: the title's intro sweep, run as a state: from the counter 0x06075940 = 0x8C the two edge widths 0x06076610
// and 0x06076612 grow (until 0x5E, alternately by 1 and 2) and then the sound 0x20 stops; the line window is set
// through 0x0603B960 (two halves of the screen, 0x70 -/+ half the widths); with the flag 0x06076616 the scroll
// 0x06076614 moves on by 0x38 (wrapping at 0x400), NBG scroll hooks 0x28, 0x30, 0x2C are set and a click sound 0x06069F74
// plays while its low bits are 1..0x38; the frame counter 0x06076620 counts and, from 0xA1 on, the VDP2 colour fill
// 0x0606FA40 (10..18) is scaled by the table at 0x060744F8.
void f_0606f8c2()
{
  if (G<int>(0x06075940) >= 0x8c) {
    if (G<ushort>(0x06076610) < 0x5e) {
      if ((G<uint>(0x06075940) & 1) == 0) {
        G<ushort>(0x06076610) = G<ushort>(0x06076610) + 1;
        G<ushort>(0x06076612) = G<ushort>(0x06076612) + 2;
      }
      else {
        G<ushort>(0x06076610) = G<ushort>(0x06076610) + 2;
        G<ushort>(0x06076612) = G<ushort>(0x06076612) + 1;
      }
    }
    else {
      hook(0x20)(0x20, 0);
    }
  }
  if (G<ushort>(0x06076610) == 0) {
    f_0603b960(0, 0, 0, 0, 0, 0x70, 0x2bf, 0x70);
  }
  else {
    f_0603b960(0, 0, 0x20, 0, 0, short(0x70 - (G<ushort>(0x06076610) >> 1)), 0x2bf,
               short((G<ushort>(0x06076612) >> 1) + 0x70));
  }
  if (G<uchar>(0x06076616) == 1) {
    const uint scroll = G<ushort>(0x06076614);
    short next = short(scroll + 0x38);
    if (next >= 0x400) {
      next = short(next - 0x400);
    }
    G<short>(0x06076614) = next;
    hook(0x28)(0x20);
    hook(0x30)((next + 8) * 0x10000, 0);
    hook(0x2c)();
    if ((scroll & 0x7f) != 0 && (scroll & 0x7f) < 0x39) {
      f_06069f74();
    }
  }
  G<int>(0x06076620) = G<int>(0x06076620) + 1;
  if (G<int>(0x06075940) > 0xa0) {
    const uint scaled = f_060638fc(G<int>(0x060744f8 + (G<int>(0x06075940) * 2 + 0x1e) * 4), 0x80000);
    f_0606fa40(10, 0x12, G<int>(0x06076618) + scaled);
  }
}

// 0x0606fa1e: the second work block (pointer at 0x06006850): +0x2A = 0x32, +0x30 and +0x34 = 0x2F000; and the halfword
// behind the pointer at 0x06006854 = 1.
void f_0606fa1e()
{
  const uint block = G<uint>(0x06006850);
  G<short>(block + 0x2a) = 0x32;
  G<uint>(block + 0x30) = 0x0002f000;
  G<uint>(block + 0x34) = 0x0002f000;
  G<short>(G<uint>(0x06006854)) = 1;
}

// 0x0606fa40: VDP2 colour RAM words param_1 .. param_2 - 1 (from 0x25E5E000) set to param_3.
void f_0606fa40(int param_1, int param_2, uint param_3)
{
  for (int i = param_1; i < param_2; i++) {
    G<uint>(0x25e5e000 + i * 4) = param_3;
  }
}

// 0x0606fa98: run the hooks at 0x060D0008 and 0x060D0020, service +0x1C4(4), the hook at 0x060D0020 again and
// service +0x1C4(4) as a tail call.
void f_0606fa98()
{
  CodeRef{G<uint>(0x060d0008)}();
  CodeRef{G<uint>(0x060d0020)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(4);
  CodeRef{G<uint>(0x060d0020)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(4);
}

// 0x0606facc: a busy delay of param_1 * 30000 loop counts (nothing in the port).
void f_0606facc(int param_1)
{
  (void)param_1;
}

// 0x0606fafa: shut down the display: hook 0x06006018(0), service +0x1C4(2), 0x0606FA98, hook 0x06006084, then ten
// times a delay, SMPC command 7 (CDOFF) and service +0x1C4(2); finally service +0x1C8(0, 0) and the byte at
// 0x06002004 cleared.
void f_0606fafa()
{
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  f_0606fa98();
  CodeRef{G<uint>(0x06006084)}();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  for (int n = 10; n != 0; n--) {
    f_0606facc(3);
    while ((G<byte>(0x20100063) & 1) == 1) {
    }
    G<byte>(0x20100063) = 1;
    G<byte>(0x2010001f) = 7;
    while ((G<byte>(0x20100063) & 1) != 0) {
    }
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(2);
  }
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c8)}(0, 0);
  G<byte>(0x06002004) = 0;
}

// 0x0606fbb0: OR the byte `value` into the bit stream at `out` at bit position 0x06076624 (shifted by param_2 bits:
// the part that spills into the next byte first), advance the position and return the byte pointer.
Ptr<byte> f_0606fbb0(undefined4 param_1, int param_2, Ptr<byte> param_3)
{
  const uint value = param_1 & 0xff;
  if (8 - param_2 < G<int>(0x06076624)) {
    param_3[0] = param_3[0] | byte(f_06063f70(value, 8 - G<int>(0x06076624)));
    param_3 = param_3 + 1;
  }
  param_3[0] = param_3[0] | byte(f_06063eb0(value, G<int>(0x06076624)));
  if (G<int>(0x06076624) == 0) {
    param_3 = param_3 + 1;
  }
  G<int>(0x06076624) = f_06063c38(8, G<int>(0x06076624) - param_2 + 8);
  return param_3;
}

// 0x0606fc04: advance the bit position 0x06076624 by param_1 - param_2, taken modulo 8 (a negative result gets +8).
void f_0606fc04(int param_1, int param_2)
{
  G<int>(0x06076624) = G<int>(0x06076624) + (param_1 - param_2);
  if (G<int>(0x06076624) < 0) {
    G<int>(0x06076624) = G<int>(0x06076624) + 8;
  } else {
    G<int>(0x06076624) = f_06063c38(8, G<int>(0x06076624));
  }
}

}  // namespace spe::game
