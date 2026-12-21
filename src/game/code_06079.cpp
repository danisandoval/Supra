// Ported from SRPBRAIN.BIN (overlay at 0x06077000, loaded by 1.BIN's 0x06029650): functions at 0x06079000-0x06079FFF,
// in address order: the computer car's physics step (export +0x14, 0x06079F46 -> 0x06079984) and its set-up (export
// +0x10, 0x06079F32). The car (*controller) is 1.BIN's car object; its four wheels are M2E_STCF objects 0x4A-0x4D.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The three words at a (x, y, z), as a pointer.
Ptr<int> vec3(uint a)
{
  return Ptr<int>(a);
}

// The wheel suspension's push of wheel i into the body's force and torque sums, shared by 0x060792FC and 0x060794EA:
// the force 0x060CDBC0 added to 0x060CDB48 and kept in the controller (+0x5C + i * 12), the wheel object 0x50 placed
// at the overlay's wheel offset (0x06077C44 + i * 12, its y raised by the car's suspension word +0x2C + i * 4) by M2E
// +0x17C and +0x14C, and the force taken off the torque sum 0x060CDB00.
void wheel_force(int i, Ptr<int> ctl, Ptr<int> car)
{
  const Ptr<int> force = vec3(0x060cdbc0);
  const Ptr<int> sum = vec3(0x060cdb48);
  for (int k = 0; k < 3; k++) {
    sum[k] = sum[k] + force[k];
  }
  const uint off = (uint)(int)(signed char)(i * 12);
  for (int k = 0; k < 3; k++) {
    G<int>(ctl.addr + 0x5c + off + (uint)k * 4) = force[k];
  }
  CodeRef{G<uint>(0x060d017c)}(0x50, 0x50);
  SatStack frame;
  const Ptr<int> at = frame.alloc<int>(3);
  const uint tab = 0x06077c44 + off;
  at[0] = G<int>(tab);
  at[1] = G<int>(tab + 4) + car[11 + i];
  at[2] = G<int>(tab + 8);
  CodeRef{G<uint>(0x060d014c)}(0x50, 0x50, at);
  const Ptr<int> torque = vec3(0x060cdb00);
  for (int k = 0; k < 3; k++) {
    torque[k] = torque[k] - force[k];
  }
}

}  // namespace

// 0x060790e0: param_1[0] is the car's segment (0-299), param_1[1] its running segment count: the count moves by the
// step from its last value, taken modulo 300 into -200..200 (a step past the course's end wraps).
void f_060790e0(Ptr<short> param_1)
{
  const int last = param_1[1];
  const int step = f_06078074(300, param_1[0] - last);
  const int next = last + step;
  if (step < -200) {
    param_1[1] = (short)(next + 300);
    return;
  }
  param_1[1] = (short)(step > 200 ? next - 300 : next);
}

