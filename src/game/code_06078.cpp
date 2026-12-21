// Ported from SRPBRAIN.BIN (overlay at 0x06077000, loaded by 1.BIN's 0x06029650): functions at 0x06078000-0x06078FFF,
// in address order. The overlay's first words are its export table (0x06078220, 0x060782b2, 0x06078300, 0x060783e6,
// 0x06079f32, 0x06079f46); its work arrays at 0x06079F6C-0x0607AE60 lie past the file's end. It drives a computer
// car along the course's 300 segment rows (0x0605D000, 0x30 bytes each) and learns the line it takes into the
// records block (0x06004F04, or 0x06049000 for the second set).
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The segment row s of the course (0x30 bytes at 0x0605D000) and its i-th word.
uint segment_row(int s)
{
  return 0x0605d000 + (uint)(s * 0x30);
}

int row_word(uint row, int i)
{
  return G<int>(row + (uint)i * 4);
}

// The four-sample mean of the word arrays at src (src advances by 4 words); sar 2 of the sum, as the SH-2 code.
int mean4(uint& src)
{
  int sum = 0;
  for (int k = 0; k < 4; k++) {
    sum += G<int>(src);
    src += 4;
  }
  return sum >> 2;
}

// 0x060783E6's blend of the 75 shorts at table (8.8) with the 75 four-sample means of 0x0607A8CC, weighted n to 1;
// returns the mean of the new shorts (16.16, as 0x06077E80(total, 75 << 16)).
int blend_shorts(uint table, int n)
{
  uint src = 0x0607a8cc;
  int total = 0;
  for (int i = 0; i < 75; i++) {
    const int sample = mean4(src);
    const uint p = table + (uint)i * 2;
    const int scaled = f_06077de0((int)G<short>(p) << 8, n << 16);
    G<short>(p) = (short)(f_06077e80(sample + scaled, (n + 1) << 16) >> 8);
    total += G<short>(p);
  }
  return f_06077e80(total, 0x4b0000);
}

}  // namespace

// 0x06078038: the SH-2 divider's quotient dividend / divisor (r0 = divisor, r1 = dividend; DVSR, DVCR = 0, DVDNT,
// then DVDNTL), as 1.BIN's 0x06018D60.
int f_06078038(int divisor, int dividend)
{
  return f_06018d60(divisor, dividend);
}

// 0x06078074: the SH-2 divider's remainder dividend % divisor (as 0x06078038 but reading DVDNTH; the remainder has
// the dividend's sign).
int f_06078074(int divisor, int dividend)
{
  if (divisor == 0 || divisor == -1) return 0;
  return dividend % divisor;
}

// 0x060781fc: copy param_3 bytes (counted in longs, param_3 / 4 by the divider) from param_2 to param_1; returns the
// long count (r0 left by 0x06078038).
int f_060781fc(uint param_1, uint param_2, int param_3)
{
  const int count = f_06078038(4, param_3);
  for (int i = 0; i < count; i++) {
    G<uint>(param_1 + i * 4) = G<uint>(param_2 + i * 4);
  }
  return count;
}

// 0x06078220 (export +0x00; Ghidra found no function here): the overlay's default records block (0xC20 bytes at
// 0x06077018) copied to 0x06004F04.
int f_06078220()
{
  return f_060781fc(0x06004f04, 0x06077018, 0xc20);
}

// 0x06078238: the car's view of the course set up by M2E_STCF (+0xC8 push a matrix, +0xD0, +0xEC with the car's word
// at +0x1C, +0x18C with the overlay's table 0x06077C38 for slot 4, +0xCC pop); 1 when the dot product of the
// vectors at 0x060CD824 and 0x060CD830 is not negative (the car faces the course's way), else 0.
int f_06078238(uint param_1)
{
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00ec)}(G<uint>(param_1 + 0x1c));
  CodeRef{G<uint>(0x060d018c)}(4, 0x06077c38);
  CodeRef{G<uint>(0x060d00cc)}();
  return f_06077efa(0x060cd824, 0x060cd830) < 0 ? 0 : 1;
}

