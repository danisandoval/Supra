// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06064000-0x06064FFF, in address order. The screen handlers are reached through the table at 0x06063008, indexed
// by the screen word 0x060630BC; 1.BIN's routines through its service table at 0x06006000.
#include <bit>
#include <cstdint>

#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The service table slot at 0x06006000 + offset (filled by 1.BIN's 0x060205B4).
CodeRef hook(uint offset)
{
  return CodeRef{G<uint>(0x06006000 + offset)};
}

// The title fade level (0x060752AA, a signed word: -255 black ... 0 clear ... 255 white) handed to the colour offset
// routine (service +0xD8, 0x0603BA90; it takes five arguments, r4-r7 and one on the stack).
void apply_fade()
{
  const short level = G<short>(0x060752aa);
  f_0603ba90(0, 0x11c, level, level, level);
}

// The title's blend (0x06064F50) at 60 (game/rate.h): its step 0x0607529A moves one eighth a tick, so a field moves
// one sixteenth, kept host side (the game's word is its whole eighths: rounded down going up, up going down, so a run
// still takes 8 ticks and flips the page 0x06004E5B on the tick it does at 30); drawn in sixteenths (0x06069048's).
int blend16 = 0;

// 0x06069048's blend of blocks 1 and 2 of 0x00230000 by `sixteenths` / 16 (the game's: by eighths), into 0x060754E0
// and to colour RAM. Even sixteenths give exactly the game's colours (the same truncating divide).
void blend_sixteenths(int sixteenths)
{
  uint a = (uint)f_06069392(0x00230000, 1) + 4;
  uint b = (uint)f_06069392(0x00230000, 2) + 4;
  uint dst = 0x060754e0;
  for (int n = 0x100; n != 0; n--) {
    const uint ca = G<ushort>(a);
    const uint cb = G<ushort>(b);
    int colour = (int)(ca & 0x1f) + f_06063b54(16, sixteenths * ((int)(cb & 0x1f) - (int)(ca & 0x1f)));
    const int ag = (int)((ca & 0x3e0) >> 5);
    const int bg = (int)((cb & 0x3e0) >> 5);
    colour |= (f_06063b54(16, sixteenths * (bg - ag)) + ag) << 5;
    const int ab = f_0606421e((int)(ca & 0x7c00)) & 0xffff;
    const int bb = f_0606421e((int)(cb & 0x7c00)) & 0xffff;
    colour |= (f_06063b54(16, sixteenths * (bb - ab)) + ab) << 10;
    G<ushort>(dst) = (ushort)colour;
    a += 2;
    b += 2;
    dst += 2;
  }
  hook(0x38)(0x600, 0x100, 0x060754e0);
}

void blend_half_step(bool running)
{
  const int step = G<signed char>(0x0607529a);
  const bool up = G<signed char>(0x06004e5b) == 0;
  if ((up ? blend16 >> 1 : (blend16 + 1) >> 1) != step) blend16 = step * 2;  // (set elsewhere: from its eighths)
  if (!running) {
    G<signed char>(0x06075299) = G<signed char>(0x06004e5b);
  }
  else if (G<signed char>(0x06075299) == G<signed char>(0x06004e5b)) {
    if (up) {
      if (++blend16 >= 16) {
        blend16 = 16;
        G<signed char>(0x06004e5b) = 1;
      }
      G<signed char>(0x0607529a) = (signed char)(blend16 >> 1);
    }
    else {
      if (--blend16 <= 0) {
        blend16 = 0;
        G<signed char>(0x06004e5b) = 0;
      }
      G<signed char>(0x0607529a) = (signed char)((blend16 + 1) >> 1);
    }
  }
  blend_sixteenths(blend16);
}

}  // namespace

// 0x06064088: r0 shifted right logically by r1 (a negative count leaves it, a count of 32 or more gives 0). The SH-2
// does it with a jump table into a cascade of single shifts.
uint f_06064088(uint value, uint shift)
{
  const int s = int(shift);
  if (s < 0) return value;
  if (s >= 32) return 0;
  return value >> s;
}

