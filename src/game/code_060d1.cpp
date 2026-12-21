// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D1000-0x060D1FFF, in address order. Most are export
// entries of the 3D library's vector table: 12-byte vectors (x, y, z ints) at 0x060CD800, addressed by index.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The address of vector `index` in the table at 0x060CD800.
uint vec(int index)
{
  return 0x060cd800 + uint(index) * 12;
}

// The square root of the 64-bit sum of squares hi:lo (0x060D101C and 0x060D10E0): small sums go to 0x060D62E0 as
// they are; larger ones are shifted right by 8 or 16 first (0x060D8F46 is an arithmetic >> 8 on r0, done here
// natively) and the root shifted back, saturating at 0x7FFFFFFF.
int vec_length(uint hi, uint lo)
{
  if ((hi & 0xffff8000u) == 0) return int(f_060d62e0(int(hi), lo));
  if ((hi & 0xff800000u) != 0) {
    const uint nlo = (hi << 16) | ((lo >> 16) & 0xffff);
    const uint nhi = (hi >> 16) & 0xffff;
    const uint r = f_060d62e0(int(nhi), nlo);
    if (r & 0xff800000u) return 0x7fffffff;
    return int(r << 8);
  }
  const uint nlo = ((hi & 0xff) << 24) | (uint(int(lo) >> 8) & 0xffffff);
  const uint nhi = uint(int(hi) >> 8) & 0xffffff;
  const uint r = f_060d62e0(int(nhi), nlo);
  if (r & 0xf8000000u) return 0x7fffffff;
  return int(r << 4);
}

}  // namespace

// 0x060d101c (export): the length of vector `index` (squares summed by 0x060D6194).
int f_060d101c(int index)
{
  const uint v = vec(index);
  SatStack frame;
  Ptr<uint> sum = frame.alloc<uint>(2);
  f_060d6194(G<uint>(v), G<uint>(v + 4), G<int>(v + 8), sum);
  return vec_length(sum[0], sum[1]);
}

// 0x060d10e0 (export): the length of the vector (x, y, z).
int f_060d10e0(int x, int y, int z)
{
  SatStack frame;
  Ptr<uint> sum = frame.alloc<uint>(2);
  f_060d6194(uint(x), uint(y), z, sum);
  return vec_length(sum[0], sum[1]);
}

// 0x060d11b6 (export, from the disassembly): the dot product of vectors a and b (0x060D6276).
uint f_060d11b6(int a, int b)
{
  return f_060d6276(Ptr<uint>(vec(a)), Ptr<uint>(vec(b)));
}

// 0x060d11d6 (export, from the disassembly): vector dst = b x c (0x060D6356).
void f_060d11d6(int dst, int b, int c)
{
  f_060d6356(Ptr<int>(vec(dst)), Ptr<uint>(vec(b)), Ptr<uint>(vec(c)));
}

// 0x060d1204 (export): vector dst = b x *v, both operands copied to the stack first.
void f_060d1204(int dst, int b, Ptr<undefined4> v)
{
  SatStack frame;
  Ptr<uint> copy_v = frame.alloc<uint>(3);
  Ptr<uint> copy_b = frame.alloc<uint>(3);
  const uint pb = vec(b);
  copy_b[0] = G<uint>(pb);
  copy_b[1] = G<uint>(pb + 4);
  copy_b[2] = G<uint>(pb + 8);
  copy_v[0] = uint(v[0]);
  copy_v[1] = uint(v[1]);
  copy_v[2] = uint(v[2]);
  f_060d6356(Ptr<int>(vec(dst)), copy_b, copy_v);
}

