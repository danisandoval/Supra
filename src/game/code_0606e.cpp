// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x0606E000-0x0606EFFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The matrix library's table at 0x060D0000: the routine at +off.
CodeRef matrix(uint off)
{
  return CodeRef{G<uint>(0x060d0000 + off)};
}

// The game's hook table at 0x06006000: the routine at +off.
CodeRef hook(uint off)
{
  return CodeRef{G<uint>(0x06006000 + off)};
}

// The attract parade's shot step (0x06075880, the state 0x060758D4 = 2 once it reaches 0x06075888): per tick, on the
// even pass only at 60 (game/rate.h).
void count_shot()
{
  if (!rate::full()) return;
  G<int>(0x06075880) = G<int>(0x06075880) + 1;
  if (G<int>(0x06075880) >= G<int>(0x06075888)) {
    G<int>(0x060758d4) = 2;
  }
}

// 0x0606e75a / 0x0606ebca: the camera matrix of a shot through four records (position 0-2, offset 3-5, angles 6-8).
// `base` holds the step (+0), its limit (+4), the matrix (+8) and the four records' axes (+0x38, +0x44, +0x50, +0x5C).
// Each record's matrix is built (translate, the angles by 0xEC, 0xE8, 0xF0) and its axes read by +0xF4; the x and z
// of the four axes go to the hook +0xB8 with the step as a 16.16 fraction (the curve point), y is blended between the
// 2nd and 3rd; the offset is blended between the 2nd and 3rd records (negated when `negate`). The matrix is stored at
// base+8 and its 48 bytes copied to dst.
void four_key_camera(uint base, bool negate, Ptr<int> key1, Ptr<int> key2, Ptr<int> key3, Ptr<int> key4, uint dst)
{
  SatStack frame;
  const Ptr<int> pos = frame.alloc<int>(3);
  const Ptr<int> curve = frame.alloc<int>(3);
  const Ptr<int> axes = frame.alloc<int>(12);
  const Ptr<int> points = frame.alloc<int>(8);
  const Ptr<int> keys[4] = {key1, key2, key3, key4};
  matrix(0xc8)();
  for (int i = 0; i < 4; i++) {
    const Ptr<int> key = keys[i];
    matrix(0xd0)();
    pos[0] = key[0];
    pos[1] = key[1];
    pos[2] = key[2];
    matrix(0xe0)(pos);
    matrix(0xec)(key[7]);
    matrix(0xe8)(key[6]);
    matrix(0xf0)(key[8]);
    matrix(0xf4)(base + 0x38 + i * 0xc, axes + i * 3);
  }
  for (int i = 0; i < 4; i++) {
    points[i * 2] = axes[i * 3];
    points[i * 2 + 1] = axes[i * 3 + 2];
  }
  // (60 Hz, game/rate.h: counted per tick, read half a tick on by the odd pass; one count a shot record)
  static rate::HalfCount steps[2];
  const int fraction =
      f_06063988(steps[negate ? 1 : 0].time(G<int>(base), G<int>(base + 4)), G<int>(base + 4) << 16);
  hook(0xb8)(points, fraction, curve);
  if (rate::full()) {
    G<int>(base) = G<int>(base) + 1;
    if (G<int>(base + 4) < G<int>(base)) {
      G<int>(base) = G<int>(base + 4);
    }
  }
  int offset[3];
  for (int k = 0; k < 3; k++) {
    offset[k] = (int)f_060638fc(fraction, key2[3 + k] - key3[3 + k]) - key2[3 + k];
    if (negate) {
      offset[k] = -offset[k];
    }
  }
  matrix(0xd0)();
  matrix(0xfc)(offset[0], offset[1], offset[2]);
  // The game also blends x and z of the 2nd and 3rd axes here and drops the results (a pure product).
  const Ptr<int> axes2 = axes + 3;
  const Ptr<int> axes3 = axes + 6;
  const int y = (int)f_060638fc(axes3[1] - axes2[1], fraction) + axes2[1];
  pos[0] = -curve[0];
  pos[1] = -y;
  pos[2] = -curve[2];
  matrix(0xe0)(pos);
  matrix(0xd4)(base + 8);
  matrix(0xcc)();
  f_06063d2c(48, dst, base + 8);
}

