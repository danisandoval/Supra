// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06068000-0x06068FFF, in address order. The first-run screens' handlers (table 0x06063008, entries 0x20-0x29,
// indexed by the word 0x060630BC): the internal-clock check, longitude, nationality and its "are you sure?".
// 0x0607532C is the screen's selection, 0x06075330 the auto-repeat count, 0x06075294 a countdown in fields.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// 1.BIN's hook table at 0x06006000: the routine at +off.
CodeRef hook(uint off)
{
  return CodeRef{G<uint>(0x06006000 + off)};
}

// The service table at *0x06002000: the routine at +off.
CodeRef service(uint off)
{
  return CodeRef{G<uint>(G<uint>(0x06002000) + off)};
}

// Pad 1: buttons pressed this field (0x06006614) and held (0x06006610).
uint pressed()
{
  return G<ushort>(0x06006614);
}

uint held()
{
  return G<ushort>(0x06006610);
}

Ref<int> state()
{
  return G<int>(0x060630bc);
}

Ref<int> selection()
{
  return G<int>(0x0607532c);
}

// Left/right with auto-repeat (held more than 5 fields) over count choices; 0x61 is the move sound.
void step_selection(int count)
{
  Ref<uint> repeat = G<uint>(0x06075330);
  repeat = repeat + 1;
  if ((pressed() & 0x4000) != 0 || ((held() & 0x4000) != 0 && repeat > 5)) {
    repeat = 0;
    selection() = f_06063c38(count, selection() + count - 1);
    hook(0x78)(0x61);
  }
  else if ((pressed() & 0x8000) != 0 || ((held() & 0x8000) != 0 && repeat > 5)) {
    repeat = 0;
    selection() = f_06063c38(count, selection() + 1);
    hook(0x78)(0x61);
  }
}

// Left picks 0, right picks 1 (a YES / NO pair).
void pick_yes_no()
{
  if ((pressed() & 0x4000) != 0) {
    selection() = 0;
    hook(0x78)(0x61);
  }
  else if ((pressed() & 0x8000) != 0) {
    selection() = 1;
    hook(0x78)(0x61);
  }
}

}  // namespace

// 0x060680a8 (screen 0x20): set up the internal-clock check: display off, planes hidden, the planes' maps cleared,
// the screen drawn (0x0606C5C6), scroll planes reset, selection 0 (YES), then screen 0x21.
void f_060680a8()
{
  hook(0x18)(0);
  hook(0x20)(4, 0);
  hook(0x20)(8, 0);
  hook(0x20)(0x10, 0);
  hook(0x20)(0x20, 0);
  hook(0x3c)(0x100, 7);
  hook(0x3c)(0x10, 1);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x80, 0x40);
  f_0606989a(8, 0x80, 0, 0x80, 0x40);
  f_0606c5c6();
  hook(0x28)(0x10);
  hook(0x30)(0, 0, 0);
  hook(0x28)(8);
  hook(0x30)(0, 0, 0);
  hook(0x64)(0x10000, 0x10000);
  hook(0x2c)();
  hook(0x20)(8, 1);
  hook(0x20)(0x10, 1);
  hook(0x18)(1);
  selection() = 0;
  state() = 0x21;
}

// 0x06068178: draw a packed BCD byte as two digits at (x, y) and (x + 3, y).
void f_06068178(byte param_1, int param_2, undefined4 param_3)
{
  f_0606c884((int)(uint)param_1 >> 4, param_2, (int)param_3);
  f_0606c884(param_1 & 0xf, param_2 + 3, (int)param_3);
}