// 0x0607828a: clear the 300-entry learning arrays (sample counts 0x06079F6C, mean lateral offsets 0x0607A41C, peaks
// 0x0607A8CC).
void f_0607828a()
{
  for (uint off = 0; off < 300 * 4; off += 4) {
    G<int>(0x06079f6c + off) = 0;
    G<int>(0x0607a41c + off) = 0;
    G<int>(0x0607a8cc + off) = 0;
  }
}

// 0x060782b2 (export +0x04): start a learning session: the record pointers of set 0 for this course (0x06079E7A),
// the learning arrays cleared and the first-pass flag 0x0607AD7C cleared.
void f_060782b2()
{
  f_06079e7a(0);
  f_0607828a();
  G<int>(0x0607ad7c) = 0;
}

// 0x06078300 (export +0x08): learn from a car (param_1 the car's controller, *param_1 the car): when it faces the
// course's way (0x06078238) on segment s (the short at +0x58, 0-299) seen fewer than 3000 times, its lateral offset
// from the segment's line goes into the running mean 0x0607A41C[s] (over 0x06079F6C[s] samples), the controller's
// word at +0x88 (scaled by 0xF5C2 when 0x06004E63 is 1) raises the peak 0x0607A8CC[s], and the sample count goes up.
void f_06078300(Ptr<int> param_1)
{
  if (f_06078238(param_1[0]) != 1) {
    return;
  }
  const Ptr<int> car(param_1[0]);
  const int seg = G<short>(car.addr + 0x58);
  if (seg < 0 || seg >= 300) {
    return;
  }
  const uint row = segment_row(seg);
  const uint count = 0x06079f6c + (uint)seg * 4;
  const int n = G<int>(count);
  if (n >= 3000) {
    return;
  }
  const int offset = f_06077de0(row_word(row, 11), car[0] - row_word(row, 8)) -
                     f_06077de0(row_word(row, 10), car[2] - row_word(row, 9));
  const uint mean = 0x0607a41c + (uint)seg * 4;
  G<int>(mean) = f_06077e6c(offset + f_06077de0(G<int>(mean), n << 16), (n + 1) << 16);
  const uint peak = 0x0607a8cc + (uint)seg * 4;
  int value = param_1[0x22];
  if (G<char>(0x06004e63) == 1) {
    value = f_06077de0(param_1[0x22], 0xf5c2);
  }
  if (G<int>(peak) < value) {
    G<int>(peak) = value;
  }
  G<int>(count) = G<int>(count) + 1;
}

// 0x060783e6 (export +0x0C): fold a learning session into records set param_1 (0: 0x06004F04, else 0x06049000) for
// this course (nothing in mode 2 of 0x06006B58): the course's 75 line words (+course * 300) blend in the four-sample
// means of 0x0607A41C, weighted by both pass counts (each counted to 600); then the first time (0x0607AD7C clear,
// then set) the 75 shorts at +0x5DC (+course * 0x134) blend in the peaks of 0x0607A8CC by the first pass count, their
// mean going to +0x708 and the count (+0xBE4 + course * 8) up by one; afterwards the shorts at +0x672, mean to +0x70C,
// second count (+0xBE8); the learning arrays are cleared at the end.
void f_060783e6(int param_1)
{
  const int course = f_06078afc();
  if ((G<uint>(0x06006b58) & 0xff) == 2) {
    return;
  }
  const uint base = param_1 == 0 ? 0x06004f04 : 0x06049000;
  const uint passes = base + 0xbe4 + (uint)course * 8;
  int both = G<int>(passes) + G<int>(passes + 4);
  if (both >= 600) both = 600;
  int first = G<int>(passes);
  if (first >= 600) first = 600;
  int second = G<int>(passes + 4);
  if (second >= 600) second = 600;

  const uint line = base + (uint)(int)(short)(course * 300);
  uint src = 0x0607a41c;
  for (int i = 0; i < 75; i++) {
    const int sample = mean4(src);
    const uint p = line + (uint)i * 4;
    G<int>(p) = f_06077e80(f_06077de0(G<int>(p), both << 16) + sample, (both + 1) << 16);
  }

  const uint off = (uint)(int)(short)(course * 0x134);
  if (G<int>(0x0607ad7c) == 0) {
    G<int>(0x0607ad7c) = 1;
    G<int>(base + 0x708 + off) = blend_shorts(base + 0x5dc + off, first) << 8;
    G<int>(passes) = G<int>(passes) + 1;
    if (G<int>(passes) >= 600) G<int>(passes) = 600;
  }
  else {
    G<int>(base + 0x70c + off) = blend_shorts(base + 0x672 + off, second) << 8;
    G<int>(passes + 4) = G<int>(passes + 4) + 1;
    if (G<int>(passes + 4) >= 600) G<int>(passes + 4) = 600;
  }
  f_0607828a();
}