// 0x060d125a (export, from the disassembly): vector dst = src scaled to length 1.0 (each component divided by the
// length, 0x060D61FC); a zero vector gives zero. Returns the length.
int f_060d125a(int dst, int src)
{
  const uint d = vec(dst);
  const uint s = vec(src);
  const int len = f_060d101c(src);
  if (len == 0) {
    G<int>(d) = 0;
    G<int>(d + 4) = 0;
    G<int>(d + 8) = 0;
    return 0;
  }
  G<int>(d) = f_060d61fc(G<int>(s), len);
  G<int>(d + 4) = f_060d61fc(G<int>(s + 4), len);
  G<int>(d + 8) = f_060d61fc(G<int>(s + 8), len);
  return len;
}

// 0x060d12c2 (export, from the disassembly): vector dst = (x, y, z) scaled to length 1.0; zero gives zero. Returns
// the length.
int f_060d12c2(int dst, int x, int y, int z)
{
  const uint d = vec(dst);
  const int len = f_060d10e0(x, y, z);
  if (len == 0) {
    G<int>(d) = 0;
    G<int>(d + 4) = 0;
    G<int>(d + 8) = 0;
    return 0;
  }
  G<int>(d) = f_060d61fc(x, len);
  G<int>(d + 4) = f_060d61fc(y, len);
  G<int>(d + 8) = f_060d61fc(z, len);
  return len;
}

// 0x060d1322 (export, from the disassembly): vector dst = src scaled to length `scale` (scale * c / length,
// 0x060D61C4); zero gives zero. Returns src's length.
int f_060d1322(int dst, int src, int scale)
{
  const uint d = vec(dst);
  const uint s = vec(src);
  const int len = f_060d101c(src);
  if (len == 0) {
    G<int>(d) = 0;
    G<int>(d + 4) = 0;
    G<int>(d + 8) = 0;
    return 0;
  }
  G<int>(d) = f_060d61c4(scale, G<int>(s), len);
  G<int>(d + 4) = f_060d61c4(scale, G<int>(s + 4), len);
  G<int>(d + 8) = f_060d61c4(scale, G<int>(s + 8), len);
  return len;
}

// 0x060d1396 (export, from the disassembly): vector dst = c projected on b: k = (b . c) / |b|, dst = k * b / |b|;
// a zero b gives zero. Returns k.
int f_060d1396(int dst, int b, int c)
{
  const uint d = vec(dst);
  const uint pb = vec(b);
  const int len = f_060d101c(b);
  if (len == 0) {
    G<int>(d) = 0;
    G<int>(d + 4) = 0;
    G<int>(d + 8) = 0;
    return 0;
  }
  const int k = f_060d61fc(int(f_060d6276(Ptr<uint>(pb), Ptr<uint>(vec(c)))), len);
  G<int>(d) = f_060d61c4(k, G<int>(pb), len);
  G<int>(d + 4) = f_060d61c4(k, G<int>(pb + 4), len);
  G<int>(d + 8) = f_060d61c4(k, G<int>(pb + 8), len);
  return k;
}

// 0x060d144c (export): each component of vector src, as an angle, wrapped by 0x060D0886 into vector dst.
void f_060d144c(int dst, int src)
{
  const uint d = vec(dst);
  const uint s = vec(src);
  G<int>(d) = f_060d0886(G<int>(s));
  G<int>(d + 4) = f_060d0886(G<int>(s + 4));
  G<int>(d + 8) = f_060d0886(G<int>(s + 8));
}

// 0x060d148c (export): vector dst = a * b component by component (16.16 products, 0x060D615C).
void f_060d148c(int dst, int a, int b)
{
  const uint d = vec(dst);
  const uint pa = vec(a);
  const uint pb = vec(b);
  G<uint>(d) = f_060d615c(G<int>(pa), G<int>(pb));
  G<uint>(d + 4) = f_060d615c(G<int>(pa + 4), G<int>(pb + 4));
  G<uint>(d + 8) = f_060d615c(G<int>(pa + 8), G<int>(pb + 8));
}