// 0x0607913a: load the physics state of car param_2 into M2E_STCF's work area: position (0x060CDAC4) and velocity
// (0x060CDADC, the car's +0x0C) and their sum (0x060CDAAC), angles (0x060CDAD0, the car's +0x18) and spin
// (0x060CDAE8: controller +0x40, the car's +0x5C, controller +0x48) and their sum (0x060CDAB8), the controller's
// +0x34 (0x060CDB54) and +0x50 (0x060CDAF4) vectors, 0x060CDB60 = (0, controller +0xA0 & 0xFFF, 0), and the matrix
// row of object param_3 (0x060CD800 + param_3 * 12) scaled by a quarter.
void f_0607913a(Ptr<int> param_1, Ptr<int> param_2, int param_3)
{
  const Ptr<int> pos = vec3(0x060cdac4);
  const Ptr<int> vel = vec3(0x060cdadc);
  const Ptr<int> next = vec3(0x060cdaac);
  for (int k = 0; k < 3; k++) {
    pos[k] = param_2[k];
    vel[k] = param_2[3 + k];
    next[k] = pos[k] + vel[k];
  }
  const Ptr<int> ang = vec3(0x060cdad0);
  const Ptr<int> spin = vec3(0x060cdae8);
  const Ptr<int> turned = vec3(0x060cdab8);
  ang[0] = param_2[6];
  spin[0] = param_1[0x10];
  turned[0] = ang[0] + spin[0];
  ang[1] = param_2[7];
  spin[1] = param_2[0x17];
  turned[1] = ang[1] + spin[1];
  ang[2] = param_2[8];
  spin[2] = param_1[0x12];
  turned[2] = ang[2] + spin[2];
  for (int k = 0; k < 3; k++) {
    G<int>(0x060cdb54 + (uint)k * 4) = param_1[0xd + k];
    G<int>(0x060cdaf4 + (uint)k * 4) = param_1[0x14 + k];
  }
  G<int>(0x060cdb60) = 0;
  G<int>(0x060cdb68) = 0;
  G<uint>(0x060cdb64) = (uint)param_1[0x28] & 0xfff;
  const uint row = 0x060cd800 + (uint)param_3 * 12;
  for (int k = 0; k < 3; k++) {
    G<int>(row + (uint)k * 4) = f_06077de0(G<int>(row + (uint)k * 4), 0x4000);
  }
}

// 0x06079250: set up M2E_STCF for the car's step (+0xD0, +0x198 of 0x39, +0x194 of 0x3A, the four wheel objects
// 0x4A-0x4D from the overlay's tables 0x06077D70 + 12 each by +0x18C, objects 0x43 and 0x45 from 0x06077DA0 and
// 0x06077DAC by +0x190) and clear the force (0x060CDB48), torque (0x060CDB00) and 0x060CDB0C sums.
void f_06079250()
{
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0198)}(0x39);
  CodeRef{G<uint>(0x060d0194)}(0x3a);
  for (uint i = 0; i < 4; i++) {
    CodeRef{G<uint>(0x060d018c)}(0x4a + i, 0x06077d70 + i * 12);
  }
  CodeRef{G<uint>(0x060d0190)}(0x43, 0x06077da0);
  CodeRef{G<uint>(0x060d0190)}(0x45, 0x06077dac);
  for (uint k = 0; k < 3; k++) {
    G<int>(0x060cdb48 + k * 4) = 0;
    G<int>(0x060cdb00 + k * 4) = 0;
    G<int>(0x060cdb0c + k * 4) = 0;
  }
}

// 0x060792fc: wheel param_1 off the ground (flag 0x8000 of its probe), at height param_2: its offset from the body
// (wheel object 0x4A + i less 0x060CDAAC) against the axis from the overlay (0x06077DB8) crossed with 0x060CDBB4 gives
// a damped force (0x1F40000 / (0xFA00000 + 0x3E80000 * d^2) * param_2) added to object param_4's row; the wheel's
// last force (controller +0x5C + i * 12) is pushed again (wheel_force), and the speed (+0x8C) scaled by 0xFEFA.
void f_060792fc(int param_1, int param_2, Ptr<int> param_3, int param_4)
{
  const Ptr<int> car(param_3[0]);
  const uint wheel = 0x060cd800 + (uint)(param_1 + 0x4a) * 12;
  const Ptr<int> force = vec3(0x060cdbc0);
  for (int k = 0; k < 3; k++) {
    force[k] = G<int>(wheel + (uint)k * 4) - G<int>(0x060cdaac + (uint)k * 4);
  }
  const Ptr<int> axis = vec3(0x060cdba8);
  for (int k = 0; k < 3; k++) {
    axis[k] = G<int>(0x06077db8 + (uint)k * 4);
  }
  f_06077fda(0x060cdba8, 0x060cdba8, 0x060cdbb4);
  const int d = f_06077efa(0x060cdbc0, 0x060cdba8);
  const int d2 = f_06077de0(d, d);
  const int den = f_06077de0(0x3e80000, d2);
  const int k0 = f_06077de0(f_06077e80(0x1f40000, den + 0xfa00000), 0xfa00000);
  const Ptr<int> dir = vec3(0x060cdbb4);
  force[0] = f_06077de0(dir[0], f_06077de0(k0, param_2));
  force[1] = f_06077de0(dir[1], f_06077de0(k0, param_2));
  force[2] = f_06077de0(dir[2], f_06077de0(k0, param_2));
  const uint row = 0x060cd800 + (uint)param_4 * 12;
  for (int k = 0; k < 3; k++) {
    G<int>(row + (uint)k * 4) = G<int>(row + (uint)k * 4) + force[k];
  }
  const uint off = (uint)(int)(signed char)(param_1 * 12);
  for (int k = 0; k < 3; k++) {
    force[k] = G<int>(param_3.addr + 0x5c + off + (uint)k * 4);
  }
  wheel_force(param_1, param_3, car);
  param_3[0x23] = f_06077de0(param_3[0x23], 0xfefa);
}