// 0x060786f0: M2E_STCF's +0x154 for object 0x4F with (param_2, 0, param_3) (a direction to x/z offset param_2,
// param_3); the vector it leaves at 0x060CDBB4 copied to param_1; returns its result (the length).
int f_060786f0(Ptr<int> param_1, int param_2, int param_3)
{
  const int r = (int)CodeRef{G<uint>(0x060d0154)}(0x4f, param_2, 0, param_3);
  param_1[0] = G<int>(0x060cdbb4);
  param_1[1] = G<int>(0x060cdbb8);
  param_1[2] = G<int>(0x060cdbbc);
  return r;
}

// 0x0607871c: the controller's speed (+0x8C) eased toward its target (+0x90: up by 0x51E or 0xA3D of the gap, down
// by 0x1999), then scaled by 0xFF7C (more, up to 0x18000, by the car's 1.BIN slope routine at *0x06006164 when
// 0x0607AE60 is set); the aim point 0x060CDBA8 eased toward the heading 0x060CDB18 by speed * 0x170A (at most
// 0x3333), and the heading set to the aim point times the speed.
void f_0607871c(Ptr<int> param_1)
{
  int ease = f_06077de0(param_1[0x23], 0x170a);
  if (ease >= 0x3333) ease = 0x3333;
  const int gap = param_1[0x24] - param_1[0x23];
  int rate;
  if (gap < 0) {
    rate = 0x1999;
  }
  else if (gap > 0x1638e) {
    rate = 0xa3d;
  }
  else {
    rate = 0x51e;
  }
  param_1[0x23] = param_1[0x23] + f_06077de0(gap, rate);
  int scale = 0xff7c;
  if (G<char>(0x0607ae60) == 1) {
    const int k = f_06077de0(0x84, 0x50000);
    const int slope = (int)CodeRef{G<uint>(0x06006164)}(param_1[0] + 0x58);
    scale = 0xff7c + f_06077de0(slope, k);
    if (scale > 0x18000) scale = 0x18000;
  }
  param_1[0x23] = f_06077de0(param_1[0x23], scale);
  const Ptr<int> aim(0x060cdba8);
  const Ptr<int> heading(0x060cdb18);
  for (int i = 0; i < 3; i++) {
    aim[i] = aim[i] - heading[i];
  }
  for (int i = 0; i < 3; i++) {
    aim[i] = f_06077de0(aim[i], ease);
  }
  for (int i = 0; i < 3; i++) {
    aim[i] = aim[i] + heading[i];
  }
  for (int i = 0; i < 3; i++) {
    heading[i] = f_06077de0(aim[i], param_1[0x23]);
  }
}

// 0x06078868: the car's steering target into param_3: above speed 0x8E38 the point six segments ahead at the
// controller's lateral offset (+0x94) relative to the car (also to 0x060CDBB4), else the aim point 0x060CDBA8; then
// its angle (M2E +0xAC of z, x) less the car's heading (+0x1C) and a quarter turn, wrapped (M2E +0xB0) and scaled by
// 0x3333, to param_3[1], 0x060CDAEC and the car's +0x24.
void f_06078868(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  if (param_2[0x23] > 0x8e38) {
    int seg = G<short>(param_1.addr + 0x58) + 6;
    if (seg >= 300) seg -= 300;
    const uint row = segment_row(seg);
    const int x = f_06077de0(row_word(row, 11), param_2[0x25]) + row_word(row, 8) - param_1[0];
    const int z = row_word(row, 9) - f_06077de0(row_word(row, 10), param_2[0x25]) - param_1[2];
    G<int>(0x060cdbb4) = x;
    G<int>(0x060cdbb8) = 0;
    G<int>(0x060cdbbc) = z;
    param_3[0] = G<int>(0x060cdbb4);
    param_3[1] = G<int>(0x060cdbb8);
    param_3[2] = G<int>(0x060cdbbc);
  }
  else {
    param_3[0] = G<int>(0x060cdba8);
    param_3[1] = G<int>(0x060cdbac);
    param_3[2] = G<int>(0x060cdbb0);
  }
  const int angle = (int)CodeRef{G<uint>(0x060d00ac)}(param_3[2], param_3[0]);
  const int turn = (int)CodeRef{G<uint>(0x060d00b0)}(angle - param_1[7] + (int)0xfffe6de1);
  const int steer = f_06077de0(turn, 0x3333);
  param_3[1] = steer;
  G<int>(0x060cdaec) = steer;
  param_1[9] = param_3[1];
}