// 0x060681d4 (screen 0x21): the internal-clock check: the clock (service +0x1D4) drawn as year, month, day,
// hour:minute; left picks YES (0), right NO (1); Start/A/C: a 40-field wait, then YES goes to screen 0x23
// (longitude), NO to 0x22. Returns r0 as the SH-2 code leaves it (the selection when confirmed, else 0x414).
int f_060681d4()
{
  const uint clock = service(0x1d4)();
  f_06068178((byte)G<sbyte>(clock + 6), 0x19, 0x24);
  f_06068178((byte)G<sbyte>(clock + 5), 0x1f, 0x24);
  const int month = G<uchar>(clock + 4) & 0xf;
  f_0606c884(f_06063b54(10, month), 0x28, 0x24);
  f_0606c884(f_06063c38(10, month), 0x2b, 0x24);
  f_06068178((byte)G<sbyte>(clock + 3), 0x31, 0x24);
  f_06068178((byte)G<sbyte>(clock + 2), 0x3a, 0x24);
  f_0606c884(10, 0x40, 0x24);
  f_06068178((byte)G<sbyte>(clock + 1), 0x43, 0x24);
  pick_yes_no();
  f_0606c912(0, f_06063c38(2, selection() + 1));
  f_0606c912(1, selection());
  int result = 0x414;
  if ((pressed() & 0xe00) != 0) {
    G<int>(0x06075294) = 0x28;
    hook(0x78)(99);
    result = selection();
    state() = result == 0 ? 0x23 : 0x22;
  }
  return result;
}

// 0x06068324 (screen 0x22, no Ghidra function): the clock check answered NO: after the countdown at 0x06075294,
// service +0x204 with 1.
void f_06068324()
{
  Ref<int> timer = G<int>(0x06075294);
  timer = timer - 1;
  if (timer > 0) {
    return;
  }
  service(0x204)(1);
}

// 0x06068342 (screen 0x23): set up the longitude screen (as 0x060680A8, drawn by 0x0606C74C), selection 7, then
// screen 0x24.
void f_06068342()
{
  hook(0x18)(0);
  hook(0x20)(4, 0);
  hook(0x20)(8, 0);
  hook(0x20)(0x10, 0);
  hook(0x20)(0x20, 0);
  hook(0x3c)(0x100, 7);
  hook(0x3c)(0x10, 1);
  f_0606989a(4, 0, 0, 0x58, 0x40);
  f_0606989a(8, 0, 0, 0x80, 0x40);
  f_0606989a(8, 0x80, 0, 0x80, 0x40);
  f_0606c74c();
  hook(0x28)(0x10);
  hook(0x30)(0, 0, 0);
  hook(0x28)(8);
  hook(0x30)(0, 0, 0);
  hook(0x2c)();
  hook(0x20)(4, 1);
  hook(0x20)(8, 1);
  hook(0x20)(0x10, 1);
  hook(0x18)(1);
  selection() = 7;
  f_0606c848(1, 7);
  state() = 0x24;
}

// 0x06068418 (screen 0x24): "Select longitude you live in": B goes back to the clock check (0x060680A8); left/right
// move over 24 longitudes; Start stores it at 0x06004E68 and goes to screen 0x25 (nationality).
void f_06068418()
{
  if ((pressed() & 0x100) != 0) {
    hook(0x78)(99);
    f_060680a8();
    return;
  }
  const int old = selection();
  step_selection(24);
  f_0606c848(old, selection());
  f_0606ca8e();
  if ((pressed() & 0x800) != 0) {
    state() = 0x25;
    G<char>(0x06004e68) = (char)selection();
    selection() = 1;
    hook(0x78)(99);
  }
}

// 0x0606853c (screen 0x25): set up the nationality screen (0x0606C6D4(1), 0x0606CB64), then screen 0x26.
void f_0606853c()
{
  hook(0x18)(0);
  f_0606c6d4(1);
  f_0606cb64(selection() + 1, selection());
  hook(0x18)(1);
  state() = 0x26;
}

// 0x060685a0 (screen 0x26): "Select your nationality": B goes back to the longitude screen (0x24, its selection
// from 0x06004E68); left/right move over 46 choices; Start stores it at 0x06004E69 and goes to screen 0x27.
void f_060685a0()
{
  if ((pressed() & 0x100) != 0) {
    hook(0x18)(0);
    state() = 0x24;
    selection() = G<sbyte>(0x06004e68);
    f_0606c6d4(0);
    hook(0x18)(1);
    return;
  }
  const int old = selection();
  step_selection(46);
  f_0606cb64(old, selection());
  f_0606ca8e();
  if ((pressed() & 0x800) != 0) {
    hook(0x78)(99);
    state() = 0x27;
    G<char>(0x06004e69) = (char)selection();
  }
}

// 0x0606869c (screen 0x27): set up "Are you sure?" (0x0606C9CC), selection 0 (YES), then screen 0x28.
void f_0606869c()
{
  f_0606c9cc();
  selection() = 0;
  state() = 0x28;
}