// 0x0606e050 / 0x0606e0ea: start step `index` of the script table whose pointer is at `table` (0x3C-byte records):
// the record's words 0 and 2 go to 0x06075818 and 0x06075824, word 1 + 1 to 0x06075820, 0x06075830 and 0x0607582c
// set to 1, service +0xB0(i, 0x06075818) for i = 0..4, then the four vectors at record + 0x0C, 0x18, 0x30, 0x24
// passed to 0x0606DFC0 (as its stack arguments), 0x0606DF8A and the step counter 0x06075814 advanced.
void start_step(int index, uint table)
{
  const uint rec = uint(index * 0x3c + G<int>(table));
  G<int>(0x06075824) = G<int>(rec + 8);
  G<int>(0x06075818) = G<int>(rec);
  G<int>(0x06075820) = G<int>(rec + 4) + 1;
  G<int>(0x06075830) = 1;
  G<int>(0x0607582c) = 1;
  for (int i = 0; i < 5; i++) {
    CodeRef{G<uint>(0x060060b0)}(i, G<int>(0x06075818));
  }
  const auto v = [rec](uint off, int k) { return G<int>(rec + off + 4 * k); };
  f_0606dfc0(v(0x0c, 0), v(0x0c, 1), v(0x0c, 2), v(0x18, 0), v(0x18, 1), v(0x18, 2), v(0x30, 0), v(0x30, 1),
             v(0x30, 2), v(0x24, 0), v(0x24, 1), v(0x24, 2));
  f_0606df8a();
  G<int>(0x06075814) = G<int>(0x06075814) + 1;
}

}  // namespace

// 0x0606e050: start step param_1 of the script table at 0x002D001C.
void f_0606e050(int param_1)
{
  start_step(param_1, 0x002d001c);
}

// 0x0606e0ea: start step param_1 of the script table at 0x002D0020.
void f_0606e0ea(int param_1)
{
  start_step(param_1, 0x002d0020);
}

// 0x0606e184: tail call of f_0606d984 with 0.
void f_0606e184()
{
  f_0606d984(0);
}

// 0x0606e188: tail call of f_0606d984 with 4.
void f_0606e188()
{
  f_0606d984(4);
}

// 0x0606e18c: tail call of f_0606d984 with 8.
void f_0606e18c()
{
  f_0606d984(8);
}

// 0x0606e190: tail call of f_0606d984 with 9.
void f_0606e190()
{
  f_0606d984(9);
}

// 0x0606e194: tail call of f_0606d984 with 0xd.
void f_0606e194()
{
  f_0606d984(0xd);
}

// 0x0606e198: tail call of f_0606d984 with 0x12.
void f_0606e198()
{
  f_0606d984(0x12);
}

// 0x0606e19c: tail call of f_0606d984 with 0x16.
void f_0606e19c()
{
  f_0606d984(0x16);
}

// 0x0606e1b8: tail call of f_0606d984 with 0x17.
void f_0606e1b8()
{
  f_0606d984(0x17);
}

// 0x0606e1bc: tail call of f_0606da0a with 2.
void f_0606e1bc()
{
  f_0606da0a(2);
}

// 0x0606e1c0: tail call of f_0606da0a with 4.
void f_0606e1c0()
{
  f_0606da0a(4);
}

// 0x0606e1c4: tail call of f_0606da0a with 8.
void f_0606e1c4()
{
  f_0606da0a(8);
}

// 0x0606e1c8: tail call of f_0606da0a with 0xb.
void f_0606e1c8()
{
  f_0606da0a(0xb);
}

// 0x0606e1cc: tail call of f_0606da0a with 0xc.
void f_0606e1cc()
{
  f_0606da0a(0xc);
}

// 0x0606e1d0: tail call of f_0606da0a with 0x12.
void f_0606e1d0()
{
  f_0606da0a(0x12);
}

// 0x0606e1d4: tail call of f_0606da0a with 0x2b.
void f_0606e1d4()
{
  f_0606da0a(0x2b);
}