// 0x060794ea: wheel param_1 on the ground at compression param_2: its height above the car (+0x3C + i * 4) kept, the
// spring force (0xB3620 per unit below 0; 0x166C40 up to 0x3333 less a damper 0x285C74 on the change from the last
// compression +0x2C + i * 4, never below 0; past 0x3333 0xFA0000 per unit more, compression held at 0x3333) along
// the ground normal 0x060CDBB4 (also summed at 0x060CDB0C) pushed into the car (wheel_force).
void f_060794ea(int param_1, int param_2, Ptr<int> param_3, int param_4)
{
  const Ptr<int> car(param_3[0]);
  G<int>(car.addr + 0x3c + (uint)param_1 * 4) =
      G<int>(0x060cd804 + (uint)(param_1 + 0x4a) * 12) + param_2 - car[1];
  const uint last = car.addr + 0x2c + (uint)param_1 * 4;
  int spring;
  if (param_2 < 0) {
    spring = f_06077de0(param_2, 0xb3620);
    param_2 = 0;
  }
  else if (param_2 > 0x3333) {
    spring = f_06077de0(param_2 - 0x3333, 0xfa0000);
    param_2 = 0x3333;
    spring += f_06077de0(0x3333, 0x166c40);
    spring -= f_06077de0(G<int>(last) - 0x3333, 0x285c74);
    if (spring < 0) spring = 0;
  }
  else {
    spring = f_06077de0(param_2, 0x166c40);
    spring -= f_06077de0(G<int>(last) - param_2, 0x285c74);
    if (spring < 0) spring = 0;
  }
  G<int>(last) = param_2;
  const Ptr<int> normal = vec3(0x060cdbb4);
  const Ptr<int> normals = vec3(0x060cdb0c);
  for (int k = 0; k < 3; k++) {
    normals[k] = normals[k] + normal[k];
  }
  const Ptr<int> force = vec3(0x060cdbc0);
  for (int k = 0; k < 3; k++) {
    force[k] = f_06077de0(normal[k], spring);
  }
  wheel_force(param_1, param_3, car);
}

// 0x0607968e: the drag: M2E +0x150 of 0x41, the force 0x060CDB54 * 200 applied at the overlay's point 0x06077DC4
// (object 0x50 by +0x17C, +0x14C) and taken off the torque sum 0x060CDB00.
void f_0607968e()
{
  CodeRef{G<uint>(0x060d0150)}(0x41, 0x41);
  const Ptr<int> force = vec3(0x060cdbc0);
  for (int k = 0; k < 3; k++) {
    force[k] = f_06077de0(G<int>(0x060cdb54 + (uint)k * 4), 0xc80000);
  }
  CodeRef{G<uint>(0x060d017c)}(0x50, 0x50);
  CodeRef{G<uint>(0x060d014c)}(0x50, 0x50, 0x06077dc4);
  const Ptr<int> torque = vec3(0x060cdb00);
  for (int k = 0; k < 3; k++) {
    torque[k] = torque[k] - force[k];
  }
}