// 0x060686f4 (screen 0x28): "Are you sure?": left YES, right NO; Start/A/C: YES goes to screen 0x29 (a 20-field
// wait), NO back to the nationality screen (0x25, its selection from 0x06004E69).
void f_060686f4()
{
  pick_yes_no();
  f_0606ca10(0, f_06063c38(2, selection() + 1));
  f_0606ca10(1, selection());
  if ((pressed() & 0xe00) != 0) {
    hook(0x78)(99);
    G<int>(0x06075294) = 0x14;
    if (selection() == 0) {
      state() = 0x29;
    }
    else {
      f_0606c6d4(1);
      selection() = G<sbyte>(0x06004e69);
      state() = 0x25;
    }
  }
}

// 0x06068798 (screen 0x29): after the countdown at 0x06075294, end the first-run screens (0x060672BC, planes
// hidden) and pick the next screen by the clock (0x0606880C).
void f_06068798()
{
  Ref<int> timer = G<int>(0x06075294);
  timer = timer - 1;
  if (timer > 0) {
    return;
  }
  f_060672bc();
  hook(0x20)(4, 0);
  hook(0x20)(8, 0);
  hook(0x20)(0x10, 0);
  f_0606880c(1);
}

// 0x0606880c: the date-limited events: from the local date (0x06068A48, packed 0xYYYYMMDD with a binary month, and
// the hour) pick screen 0x2A with the event number at 0x06075334 (0-2 before an event, 4-6 on its day with the mode
// at 0x06006B90) while its counter (0x06004E6C/70/74) is under 0x5A0, else screen 0; 0x06006BF8 counts the events
// past. param_1 (or 0x06002004 clear and the date in the event's last week) allows the before-event entries.
void f_0606880c(int param_1)
{
  SatStack frame;
  const Ptr<uint> date_p = frame.alloc<uint>();
  const Ptr<short> hour_p = frame.alloc<short>(2);
  f_06068a48(date_p, hour_p);
  const uint date = date_p[0];
  const auto hour = [&] { return (int)(short)hour_p[0]; };
  const bool locked = G<char>(0x06002004) != 0;
  if (date < 0x19980402 || (date == 0x19980402 && hour() < 9)) {
    state() = 0x2a;
    if (date < 0x19970c25 || (date == 0x19970c25 && hour() < 12)) {
      if (!locked && (0x19970c18 < date || param_1 != 0) && G<int>(0x06004e6c) < 0x5a0) {
        G<int>(0x06075334) = 0;
      }
      else {
        state() = 0;
      }
    }
    else if ((date == 0x19970c25 && hour() >= 12) || (date == 0x19970c26 && hour() < 12)) {
      if (G<int>(0x06004e6c) < 0x5a0) {
        G<int>(0x06075334) = 4;
        G<char>(0x06006b90) = 1;
      }
      else {
        state() = 0;
      }
    }
    else if (date < 0x19980214 || (date == 0x19980214 && hour() < 0)) {
      if (!locked && (0x19980207 < date || param_1 != 0) && G<int>(0x06004e70) < 0x5a0) {
        G<int>(0x06075334) = 1;
      }
      else {
        state() = 0;
      }
    }
    else if ((date == 0x19980214 && hour() >= 0) || (date == 0x19980215 && hour() < 0)) {
      if (G<int>(0x06004e70) < 0x5a0) {
        G<int>(0x06075334) = 5;
        G<char>(0x06006b90) = 2;
      }
      else {
        state() = 0;
      }
    }
    else if (date < 0x19980401 || (date == 0x19980401 && hour() < 9)) {
      if (!locked && (0x19980325 < date || param_1 != 0) && G<int>(0x06004e74) < 0x5a0) {
        G<int>(0x06075334) = 2;
      }
      else {
        state() = 0;
      }
    }
    else if (G<int>(0x06004e74) < 0x5a0) {
      G<int>(0x06075334) = 6;
      G<char>(0x06006b90) = 3;
    }
  }
  else {
    state() = 0;
  }
  G<char>(0x06006bf8) = 0;
  if ((date == 0x19980402 && hour() >= 9) || date > 0x19980402) {
    G<char>(0x06006bf8) = 3;
  }
  else if ((date == 0x19980215 && hour() >= 0) || date > 0x19980215) {
    G<char>(0x06006bf8) = 2;
  }
  else if ((date == 0x19970c26 && hour() >= 12) || date > 0x19970c26) {
    G<char>(0x06006bf8) = 1;
  }
}