// 0x060d14e2 (export, from the disassembly): vector dst = a / b component by component (0x060D61FC); a zero
// divisor component gives 0.
void f_060d14e2(int dst, int a, int b)
{
  const uint d = vec(dst);
  const uint pa = vec(a);
  const uint pb = vec(b);
  for (uint i = 0; i < 12; i += 4) {
    if (G<int>(pb + i) == 0) G<int>(d + i) = 0;
    else G<int>(d + i) = f_060d61fc(G<int>(pa + i), G<int>(pb + i));
  }
}

// 0x060d155c: value clamped to [-limit, limit].
int f_060d155c(int value, int limit)
{
  if (value >= 0) return value > limit ? limit : value;
  return -value > limit ? -limit : value;
}

// 0x060d1578 (export): vector dst = src with each component clamped to [-|limit|, |limit|].
void f_060d1578(int dst, int src, int limit)
{
  const uint d = vec(dst);
  const uint s = vec(src);
  if (limit < 0) limit = -limit;
  G<int>(d) = f_060d155c(G<int>(s), limit);
  G<int>(d + 4) = f_060d155c(G<int>(s + 4), limit);
  G<int>(d + 8) = f_060d155c(G<int>(s + 8), limit);
}

// 0x060d15c4 (export, from the disassembly): vector index's y.
int f_060d15c4(int index)
{
  return G<int>(vec(index) + 4);
}

// 0x060d15d4 (export, from the disassembly): vector index's y set.
void f_060d15d4(int index, int y)
{
  G<int>(vec(index) + 4) = y;
}

// 0x060d15e4 (export, from the disassembly): an endless loop (bra to itself).
void f_060d15e4()
{
  for (;;) wait_field();
}

// 0x060d15e8 (export): vector dst = src transformed by the current matrix (0x060D6912), src copied to the stack.
void f_060d15e8(int dst, int src)
{
  const uint s = vec(src);
  SatStack frame;
  Ptr<int> copy = frame.alloc<int>(3);
  copy[0] = G<int>(s);
  copy[1] = G<int>(s + 4);
  copy[2] = G<int>(s + 8);
  f_060d6912(copy, Ptr<uint>(vec(dst)));
}

// 0x060d1626 (export, from the disassembly): vector dst = src * scale (16.16, 0x060D615C).
void f_060d1626(int dst, int src, int scale)
{
  const uint d = vec(dst);
  const uint s = vec(src);
  G<uint>(d) = f_060d615c(G<int>(s), scale);
  G<uint>(d + 4) = f_060d615c(G<int>(s + 4), scale);
  G<uint>(d + 8) = f_060d615c(G<int>(s + 8), scale);
}

// 0x060d1672 (export, from the disassembly): 0x060D64B8 (the current matrix and a vector) from vector src into
// vector dst.
void f_060d1672(int dst, int src)
{
  f_060d64b8(Ptr<int>(vec(src)), Ptr<int>(vec(dst)));
}

// 0x060d1696 (export, from the disassembly): 0x060D6516 (the current matrix and a vector) from vector src into
// vector dst.
void f_060d1696(int dst, int src)
{
  f_060d6516(Ptr<uint>(vec(src)), Ptr<uint>(vec(dst)));
}

// 0x060d16ba (export): 0x060D64B8 from the vector at src into vector dst.
void f_060d16ba(int dst, Ptr<int> src)
{
  f_060d64b8(src, Ptr<int>(vec(dst)));
}

// 0x060d16d4 (export, from the disassembly): 0x060D6516 from the vector at src into vector dst.
void f_060d16d4(int dst, Ptr<uint> src)
{
  f_060d6516(src, Ptr<uint>(vec(dst)));
}

// 0x060d16ee (export, from the disassembly): the current matrix rotated by vector index's angles: y (0x060D6B70),
// then x (0x060D6AF4), then z (0x060D6BF2). Each takes only r4.
void f_060d16ee(int index)
{
  const uint v = vec(index);
  f_060d6b70(G<int>(v + 4), 0, 0, 0);
  f_060d6af4(G<int>(v), 0, 0, 0);
  f_060d6bf2(G<int>(v + 8), 0, 0, 0);
}