// 0x0606421e: r0 >> 10 (arithmetic; ten shar).
int f_0606421e(int value)
{
  return value >> 10;
}

// 0x06064274: memmove(dst, src, n), byte by byte; overlapping ranges are copied in the safe direction.
Ptr<undefined1> f_06064274(Ptr<undefined1> dst, Ptr<undefined1> src, uint n)
{
  if (dst == src) return dst;
  if (dst < src) {
    for (uint i = 0; i < n; ++i) mem().w8(dst.addr + i, mem().r8(src.addr + i));
  } else {
    for (uint i = n; i-- > 0;) mem().w8(dst.addr + i, mem().r8(src.addr + i));
  }
  return dst;
}

// 0x060642b8: memset(dst, value, n); returns dst.
Ptr<undefined1> f_060642b8(Ptr<undefined1> dst, undefined1 value, uint n)
{
  for (uint i = 0; i < n; ++i) mem().w8(dst.addr + i, value);
  return dst;
}

// 0x060642d0: a double (high and low word, the two stack arguments) truncated to a 32-bit integer. The value is 0
// below 1.0 and from 2^84 up; otherwise the integer part, kept to its low 32 bits, with the sign applied.
int f_060642d0(uint hi, uint lo)
{
  int e = int((hi >> 20) & 0x7ff) - 0x3ff;
  if (e < 0 || e > 83) return 0;
  uint r0 = (hi & 0xfffff) | 0x100000;  // mantissa high part with the hidden bit
  uint r1 = lo;
  e -= 20;
  if (e >= 0) {
    if (e >= 32) {
      r0 = r1;
      e -= 32;
      for (; e > 0; --e) r0 <<= 1;
    } else {
      for (; e > 0; --e) {
        r0 = (r0 << 1) | (r1 >> 31);
        r1 <<= 1;
      }
    }
  } else {
    for (int k = -e; k > 0; --k) r0 >>= 1;
  }
  if ((hi & 0x80000000u) != 0) r0 = 0u - r0;
  return int(r0);
}

// 0x0606435c: a signed 32-bit integer (r0) converted to single-precision float bits (returned in r0), rounded to
// nearest even; the native conversion does the same.
uint f_0606435c(int value)
{
  return std::bit_cast<uint>(float(value));
}

// 0x06064458: double multiply (soft-float): *out = a * b, the two doubles given as high and low words. A NaN input,
// or infinity times zero, gives the NaN 0x7FF00000:00000001 (positive); infinity times a non-zero gives a signed
// infinity; the rest is the IEEE product (round to nearest even, overflow to infinity, underflow to signed zero).
void f_06064458(Ptr<uint> out, uint a_hi, uint a_lo, uint b_hi, uint b_lo)
{
  const uint sign = (a_hi ^ b_hi) & 0x80000000u;
  const uint ea = (a_hi >> 20) & 0x7ff, eb = (b_hi >> 20) & 0x7ff;
  const bool a_mant_zero = (a_hi & 0xfffff) == 0 && a_lo == 0;
  const bool b_mant_zero = (b_hi & 0xfffff) == 0 && b_lo == 0;
  const bool a_zero = ea == 0 && a_mant_zero;
  const bool b_zero = eb == 0 && b_mant_zero;
  const uint inf_hi = sign | 0x7ff00000u;
  bool nan = false, inf = false;
  if (ea == 0x7ff) {
    if (!a_mant_zero) nan = true;
    else if (eb == 0x7ff) nan = !b_mant_zero;
    else if (b_zero) nan = true;
    else inf = true;
  } else if (eb == 0x7ff) {
    if (!b_mant_zero || a_zero) nan = true;
    else inf = true;
  }
  if (nan) {
    out[0] = 0x7ff00000u;
    out[1] = 1;
    return;
  }
  if (inf) {
    out[0] = inf_hi;
    out[1] = 0;
    return;
  }
  const double a = std::bit_cast<double>((uint64_t(a_hi) << 32) | a_lo);
  const double b = std::bit_cast<double>((uint64_t(b_hi) << 32) | b_lo);
  const uint64_t r = std::bit_cast<uint64_t>(a * b);
  out[0] = uint(r >> 32);
  out[1] = uint(r);
}