// 0x060796fe: integrate: the torque sum plus object param_2 + 1's row, scaled per axis by 0x060CDAF4, into the spin
// 0x060CDAE8; the force sum plus object param_2's row, times 65 (16.16), into the velocity 0x060CDADC, which goes to
// param_1 and (with y 0) to the heading 0x060CDB18.
void f_060796fe(Ptr<int> param_1, int param_2)
{
  const Ptr<int> torque = vec3(0x060cdb00);
  const uint row1 = 0x060cd800 + (uint)(param_2 + 1) * 12;
  for (int k = 0; k < 3; k++) {
    torque[k] = torque[k] + G<int>(row1 + (uint)k * 4);
  }
  for (int k = 0; k < 3; k++) {
    torque[k] = f_06077de0(torque[k], G<int>(0x060cdaf4 + (uint)k * 4));
  }
  const Ptr<int> spin = vec3(0x060cdae8);
  for (int k = 0; k < 3; k++) {
    spin[k] = spin[k] + torque[k];
  }
  const Ptr<int> force = vec3(0x060cdb48);
  const uint row0 = 0x060cd800 + (uint)param_2 * 12;
  for (int k = 0; k < 3; k++) {
    force[k] = force[k] + G<int>(row0 + (uint)k * 4);
  }
  for (int k = 0; k < 3; k++) {
    force[k] = f_06077de0(force[k], 0x41);
  }
  const Ptr<int> vel = vec3(0x060cdadc);
  for (int k = 0; k < 3; k++) {
    vel[k] = vel[k] + force[k];
  }
  param_1[0] = vel[0];
  param_1[1] = vel[1];
  param_1[2] = vel[2];
  const int x = param_1[0];
  const int z = param_1[2];
  G<int>(0x060cdb18) = x;
  G<int>(0x060cdb1c) = 0;
  G<int>(0x060cdb20) = z;
}

// 0x06079854: store the step's result in car param_3: velocity (+0x0C) = heading 0x060CDB18 with y from param_1[1],
// position (+0x00) moved by it, the controller's +0x34 cleared, M2E +0x16C of 0x3E with 0x6666, the spin into the
// controller (+0x40) and the car's yaw rate (+0x5C, times param_4), the angles (+0x18) turned by it after M2E +0x160
// of 0x3C, and the velocity's x and z scaled by param_4 and its y lowered by 0x2DE (gravity).
void f_06079854(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3, int param_4)
{
  const Ptr<int> vel = vec3(0x060cdadc);
  const Ptr<int> heading = vec3(0x060cdb18);
  vel[0] = heading[0] + 0;
  vel[1] = heading[1] + param_1[1];
  vel[2] = heading[2] + 0;
  param_3[3] = vel[0];
  param_3[4] = vel[1];
  param_3[5] = vel[2];
  const Ptr<int> pos = vec3(0x060cdac4);
  for (int k = 0; k < 3; k++) {
    pos[k] = pos[k] + vel[k];
  }
  param_3[0] = pos[0];
  param_3[1] = pos[1];
  param_3[2] = pos[2];
  const Ptr<int> drag = vec3(0x060cdb54);
  drag[0] = 0;
  drag[1] = 0;
  drag[2] = 0;
  param_2[0xd] = drag[0];
  param_2[0xe] = drag[1];
  param_2[0xf] = drag[2];
  CodeRef{G<uint>(0x060d016c)}(0x3e, 0x3e, 0x6666);
  const Ptr<int> spin = vec3(0x060cdae8);
  param_2[0x10] = spin[0];
  param_2[0x11] = spin[1];
  param_2[0x12] = spin[2];
  param_3[0x17] = f_06077de0(param_2[0x11], param_4);
  const Ptr<int> ang = vec3(0x060cdad0);
  for (int k = 0; k < 3; k++) {
    ang[k] = ang[k] + spin[k];
  }
  CodeRef{G<uint>(0x060d0160)}(0x3c, 0x3c);
  param_3[6] = ang[0];
  param_3[7] = ang[1];
  param_3[8] = ang[2];
  param_3[3] = f_06077de0(param_3[3], param_4);
  param_3[5] = f_06077de0(param_3[5], param_4);
  param_3[4] = param_3[4] - 0x2de;
}