// 0x0607893c: keep car param_1 off the other cars (the list 0x06006B60, count 0x06006B5C): for each other car closer
// than 0x140000 and not falling away fast, a push (closing speed + 0x17B4, less with distance) moves the lateral
// target *param_3 away from it (by its side of the segment line param_2, or of its own lane when it is ahead and
// near the line), and an ahead car also takes five pushes off *param_4.
void f_0607893c(Ptr<int> param_1, uint param_2, Ptr<int> param_3, Ptr<int> param_4)
{
  SatStack frame;
  const Ptr<int> dir = frame.alloc<int>(3);
  for (int i = 0; i < G<int>(0x06006b5c); i++) {
    const Ptr<int> other(G<uint>(0x06006b60 + (uint)i * 4));
    if (G<char>(other.addr + 0x4f) == G<char>(param_1.addr + 0x4f)) {
      continue;
    }
    const int dx = other[0] - param_1[0];
    const int dz = other[2] - param_1[2];
    int dist = f_060786f0(dir, dx, dz);
    const int closing = f_06077de0(dir[0], param_1[3] - other[3]) + f_06077de0(dir[2], param_1[5] - other[5]);
    if (closing <= -0xbda || dist >= 0x140000) {
      continue;
    }
    const int push = f_06077de0(closing + 0x17b4, 0x10000 - f_06077de0(dist, 0xccc));
    const int ahead = f_06077de0(row_word(param_2, 10), dx) + f_06077de0(row_word(param_2, 11), dz);
    const int side = f_06077de0(row_word(param_2, 11), dir[0]) - f_06077de0(row_word(param_2, 10), dir[2]);
    if ((side < 0 ? -side : side) > 0x8000) {
      *param_3 = *param_3 - (side < 0 ? -push : push);
      continue;
    }
    if (ahead < 0) {
      continue;
    }
    const uint row = segment_row(G<short>(other.addr + 0x58));
    const int lane = f_06077de0(row_word(row, 11), other[0] - row_word(row, 8)) -
                     f_06077de0(row_word(row, 10), other[2] - row_word(row, 9));
    if ((lane < 0 ? -lane : lane) < 0x20000) {
      *param_3 = *param_3 - (side < 0 ? -push : push);
    }
    else {
      *param_3 = *param_3 - (lane < 0 ? -push : push);
    }
    *param_4 = *param_4 - push * 5;
  }
}

// 0x06078afc: the overlay's course word for the current course (0x06077C74[*0x06006C04]).
int f_06078afc()
{
  return G<int>(0x06077c74 + (uint)G<int>(0x06006c04) * 4);
}