// 0x060645c8: single-precision float bits (r0) widened to a double stored at *out (high word, then low word). A NaN
// gives 0x7FF00000:00000001; zero, infinity and denormals keep their sign and value.
void f_060645c8(uint bits, Ptr<uint> out)
{
  if (((bits >> 23) & 0xff) == 0xff && (bits << 9) != 0) {
    out[0] = 0x7ff00000u;
    out[1] = 1;
    return;
  }
  const uint64_t r = std::bit_cast<uint64_t>(double(std::bit_cast<float>(bits)));
  out[0] = uint(r >> 32);
  out[1] = uint(r);
}

// 0x06064650: strlen.
int f_06064650(Ptr<char> s)
{
  int n = 0;
  while (G<byte>(s.addr + std::uint32_t(n)) != 0) ++n;
  return n;
}

// 0x06064660: strncpy(dst, src, n): copies up to n characters and pads the rest of n with zeros.
Ptr<char> f_06064660(Ptr<char> dst, Ptr<char> src, uint n)
{
  uint i = 0;
  for (; i < n; ++i) {
    const std::uint8_t c = mem().r8(src.addr + i);
    if (c == 0) break;
    mem().w8(dst.addr + i, c);
  }
  for (; i < n; ++i) mem().w8(dst.addr + i, 0);
  return dst;
}

// 0x06064694: the front end's frame: the screen word 0x060630BC picks the handler in the table at 0x06063008. Screen
// 0x20 (the first-run entry) resets the pad repeat state and goes on to screen 0 or to 0x0606880C; any other screen
// first updates the pad repeat state (0x060647A8). Then the frame hook (service +0x24); returns the exit byte
// 0x060752A8 the handlers set.
int f_06064694()
{
  G<signed char>(0x060752a8) = 0;
  if (G<int>(0x060630bc) == 0x20) {
    f_060646fa();
    if (G<signed char>(0x06004e68) == -1) {
      G<int>(0x060630bc) = 0x20;
      G<signed char>(0x06004e68) = 0;
    }
    else if (G<signed char>(0x06002004) == 0) {
      f_0606880c(0);
    }
    else {
      G<int>(0x060630bc) = 0;
    }
  }
  else {
    f_060647a8();
  }
  // The internal-clock check (screens 0x20 set-up, 0x21 "CORRECT? YES NO") is not ported (owner, 2026-12-15): the
  // port goes on as YES does (0x21 with selection 0 moves straight to 0x23, the longitude screen's set-up; the B
  // button on longitude, which goes back to 0x20, lands here again). YES's 40-field timer 0x06075294 is set as YES
  // sets it; its click (sound 99 through hook +0x78) is not played, since no button was pressed. What the skipped
  // screens leave behind on the oracle (pass count, their blink counters) is debt B0002.
  if (G<int>(0x060630bc) == 0x20) {
    G<int>(0x06075294) = 0x28;
    G<int>(0x060630bc) = 0x23;
  }
  CodeRef{G<uint>(0x06063008 + (uint)G<int>(0x060630bc) * 4)}();
  hook(0x24)();
  return G<signed char>(0x060752a8);
}

// 0x060646fa: the pad repeat state cleared (the two repeated-press words 0x060752D0, the last held words 0x060752D6 =
// 0xFFFF) and the front end's button masks set (0x060752BE-0x060752CE; 0x060752CE = 0xF000, the repeating keys).
void f_060646fa()
{
  G<ushort>(0x060752d0) = 0;
  G<ushort>(0x060752d2) = 0;
  G<ushort>(0x060752d6) = 0xffff;
  G<ushort>(0x060752d8) = 0xffff;
  G<ushort>(0x060752be) = 0xe00;
  G<ushort>(0x060752c0) = 0x100;
  G<ushort>(0x060752c2) = 0x1000;
  G<ushort>(0x060752c4) = 0x2000;
  G<ushort>(0x060752c8) = 0x4000;
  G<ushort>(0x060752c6) = 0x8000;
  G<ushort>(0x060752cc) = 8;
  G<ushort>(0x060752ca) = 0x80;
  G<ushort>(0x060752ce) = 0xf000;
}