// 0x0606e1d8: tail call of f_0606da0a with 0x2c.
void f_0606e1d8()
{
  f_0606da0a(0x2c);
}

// 0x0606e1f8: tail call of f_0606daa8 with 28.
void f_0606e1f8()
{
  f_0606daa8(28);
}

// 0x0606e1fc: tail call of f_0606daa8 with 29.
void f_0606e1fc()
{
  f_0606daa8(29);
}

// 0x0606e200: tail call of f_0606daa8 with 30.
void f_0606e200()
{
  f_0606daa8(30);
}

// 0x0606e204, 0x0606e208, 0x0606e20c, 0x0606e210 (no Ghidra functions; from the disassembly): tail calls of
// f_0606daa8 with 31, 32, 33 and 34.
void f_0606e204()
{
  f_0606daa8(31);
}

void f_0606e208()
{
  f_0606daa8(32);
}

void f_0606e20c()
{
  f_0606daa8(33);
}

void f_0606e210()
{
  f_0606daa8(34);
}

// 0x0606e214: f_0606d592, then f_0606daa8 with 35.
void f_0606e214()
{
  f_0606d592();
  f_0606daa8(35);
}

// 0x0606e220: f_0606d592, then f_0606daa8 with 36.
void f_0606e220()
{
  f_0606d592();
  f_0606daa8(36);
}

// 0x0606e22c: f_0606d592, then f_0606daa8 with 37.
void f_0606e22c()
{
  f_0606d592();
  f_0606daa8(37);
}

// 0x0606e238: tail call of f_0606daa8 with 38.
void f_0606e238()
{
  f_0606daa8(38);
}

// 0x0606e23c: tail call of f_0606daa8 with 39.
void f_0606e23c()
{
  f_0606daa8(39);
}

// 0x0606e240: f_0606d592, then f_0606daa8 with 40.
void f_0606e240()
{
  f_0606d592();
  f_0606daa8(40);
}

// 0x0606e24c: tail call of f_0606daa8 with 41.
void f_0606e24c()
{
  f_0606daa8(41);
}

// 0x0606e250: tail call of f_0606ddb2 with 0.
void f_0606e250()
{
  f_0606ddb2(0);
}

// 0x0606e254: tail call of f_0606ddb2 with 1.
void f_0606e254()
{
  f_0606ddb2(1);
}

// 0x0606e258: start the scripted sequence of entry 2 (f_0606ddb2, tail call).
void f_0606e258()
{
  f_0606ddb2(2);
}

// 0x0606e25c: f_0606d57a, then start step 0 (f_0606e050).
void f_0606e25c()
{
  f_0606d57a();
  f_0606e050(0);
}

// 0x0606e268: f_0606d592, then start step 1 (f_0606e050).
void f_0606e268()
{
  f_0606d592();
  f_0606e050(1);
}

// 0x0606e274: f_0606d582, then start step 2 (f_0606e050).
void f_0606e274()
{
  f_0606d582();
  f_0606e050(2);
}

// 0x0606e280: f_0606d592, then start step 3 (f_0606e050).
void f_0606e280()
{
  f_0606d592();
  f_0606e050(3);
}

// 0x0606e28c: f_0606d58a, then start step 4 (f_0606e050).
void f_0606e28c()
{
  f_0606d58a();
  f_0606e050(4);
}

// 0x0606e298: f_0606d592, then start step 5 (f_0606e050).
void f_0606e298()
{
  f_0606d592();
  f_0606e050(5);
}

// 0x0606e2a4: f_0606d57a, then start step 6 (f_0606e050).
void f_0606e2a4()
{
  f_0606d57a();
  f_0606e050(6);
}

// 0x0606e2b0: f_0606d592, then start step 7 (f_0606e050).
void f_0606e2b0()
{
  f_0606d592();
  f_0606e050(7);
}

// 0x0606e2bc: f_0606d582, then start step 8 (f_0606e050).
void f_0606e2bc()
{
  f_0606d582();
  f_0606e050(8);
}