// 0x060d1716 (export, from the disassembly): the current matrix translated by vector index (0x060D6680).
void f_060d1716(int index)
{
  f_060d6680(Ptr<int>(vec(index)));
}

// 0x060d1754 (export): vector index = the current matrix's translation (words +12, +28, +44 of 0x060D69CE's
// matrix).
void f_060d1754(int index)
{
  const uint v = vec(index);
  const uint m = uint(f_060d69ce());
  G<uint>(v) = G<uint>(m + 12);
  G<uint>(v + 4) = G<uint>(m + 28);
  G<uint>(v + 8) = G<uint>(m + 44);
}

// 0x060d177e (export): the current matrix's translation to out[0..2].
void f_060d177e(Ptr<undefined4> out)
{
  const uint m = uint(f_060d69ce());
  out[0] = G<undefined4>(m + 12);
  out[1] = G<undefined4>(m + 28);
  out[2] = G<undefined4>(m + 44);
}

// 0x060d179c (export): the current matrix's translation set to vector index.
void f_060d179c(int index)
{
  const uint v = vec(index);
  const uint m = uint(f_060d69ce());
  G<uint>(m + 12) = G<uint>(v);
  G<uint>(m + 28) = G<uint>(v + 4);
  G<uint>(m + 44) = G<uint>(v + 8);
}

// 0x060d17c6 (export): the current matrix's translation set to (x, y, z); r0 is left as the matrix's address.
int f_060d17c6(undefined4 x, undefined4 y, undefined4 z)
{
  const uint m = uint(f_060d69ce());
  G<undefined4>(m + 12) = x;
  G<undefined4>(m + 28) = y;
  G<undefined4>(m + 44) = z;
  return int(m);
}

// 0x060d17ec (export, from the disassembly): vector index cleared.
void f_060d17ec(int index)
{
  const uint v = vec(index);
  G<int>(v) = 0;
  G<int>(v + 4) = 0;
  G<int>(v + 8) = 0;
}

// 0x060d180c: a body's motion vectors updated from its block: the vector at +0x2c cleared, the one at +0x44 = the sum
// of those at +0x38 and +0x34 (x and z), the angle at +0x48's word 1 = 0x060D0886 of (the +0x40 word 1 + the +0x3c
// word 1), and the sine/cosine pairs of the +0x40 word 1 (to +0x1c, +0x20) and of that angle (to +0x24, +0x28).
void f_060d180c(int param_1)
{
  const uint block = uint(param_1);
  const uint cleared = G<uint>(block + 0x2c);
  G<uint>(cleared) = 0;
  G<uint>(cleared + 4) = 0;
  G<uint>(cleared + 8) = 0;
  const uint sum = G<uint>(block + 0x44);
  const uint a = G<uint>(block + 0x38);
  const uint b = G<uint>(block + 0x34);
  G<int>(sum) = G<int>(a) + G<int>(b);
  G<int>(sum + 8) = G<int>(a + 8) + G<int>(b + 8);
  const uint target = G<uint>(block + 0x48);
  const uint heading = G<uint>(block + 0x40);
  const int angle = f_060d0886(G<int>(heading + 4) + G<int>(G<uint>(block + 0x3c) + 4));
  G<int>(block + 0x1c) = f_060d6cd2(G<int>(heading + 4));
  G<int>(block + 0x20) = f_060d6d2a(G<int>(heading + 4));
  G<int>(target + 4) = angle;
  G<int>(block + 0x24) = f_060d6cd2(angle);
  G<int>(block + 0x28) = f_060d6d2a(G<int>(target + 4));
}