// 0x06078b08: the speed target (+0x90) and lateral target (+0x94) of controller param_2 for car param_1 from the
// learned records (the slot of 0x06079E7A for param_1: the line shorts of the first or second pass by the race's
// progress, and their mean) and the lane window param_3 (0: lateral offset, 1/2: room left/right, 3: speed): on the
// ground (+0x4E clear) the target speed follows the learned line with a gain by course and car class
// (0x06077CB0), other cars push it (0x0607893C), and the lateral target eases (M2E +0x98 clamp of 0x6666) toward the
// learned line or away from a car; in the air it drifts toward the room; it is kept inside the window.
void f_06078b08(int param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  const Ptr<int> car(param_2[0]);
  const int course = f_06078afc();
  const uint slot = 0x0607ad80 + (((uint)(param_1 & 0xffff) * 28) & 0xff);
  const int group = (G<short>(car.addr + 0x58) >> 2) * 2;
  int line;
  int target;
  if (G<short>(car.addr + 0x5a) < G<int>(0x060066b4) + 300) {
    line = f_06077de0((int)G<short>(G<uint>(slot + 4) + (uint)group) << 8, 0x131eb);
    target = G<int>(slot + 0x14);
  }
  else {
    line = f_06077de0((int)G<short>(G<uint>(slot + 8) + (uint)group) << 8, 0x131eb);
    target = G<int>(slot + 0x18);
  }
  const uint tables = G<uint>(0x06006c00);
  const uint driver = G<uint>(tables + 0xac0 + (uint)param_1 * 4);
  const int cls = G<int>(tables + 0xb24 + (uint)G<uchar>(driver + 0x50) * 4);
  const int gain = f_06077de0(target - line, G<int>(0x06077cb0 + (uint)course * 32 + (uint)cls * 4));
  const uint row = segment_row(G<short>(car.addr + 0x58));
  if (G<uchar>(car.addr + 0x4e) != 0) {
    const int room = param_3[0] < 0 ? param_3[1] : param_3[2];
    if (room > 0x1999) {
      param_2[0x25] = param_2[0x25] + (param_3[0] < 0 ? -0x1999 : 0x1999);
      param_2[0x24] = f_06077de0(param_2[0x24], 0xf333) + 0x71c;
    }
    else {
      param_2[0x25] = param_2[0x25] + (param_3[0] < 0 ? -room : room);
      param_2[0x24] = f_06077de0(param_2[0x24], 0xf333);
    }
  }
  else {
    SatStack frame;
    const Ptr<int> lateral = frame.alloc<int>(1);
    const Ptr<int> push = frame.alloc<int>(1);
    *lateral = 0;
    const int speed = param_3[3];
    *push = f_06077de0(gain, f_06077de0(speed, speed));
    f_0607893c(car, row, lateral, push);
    if (G<short>(car.addr + 0x5a) > G<int>(0x060066a8) * 300 + G<int>(0x060066b4)) {
      param_2[0x24] = f_06077de0(param_2[0x24], 0xfd70) + 0x1e5;
    }
    else {
      param_2[0x24] = line + *push;
      if (G<uchar>(0x06004e39) == 3) {
        param_2[0x24] = param_2[0x24] - param_2[0x2a];
      }
      if (param_2[0x24] < 0x8e38) {
        param_2[0x24] = 0x8e38;
      }
    }
    if (f_06077de0(car[11], car[12]) > 0) {
      const int l = *lateral;
      if ((l < 0 ? -l : l) > 0x83) {
        param_2[0x25] = param_2[0x25] + (int)CodeRef{G<uint>(0x060d0098)}(l, 0x6666);
      }
      else {
        const int learned = G<int>(G<uint>(slot) + (uint)((G<short>(car.addr + 0x58) >> 2) * 4) + 4);
        param_2[0x25] = param_2[0x25] + (int)CodeRef{G<uint>(0x060d0098)}(learned - param_2[0x25], 0x6666);
      }
    }
  }
  if (param_2[0x25] < param_3[0] - param_3[1]) {
    param_2[0x25] = param_3[0] - param_3[1];
  }
  if (param_2[0x25] > param_3[0] + param_3[2]) {
    param_2[0x25] = param_3[0] + param_3[2];
  }
}