// 0x0606e2c8: f_0606d592, then start step 9 (f_0606e050).
void f_0606e2c8()
{
  f_0606d592();
  f_0606e050(9);
}

// 0x0606e2d4: f_0606d58a, then start step 10 (f_0606e050).
void f_0606e2d4()
{
  f_0606d58a();
  f_0606e050(10);
}

// 0x0606e2e0: f_0606d592, then start step 11 (f_0606e050).
void f_0606e2e0()
{
  f_0606d592();
  f_0606e050(11);
}

// 0x0606e2ec: f_0606d57a, then start step 12 (f_0606e050).
void f_0606e2ec()
{
  f_0606d57a();
  f_0606e050(12);
}

// 0x0606e2f8: f_0606d592, then start step 13 (f_0606e050).
void f_0606e2f8()
{
  f_0606d592();
  f_0606e050(13);
}

// 0x0606e304: f_0606d592, then start step 15 (f_0606e050).
void f_0606e304()
{
  f_0606d592();
  f_0606e050(0xf);
}

// 0x0606e310: f_0606d592, then start step 17 (f_0606e050).
void f_0606e310()
{
  f_0606d592();
  f_0606e050(0x11);
}

// 0x0606e31c: f_0606d57a, then start step 18 (f_0606e050).
void f_0606e31c()
{
  f_0606d57a();
  f_0606e050(0x12);
}

// 0x0606e328: f_0606d592, then start step 19 (f_0606e050).
void f_0606e328()
{
  f_0606d592();
  f_0606e050(0x13);
}

// 0x0606e334: f_0606d582, then start step 20 (f_0606e050).
void f_0606e334()
{
  f_0606d582();
  f_0606e050(0x14);
}

// 0x0606e340: f_0606d592, then start step 21 (f_0606e050).
void f_0606e340()
{
  f_0606d592();
  f_0606e050(0x15);
}

// 0x0606e34c: f_0606d592, then start step 23 (f_0606e050).
void f_0606e34c()
{
  f_0606d592();
  f_0606e050(0x17);
}

// 0x0606e358: f_0606d592, then start step 25 (f_0606e050).
void f_0606e358()
{
  f_0606d592();
  f_0606e050(0x19);
}

// 0x0606e364: f_0606d582, then start step 26 (f_0606e050).
void f_0606e364()
{
  f_0606d582();
  f_0606e050(0x1a);
}

// 0x0606e370: f_0606d592, then start step 27 (f_0606e050).
void f_0606e370()
{
  f_0606d592();
  f_0606e050(0x1b);
}

// 0x0606e37c: f_0606d58a, then start step 28 (f_0606e050).
void f_0606e37c()
{
  f_0606d58a();
  f_0606e050(0x1c);
}

// 0x0606e388: f_0606d592, then start step 29 (f_0606e050).
void f_0606e388()
{
  f_0606d592();
  f_0606e050(0x1d);
}

// 0x0606e394: f_0606d592, then start step 31 (f_0606e050).
void f_0606e394()
{
  f_0606d592();
  f_0606e050(0x1f);
}

// 0x0606e3e8: f_0606d57a, then start step 6 (f_0606e0ea).
void f_0606e3e8()
{
  f_0606d57a();
  f_0606e0ea(6);
}

// 0x0606e400: f_0606d582, then start step 8 (f_0606e0ea).
void f_0606e400()
{
  f_0606d582();
  f_0606e0ea(8);
}

// 0x0606e418: f_0606d58a, then start step 10 (f_0606e0ea).
void f_0606e418()
{
  f_0606d58a();
  f_0606e0ea(10);
}

// 0x0606e430: f_0606d57a, then start step 12 (f_0606e0ea).
void f_0606e430()
{
  f_0606d57a();
  f_0606e0ea(0xc);
}

// 0x0606e448: f_0606d582, then start step 14 (f_0606e0ea).
void f_0606e448()
{
  f_0606d582();
  f_0606e0ea(0xe);
}

// 0x0606e460: f_0606d58a, then start step 16 (f_0606e0ea).
void f_0606e460()
{
  f_0606d58a();
  f_0606e0ea(0x10);
}