// 0x060d1886: two contacts (5 words each) added to bodies a and b: for each with a positive last word and fewer than
// 11 contacts in its body (count at +0x4c, slot pointers from +0x50), the next free record at 0x060D912C is linked
// into the body's slots, filled with the contact and advanced by 5 words (0x060D9128 counts them, up to 63).
void f_060d1886(int param_1, int param_2, Ptr<undefined4> param_3, Ptr<undefined4> param_4)
{
  const uint bodies[2] = {uint(param_1), uint(param_2)};
  const Ptr<undefined4> contacts[2] = {param_3, param_4};
  if (G<int>(0x060d9128) >= 0x3f) return;
  for (int k = 0; k < 2; ++k) {
    const uint body = bodies[k];
    const Ptr<undefined4> contact = contacts[k];
    if (!(int(contact[4]) > 0) || G<int>(body + 0x4c) >= 11) continue;
    const uint record = G<uint>(0x060d912c);
    G<uint>(body + uint(G<int>(body + 0x4c)) * 4 + 0x50) = record;
    G<int>(body + 0x4c) = G<int>(body + 0x4c) + 1;
    for (int i = 0; i < 5; ++i) G<undefined4>(record + uint(i) * 4) = contact[i];
    G<uint>(0x060d912c) = record + 20;
    G<int>(0x060d9128) = G<int>(0x060d9128) + 1;
  }
}

// 0x060d1922: 1 when |param_1| <= |param_2|, else 0.
undefined4 f_060d1922(int param_1, int param_2)
{
  if (param_2 < 0) param_2 = -param_2;
  if (param_1 < 0) param_1 = -param_1;
  return param_1 <= param_2 ? 1 : 0;
}

// 0x060d1944: 1 when the point `point` (x, y) lies inside the convex quad `quad` (4 points of 2 ints): per edge the
// cross product (0x060D6314) of the point-to-point vector with the edge must lie between 0 and the cross product of the
// edge with the point's offset to the edge start, for both vectors, with the signs agreeing.
undefined4 f_060d1944(Ptr<int> param_1, Ptr<int> param_2, Ptr<int> param_3)
{
  SatStack frame;
  Ptr<int> v = frame.alloc<int>(6);  // 0: first -> second, 2: the edge, 4: the point from the edge start
  v[0] = *param_1 - *param_2;
  v[1] = param_1[1] - param_2[1];
  for (int i = 0; i < 4; ++i) {
    Ptr<int> from = param_3 + i * 2;
    Ptr<int> to = (i != 3) ? from + 2 : param_3;
    v[2] = *to - *from;
    v[3] = to[1] - from[1];
    const int c = int(f_060d6314(Ptr<uint>(v), v + 2));
    if (c != 0) {
      v[4] = *param_2 - *from;
      v[5] = param_2[1] - from[1];
      const int c1 = int(f_060d6314(Ptr<uint>(v + 2), v + 4));
      const int c2 = int(f_060d6314(Ptr<uint>(v), v + 4));
      if (((c > 0 && c1 >= 0 && c1 <= c) || (c < 0 && c <= c1 && c1 < 1)) &&
          ((c > 0 && c2 >= 0 && c2 <= c) || (c < 0 && c <= c2 && c2 < 1))) {
        return 1;
      }
    }
  }
  return 0;
}