// 0x06078dce: steer controller param_2 when its car is moving (+0x2C + +0x30 above 0): the heading 0x060CDB18 snaps
// to 0x060CDB3C when they are close (else M2E +0x150 of 0x42); the lane window (lateral offset, room each side) from
// the segment row; the aim point two segments ahead at the lateral target, scored by M2E +0x15C (0x4E): with a
// positive score the best of three to five segments ahead is kept (0x4F) and the targets set by 0x06078B08 (car
// param_1); else the lateral target is pushed 4.0 toward the road and the speed target set to 0x8E38; then M2E
// +0x150 of 0x4E, the speed eased (0x0607871C) and the steering set (0x06078868).
void f_06078dce(int param_1, Ptr<int> param_2)
{
  const Ptr<int> car(param_2[0]);
  if (car[11] + car[12] <= 0) {
    return;
  }
  SatStack frame;
  const Ptr<int> lane = frame.alloc<int>(4);
  const Ptr<int> steer = frame.alloc<int>(3);
  if (f_06077efa(0x060cdb3c, 0x060cdb18) < 0x83) {
    G<int>(0x060cdb18) = G<int>(0x060cdb3c);
    G<int>(0x060cdb1c) = G<int>(0x060cdb40);
    G<int>(0x060cdb20) = G<int>(0x060cdb44);
  }
  else {
    CodeRef{G<uint>(0x060d0150)}(0x42, 0x42);
  }
  const int seg = G<short>(car.addr + 0x58);
  const uint row = segment_row(seg);
  lane[0] = f_06077de0(row_word(row, 11), car[0] - row_word(row, 8)) -
            f_06077de0(row_word(row, 10), car[2] - row_word(row, 9));
  lane[1] = f_06077de0(row_word(row, 3), car[0] - row_word(row, 0)) -
            f_06077de0(row_word(row, 2), car[2] - row_word(row, 1)) + (int)0xfffe0000;
  lane[2] = f_06077de0(car[2] - row_word(row, 5), row_word(row, 6)) -
            f_06077de0(car[0] - row_word(row, 4), row_word(row, 7)) + (int)0xfffe0000;
  int ahead = G<short>(car.addr + 0x58) + 2;
  if (ahead >= 300) ahead -= 300;
  const uint row2 = segment_row(ahead);
  {
    const int x = f_06077de0(row_word(row2, 11), param_2[0x25]) + row_word(row2, 8) - car[0];
    const int z = row_word(row2, 9) - f_06077de0(row_word(row2, 10), param_2[0x25]) - car[2];
    G<int>(0x060cdba8) = x;
    G<int>(0x060cdbac) = 0;
    G<int>(0x060cdbb0) = z;
  }
  int best = (int)CodeRef{G<uint>(0x060d015c)}(0x4e, 0x4e, 0x42);
  lane[3] = f_06077de0(row_word(row, 11), row_word(row2, 10)) - f_06077de0(row_word(row, 10), row_word(row2, 11));
  if (best > 0) {
    for (int k = 3; k <= 5; k++) {
      int s = G<short>(car.addr + 0x58) + k;
      if (s >= 300) s -= 300;
      const uint rowk = segment_row(s);
      const int a = f_06077de0(row_word(rowk, 11), param_2[0x25]);
      const int b = f_06077de0(row_word(rowk, 10), param_2[0x25]);
      G<int>(0x060cdbb4) = row_word(rowk, 8) + a - car[0];
      G<int>(0x060cdbb8) = 0;
      G<int>(0x060cdbbc) = row_word(rowk, 9) - b - car[2];
      const int score = (int)CodeRef{G<uint>(0x060d015c)}(0x4f, 0x4f, 0x42);
      if (score > best) {
        G<int>(0x060cdba8) = G<int>(0x060cdbb4);
        G<int>(0x060cdbac) = G<int>(0x060cdbb8);
        G<int>(0x060cdbb0) = G<int>(0x060cdbbc);
        best = score;
      }
      const int c = f_06077de0(row_word(row, 11), row_word(rowk, 10));
      lane[3] = lane[3] + (c - f_06077de0(row_word(row, 10), row_word(rowk, 11)));
    }
    f_06078b08(param_1, param_2, lane);
  }
  else {
    steer[0] = G<int>(0x060cdb3c);
    steer[1] = G<int>(0x060cdb40);
    steer[2] = G<int>(0x060cdb44);
    const int across = f_06077de0(row_word(row, 11), steer[0]) - f_06077de0(row_word(row, 10), steer[2]);
    int step;
    if (f_06077de0(lane[0], across) > 0) {
      step = lane[0] < 0 ? (int)0xfffc0000 : 0x40000;
    }
    else {
      step = lane[0] < 0 ? 0x40000 : (int)0xfffc0000;
    }
    const int x = f_06077de0(row_word(row2, 11), step) + row_word(row2, 8) - car[0];
    const int z = row_word(row2, 9) - f_06077de0(row_word(row2, 10), step) - car[2];
    G<int>(0x060cdba8) = x;
    G<int>(0x060cdbac) = 0;
    G<int>(0x060cdbb0) = z;
    param_2[0x25] = step;
    param_2[0x24] = 0x8e38;
  }
  CodeRef{G<uint>(0x060d0150)}(0x4e, 0x4e);
  f_0607871c(param_2);
  f_06078868(car, param_2, steer);
}

}  // namespace spe::game