// 0x0606e478: f_0606d57a, then start step 18 (f_0606e0ea).
void f_0606e478()
{
  f_0606d57a();
  f_0606e0ea(0x12);
}

// 0x0606e490: f_0606d582, then start step 20 (f_0606e0ea).
void f_0606e490()
{
  f_0606d582();
  f_0606e0ea(0x14);
}

// 0x0606e4a8: f_0606d58a, then start step 22 (f_0606e0ea).
void f_0606e4a8()
{
  f_0606d58a();
  f_0606e0ea(0x16);
}

// 0x0606e4c0: f_0606d57a, then start step 24 (f_0606e0ea).
void f_0606e4c0()
{
  f_0606d57a();
  f_0606e0ea(0x18);
}

// 0x0606e4d8: f_0606d582, then start step 26 (f_0606e0ea).
void f_0606e4d8()
{
  f_0606d582();
  f_0606e0ea(0x1a);
}

// 0x0606e520: the camera matrix of a scripted shot: the shot's step 0x06075880 counted (state 0x060758D4 = 2 once it
// reaches 0x06075888), the target object (the one at 0x06075B50 + 0x60 * 0x06075890 when that is below 8, else the
// record at 0x060067E0) looked at from a fixed offset, the heading turned by the 16.16 product of the step and 0x106
// plus 0x51EB, and the matrix stored at 0x060758A4.
void f_0606e520()
{
  SatStack frame;
  const Ptr<int> vec = frame.alloc<int>(3);
  const int which = G<int>(0x06075890);
  const uint target = which < 8 ? 0x06075b50 + uint(int(int16_t(which * 0x60))) : 0x060067e0;
  count_shot();
  matrix(0xc8)();
  matrix(0xd0)();
  // (the odd pass at 60 turns half a tick on from the count the even pass reached, game/rate.h)
  const int time = (G<int>(0x06075880) << 16) + (rate::full() ? 0 : 0x8000);
  const int turn = int(f_060638fc(time, 0x106)) + 0x51eb;
  const int heading = int(matrix(0x140)(-0x1180000 - G<int>(target), 0x20000 - G<int>(target + 4),
                                         -0x1cccc - G<int>(target + 8)));
  vec[0] = 0;
  vec[1] = 0;
  vec[2] = int(f_060638fc(-heading, turn));
  matrix(0xe0)(vec);
  matrix(0xfc)(G<int>(target) + 0x1180000, 0, G<int>(target + 8) + 0x1cccc);
  vec[0] = 0x1180000;
  vec[1] = -0x20000;
  vec[2] = 0x1cccc;
  matrix(0xe0)(vec);
  matrix(0xd4)(0x060758a4);
  matrix(0xcc)();
}

