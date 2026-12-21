// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x1606F000-0x1606FFFF, in address
// order (SH-2 addresses 0x0606F000-0x0606FFFF).
#include "game/functions.h"
#include "game/rate.h"

namespace spe::game {

namespace {
// The overlay's timer digit: the SH-2 divide unit computes ((frames / 90) % 60) % 10 through three small routines at
// 0x0606e430 (quotient) and 0x0606e46c (remainder, twice); the divisors are never zero, so the plain operators do the
// same.
int timer_digit(int frames) { return ((frames / 90) % 60) % 10; }
}  // namespace

// 0x1606f05a: clear the word at 0x06077880
void f_1606f05a()
{
  G<undefined4>(0x06077880) = 0;
}

// 0x1606f062: run the step at 0x06070d60 and advance the scene step counter when it reports 2
int f_1606f062()
{
  int result = f_16070d60();
  if (result == 2) {
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  return result;
}

// 0x1606f0dc: advance the scene step counter
void f_1606f0dc()
{
  f_1606f0ee();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x1606f0ee: empty step
void f_1606f0ee()
{
}

// 0x1606f0f2: set up the scene's start state (timer, selected slot, per-player words) and the screen, then step on
void f_1606f0f2()
{
  G<undefined4>(0x06006218) = 0x352;
  G<undefined4>(0x06006224) = 0;
  G<undefined4>(0x06077824) = 0;
  uint slot;
  if (G<byte>(0x06004e3a) == 0) {
    slot = G<uint>(0x060778b0) >> 1 & 3;
  }
  else {
    slot = uint(G<byte>(0x06004e3a)) - 1;
  }
  slot &= 7;
  G<uint>(0x06077820) = slot;
  G<int>(0x06006228) = G<int>(0x06075e14 + slot * 4);
  G<undefined4>(0x0600622c) = 0xffffffff;
  G<int>(0x0607788c) = G<int>(0x0607788c) - 0x180;
  uint digit = uint(timer_digit(G<int>(0x06006218)));
  f_16070e94(G<int>(0x06006228), digit & 0xf, G<undefined4>(0x06006224));
  f_16071a18(G<char>(0x06077895), G<char>(0x060778a1));
  f_1606f268();
  f_1606f96c();
  CodeRef{G<uint>(0x06006078)}(0x2d);
  f_16070934();
  int i = 0;
  do {
    if (i == G<int>(0x06006228)) {
      G<undefined4>(0x06077848 + i * 4) = f_1606e1d8(0x6666, 0x30000);
    }
    else {
      G<undefined4>(0x06077848 + i * 4) = 0;
    }
    G<undefined4>(0x06077858 + i * 4) = 0;
    G<undefined4>(0x06077868 + i * 4) = 0xfffe0000;
    i++;
  } while (i < 4);
  G<undefined4>(0x06077844) = 0;
  G<undefined4>(0x06077878) = 0;
  G<int>(0x0607787c) = G<int>(0x06006228);
  f_16071910();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x1606f268: call the text routine (pointer at 0x060060f8) for two strings, and a third when 0x060778a0 is 1
void f_1606f268()
{
  CodeRef{G<uint>(0x060060f8)}(0x06075e3c);
  CodeRef{G<uint>(0x060060f8)}(0x06075e48);
  if (G<char>(0x060778a0) == '\x01') {
    CodeRef{G<uint>(0x060060f8)}(0x06075e54);
  }
}

// 0x1606f29c: run the step at 0x06070d60; on 2 advance the scroll offset and ease the three words back, on 1 step the
// scene; then draw the frame. At 60 (game/rate.h) the panel width, the drops and the scroll move in half steps.
void f_1606f29c()
{
  int result = f_16070d60();
  if (result == 2) {
    int scroll = G<int>(0x06077890) + rate::half(0x100000);
    G<int>(0x06077890) = scroll;
    if (scroll > 0x1300000) {
      G<int>(0x06077890) = 0x1300000;
    }
    for (uint a = 0x06077868; a < 0x06077878; a += 4) {
      int delta = rate::half(int(f_1606e1d8(0xccc, 0x20000)));
      G<int>(a) = G<int>(a) + delta;
      if (0 < G<int>(a)) {
        G<int>(a) = 0;
      }
    }
    if (G<int>(0x0607788c) != 0) {
      G<int>(0x0607788c) = G<int>(0x0607788c) + rate::half(0x10);
    }
  }
  if (result == 1) {
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  f_1606f388(1, G<int>(0x0607788c), G<undefined4>(0x06077918), 0, 0, 1);
}

// 0x1606f388: draw the scene's frame: clear and set up the screen, draw the layer for the current mode, remember the
// mode bytes, and finish
void f_1606f388(undefined4 param_1, undefined4 param_2, undefined4 param_3, int param_4, undefined4 param_5, int param_6)
{
  SatStack frame;
  Ptr<int> args = frame.alloc<int>(3);
  CodeRef{G<uint>(0x06006004)}();
  f_16070c38(0x160, 0xe0, 0, 0, 0xc000);
  CodeRef{G<uint>(0x060d00d0)}();
  args[0] = 0;
  args[1] = param_4 - 0x5999;
  args[2] = 0xa8000;
  CodeRef{G<uint>(0x060d00e0)}(args);
  uint fn = G<uint>(0x060d00ec);
  uint v = f_1606e1d8(0xb70000, 0x477);
  CodeRef{fn}(v);
  if (G<char>(0x0607789c) != G<char>(0x0607789d) || G<char>(0x0607789e) != G<char>(0x0607789f) ||
      G<char>(0x060778a1) != G<char>(0x060778a2)) {
    f_1606f96c();
  }
  if (G<char>(0x060778a1) == '\x01') {
    f_1606f4b0(param_1, param_5);
  }
  else {
    f_1606f638(param_1, param_5);
  }
  G<char>(0x060778a2) = G<char>(0x060778a1);
  G<char>(0x0607789d) = G<char>(0x0607789c);
  G<char>(0x0607789f) = G<char>(0x0607789e);
  f_16071320(param_2);
  if (param_6 != 0) {
    f_16071926(0, param_2, 0, 0);
  }
  f_1606f9e2();
}

// 0x1606f4b0: draw the scene's panel for the player at 0x06006228 (the slide and spin of its model), with the HUD flag
// word at 0x060778b8 set around the draw; param_1 and param_2 are the draw mode and the spin step
void f_1606f4b0(int param_1, int param_2)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  int player = G<int>(0x06006228);
  CodeRef{G<uint>(0x060d00c8)}();
  uint fn = G<uint>(0x060d00e8);
  uint v = f_1606e1d8(0xffec0000, 0x477);
  CodeRef{fn}(v);
  fn = G<uint>(0x060d00ec);
  int slide = int(f_1606e1d8(uint((player * 0x5a + G<int>(0x06075e14 + G<int>(0x06077820) * 4) * -0x5a) * 0x10000),
                             0x477));
  CodeRef{fn}(slide - G<int>(0x06077844));
  uint spin = 0x06077858 + uint(player) * 4;
  G<int>(spin) = G<int>(spin) + rate::half(param_2);  // (half steps at 60, game/rate.h)
  int spin_value = G<int>(spin);
  if (int(f_1606e1d8(0x1680000, 0x477)) <= spin_value) {
    G<int>(spin) = 0;
  }
  pos[0] = 0;
  pos[1] = 0x20000;
  pos[2] = 0x3c51e + G<int>(0x06077848 + uint(player) * 4) + G<int>(0x06077868 + uint(player) * 4);
  CodeRef{G<uint>(0x060d00e0)}(pos);
  int angle = int(f_1606e1d8(0xffd80000, 0x477)) - G<int>(spin);
  G<int>(0x060778d0) = angle;
  G<int>(0x060778d0) = int(CodeRef{G<uint>(0x06006008)}(angle));
  G<undefined1>(0x06077900) = 0xb;
  G<undefined1>(0x06077907) = 8;
  G<undefined1>(0x06077904) = (undefined1)player;
  if (param_1 == 0 && player == G<int>(0x06006228)) {
    G<undefined4>(0x060778b8) = 0xa0000;
  }
  else {
    G<undefined4>(0x060778b8) = 0;
  }
  if (0x1e0000 < G<int>(0x06077868 + uint(player) * 4)) {
    G<undefined4>(0x060778b8) = 0x3e80000;
  }
  if (G<char>(0x060778a2) == '\x01') {
    f_16072a7c(0x060778b4);
  }
  G<undefined4>(0x060778b8) = 0;
  CodeRef{G<uint>(0x060d00cc)}();
  CodeRef{G<uint>(0x060d0060)}(0);
}

// 0x1606f638: draw the scene's four panels: first ease the rotation offset at 0x06077878 toward 0 by 0x20000 a step
// (turning the angle at 0x06077844 with it, the player at 0x06006228 selected once it is near), then for each panel
// grow the selected one's lift (0x06077848) and spin it by param_2 (0x06077858) while the others settle back, and draw
// its model with the HUD flag word at 0x060778b8 set around the draw; param_1 is the draw mode
void f_1606f638(int param_1, int param_2)
{
  SatStack frame;
  Ptr<int> pos = frame.alloc<int>(3);
  // (at 60, game/rate.h: the carousel's turn, the lift and the spins in half steps)
  const int offset = G<int>(0x06077878);
  if (offset != 0) {
    int turn = rate::half(0x20000);
    if (offset < 1) {
      turn = -turn;
      G<int>(0x06077878) = offset - turn;
      if (0 < G<int>(0x06077878)) {
        G<int>(0x06077878) = 0;
      }
      if (-0x2d0001 < G<int>(0x06077878)) {
        G<int>(0x0607787c) = G<int>(0x06006228);
      }
    }
    else {
      G<int>(0x06077878) = offset - turn;
      if (G<int>(0x06077878) < 0) {
        G<int>(0x06077878) = 0;
      }
      if (G<int>(0x06077878) < 0x2d0001) {
        G<int>(0x0607787c) = G<int>(0x06006228);
      }
    }
    G<int>(0x06077844) = G<int>(0x06077844) + int(f_1606e1d8(turn, 0x477));
    const int angle = int(CodeRef{G<uint>(0x06006008)}(G<int>(0x06077844)));
    G<int>(0x06077844) = angle;
    if (int(f_1606e1d8(0x1680000, 0x477)) <= angle) {
      G<int>(0x06077844) = G<int>(0x06077844) - int(f_1606e1d8(0x1680000, 0x477));
    }
  }
  for (int panel = 0; panel < 4; panel++) {
    const uint lift = 0x06077848 + uint(panel) * 4;
    const uint spin = 0x06077858 + uint(panel) * 4;
    const uint drop = 0x06077868 + uint(panel) * 4;
    CodeRef{G<uint>(0x060d00c8)}();
    uint fn = G<uint>(0x060d00e8);
    uint v = f_1606e1d8(int(0xffec0000), 0x477);
    CodeRef{fn}(v);
    fn = G<uint>(0x060d00ec);
    int slide = int(f_1606e1d8((panel * 0x5a + G<int>(0x06075e14 + G<int>(0x06077820) * 4) * -0x5a) * 0x10000, 0x477));
    CodeRef{fn}(slide - G<int>(0x06077844));
    if (panel == G<int>(0x0607787c)) {
      G<int>(lift) = G<int>(lift) + rate::half(0xccc);
      const int lift_value = G<int>(lift);
      if (int(f_1606e1d8(0x6666, 0x30000)) < lift_value) {
        G<uint>(lift) = f_1606e1d8(0x6666, 0x30000);
        G<int>(spin) = G<int>(spin) + rate::half(param_2);
        const int spin_value = G<int>(spin);
        if (int(f_1606e1d8(0x1680000, 0x477)) <= spin_value) {
          G<int>(spin) = 0;
        }
      }
    }
    else {
      if (0 < G<int>(lift)) {
        G<int>(lift) = G<int>(lift) - rate::half(0xccc);
        if (G<int>(lift) < 0) {
          G<int>(lift) = 0;
        }
      }
      if (0 < G<int>(spin)) {
        G<int>(spin) = G<int>(spin) - rate::half(0x28f);
        if (G<int>(spin) < 0) {
          G<int>(spin) = 0;
        }
      }
    }
    pos[0] = 0;
    pos[1] = 0x20000;
    pos[2] = 0x3c51e + G<int>(lift) + G<int>(drop);
    CodeRef{G<uint>(0x060d00e0)}(pos);
    const int heading = int(f_1606e1d8(int(0xffd80000), 0x477)) - G<int>(spin);
    G<int>(0x060778d0) = heading;
    G<int>(0x060778d0) = int(CodeRef{G<uint>(0x06006008)}(heading));
    uint colour_table;
    if (G<char>(0x06077895) == '\x01' && G<int>(0x06006228) == panel) {
      G<undefined1>(0x06077900) = undefined1(G<uint>(0x06075f50 + uint(panel) * 4));
      colour_table = 0x06075f60;
    }
    else {
      G<undefined1>(0x06077900) = undefined1(G<uint>(0x06075f70 + uint(panel) * 4));
      colour_table = 0x06075f80;
    }
    G<undefined1>(0x06077907) = undefined1(G<uint>(colour_table + uint(panel) * 4));
    G<undefined1>(0x06077904) = (undefined1)panel;
    if (param_1 == 0 && panel == G<int>(0x06006228)) {
      G<undefined4>(0x060778b8) = 0xa0000;
    }
    else {
      G<undefined4>(0x060778b8) = 0;
    }
    if (0x1e0000 < G<int>(drop)) {
      G<undefined4>(0x060778b8) = 0x3e80000;
    }
    f_16072a7c(0x060778b4);
    G<undefined4>(0x060778b8) = 0;
    CodeRef{G<uint>(0x060d00cc)}();
  }
  CodeRef{G<uint>(0x060d0060)}(0);
}

// 0x1606f96c: load the backdrop pictures for the current mode into VDP memory
void f_1606f96c()
{
  if (G<char>(0x060778a1) == '\x01') {
    uint src = (G<char>(0x0607789e) == '\0') ? 0x002d0a00 : 0x002d0b00;
    CodeRef{G<uint>(0x06006038)}(0x80, 0x80, src);
    return;
  }
  CodeRef{G<uint>(0x0600607c)}(2);
  CodeRef{G<uint>(0x060d0024)}();
  uint srcA;
  uint srcB;
  if (G<char>(0x0607789c) != '\0') {
    srcA = 0x0027e000;
    srcB = 0x002ba000;
  }
  else {
    srcA = 0x00258800;
    srcB = 0x002a3800;
  }
  G<byte>(0x06006b00) = G<char>(0x0607789c) == '\0';
  f_160725b6(P<undefined4>(0x0020a800), P<undefined4>(srcA), 0x9600);
  CodeRef{G<uint>(0x060d0008)}();
  f_160725b6(P<undefined4>(0x25c1f800), P<undefined4>(srcB), 0x5a00);
}

// 0x1606f9e2: run the routine at 0x060718b0 for the word at 0x06077890
void f_1606f9e2()
{
  f_160718b0(G<int>(0x06077890));
}

// 0x1606fa60: read the pad for the selection scene (the left/right choice among four, the two toggles and the
// confirm), then draw the HUD and the frame
void f_1606fa60()
{
  if (G<char>(0x06077894) == '\x01' && G<char>(0x060778a1) == '\0' &&
      (G<int>(0x06006228) == 0 || G<int>(0x06006228) == 3) && (G<ushort>(0x06006614) & 0x10) != 0) {
    G<char>(0x06077895) = (G<char>(0x06077895) == '\0') ? '\x01' : '\0';
  }
  if (G<char>(0x060778a1) == '\x01') {
    if ((G<ushort>(0x06077404) & 0x40) != 0) {
      G<char>(0x060778a1) = '\0';
    }
    if ((G<ushort>(0x06077404) & (G<ushort>(0x0607740a) | G<ushort>(0x0607740c))) != 0) {
      G<undefined1>(0x0607789e) = (G<undefined1>(0x0607789e) != '\0') ? 0 : 1;
    }
  }
  else {
    if (G<int>(0x06077878) == 0) {
      if ((G<ushort>(0x06077404) & 0x40) == 0) {
        if ((G<ushort>(0x06077404) & G<ushort>(0x06077410)) == 0) {
          if ((G<ushort>(0x0607740e) & G<ushort>(0x06077404)) != 0) {
            G<int>(0x06006228) = G<int>(0x06006228) - 1;
            if (G<int>(0x06006228) < 0) {
              G<int>(0x06006228) = 3;
            }
            G<int>(0x06077878) = -0x5a0000;
            G<undefined4>(0x0607787c) = 0xffffffff;
            CodeRef{G<uint>(0x06006044)}();
          }
        }
        else {
          G<int>(0x06006228) = G<int>(0x06006228) + 1;
          if (3 < G<int>(0x06006228)) {
            G<int>(0x06006228) = 0;
          }
          G<int>(0x06077878) = 0x5a0000;
          G<undefined4>(0x0607787c) = 0xffffffff;
          CodeRef{G<uint>(0x06006044)}();
        }
      }
      else if (G<char>(0x060778a0) == '\x01') {
        G<char>(0x060778a1) = '\x01';
      }
    }
    if (((G<ushort>(0x0607740a) | G<ushort>(0x0607740c)) & G<ushort>(0x06006610)) == 0) {
      G<undefined1>(0x0607789c) = 0;
    }
    else {
      G<undefined1>(0x0607789c) = 1;
    }
  }
  f_1606fbe2();
  f_160719d4();
  f_16071a18(G<char>(0x06077895), G<char>(0x060778a1));
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0x41, 1);
  f_1606fd1a();
}

// 0x1606fbe2: draw the scene's HUD: the digits, the timer and the flags
void f_1606fbe2()
{
  int sprite;
  if (G<char>(0x060778a1) == '\x01') {
    sprite = 6;
  }
  else {
    sprite = G<int>(0x06006228);
    if (G<char>(0x06077895) == '\x01') {
      if (G<int>(0x06006228) == 0) {
        sprite = 5;
      }
      else if (G<int>(0x06006228) == 3) {
        sprite = 4;
      }
    }
  }
  f_160710c6(0, sprite, 0, 0);
  uint flag = G<uint>(0x060778b0) >> 4 & 1;
  uint shown = flag;
  if (9 < G<int>(0x06006210)) {
    shown = 1;
  }
  f_1607177a(int(shown));
  if (G<int>(0x06006210) < 8) {
    f_16070f44(0, 0, G<undefined4>(0x06006224), int(flag));
  }
  else {
    if (9 < G<int>(0x06006210)) {
      flag = 1;
    }
    f_16070f44(0, 1, G<undefined4>(0x06006224), int(flag));
  }
  uint digit = uint(timer_digit(G<int>(0x06006218)));
  f_1607110e(int(digit & 0xf), 0, 0, 0);
  f_1607114e(G<char>(0x060778a1), G<char>(0x0607789e), 0, 0);
  f_160711a8(G<char>(0x060778a3), G<char>(0x060778a4), 0, 0);
  int running = 0;
  if (G<char>(0x060778a0) == '\x01' && G<char>(0x060778a1) == '\0' && G<int>(0x06006210) < 6) {
    running = 1;
  }
  f_160712d4(running, 0, 0, 0);
}

// 0x1606fd1a: count the timer down and watch the pad; on start leave for the next scene, on time-out set the scene up
// again for the next round
void f_1606fd1a()
{
  if (G<int>(0x06006214) == 0 && rate::full()) {  // (the timer counts per tick at 60, game/rate.h)
    G<int>(0x06006218) = G<int>(0x06006218) - 1;
  }
  if ((G<ushort>(0x06077404) & G<ushort>(0x06077406)) == 0 && -1 < G<int>(0x06006218)) {
    if ((G<ushort>(0x06077408) & G<ushort>(0x06077404)) != 0) {
      CodeRef{G<uint>(0x06006078)}(0x62);
      CodeRef{G<uint>(0x0600607c)}(0x14);
      G<undefined4>(0x06006724) = 1;
      G<undefined4>(0x06006204) = 0;
      G<undefined4>(0x06006200) = 0;
      CodeRef{G<uint>(0x0600614c)}(1);
    }
    return;
  }
  if (G<byte>(0x06004e39) == 3) {
    G<undefined4>(0x060065c4) = 2;
    G<undefined4>(0x06006210) = 6;
    G<undefined4>(0x06006218) = 0x352;
    G<undefined4>(0x0600622c) = 0;
  }
  else if (G<byte>(0x06004e34) == 1) {
    if (G<int>(0x060065dc) == 0) {
      G<undefined4>(0x060065c4) = 3;
    }
    else {
      G<undefined4>(0x060065c4) = 0;
    }
    G<undefined4>(0x06006210) = 6;
    G<undefined4>(0x06006218) = 0x3c;
    return;
  }
  else {
    G<undefined4>(0x060065c4) = 0;
    G<undefined4>(0x06006210) = 6;
    G<undefined4>(0x06006218) = 0x352;
  }
  if (G<char>(0x060778a1) == 1 && G<char>(0x0607789e) == 1) {
    G<undefined4>(0x06006218) = 0x1e;
    G<undefined4>(0x06006210) = 10;
    CodeRef{G<uint>(0x06006048)}();
  }
}

// 0x1606fe64: after the choice: ask 0x06038b26 (hook 0x06006140) which of the four CAR SET UP slots at 0x06004ec0
// hold a set-up of the chosen car, in the AT bank and the MT bank; count them, draw the frame, and go to scene step 7
// (use a set-up?) when any is, else 9 (AT / MT)
void f_1606fe64()
{
  SatStack frame;
  Ptr<byte> query = frame.alloc<byte>(8);
  G<undefined1>(0x06006bac) = 0xff;
  G<char>(0x060778ad) = '\0';
  G<char>(0x060778ae) = -1;
  if (G<char>(0x06004e5b) == '\x01' && G<char>(0x06004e39) != '\x04' && G<char>(0x06004e39) != '\x05' &&
      G<char>(0x06004e39) != '\x06') {
    if (G<char>(0x060778a1) == '\x01') {
      query[0] = (G<char>(0x0607789e) == '\x01') ? 0xc : 0xb;
    }
    else if (G<char>(0x06077895) == '\x01' && G<int>(0x06006228) == 0) {
      query[0] = 10;
    }
    else if (G<char>(0x06077895) == '\x01' && G<int>(0x06006228) == 3) {
      query[0] = 9;
    }
    else {
      uint table = (G<char>(0x0607789c) == '\x01') ? 0x06075e38 : 0x06075e34;
      query[0] = G<byte>(table + uint(G<int>(0x06006228)));
    }
    // The bank (AT 0 / MT 1) goes in byte 5 (Ghidra's uStack_23 = local_28 + 5), the byte 0x06038b26 compares with
    // each set-up slot's second byte.
    query[5] = 0;
    CodeRef{G<uint>(0x06006140)}(query, 0x060778a5);
    query[5] = 1;
    CodeRef{G<uint>(0x06006140)}(query, 0x060778a9);
    for (int i = 0; i < 4; i++) {
      if (G<byte>(0x060778a5 + i) == 1 || G<byte>(0x060778a9 + i) == 1) {
        G<char>(0x060778ad) = G<char>(0x060778ad) + 1;
        if (G<char>(0x060778ae) == -1) {
          G<char>(0x060778ae) = (char)i;
        }
      }
    }
  }
  f_1606fbe2();
  f_1606f388(1, G<undefined4>(0x0607788c), G<undefined4>(0x06077918), 0, 0, 1);
  if (G<char>(0x060778ad) < '\x01') {
    G<undefined4>(0x06006210) = 9;
  }
  else {
    G<undefined4>(0x06006210) = 7;
  }
}

}  // namespace spe::game