// 0x060647a8: the pad repeat for both pads: each pad's presses (0x06006614) copied to 0x060752D0; while a repeating
// key (mask 0x060752CE) stays held as it was last frame (0x06006610 against 0x060752D6), its counter (0x060752D4)
// counts up and past 6 it restarts and the held keys count as pressed again.
void f_060647a8()
{
  if (!rate::full()) {  // (the odd pass at 60: no pads read, no presses; the repeat counts per tick, game/rate.h)
    G<ushort>(0x060752d0) = 0;
    G<ushort>(0x060752d2) = 0;
    return;
  }
  ushort held[2];
  for (int i = 0; i < 2; i++) {
    held[i] = G<ushort>(0x06006610 + i * 2);
    const uint pressed = 0x060752d0 + i * 2;
    G<ushort>(pressed) = G<ushort>(0x06006614 + i * 2);
    const ushort mask = G<ushort>(0x060752ce);
    const uint counter = 0x060752d4 + i;
    if ((G<ushort>(pressed) & mask) != 0) {
      G<signed char>(counter) = 0;
    }
    else if ((held[i] & mask) == (G<ushort>(0x060752d6 + i * 2) & mask)) {
      G<signed char>(counter) = (signed char)(G<signed char>(counter) + 1);
      if (G<signed char>(counter) > 6) {
        G<signed char>(counter) = 0;
        G<ushort>(pressed) = (ushort)(G<ushort>(pressed) | (held[i] & G<ushort>(0x060752ce)));
      }
    }
    G<ushort>(0x060752d6 + i * 2) = held[i];
  }
}

// 0x0606486a: once (flag 0x06006B00): the four cars' model files (SUPRA/OPEL/ALFA/BENZ.MFD, names at 0x06073C40..)
// loaded (service +0xF8) and handed to +0x38(0, 0x400, 0x0607F000), then SPIDER.MFD to +0x38(0x500, 0x100,
// 0x0607F000), each followed by +0x24 and +0x7C(2).
void f_0606486a()
{
  if (G<signed char>(0x06006b00) == 1) return;
  G<signed char>(0x06006b00) = 1;
  hook(0xf8)(0x06073c40);
  hook(0xf8)(0x06073c4c);
  hook(0xf8)(0x06073c58);
  hook(0xf8)(0x06073c64);
  hook(0x38)(0, 0x400, 0x0607f000);
  hook(0x24)();
  hook(0x7c)(2);
  hook(0xf8)(0x06073c70);
  hook(0x38)(0x500, 0x100, 0x0607f000);
  hook(0x24)();
  hook(0x7c)(2);
}