namespace {

// The 12-word block of four 3-word vectors (the stack arguments of 0x0606E716 / 0x0606EB86 / 0x0606DFC0) and the
// SDK's 12-byte copy 0x06063D38 into a shot's record.
void copy_vec(uint dst, uint src)
{
  for (uint k = 0; k < 12; k += 4) {
    G<int>(dst + k) = G<int>(src + k);
  }
}

// 0x0606ead4 / 0x0606ef50 (no Ghidra functions: reached only through the stubs below, from the attract race's
// shot tables at 0x06074FC0..0x06075050; ported from the disassembly): start four-record shot `index` of the 80-byte
// records at `table`: word 0 to the step 0x06075880 and 0x06075884, word 1 to the step count 0x06075888, the four
// object numbers (words `obj[0..3]`) to 0x06075890..0x0607589C, 0x060758D4 = 1; the four vectors (record + `vec[i]`)
// and words 24 / 28 to the shot's set-up `setup` (0x0606E716 / 0x0606EB86), its matrix `step`, then the script's
// counter 0x06075878 advanced.
void four_record_shot(int index, uint table, const uint (&obj)[4], const uint (&vec)[4],
                      void (*setup)(int, int, uint, uint, uint, uint), void (*step)())
{
  const uint rec = table + uint(int(int16_t(index * 80)));
  for (int i = 0; i < 4; i++) {
    G<int>(0x06075890 + i * 4) = G<int>(rec + obj[i]);
  }
  G<int>(0x06075884) = G<int>(rec);
  G<int>(0x06075880) = G<int>(rec);
  G<int>(0x06075888) = G<int>(rec + 4);
  G<int>(0x060758d4) = 1;
  setup(G<int>(rec + 24), G<int>(rec + 28), rec + vec[0], rec + vec[1], rec + vec[2], rec + vec[3]);
  step();
  G<int>(0x06075878) = G<int>(0x06075878) + 1;
}

// 0x0606e716 / 0x0606eb86 (the caller's four stack vectors; called only from the functions above): the shot record
// `shot` (0x06075A80 / 0x06075AE8): the four vectors at +56, +68, +80, +92, +4 = r4 and +0 = r5.
void shot_setup(uint shot, int r4, int r5, uint v0, uint v1, uint v2, uint v3)
{
  copy_vec(shot + 56, v0);
  copy_vec(shot + 68, v1);
  copy_vec(shot + 80, v2);
  copy_vec(shot + 92, v3);
  G<int>(shot + 4) = r4;
  G<int>(shot) = r5;
}

void setup_e716(int r4, int r5, uint v0, uint v1, uint v2, uint v3)
{
  shot_setup(0x06075a80, r4, r5, v0, v1, v2, v3);
}

void setup_eb86(int r4, int r5, uint v0, uint v1, uint v2, uint v3)
{
  shot_setup(0x06075ae8, r4, r5, v0, v1, v2, v3);
}

}  // namespace

// 0x0606e616 (no Ghidra function: reached only through the stub 0x0606E712, the attract race's shot table at
// 0x06074FC0; ported from the disassembly): start one-object shot `index` of the 60-byte records at 0x06073E08 (the
// offset is the low byte of 60 * index, as the game's extu.b): word 0 to the step 0x06075880, word 1 to the step
// count 0x06075888, word 2 to the object number 0x06075890, 0x060758D4 = 1; the object's 96-byte record (0x06075B50 +
// 0x60 * n below 8, else 0x060067E0) copied to 0x060758D8; the vectors at +12, +24, +48, +36 to 0x0606DFC0, the
// matrix 0x0606E520, then the script's counter 0x06075878 advanced.
void f_0606e616(int param_1)
{
  const uint rec = 0x06073e08 + (uint(param_1 * 60) & 0xff);
  G<int>(0x06075890) = G<int>(rec + 8);
  G<int>(0x06075880) = G<int>(rec);
  G<int>(0x06075888) = G<int>(rec + 4);
  G<int>(0x060758d4) = 1;
  const int which = G<int>(0x06075890);
  const uint src = which < 8 ? 0x06075b50 + uint(int(int16_t(which * 0x60))) : 0x060067e0;
  for (uint k = 0; k < 0x60; k += 4) {
    G<int>(0x060758d8 + k) = G<int>(src + k);
  }
  const auto v = [rec](uint off, int k) { return G<int>(rec + off + 4 * k); };
  f_0606dfc0(v(0x0c, 0), v(0x0c, 1), v(0x0c, 2), v(0x18, 0), v(0x18, 1), v(0x18, 2), v(0x30, 0), v(0x30, 1),
             v(0x30, 2), v(0x24, 0), v(0x24, 1), v(0x24, 2));
  f_0606e520();
  G<int>(0x06075878) = G<int>(0x06075878) + 1;
}

// 0x0606e712: the shot table's entry for 0x0606E616(0) (bra with r4 = 0 in the delay slot).
void f_0606e712() { f_0606e616(0); }

// 0x0606ead4: four-record shot `index` of the table 0x06073EF8 (objects from words 8, 12, 16, 20; vectors at +32,
// +44, +56, +68) through 0x0606E716 and 0x0606E9FA.
void f_0606ead4(int param_1)
{
  four_record_shot(param_1, 0x06073ef8, {8, 12, 16, 20}, {32, 44, 56, 68}, setup_e716, f_0606e9fa);
}

