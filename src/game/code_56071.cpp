// LIVE.BIN (0STC/LIVE.BIN, overlay tag 5): the replay's camera, at 0x06071000-0x06071FFF. Ported from the SH-2
// code (sh2dis.py); Ghidra covers only part of it.
#include "game/functions.h"
#include "game/port.h"
#include "game/rate.h"

namespace spe::game {

namespace {

// The camera object (0x06071f6c): +8 the current entry of the table at 0x06071008, +0x20 the car followed, +0x40
// the free camera's turn angle.
constexpr uint kCam = 0x06071f6c;
// The fixed camera (0x06071fb0): its matrix (48 bytes), +48 its position, +72 its zoom factor.
constexpr uint kFixed = 0x06071fb0;
// The free camera (0x06071ffc): +60 an offset, +84 radii, +96 angle steps, +108 angles, +12 its matrix (48 bytes).
constexpr uint kFree = 0x06071ffc;

// Copy a 3-word vector (the struct copies 0x060722e8 makes for arguments passed by value).
void copy_vec(uint dst, uint src)
{
  f_560722e8(dst, src, 12);
}

}  // namespace

// 0x060710a4: set the fixed camera's position (+48..+56 of 0x06071fb0) and its zoom factor (+72)
void f_560710a4(int x, int y, int z, int zoom)
{
  G<int>(kFixed + 48) = x;
  G<int>(kFixed + 52) = y;
  G<int>(kFixed + 56) = z;
  G<int>(kFixed + 72) = zoom;
}

// 0x060710b2: build the fixed camera's matrix looking at the position pos (3 words) from its own position: push,
// identity, point along pos - camera, move back by the distance times the zoom factor, move to the camera; store the
// matrix at 0x06071fb0 and copy its 48 bytes to out (a stack argument on the SH-2)
void f_560710b2(int pos, uint out)
{
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(4);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  int dx = G<int>(pos) - G<int>(kFixed + 48);
  int dy = G<int>(pos + 4) - G<int>(kFixed + 52);
  int dz = G<int>(pos + 8) - G<int>(kFixed + 56);
  int dist = (int)CodeRef{G<uint>(0x060d0140)}(dx, dy, dz);
  v[0] = dist;
  v[1] = 0;
  v[2] = 0;
  v[3] = (int)f_56072084(-dist, G<int>(kFixed + 72));
  CodeRef{G<uint>(0x060d00e0)}(v.addr + 4);
  CodeRef{G<uint>(0x060d00fc)}(dx, dy, dz);
  v[1] = -G<int>(kFixed + 48);
  v[2] = -G<int>(kFixed + 52);
  v[3] = -G<int>(kFixed + 56);
  CodeRef{G<uint>(0x060d00e0)}(v.addr + 4);
  CodeRef{G<uint>(0x060d00d4)}(kFixed);
  CodeRef{G<uint>(0x060d00cc)}();
  f_560722dc(out, kFixed, 48);
}

// 0x06071162: start the free camera: words 0, 1, 0 at 0x06071ffc, then the four vectors passed by value (offset,
// radii, angle steps, angles) at +60, +84, +96 and +108
void f_56071162(uint offset, uint radii, uint steps, uint angles)
{
  G<int>(kFree + 8) = 0;
  G<int>(kFree) = 0;
  G<int>(kFree + 4) = 1;
  copy_vec(kFree + 60, offset);
  copy_vec(kFree + 84, radii);
  copy_vec(kFree + 96, steps);
  copy_vec(kFree + 108, angles);
}

// 0x060711ae: step the free camera's angles (each wrapped by 0x060d00b0), place it on the ellipsoid they give around
// its offset, and build its matrix: push, identity, look from that point, then the car's rotation (+0x20, +0x18,
// +0x1c, negated) and position (+0..+8, negated); store the matrix at 0x06072008 and copy its 48 bytes to out
void f_560711ae(int car, uint out)
{
  SatStack frame;
  Ptr<int> neg = frame.alloc<int>(3);
  Ptr<int> eye = frame.alloc<int>(3);
  CodeRef wrap{G<uint>(0x060d00b0)};
  G<int>(kFree + 108) = (int)wrap(G<int>(kFree + 108) + G<int>(kFree + 96));
  G<int>(kFree + 112) = (int)wrap(G<int>(kFree + 112) + G<int>(kFree + 100));
  G<int>(kFree + 116) = (int)wrap(G<int>(kFree + 116) + G<int>(kFree + 104));
  eye[0] = (int)CodeRef{G<uint>(0x060d00a4)}(G<int>(kFree + 108), G<int>(kFree + 84)) + G<int>(kFree + 60);
  eye[1] = (int)CodeRef{G<uint>(0x060d00a4)}(G<int>(kFree + 112), G<int>(kFree + 88)) + G<int>(kFree + 64);
  eye[2] = (int)CodeRef{G<uint>(0x060d00a8)}(G<int>(kFree + 116), G<int>(kFree + 92)) + G<int>(kFree + 68);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00fc)}(-eye[0], -eye[1], -eye[2]);
  neg[0] = -eye[0];
  neg[1] = -eye[1];
  neg[2] = -eye[2];
  CodeRef{G<uint>(0x060d00e0)}(neg.addr);
  CodeRef{G<uint>(0x060d00f0)}(-G<int>(car + 32));
  CodeRef{G<uint>(0x060d00e8)}(-G<int>(car + 24));
  CodeRef{G<uint>(0x060d00ec)}(-G<int>(car + 28));
  neg[0] = -G<int>(car);
  neg[1] = -G<int>(car + 4);
  neg[2] = -G<int>(car + 8);
  CodeRef{G<uint>(0x060d00e0)}(neg.addr);
  CodeRef{G<uint>(0x060d00d4)}(kFree + 12);
  CodeRef{G<uint>(0x060d00cc)}();
  f_560722dc(out, kFree + 12, 48);
}