// 0x06068a48: the local date and hour: the clock (service +0x1D4) as 0xYYYYMMDD in *param_1 (BCD year and day,
// binary month) and the hour in *param_2, shifted by the longitude (0x06004E68) to the game's zone (+20 - lon % 24),
// the date moved a day when the hour wraps (only the 31 March / 1 April 1998 step is calendar-aware).
void f_06068a48(Ptr<uint> param_1, Ptr<short> param_2)
{
  const uint clock = service(0x1d4)();
  param_1[0] = (uint)G<uchar>(clock + 6);
  param_1[0] = (uint)G<uchar>(clock + 5) + (param_1[0] << 8);
  param_1[0] = (uint)(G<uchar>(clock + 4) & 0xf) + (param_1[0] << 8);
  param_1[0] = (uint)G<uchar>(clock + 3) + (param_1[0] << 8);
  const uint h = G<uchar>(clock + 2);
  param_2[0] = (short)((h >> 4) * 10 + (h & 0xf));
  const int shift = f_06063c38(24, G<sbyte>(0x06004e68));
  param_2[0] = (short)(param_2[0] - shift + 20);
  if (param_2[0] < 0) {
    param_2[0] = (short)(param_2[0] + 24);
    if (param_1[0] == 0x19980401) {
      param_1[0] = 0x19980331;
    }
    else {
      param_1[0] = param_1[0] - 1;
    }
  }
  else if (param_2[0] > 23) {
    param_2[0] = (short)(param_2[0] - 24);
    if (param_1[0] == 0x19980331) {
      param_1[0] = 0x19980401;
    }
    else {
      param_1[0] = param_1[0] + 1;
    }
  }
}

// 0x06068afe: set up a screen: call 0x06006018 (0), clear the four masks with 0x06006020, set
// three 0x0600603c pairs, run 0x0600601c, f_0606cba2 on the word at 0x06075334, the masks 0x10 and 8 with
// 0x06006028/0x06006030, 0x06006064 (0x10000, 0x10000), 0x0600602c, re-enable masks 0x10 and 8, call 0x06006018 (1),
// set the screen word 0x060630bc to 0x2b and clear the countdown 0x06075294.
void f_06068afe()
{
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x06006020)}(4, 0);
  CodeRef{G<uint>(0x06006020)}(8, 0);
  CodeRef{G<uint>(0x06006020)}(0x10, 0);
  CodeRef{G<uint>(0x06006020)}(0x20, 0);
  CodeRef{G<uint>(0x0600603c)}(0x100, 7);
  CodeRef{G<uint>(0x0600603c)}(0x10, 1);
  CodeRef{G<uint>(0x0600603c)}(8, 2);
  CodeRef{G<uint>(0x0600601c)}();
  f_0606cba2(G<uint>(0x06075334));
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0, 0);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006030)}(0, 0, 0);
  CodeRef{G<uint>(0x06006064)}(0x00010000, 0x00010000);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006020)}(0x10, 1);
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x060630bc) = 0x2b;
  G<int>(0x06075294) = 0;
}

// 0x06068bd8: count up 0x06075294 (jumped to 0x708 after 0x78 steps once any pad bit of 0x06006614 is set); at 900 play
// sound 99, set the countdown to 20 and the screen word 0x060630bc to 0x2c.
void f_06068bd8()
{
  G<int>(0x06075294) = G<int>(0x06075294) + 1;
  if (G<int>(0x06075294) > 0x78 && G<short>(0x06006614) != 0) {
    G<int>(0x06075294) = 0x708;
  }
  if (G<int>(0x06075294) > 899) {
    CodeRef{G<uint>(0x06006078)}(99);
    G<int>(0x06075294) = 0x14;
    G<int>(0x060630bc) = 0x2c;
  }
}