// 0x0606eb5e..0x0606eb82: the shot table's entries for 0x0606EAD4(0..9).
void f_0606eb5e() { f_0606ead4(0); }
void f_0606eb62() { f_0606ead4(1); }
void f_0606eb66() { f_0606ead4(2); }
void f_0606eb6a() { f_0606ead4(3); }
void f_0606eb6e() { f_0606ead4(4); }
void f_0606eb72() { f_0606ead4(5); }
void f_0606eb76() { f_0606ead4(6); }
void f_0606eb7a() { f_0606ead4(7); }
void f_0606eb7e() { f_0606ead4(8); }
void f_0606eb82() { f_0606ead4(9); }

// 0x0606ef50: four-record shot `index` of the table 0x06074218 (objects from words 20, 16, 12, 8; vectors at +68,
// +56, +44, +32) through 0x0606EB86 and 0x0606EE76.
void f_0606ef50(int param_1)
{
  four_record_shot(param_1, 0x06074218, {20, 16, 12, 8}, {68, 56, 44, 32}, setup_eb86, f_0606ee76);
}

// 0x0606efda..0x0606eff6: the shot table's entries for 0x0606EF50(1..8).
void f_0606efda() { f_0606ef50(1); }
void f_0606efde() { f_0606ef50(2); }
void f_0606efe2() { f_0606ef50(3); }
void f_0606efe6() { f_0606ef50(4); }
void f_0606efea() { f_0606ef50(5); }
void f_0606efee() { f_0606ef50(6); }
void f_0606eff2() { f_0606ef50(7); }
void f_0606eff6() { f_0606ef50(8); }

// 0x0606e75a: the four-record camera matrix of the shot at 0x06075A80 (see four_key_camera), copied to param_5 (the
// caller passes it on the stack).
void f_0606e75a(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3, Ptr<int> param_4, uint param_5)
{
  four_key_camera(0x06075a80, false, param_1, param_2, param_3, param_4, param_5);
}

// 0x0606e9fa: the camera matrix of a four-record shot: each of the four objects numbered at 0x06075890..0x0607589C
// is the one at 0x06075B50 + 0x60 * n when n is below 8, else the record at 0x060067E0; the shot's step 0x06075880
// is counted (state 0x060758D4 = 2 once it reaches 0x06075888) and the matrix stored at 0x060758A4.
void f_0606e9fa()
{
  uint records[4];
  for (int i = 0; i < 4; i++) {
    const int which = G<int>(0x06075890 + i * 4);
    records[i] = which < 8 ? 0x06075b50 + uint(int(int16_t(which * 0x60))) : 0x060067e0;
  }
  count_shot();
  f_0606e75a(Ptr<int>(records[0]), Ptr<int>(records[1]), Ptr<int>(records[2]), Ptr<int>(records[3]), 0x060758a4);
}

// 0x0606ebca: as 0x0606e75a for the shot at 0x06075AE8, the offset negated.
void f_0606ebca(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3, Ptr<int> param_4, uint param_5)
{
  four_key_camera(0x06075ae8, true, param_1, param_2, param_3, param_4, param_5);
}

// 0x0606ee76: as 0x0606e9fa through 0x0606ebca: the four objects numbered at 0x06075890..0x0607589C (0x06075B50 +
// 0x60 * n below 8, else the record at 0x060067E0), the shot's step 0x06075880 counted (state 0x060758D4 = 2 once it
// reaches 0x06075888) and the matrix stored at 0x060758A4.
void f_0606ee76()
{
  uint records[4];
  for (int i = 0; i < 4; i++) {
    const int which = G<int>(0x06075890 + i * 4);
    records[i] = which < 8 ? 0x06075b50 + uint(int(int16_t(which * 0x60))) : 0x060067e0;
  }
  count_shot();
  f_0606ebca(Ptr<int>(records[0]), Ptr<int>(records[1]), Ptr<int>(records[2]), Ptr<int>(records[3]), 0x060758a4);
}

// 0x0606e4f0: f_0606d58a, then start step 0x1c of the script table at 0x002D0020.
void f_0606e4f0()
{
  f_0606d58a();
  f_0606e0ea(0x1c);
}

}  // namespace spe::game