// 0x06079984: the computer car's step (export +0x14 through 0x06079F46; param_1 the car's id, its records slot,
// param_2 its controller): physics state loaded (0x0607913A), M2E set up (+0xC8, 0x06079250), the four wheels probed
// (M2E +0x1C8, +0x1D0: segment, height, flags into the car's +0x54) and pushed (0x060792FC off the ground, 0x060794EA
// on it), the drag (0x0607968E), +0xCC; the lap boost (+0xA8 up 0x71C each 300 segments, laps at +0xA4), the segment
// (+0x58, +0xA0) and its count (0x060790E0), the integration (0x060796FE); then by the drive mode 0x0600677C[...]: 0/1
// drive by the learned line (0x06078DCE) or, spun out (+0x52), wait for the speed to drop below 0x51E (grip 0xE70A);
// 2 follow the controller's own heading and position; 3/4 no grip; the result stored (0x06079854), the roll and pitch
// (+0x20, +0x18) damped when they agree with the spin, and the yaw (+0x28) turned by the heading's dot with 0x060CDB3C.
void f_06079984(int param_1, Ptr<int> param_2)
{
  const Ptr<int> car(param_2[0]);
  const uint id = G<uchar>(car.addr + 0x4f);
  const int body = (int)id * 6 + 13;
  f_0607913a(param_2, car, body + 1);
  CodeRef{G<uint>(0x060d00c8)}();
  f_06079250();
  SatStack frame;
  const Ptr<uint> flags = frame.alloc<uint>(1);
  const Ptr<int> height = frame.alloc<int>(1);
  const Ptr<int> pos = frame.alloc<int>(3);
  const Ptr<int> segs = frame.alloc<int>(4);
  for (int i = 0; i < 4; i++) {
    CodeRef{G<uint>(0x060d01c8)}(i + 0x4a, 0x39, 0x4f, 0x48);
    CodeRef{G<uint>(0x060d01d0)}(0x48, height, flags, segs + i);
    const uint f = *flags;
    G<uint>(car.addr + 0x54) = (G<uint>(car.addr + 0x54) >> 8) | ((f & 0xf0000) << 8) | (f & 0x80000000u);
    if ((f & 0x8000) != 0) {
      f_060792fc(i, *height, param_2, body);
    }
    else {
      f_060794ea(i, *height, param_2, body);
    }
  }
  f_0607968e();
  CodeRef{G<uint>(0x060d00cc)}();
  const int seg = segs[0] & 0xfff;
  if (G<short>(car.addr + 0x5a) >= (param_2[0x29] + 1) * 300) {
    param_2[0x2a] = param_2[0x2a] + 0x71c;
    param_2[0x29] = param_2[0x29] + 1;
  }
  param_2[0x28] = segs[0];
  G<short>(car.addr + 0x58) = (short)seg;
  f_060790e0(Ptr<short>(car.addr + 0x58));
  f_060796fe(pos, body);
  int grip = 0xfefa;
  const int which = (G<uchar>(0x06004e39) == 8 && param_1 != 0) ? 1 : 0;
  const int mode = G<int>(0x0600677c + (uint)which * 4);
  if (mode == 0 || mode == 1) {
    if (G<char>(car.addr + 0x52) != 0) {
      if ((int)CodeRef{G<uint>(0x060d013c)}(0x42) < 0x51e) {
        G<char>(car.addr + 0x52) = 0;
        param_2[0x23] = 0;
        G<int>(0x060cdb18) = 0;
        G<int>(0x060cdb1c) = 0;
        G<int>(0x060cdb20) = 0;
      }
      grip = 0xe70a;
    }
    else {
      if ((int)CodeRef{G<uint>(0x060d01c0)}(id) > 0) {
        param_2[0x23] = (int)CodeRef{G<uint>(0x060d013c)}(0x42);
      }
      if ((int)CodeRef{G<uint>(0x060d013c)}(0x46) > 0x6666) {
        G<char>(car.addr + 0x52) = 1;
      }
      else {
        f_06078dce(param_1, param_2);
      }
    }
  }
  else if (mode == 2) {
    const int x = param_2[7];
    const int z = param_2[9];
    G<int>(0x060cdb18) = x;
    G<int>(0x060cdb1c) = 0;
    G<int>(0x060cdb20) = z;
    param_2[0x23] = (int)CodeRef{G<uint>(0x060d013c)}(0x42);
    G<int>(0x060cdaec) = (int)CodeRef{G<uint>(0x060d00b0)}(param_2[0xb] - car[7]);
    const uint row = 0x0605d000 + (uint)(G<short>(car.addr + 0x58) * 0x30);
    const int a = f_06077de0(G<int>(row + 0x2c), car[0] - G<int>(row + 0x20));
    param_2[0x25] = a - f_06077de0(G<int>(row + 0x28), car[2] - G<int>(row + 0x24));
    car[3] = param_2[7];
    car[5] = param_2[9];
  }
  else if (mode == 3 || mode == 4) {
    grip = 0;
  }
  f_06079854(pos, param_2, car, grip);
  if ((param_2[0x12] < 0) == (car[8] < 0)) {
    const int v = car[8];
    int sq = f_06077de0(v, v);
    if (car[8] < 0) sq = -sq;
    car[8] = car[8] - f_06077de0(0x1cccc, sq);
  }
  if ((param_2[0x10] < 0) == (car[6] < 0)) {
    const int v = car[6];
    int sq = f_06077de0(v, v);
    if (car[6] < 0) sq = -sq;
    car[6] = car[6] - f_06077de0(0x1cccc, sq);
  }
  const int turn = f_06077de0(f_06077efa(0x060cdb3c, 0x060cdadc), 0x35555);
  car[10] = (int)CodeRef{G<uint>(0x060d00b0)}(car[10] + turn);
}