// 0x0606492c (screen 0): the front end's set-up: the car models (0x0606486A), the menu state from the options
// (0x06064AB2, 0x06064B80), the backdrop (0x06069142 ... 0x06068C9C), NBG3's map cleared, then the first screen: 3
// (0x06002005 set or 0x060757E4 = 2), 7 (0x06006724 set), 5 (back from a game), or 1 (first start; 0x06002004 set).
void f_0606492c()
{
  G<signed char>(0x060752bc) = 0;
  if (G<signed char>(0x06002004) == 0 || G<int>(0x060757e4) == 2) {
    hook(0x18)(0);
  }
  if (G<signed char>(0x06002004) == 0 || G<int>(0x06006948) != 0) {
    G<int>(0x06006948) = 0;
  }
  f_0606486a();
  f_06064ab2();
  f_06064b80();
  f_06069142(G<signed char>(0x0607529a), 1);
  hook(0x18)(0);
  hook(0x7c)(2);
  hook(0x11c)();
  f_060691c4();
  f_060698fc(0);
  // The service slot +0x114 takes eight arguments (r4-r7 and four on the stack); 0x060205B4 sets it to 0x0603B960.
  f_0603b960(0, 0, 0, 0, 0, 0x70, 0x2bf, 0x70);
  CodeRef{G<uint>(0x060d0060)}(0);
  f_06068c9c();
  G<int>(0x0600632c) = 2;
  G<int>(0x06006548) = 2;
  for (int i = 0; i < 0x40; i++) {
    G<uint>(0x25e5e000 + i * 4) = 0;
  }
  if (G<uchar>(0x06002005) == 1) {
    f_06069218();
    G<uchar>(0x06002005) = 0;
    G<int>(0x060630bc) = 3;
  }
  else if (G<int>(0x06006724) == 1) {
    G<int>(0x060630bc) = 7;
    G<int>(0x06006724) = 0;
  }
  else {
    f_06069218();
    if (G<uchar>(0x06002004) == 1) {
      if (G<int>(0x060757e4) == 2) {
        G<int>(0x060630bc) = 3;
      }
      else {
        if (G<int>(0x060757f8) == 4) G<short>(0x060752aa) = 0;
        G<int>(0x060630bc) = 5;
      }
    }
    else {
      G<uchar>(0x06002004) = 1;
      G<int>(0x060630bc) = 1;
    }
  }
}

// 0x06064ab2: the menu's option bytes from the game's settings block (0x06004E37.. into the entries at
// 0x060630C0, 20 bytes apart), and the three 20-byte name records at 0x06004E84 into 0x060634C8 + 30 (50 apart).
void f_06064ab2()
{
  for (int i = 0; i < 2; i++) {
    const uint entry = 0x060630c0 + (uint)(signed char)(i * 20);
    G<uchar>(entry) = G<uchar>(0x06004e37 + i);
    G<uchar>(entry + 2) = G<uchar>(0x06004e3c + i);
  }
  G<uchar>(0x060630c8) = G<uchar>(0x06004e3f);
  G<uchar>(0x060630d8) = G<uchar>(0x06004e63);
  G<uchar>(0x060630da) = G<uchar>(0x06004e64);
  G<uchar>(0x060630dc) = G<uchar>(0x06004e65);
  G<uchar>(0x060630e2) = G<uchar>(0x06004e66);
  signed char k = 0;
  for (uint dst = 0x060634c8; dst < 0x0606355e; dst += 50) {
    uint src = 0x06004e84 + k;
    uint out = dst + 30;
    for (int n = 0; n < 20; n++) {
      G<uchar>(out++) = G<uchar>(src++);
    }
    k = (signed char)(k + 20);
  }
}

// 0x06064b80: the front end's state cleared (screen 0, counters, fade -255) and the menu entries enabled from the
// settings (0x06004E16/0x06004E17 counts, 0x06006B90, 0x0600694C); the blend step 0x0607529A from 0x06004E5B.
void f_06064b80()
{
  G<int>(0x060630bc) = 0;
  G<int>(0x06075290) = 0;
  G<uchar>(0x06075298) = 0;
  G<uchar>(0x060752a1) = 0;
  G<uchar>(0x060752a2) = 0;
  G<uchar>(0x060752a3) = 0;
  G<uchar>(0x060752a4) = 0;
  G<uchar>(0x060752a7) = 0;
  G<short>(0x060752aa) = -255;
  const signed char e16 = extras::unlock_arcade();
  const signed char e17 = extras::unlock_saturn();
  G<uchar>(0x060630eb) = e16 >= 2 ? 1 : 0;
  G<uchar>(0x060630ec) = e16 >= 1 ? 1 : 0;
  G<uchar>(0x060630f3) = 0;
  if (e17 >= 1) G<uchar>(0x060630f3) = 1;
  G<uchar>(0x060630f5) = 1;
  G<uchar>(0x060630f9) = G<uchar>(0x06006b90) != 0 ? 1 : 0;
  if (e17 >= 2) {
    G<uchar>(0x0606310c) = 1;
    G<uchar>(0x0606310d) = G<int>(0x0600694c) == -3 ? 0 : 1;
  }
  G<uchar>(0x0607529a) = G<signed char>(0x06004e5b) == 0 ? 0 : 8;
}