// 0x06068c18: count down 0x06075294; when it is below 1 clear masks 4, 8 and 0x10 with 0x06006020 and set the screen word
// 0x060630bc to 0.
void f_06068c18()
{
  G<int>(0x06075294) = G<int>(0x06075294) - 1;
  if (G<int>(0x06075294) < 1) {
    CodeRef{G<uint>(0x06006020)}(4, 0);
    CodeRef{G<uint>(0x06006020)}(8, 0);
    CodeRef{G<uint>(0x06006020)}(0x10, 0);
    G<int>(0x060630bc) = 0;
  }
}

// 0x06068c68: copy param_3 words from param_2 to param_1.
void f_06068c68(Ptr<undefined2> param_1, Ptr<undefined2> param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    param_1[i] = (undefined2)param_2[i];
  }
}

// 0x06068c84: fill param_3 words at param_1 with param_2.
void f_06068c84(Ptr<undefined2> param_1, undefined2 param_2, int param_3)
{
  for (int i = 0; i < param_3; i++) {
    param_1[i] = param_2;
  }
}

// 0x06068c9c: set up the two sets of four sprite commands (0x34 bytes each at 0x06075338 and 0x06075408): their
// quads from 0x06073CA0 / 0x06073C98, their words from the tables 0x060633A4 / 0x060633AC, bytes 0x1A and 0x10;
// the slide offset and speed (0x060754D8, 0x060754DC) cleared.
void f_06068c9c()
{
  for (int i = 0; i < 4; i++) {
    const uint off = (uint)(i * 0x34) & 0xff;
    f_06068d3a(P<int>(0x0607533c + off), P<int>(0x06073ca0), P<int>(0x06073c98));
    f_06068d3a(P<int>(0x0607540c + off), P<int>(0x06073ca0), P<int>(0x06073c98));
  }
  for (int i = 0; i < 4; i++) {
    const uint off = (uint)(i * 0x34) & 0xff;
    G<ushort>(0x06075338 + off) = G<ushort>(0x060633a4 + i * 2);
    G<uchar>(0x0607533a + off) = 0x1a;
    G<uchar>(0x0607533b + off) = 0x10;
    G<ushort>(0x06075408 + off) = G<ushort>(0x060633ac + i * 2);
    G<uchar>(0x0607540a + off) = 0x1a;
    G<uchar>(0x0607540b + off) = 0x10;
  }
  G<int>(0x060754d8) = 0;
  G<int>(0x060754dc) = 0;
}

// 0x06068d3a: the four corners of a rectangle at param_2 (x, y, z) of size param_3 (w, h) into param_1 (four x, y,
// z triples: top-left, top-right, bottom-right, bottom-left; y grows upwards).
void f_06068d3a(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  const int z = param_2[2];
  param_1[11] = z;
  param_1[8] = z;
  param_1[5] = z;
  param_1[2] = z;
  param_1[0] = param_2[0];
  param_1[1] = param_2[1];
  param_1[3] = param_2[0] + param_3[0] - 1;
  param_1[4] = param_2[1];
  param_1[6] = param_2[0] + param_3[0] - 1;
  param_1[7] = param_2[1] - param_3[1] + 1;
  param_1[9] = param_2[0];
  param_1[10] = param_2[1] - param_3[1] + 1;
}