// 0x06071334: pick the current entry from the table at 0x06006200 and copy its pointers into the object at
// 0x06071f6c, then run the tail code at 0x06071098 (store a constant at offset 0x40 of the object at 0x06071f6c)
void f_56071334()
{
  Ptr<undefined> table = G<Ptr<undefined>>(0x06071440).get();
  Ptr<undefined> obj = G<Ptr<undefined>>(0x0607143c).get();
  if (*(Ptr<int>)(table + G<short>(0x06071432)) == 0) {
    *(Ptr<undefined4>)(obj + 8) = 1;
  }
  else {
    *(Ptr<undefined4>)(obj + 8) = *(Ptr<undefined4>)(table + G<short>(0x06071432));
  }
  int stride = (int)G<short>(0x06071434);
  for (int i = 0; i < *(Ptr<int>)(table + G<short>(0x06071438)); i = i + 1) {
    *(Ptr<undefined4>)(obj + i * 4 + 0x20) = *(Ptr<undefined4>)(i * stride + *(Ptr<int>)(table + G<short>(0x06071436)));
  }
  // tail: bra 0x06071098
  *(Ptr<undefined4>)(G<int>(0x060712e4) + 0x40) = G<undefined4>(0x060712e8);
}

// 0x06071378: the replay camera, once a field. The current entry (camera object +8) of the 16-byte records at
// 0x06071008 gives a range (9 when the word at 0x06006ba8 is set), a -1-terminated list of course points, their
// camera positions (12 bytes each) and zoom factors (+12 of 20-byte records). Near one of those points (the car's
// course point, short +0x58, within the range) the fixed camera there looks at the car (raised by 5.0); elsewhere
// the free camera circles the car (its turn angle at +0x40 advanced by a quarter degree). The matrix is then loaded
// (0x060d00d0, 0x060d00d8).
void f_56071378()
{
  SatStack frame;
  Ptr<int> mtx = frame.alloc<int>(12);
  int entry = G<int>(kCam + 8);
  uint rec = 0x06071008 + (uint)entry * 16;
  int range = G<int>(0x06006ba8) == 0 ? G<int>(rec) : 9;
  uint points = G<uint>(rec + 4);
  uint positions = G<uint>(rec + 8);
  uint zooms = G<uint>(rec + 12);
  int car = G<int>(kCam + 0x20);
  bool found = false;
  int i = 0;
  if (points != 0) {
    int at = (int)G<short>(car + 0x58);
    for (; G<int>(points + i * 4) != -1; i++) {
      int p = G<int>(points + i * 4);
      if (p - range < at && at < p + range) {
        found = true;
        break;
      }
    }
  }
  if (found) {
    uint pos = positions + i * 12;
    f_560710a4(G<int>(pos), G<int>(pos + 4) + 0x50000, G<int>(pos + 8), G<int>(zooms + i * 20 + 12));
    f_560710b2(car, mtx.addr);
  }
  else {
    Ptr<int> angles = frame.alloc<int>(3);
    Ptr<int> steps = frame.alloc<int>(3);
    Ptr<int> radii = frame.alloc<int>(3);
    Ptr<int> offset = frame.alloc<int>(3);
    offset[0] = 0;
    offset[1] = 0x10000;
    offset[2] = 0;
    radii[0] = 0x30000;
    radii[1] = 0x10000;
    radii[2] = 0x40000;
    steps[0] = f_56072110(0x3243f, 0xb40000);
    steps[1] = f_56072110(0x3243f, 0xb40000);
    steps[2] = f_56072110(0x3243f, 0xb40000);
    int turn = G<int>(kCam + 0x40);
    angles[0] = turn;
    angles[1] = 0;
    angles[2] = turn;
    CodeRef wrap{G<uint>(0x060d00b0)};
    int step = f_56072110((int)f_56072084(0x8000, 0x3243f), 0xb40000);
    // (60 Hz, game/rate.h: the turn is a per-tick increment, half a step at 60; the rest of the view is derived from
    // the car and the turn each step)
    G<int>(kCam + 0x40) = (int)wrap(G<int>(kCam + 0x40) + rate::half(step));
    f_56071162(offset.addr, radii.addr, steps.addr, angles.addr);
    f_560711ae(car, mtx.addr);
  }
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d00d8)}(mtx.addr);
}

}  // namespace spe::game