// 0x06064c6c (screen 1): the first title picture: timer 120, NBG layers set (services +0x28, +0x64, +0x2C), the
// picture drawn (0x0606933A), fade at -255 (black), layers on (+0x20), then a fade in (0x060752A7 = 1) on screen 2.
void f_06064c6c()
{
  G<int>(0x06075294) = 0x78;
  hook(0x28)(8);
  hook(0x64)(0x10000, 0x10000);
  hook(0x2c)();
  f_0606933a(0, 0, 0, 0);
  G<short>(0x060752aa) = -255;
  apply_fade();
  hook(0x20)(8, 1);
  hook(0x20)(4, 0);
  hook(0x20)(0x10, 0);
  hook(0x18)(1);
  G<uchar>(0x060752a7) = 1;
  G<int>(0x060630bc) = 2;
}

// 0x06064ce2 (screen 2; Ghidra found no function here, ported from the disassembly): the first title picture shown:
// fade in (0x060752A7 = 1, +24 a frame up to 0), hold until the timer 0x06075294 runs out, then fade out (= 2, -24 a
// frame down to -255) and go on to screen 3.
// At 60 (game/rate.h) the fades take half steps and the hold counts per tick.
void f_06064ce2()
{
  const signed char state = G<signed char>(0x060752a7);
  if (state == 1) {
    G<short>(0x060752aa) = (short)(G<short>(0x060752aa) + rate::half(24));
    if (G<short>(0x060752aa) >= 0) {
      G<short>(0x060752aa) = 0;
      G<signed char>(0x060752a7) = 0;
    }
  }
  else if (state == 2) {
    G<short>(0x060752aa) = (short)(G<short>(0x060752aa) - rate::half(24));
    if (G<short>(0x060752aa) <= -255) {
      G<short>(0x060752aa) = -255;
      G<signed char>(0x060752a7) = 0;
      G<int>(0x060630bc) = 3;
    }
  }
  else if (rate::full()) {
    G<int>(0x06075294) = G<int>(0x06075294) - 1;
    if (G<int>(0x06075294) <= 0) G<signed char>(0x060752a7) = 2;
  }
  apply_fade();
}

// 0x06064d78 (screen 3): the title screen's set-up: timer 300, the logo (0x0606989A) and the title pictures
// (0x06069278) drawn, layers on, colour calculation (+0x3C), then a fade in on screen 4.
void f_06064d78()
{
  G<int>(0x06006be4) = 0;
  G<int>(0x06075294) = 300;
  f_0606989a(0x10, 0, 0, 0x58, 0x40);
  f_06069278(0, 0, 0, 0);
  hook(0x20)(4, 1);
  hook(0x20)(8, 0);
  hook(0x20)(0x10, 1);
  hook(0x18)(1);
  hook(0x3c)(0xff00, 4);
  G<uchar>(0x060752a7) = 1;
  G<int>(0x060630bc) = 4;
}