// 0x06068d8e: slide the two sets of sprite commands one step (param_1 1: left, 2: right, 0: none) with the offset
// 0x060754D8 and the speed 0x060754DC (eased in and out; at the end both are cleared and 0 is returned, else
// param_1); the shown set (0x06004E5B) and the incoming one placed 0x15E0000 apart, each command transformed by
// M2E_STCF's hook +0x44, then the palette cycled (0x06068F58).
int f_06068d8e(int param_1)
{
  Ref<int> offset = G<int>(0x060754d8);
  Ref<int> speed = G<int>(0x060754dc);
  // (at 60, game/rate.h: the offset and the spread move in half steps, 14 and 10 of them: the slide's 12 ticks)
  if (param_1 == 1) {
    if (offset > -0x15e0000) {
      offset = offset - rate::half(0x320000);
      speed = speed + rate::half(0x80000);
      if (speed >= 0x280000) {
        speed = 0x280000;
      }
    }
    else {
      speed = speed - rate::half(0x80000);
      if (speed <= 0) {
        param_1 = 0;
        speed = 0;
        offset = 0;
      }
    }
  }
  else if (param_1 == 2) {
    if (offset < 0x15e0000) {
      offset = offset + rate::half(0x320000);
      speed = speed - rate::half(0x80000);
      if (speed <= -0x280000) {
        speed = -0x280000;
      }
    }
    else {
      speed = speed + rate::half(0x80000);
      if (speed >= 0) {
        param_1 = 0;
        speed = 0;
        offset = 0;
      }
    }
  }
  uint shown = 0x06075338;
  uint other = 0x06075408;
  if (G<char>(0x06004e5b) == 0) {
    shown = 0x06075408;
    other = 0x06075338;
  }
  SatStack frame;
  const Ptr<int> pos = frame.alloc<int>(3);
  pos[0] = G<int>(0x06073ca0) + offset;
  pos[1] = G<int>(0x06073ca4);
  pos[2] = G<int>(0x06073ca8);
  for (uint p = shown; p < shown + 0xd0; p += 0x34) {
    pos[0] = pos[0] + speed;
    f_06068d3a(P<int>(p + 4), pos, P<int>(0x06073c98));
  }
  if (param_1 == 1) {
    pos[0] = G<int>(0x06073ca0) + offset + 0x15e0000;
  }
  else {
    pos[0] = G<int>(0x06073ca0) + offset - 0x15e0000;
  }
  for (uint p = other; p < other + 0xd0; p += 0x34) {
    pos[0] = pos[0] + speed;
    f_06068d3a(P<int>(p + 4), pos, P<int>(0x06073c98));
  }
  uint step = 0x9c;
  for (int i = 3; i >= 0; i--) {
    const uint off = step & 0xff;
    CodeRef{G<uint>(0x060d0044)}(0x06075338 + off, 0x0607533c + off, 0, 0x400);
    CodeRef{G<uint>(0x060d0044)}(0x06075408 + off, 0x0607540c + off, 0, 0x400);
    step += 0xcc;
  }
  f_06068f58();
  return param_1;
}

// 0x06068f58: cycle 16 colours: the words from offset 0x44 of block 14 of the data at 0x00230000, each brightened by
// a triangle wave of the counter 0x06075760 (period 14), into 0x060756E0, loaded to colour RAM (hook +0x38, 0x420);
// the counter steps.
void f_06068f58()
{
  // (60 Hz, game/rate.h: the counter steps per tick, after the even step's load; the odd step's colours lie halfway
  // from that load's to this one's, where the wave climbs or falls by one (two levels a tick, one a step); across its
  // jumps (7 to -1, -6 to 0) the even step's stay)
  const auto wave = [](int count) {
    int k = f_06063c38(14, count);
    return k > 7 ? 7 - k : k;
  };
  const int count = G<int>(0x06075760);
  int bright = wave(count) * 2;
  if (rate::halves() && !rate::full() && count > 0) {
    const int last = wave(count - 1);
    const int now = wave(count);
    bright = (now - last == 1 || last - now == 1) ? last + now : last * 2;
  }
  int off = 0x44;
  for (uint p = 0x060756e0; p < 0x06075700; p += 2) {
    const int block = f_06069392(0x00230000, 14);
    G<ushort>(p) = G<ushort>(block + off);
    G<ushort>(p) = (ushort)f_06068fda(G<ushort>(p), bright);
    off += 2;
  }
  hook(0x38)(0x420, 0x10, 0x060756e0);
  if (rate::full()) G<int>(0x06075760) = G<int>(0x06075760) + 1;  // (per tick at 60, game/rate.h)
}

// 0x06068fda: an RGB555 colour with param_2 added to each component, clamped to 0-31.
uint f_06068fda(uint param_1, int param_2)
{
  int r = (int)(param_1 & 0x1f) + param_2;
  int g = (int)(param_1 >> 5 & 0x1f) + param_2;
  int b = (int)(param_1 >> 10 & 0x1f) + param_2;
  if (r > 0x1f) r = 0x1f;
  if (g > 0x1f) g = 0x1f;
  if (b > 0x1f) b = 0x1f;
  if (r < 0) r = 0;
  if (g < 0) g = 0;
  if (b < 0) b = 0;
  return (uint)(g << 5 | b << 10 | r);
}

}  // namespace spe::game