// 0x06079cc2: reset controller param_1 from its car (*param_1): forces, spin and wheel forces cleared, the car's
// position, velocity and angles copied (+0x10, +0x1C, +0x28), the constants +0x4C = 1000.0, +0x50 = 21, +0x54 = 16,
// +0x58 = 32, speed and targets, laps and boost cleared, the flags at +0xAC/+0xAD/+0xB0 cleared and the car's id
// (+0x4F) kept at +0xAE.
void f_06079cc2(Ptr<int> param_1)
{
  const Ptr<int> car(param_1[0]);
  for (int i = 0xd; i <= 0x12; i++) {
    param_1[i] = 0;
  }
  for (int i = 0x17; i <= 0x22; i++) {
    param_1[i] = 0;
  }
  param_1[4] = car[0];
  param_1[5] = car[1];
  param_1[6] = car[2];
  param_1[10] = car[6];
  param_1[11] = car[7];
  param_1[12] = car[8];
  param_1[7] = car[3];
  param_1[8] = car[4];
  param_1[9] = car[5];
  param_1[0x13] = 0x3e80000;
  param_1[0x15] = 0x10;
  param_1[0x14] = 0x15;
  param_1[0x16] = 0x20;
  param_1[0x24] = 0;
  param_1[0x23] = 0;
  param_1[0x25] = 0;
  param_1[0x28] = 0;
  param_1[0x29] = 0;
  param_1[0x2a] = 0;
  G<uchar>(param_1.addr + 0xac) = 0;
  G<uchar>(param_1.addr + 0xb0) = 0;
  G<uchar>(param_1.addr + 0xad) = 0;
  G<uchar>(param_1.addr + 0xae) = G<uchar>(car.addr + 0x4f);
}