// 0x06064de0 (screen 4): the title screen: any of the two menu keys restarts the 300-frame timer; fade in, then
// wait: the backdrop picture changes every 40 frames of 0x06075290 (0x06069818), START goes to screen 7 (+0x78 sound
// 99, then +0x7C(30)), the timer running out fades out to white and ends the front end's frame with 0x060752A8 = 1
// (screen 5), or to black and screen 0x1C when 0x060752BC is set. The blend (0x06064F50) and the fade are applied every frame.
void f_06064de0()
{
  if (((G<ushort>(0x060752c8) | G<ushort>(0x060752c6)) & G<ushort>(0x06006614)) != 0) {
    G<int>(0x06075294) = 300;
  }
  // (at 60, game/rate.h: the fades in half steps; the backdrop's pulse, START and the timer per tick, on the even pass)
  const signed char state = G<signed char>(0x060752a7);
  if (state == 1) {
    G<short>(0x060752aa) = (short)(G<short>(0x060752aa) + rate::half(24));
    if (G<short>(0x060752aa) >= 0) {
      G<short>(0x060752aa) = 0;
      G<signed char>(0x060752a7) = 0;
    }
  }
  else if (state == 2) {
    if (G<signed char>(0x060752bc) == 1) {
      G<short>(0x060752aa) = (short)(G<short>(0x060752aa) - rate::half(24));
      if (G<short>(0x060752aa) <= -255) {
        G<short>(0x060752aa) = -255;
        G<signed char>(0x060752a7) = 0;
        G<signed char>(0x060752bc) = 0;
        G<int>(0x060630bc) = 0x1c;
      }
    }
    else {
      G<short>(0x060752aa) = (short)(G<short>(0x060752aa) + rate::half(24));
      if (G<short>(0x060752aa) >= 255) {
        G<short>(0x060752aa) = 255;
        G<signed char>(0x060752a7) = 0;
        f_06069818(0, 0);
        G<signed char>(0x060752a8) = 1;
        G<int>(0x060630bc) = 5;
      }
    }
  }
  else if (rate::full()) {
    const int phase = f_06063c38(40, G<int>(0x06075290));
    if (phase == 0) {
      f_06069818(0, 0);
    }
    else if (phase == 10) {
      f_06069818(0, 1);
    }
    if (G<signed char>(0x06075298) == 0) {
      if ((G<ushort>(0x06006614) & 0x800) != 0) {
        hook(0x78)(99);
        hook(0x7c)(30);
        G<int>(0x060630bc) = 7;
      }
      else {
        G<int>(0x06075294) = G<int>(0x06075294) - 1;
        if (G<int>(0x06075294) <= 0) G<signed char>(0x060752a7) = 2;
      }
    }
  }
  f_06064f50();
  apply_fade();
}

// 0x06064f50: the title's blend: when idle, a menu key starts a blend (1 or 2, with the cursor sound +0x44)
// handed to 0x06068D8E, whose state goes to 0x06075298; while it runs the blend step 0x0607529A moves toward the
// other picture (0..8, 0x06004E5B flipped at the end); the step is applied by 0x06069048.
void f_06064f50()
{
  int request = G<signed char>(0x06075298);
  if (request == 0 && G<signed char>(0x060752a7) == 0) {
    if ((G<ushort>(0x06006614) & G<ushort>(0x060752c8)) != 0) {
      hook(0x44)();
      request = 1;
    }
    else if ((G<ushort>(0x06006614) & G<ushort>(0x060752c6)) != 0) {
      hook(0x44)();
      request = 2;
    }
  }
  G<signed char>(0x06075298) = (signed char)f_06068d8e(request);
  const signed char running = G<signed char>(0x06075298);
  if (rate::halves()) {  // (at 60, game/rate.h: the blend in sixteenths, a half step each field)
    blend_half_step(running == 1 || running == 2);
    return;
  }
  if (running == 1 || running == 2) {
    if (G<signed char>(0x06075299) == G<signed char>(0x06004e5b)) {
      if (G<signed char>(0x06004e5b) == 0) {
        G<signed char>(0x0607529a) = (signed char)(G<signed char>(0x0607529a) + 1);
        if (G<signed char>(0x0607529a) >= 8) {
          G<signed char>(0x0607529a) = 8;
          G<signed char>(0x06004e5b) = 1;
        }
      }
      else {
        G<signed char>(0x0607529a) = (signed char)(G<signed char>(0x0607529a) - 1);
        if (G<signed char>(0x0607529a) <= 0) {
          G<signed char>(0x0607529a) = 0;
          G<signed char>(0x06004e5b) = 0;
        }
      }
    }
  }
  else {
    G<signed char>(0x06075299) = G<signed char>(0x06004e5b);
  }
  f_06069048(G<signed char>(0x0607529a));
}

}  // namespace spe::game