// 0x060d1a38: contacts between box a (half extents at +4/+8) and the 4 corners of box b (half extents at +4/+8): each
// corner is moved by the matrices at 0x060D9144 (now) and 0x060D915C (before); a corner inside a, or one that crossed
// into it (0x060D1944), gives a pair of 5-word contacts added to both bodies (0x060D1886). r0 at the rts is a leftover.
void f_060d1a38(int param_1, int param_2, int param_3, int param_4)
{
  bool crossed;
  int iVar2;
  int iVar3;
  int iVar4;
  int iVar5;
  int angle;
  int iVar7;
  int iVar10;
  int iStack_12c;
  int iStack_120;
  int iStack_11c;
  int local_e4;

  // The stack frame from sp+0x68 up (Saturn offsets kept: the contacts and the points are read as blocks by callees).
  SatStack frame;
  Ptr<uint> len2 = frame.alloc<uint>(2);    // sp+0x60: squared length (0x060D6180)
  Ptr<int> fr = frame.alloc<int>(42);
  Ptr<int> contact_b = fr;                  // sp+0x68: corner x, y, pushed x, y, depth
  Ptr<int> contact_a = fr + 5;              // sp+0x7c: point x, y, normal x, y, depth
  Ptr<int> ext = fr + 10;                   // sp+0x90: a's half extents toward the corner
  Ptr<int> before = fr + 12;                // sp+0x98: 4 corners through the old matrix
  Ptr<int> now = fr + 20;                   // sp+0xb8: 4 corners through the new matrix
  Ptr<int> corner = fr + 28;                // sp+0xd8: b's 4 corners
  Ptr<int> rot = fr + 36;                   // sp+0xf8: 2x3 matrix

  const int half_x = G<int>(uint(param_2) + 4);
  const int half_y = G<int>(uint(param_2) + 8);
  corner[0] = -half_x;
  corner[1] = half_y;
  corner[2] = half_x;
  corner[3] = half_y;
  corner[4] = half_x;
  corner[5] = -half_y;
  corner[6] = -half_x;
  corner[7] = -half_y;
  for (int i = 0; i < 4; ++i) {
    f_060d69dc(Ptr<int>(0x060d9144u), corner + i * 2, now + i * 2);
    f_060d69dc(Ptr<int>(0x060d915cu), corner + i * 2, before + i * 2);
  }
  const int ax = G<int>(uint(param_1) + 4);
  const int ay = G<int>(uint(param_1) + 8);
  const int span = param_4 - param_3;
  const int mirror = param_3 * 2 - param_4;
  for (int i = 0; i < 4; ++i) {
    Ptr<int> p_now = now + i * 2;
    Ptr<int> p_before = before + i * 2;
    Ptr<int> p_corner = corner + i * 2;
    crossed = false;
    if (f_060d1922(p_before[0], ax) == 1 && f_060d1922(p_before[1], ay) == 1) {
LAB_060d1b8c:
      if (f_060d1922(p_now[0], ax) == 1 && f_060d1922(p_now[1], ay) == 1) {
        p_now[0] = G<int>(0x060d914c);
        p_now[1] = G<int>(0x060d9158);
        if (f_060d1922(p_now[0], ax) != 1 || f_060d1922(p_now[1], ay) != 1) {
          crossed = true;
          goto LAB_060d1d98;
        }
        ext[0] = (-1 < p_now[0]) ? ax : -ax;
        ext[1] = (-1 < p_now[1]) ? ay : -ay;
        if (p_now[1] == 0) {
          iStack_12c = 0;
          iVar3 = ext[0];
        }
        else if (p_now[0] == 0) {
          iStack_12c = ext[1];
          iVar3 = 0;
        }
        else {
          iVar4 = int(f_060d3420(Ptr<uint>(p_now), ext));
          iVar3 = ext[0];
          iVar7 = (p_now[0] == 0) ? 0 : (p_now[0] < 1 ? -1 : 1);
          iVar5 = (p_now[1] == 0) ? 0 : (p_now[1] < 1 ? -1 : 1);
          if (iVar7 * iVar5 < 0) {
            iVar4 = -iVar4;
          }
          if (iVar4 < 1) {
            iVar3 = f_060d61c4(ext[1], p_now[0], p_now[1]);
            iStack_12c = ext[1];
          }
          else {
            iStack_12c = f_060d61c4(ext[0], p_now[1], p_now[0]);
          }
        }
        f_060d6180(uint(G<int>(0x060d914c)), G<int>(0x060d9158), len2);
        iVar4 = int(f_060d62e0(int(len2[0]), len2[1]));
        if (iVar4 < 1) continue;
        contact_a[1] = iStack_12c;
        contact_a[0] = iVar3;
        contact_a[2] = f_060d61fc(-G<int>(0x060d914c), iVar4);
        contact_a[3] = f_060d61fc(-G<int>(0x060d9158), iVar4);
        contact_a[4] = G<int>(0x060d9130);
        if (crossed) {
          contact_a[4] = G<int>(0x060d9130) << 1;
        }
        rot[0] = -G<int>(0x060d9138);
        rot[1] = -G<int>(0x060d9134);
        rot[2] = 0;
        rot[3] = G<int>(0x060d9134);
        rot[4] = -G<int>(0x060d9138);
        rot[5] = 0;
        f_060d69dc(rot, contact_a + 2, contact_b + 2);
        contact_b[4] = contact_a[4] << 2;
        contact_b[0] = p_corner[0];
        contact_b[1] = p_corner[1];
        contact_a[4] = contact_b[4];
      }
      else {
LAB_060d1d98:
        iVar7 = p_before[0] - p_now[0];
        iVar3 = p_before[1] - p_now[1];
        f_060d6180(uint(iVar7), iVar3, len2);
        iVar4 = int(f_060d62e0(int(len2[0]), len2[1]));
        if (iVar4 < 1) continue;
        iStack_120 = (-1 < p_now[0]) ? ax : -ax;
        iStack_11c = (-1 < p_now[1]) ? ay : -ay;
        if (iVar7 * p_now[0] < 0) {
          local_e4 = f_060d61fc(iStack_120 - p_now[0], iVar7);
        }
        else {
          local_e4 = -0x10000;
        }
        if (iVar3 * p_now[1] < 0) {
          iVar5 = f_060d61fc(iStack_11c - p_now[1], iVar3);
        }
        else {
          iVar5 = -0x10000;
        }
        iVar10 = mirror;
        iVar2 = iVar4 << 1;
        if (local_e4 < iVar5) {
          contact_a[0] = p_now[0];
          contact_a[1] = iStack_11c;
          contact_a[2] = 0;
          contact_a[3] = f_060d61fc(iVar3, iVar4);
          if (iVar3 * p_now[1] < 0) {
            contact_a[4] = f_060d61c4(iVar4, iStack_11c - p_now[1], iVar3);
            iStack_120 = iStack_11c - p_now[1];
            goto LAB_060d1f48;
          }
        }
        else {
          contact_a[0] = iStack_120;
          contact_a[1] = p_now[1];
          contact_a[2] = f_060d61fc(iVar7, iVar4);
          contact_a[3] = 0;
          if (iVar7 * p_now[0] < 0) {
            contact_a[4] = f_060d61c4(iVar4, iStack_120 - p_now[0], iVar7);
            iStack_120 = iStack_120 - p_now[0];
            iVar3 = iVar7;
LAB_060d1f48:
            contact_a[4] = iVar4 - contact_a[4];
            iVar3 = f_060d61c4(span, iStack_120, iVar3);
            iVar10 = param_3 + iVar3;
            iVar2 = contact_a[4];
          }
        }
        contact_a[4] = iVar2;
        angle = f_060d0886(iVar10);
        if (crossed) {
          contact_a[4] = contact_a[4] << 1;
        }
        contact_b[4] = contact_a[4];
        contact_b[0] = p_corner[0];
        contact_b[1] = p_corner[1];
        rot[0] = -f_060d6cd2(angle);
        rot[3] = f_060d6d2a(angle);
        rot[1] = -rot[3];
        rot[4] = rot[0];
        rot[2] = 0;
        rot[5] = 0;
        f_060d69dc(rot, contact_a + 2, contact_b + 2);
      }
      f_060d1886(param_1, param_2, Ptr<undefined4>(contact_a), Ptr<undefined4>(contact_b));
    }
    else if (f_060d1944(p_before, p_now, corner) == 1) {
      p_before[0] = 0;
      p_before[1] = 0;
      crossed = true;
      goto LAB_060d1b8c;
    }
  }
}

}  // namespace spe::game