// 0x06079d90: set up computer car param_1 (controller; *param_1 the car): the controller reset (0x06079CC2), the car's
// suspension words (+0x2C-+0x38) 0.2 and its wheel heights, yaw rate, roll/pitch rates, spin-out flag and segment
// counters cleared, its M2E objects (id * 6 + 9..14) registered with the overlay's model table 0x06077DD0 by +0x1B4,
// the rows of objects id * 6 + 13 and + 14 cleared, and 0x0607AE60 set when the mode (0x06004E39: 8 and 1 by
// 0x06004E5E, others by 0x06004E63) asks for the slope boost.
void f_06079d90(Ptr<int> param_1)
{
  const Ptr<int> car(param_1[0]);
  const uint id = G<uchar>(car.addr + 0x4f);
  f_06079cc2(param_1);
  car[11] = 0x3333;
  car[12] = 0x3333;
  car[13] = 0x3333;
  car[14] = 0x3333;
  car[15] = 0;
  car[16] = 0;
  car[17] = 0;
  car[18] = 0;
  car[0x17] = 0;
  car[10] = 0;
  car[9] = 0;
  G<uchar>(car.addr + 0x52) = 0;
  G<short>(car.addr + 0x58) = 0;
  G<short>(car.addr + 0x5a) = 0;
  const uint n = id * 6 + 13;
  CodeRef{G<uint>(0x060d01b4)}(id, 0x06077dd0, ((n - 3) << 24) | ((n - 1) << 16) | ((n - 4) << 8) | (n - 2),
                               ((n + 1) << 24) | (n << 16));
  const uint a = 0x060cd800 + n * 12;
  G<uint>(a) = 0;
  G<uint>(a + 4) = 0;
  G<uint>(a + 8) = 0;
  const uint b = 0x060cd800 + (n + 1) * 12;
  G<uint>(b) = 0;
  G<uint>(b + 4) = 0;
  G<uint>(b + 8) = 0;
  G<uchar>(0x0607ae60) = 0;
  const uchar mode = G<uchar>(0x06004e39);
  if (mode == 8 || mode == 1) {
    if (G<char>(0x06004e5e) == 1) {
      G<uchar>(0x0607ae60) = 1;
    }
  }
  else if (G<char>(0x06004e63) == 1) {
    G<uchar>(0x0607ae60) = 1;
  }
}

// 0x06079e7a: point slot param_1 (0x0607AD80 + param_1 * 28) at records set param_1 (0: 0x06004F04, else 0x06049000)
// for this course (0x06078AFC): its line words (+course * 300), the two passes' shorts (+0x5DC, +0x672 + course *
// 0x134), the pass counts (+0xBE4 + course * 8) and the two means (+0x708, +0x70C); returns 0x130 (r0 left).
int f_06079e7a(int param_1)
{
  const int course = f_06078afc();
  const uint base = param_1 == 0 ? 0x06004f04 : 0x06049000;
  const uint slot = 0x0607ad80 + (((uint)(param_1 & 0xffff) * 28) & 0xff);
  G<uint>(slot) = base + (uint)(int)(short)(course * 300);
  const uint off = (uint)(int)(short)(course * 0x134);
  G<uint>(slot + 4) = base + 0x5dc + off;
  G<uint>(slot + 8) = base + 0x672 + off;
  G<int>(slot + 12) = G<int>(base + 0xbe4 + (uint)course * 8);
  G<int>(slot + 16) = G<int>(base + 0xbe8 + (uint)course * 8);
  G<int>(slot + 20) = G<int>(base + 0x708 + off);
  G<int>(slot + 24) = G<int>(base + 0x70c + off);
  return 0x130;
}

// 0x06079f32 (export +0x10): set up computer car param_1 with controller param_2: the car (0x06079D90), then its
// records slot (0x06079E7A); returns 0x06079E7A's r0.
int f_06079f32(int param_1, Ptr<int> param_2)
{
  f_06079d90(param_2);
  return f_06079e7a(param_1);
}

// 0x06079f46 (export +0x14): a tail call of the computer car's step 0x06079984.
void f_06079f46(int param_1, Ptr<int> param_2)
{
  f_06079984(param_1, param_2);
}

}  // namespace spe::game
