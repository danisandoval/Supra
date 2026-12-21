// Ported from the decompiled main program (docs/porting.md): functions at 0x0602A000-0x0602AFFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/lib.h"
#include "sat/machine.h"

namespace spe::game {

namespace {

// The cell-copy request 0x0602a55a reads (20 bytes): x, y, width, height (shorts, in cells), the destination page
// (+8), the source cells (+0xc), the value added to each cell (+0x10) and its palette bank (+0x12, shifted by 12).
void set_blit(uint d, int x, int y, int w, int h, uint dest, uint src, int add, int bank)
{
  G<short>(d + 0) = (short)x;
  G<short>(d + 2) = (short)y;
  G<short>(d + 4) = (short)w;
  G<short>(d + 6) = (short)h;
  G<uint>(d + 8) = dest;
  G<uint>(d + 0xc) = src;
  G<short>(d + 0x10) = (short)add;
  G<short>(d + 0x12) = (short)bank;
}

// The frame hook at 0x0600607c (set by 0x060205b4).
void frame_hook(uint n)
{
  CodeRef{G<uint>(0x0600607c)}(n);
}

// The scroll-screen configuration 0x060397b2 takes (filled with defaults by 0x06039774): flag bytes at +0..+8, a
// short at +0xa and four page addresses from +0xc.
void set_pages(uint c, int mode, uint p0, uint p1, uint p2, uint p3)
{
  G<short>(c + 0xa) = (short)mode;
  G<uint>(c + 0xc) = p0;
  G<uint>(c + 0x10) = p1;
  G<uint>(c + 0x14) = p2;
  G<uint>(c + 0x18) = p3;
}

}  // namespace

// 0x0602a090: step the timed list (0x06045f28, or the one 0x6c bytes on when param_1's byte +7 is set and that list is
// in use): its time (+0) from 0x06029d6e, the next event time (+2) and event count (+4); each due event (+6 negative:
// 0x06029dde, else 0x06029e40 with the counter at 0x06046004) moves the next time on by 0x50
void f_0602a090(int param_1)
{
  uint list = 0x06045f28;
  uint other = list + 0x6c;
  if (G<char>(param_1 + 7) != 0) {
    list = other;
    other = 0x06045f28;
    if (G<char>(list + 5) == -1) {
      return;
    }
  }
  G<short>(list) = (short)f_06029d6e(Ptr<short>(list), param_1);
  if (G<short>(list + 2) >= 300 && G<short>(list) >= 300) {
    G<short>(list + 2) = 0x50;
    G<char>(list + 4) = 0;
  }
  if (G<short>(list) >= 300) {
    G<short>(list) = (short)(G<short>(list) - 300);
  }
  if (G<short>(list + 2) < G<short>(list)) {
    G<short>(list + 2) = (short)(G<short>(list + 2) + 0x50);
    if (G<char>(list + 6) < 0) {
      f_06029dde((int)list, (int)other);
    }
    else {
      f_06029e40((int)list, (int)other, G<undefined4>(0x06046004));
    }
    G<char>(list + 4) = (char)(G<char>(list + 4) + 1);
  }
}

// 0x0602a13c: fire one event of the timed list picked as 0x0602a090 does (param_2 for a negative +6, else the counter
// at 0x06046004) and count it in byte +7
void f_0602a13c(int param_1, undefined4 param_2)
{
  uint list = 0x06045f28;
  uint other = list + 0x6c;
  if (G<char>(param_1 + 7) != 0) {
    list = other;
    other = 0x06045f28;
    if (G<char>(list + 5) == -1) {
      return;
    }
  }
  if (G<char>(list + 6) < 0) {
    f_06029eac((int)list, (int)other, (int)param_2);
  }
  else {
    f_06029efe((int)list, (int)other, G<undefined4>(0x06046004));
  }
  G<char>(list + 7) = (char)(G<char>(list + 7) + 1);
}

// 0x0602a184: take an entry of the 0x6c-byte records at 0x06045f28 (index param_1 * 0x6c, low 8 bits): its +0x10 goes
// to *param_2; its +0xc counts down and the old count is returned (0 when not above 0)
int f_0602a184(uint param_1, Ptr<undefined4> param_2)
{
  const uint entry = 0x06045f28 + ((param_1 & 0xffff) * 0x6c & 0xff);
  *param_2 = G<undefined4>(entry + 0x10);
  const int count = G<int>(entry + 0xc);
  if (count > 0) {
    G<int>(entry + 0xc) = count - 1;
    return count;
  }
  return 0;
}

// 0x0602a1aa: add param_1 to the counter at 0x06046004
void f_0602a1aa(int param_1)
{
  G<int>(0x06046004) = G<int>(0x06046004) + param_1;
}

// 0x0602a1c0: start a fade of param_1 (0x0603ba90) to colour offsets 0, over 30 steps (0x0603b094) with the targets -255.
// The decompiler's value (0) is not one the SH-2 code leaves in r0.
undefined4 f_0602a1c0(undefined4 param_1)
{
  SatStack frame;
  const Ptr<short> from = frame.alloc<short>(3);
  const Ptr<short> to = frame.alloc<short>(3);
  f_0603b24c();
  for (uint i = 0; i < 3; i++) {
    G<short>(to.addr + i * 2) = -255;
    G<short>(from.addr + i * 2) = 0;
  }
  f_0603ba90(0, param_1, (undefined2)0xff01, (undefined2)0xff01, (undefined2)0xff01);
  f_0603b094(0, 1, 0x1e, to, from);
  return 0;
}

// 0x0602a20e: as 0x0602a1c0, but the first fade's colour comes from the three 9-bit signed values at 0x06047f6e,
// 0x06047f70 and 0x06047f72
undefined4 f_0602a20e(undefined4 param_1)
{
  SatStack frame;
  const Ptr<short> from = frame.alloc<short>(3);
  const Ptr<short> to = frame.alloc<short>(3);
  f_0603b24c();
  ushort c0 = G<ushort>(0x06047f6e) & 0x1ff;
  ushort c2 = G<ushort>(0x06047f72) & 0x1ff;
  ushort c1 = G<ushort>(0x06047f70) & 0x1ff;
  if (c0 > 0xff) {
    c0 = (ushort)(c0 | 0xfe00);
  }
  if (c2 > 0xff) {
    c2 = (ushort)(c2 | 0xfe00);
  }
  if (c1 > 0xff) {
    c1 = (ushort)(c1 | 0xfe00);
  }
  G<short>(from.addr + 0) = -255;
  G<short>(from.addr + 2) = -255;
  G<short>(from.addr + 4) = -255;
  f_0603ba90(0, param_1, (undefined2)c0, (undefined2)c1, (undefined2)c2);
  G<short>(to.addr + 0) = (short)c0;
  G<short>(to.addr + 2) = (short)c1;
  G<short>(to.addr + 4) = (short)c2;
  f_0603b094(0, 1, 0x1e, to, from);
  return 0;
}

// 0x0602a292: 1 when the byte at 0x06047fd0 is set
undefined4 f_0602a292()
{
  return G<char>(0x06047fd0) != 0 ? 1 : 0;
}

// 0x0602a2c4: set up VDP2 for the menus: clear VRAM and load the font, colour and priority set-up, then the scroll
// screens (0x0602a352)
void f_0602a2c4()
{
  SatStack frame;
  const uint base = frame.alloc<undefined1>(0x14).addr;
  f_06039f7c();
  f_0602a49a(0);
  f_06039174(0, 0, 3);
  f_0603a820(1);
  f_0603ac62(0x10d, 0x100, 0);
  G<undefined2>(base) = 0;
  f_060390f4(0x25e7fffe, 1, base);
  f_0602a4bc();
  f_0603a86c(1, 1, 1);
  f_0603931c(Ptr<undefined4>(base + 4));
  G<undefined1>(base + 0xc) = 1;
  G<undefined1>(base + 0xd) = 1;
  f_06039334(Ptr<int>(base + 4));
  f_0603af04(4, 7);
  f_0603af04(0x10, 6);
  f_0603af04(0x20, 5);
  f_0603af04(0xff00, 4);
  f_0603af04(8, 2);
  f_0602a352();
}

// 0x0602a352: configure the four scroll screens (pages at 0x25e40000-0x25e5e000; the colour set-up and NBG3's mode
// depend on the 2-player split, 0x06006948 / 0x06006618)
void f_0602a352()
{
  f_0603ad5c(4, 7, 0);
  f_0603ad5c(8, 0, 0);
  f_0603ad5c(0x10, 7, 0);
  f_0603ad5c(0x20, 0, 0);
  const bool split = G<int>(0x06006948) == 1 && G<int>(0x06006618) == 1;
  f_06039f40(split ? 0x060412e4 : 0x060412d4);
  SatStack frame;
  const Ptr<undefined1> config = frame.alloc<undefined1>(0x4c);  // 0x06039774 clears 0x4c bytes
  const uint c = config.addr;
  f_06039774(config);
  G<undefined1>(c + 0) = 1;
  G<undefined1>(c + 2) = 1;
  G<undefined1>(c + 1) = 0;
  G<undefined1>(c + 6) = 0;
  G<undefined1>(c + 8) = 1;
  G<undefined1>(c + 5) = 0;
  G<undefined1>(c + 3) = 0;
  set_pages(c, 0xc, 0x25e40000, 0x25e42000, 0x25e44000, 0x25e46000);
  f_060397b2(4, Ptr<byte>(c));
  set_pages(c, 0xc, 0x25e50000, 0x25e52000, 0x25e54000, 0x25e56000);
  f_060397b2(0x10, Ptr<byte>(c));
  G<undefined1>(c + 5) = 1;
  set_pages(c, 0, 0x25e48000, 0x25e4a000, 0x25e4c000, 0x25e4e000);
  f_060397b2(8, Ptr<byte>(c));
  const int mode = (G<int>(0x06006948) == 1 && G<int>(0x06006618) == 1) ? 0 : 4;
  set_pages(c, mode, 0x25e58000, 0x25e5a000, 0x25e5c000, 0x25e5e000);
  f_060397b2(0x20, Ptr<byte>(c));
}

// (Host, B0006: the course map screen 0x0602ACC4 shows while the course loads, on the Saturn 151 to 174 frames
// before a round; the port's reads are instant, so it went off in the field it came on. From the map's end to the
// next display off the loads are counted (gfs_reads) and the display off waits out their time on a 2x drive: 9
// fields a file and 0.4 a sector (Round 1: 4 files, 322 sectors, 165 fields, the oracle 163; Round 2: 4 files, 346
// sectors, 174 and 174). Only fields pass; game RAM sees the longer load the Saturn has.)
namespace {
struct CourseMapHold {
  bool up = false;
  std::uint64_t field = 0;
  GfsReads reads;
};
CourseMapHold g_course_map;

void course_map_up()
{
  g_course_map = {true, sat::machine().field, gfs_reads()};
}

void course_map_hold()
{
  if (!g_course_map.up) return;
  g_course_map.up = false;
  const GfsReads now = gfs_reads();
  const std::uint64_t files = now.files - g_course_map.reads.files;
  const std::uint64_t sectors = now.sectors - g_course_map.reads.sectors;
  auto& m = sat::machine();
  auto& transition = m.round_transition;
  const bool round = m.rate.one_field && G<uint>(0x06006150) == 0x0601d200;
  const std::uint64_t fields = files * 9 + (sectors * 2 + 4) / 5;
  if (round) {
    // Let the new map reach the display latch before reusing VRAM. Finish
    // the simulated load after the music seek, including 30 ticks of grid setup.
    while (m.field - g_course_map.field < 4) wait_field();
    transition.picture = m.display;
    transition.map = true;
    transition.prepare_at = g_course_map.field + (fields > 60 ? fields - 60 : 0);
    return;
  }
  while (m.field - g_course_map.field < fields) wait_field();
}
}  // namespace

// 0x0602a49a: display on (param_1 1) or off: bit 15 of the TVMD shadow at 0x06047238, marked for upload
void f_0602a49a(int param_1)
{
  if (param_1 != 1) course_map_hold();
  if (param_1 == 1) {
    G<ushort>(0x06047238) = G<ushort>(0x06047238) | 0x8000;
  }
  else {
    G<ushort>(0x06047238) = G<ushort>(0x06047238) & 0x7fff;
  }
  G<short>(0x06041854) = 1;
}

// 0x0602a4bc: clear VDP2 VRAM (0x3001f words from 0x25e00000) and load the font (0x0602aa5e)
void f_0602a4bc()
{
  uint p = 0x25e00000;
  for (int i = 0; i < 0x3001f; i++) {
    G<undefined2>(p) = 0;
    p += 2;
  }
  f_0602aa5e();
}

// 0x0602a544: clear the 0x20000 bytes of scroll pages at 0x25e40000
void f_0602a544()
{
  uint p = 0x25e40000;
  for (int i = 0; i < 0x8000; i++) {
    G<undefined4>(p) = 0;
    p += 4;
  }
}

// 0x0602a55a: copy a block of cells into a 64x64 scroll map (two 32-cell-wide halves, 0x2000 bytes apart; x beyond
// 128 moves on to the next 0x4000-byte map, written back into the request): each source cell plus the request's add
// value and palette bank
void f_0602a55a(Ptr<short> param_1)
{
  const uint d = param_1.addr;
  int x;
  for (;;) {
    x = G<short>(d);
    if (x < 0x80) {
      break;
    }
    G<short>(d) = (short)(G<short>(d) - 0x80);
    G<uint>(d + 8) = G<uint>(d + 8) + 0x4000;
  }
  const int y = G<short>(d + 2);
  const int w = G<short>(d + 4);
  const int h = G<short>(d + 6);
  const ushort add = (ushort)(G<short>(d + 0x10) + G<short>(d + 0x12) * 0x1000);
  int left;       // cells in the first half
  int right;      // cells in the second half
  int right_x = 0;
  if (0x3f < x) {
    right_x = x - 0x40;
    left = 0;
    right = w;
  }
  else if (0x40 < x + w) {
    right_x = 0;
    left = 0x40 - x;
    right = w - left;
  }
  else {
    left = w;
    right = 0;
  }
  const uint src_stride = (uint)w * 2;
  if (left != 0) {
    uint dst = G<uint>(d + 8) + y * 0x80 + x * 2;
    uint src = G<uint>(d + 0xc);
    int rows = h;
    do {
      uint s = src;
      uint t = dst;
      for (int i = 0; i < left; i++) {
        G<ushort>(t) = (ushort)(G<ushort>(s) + add);
        s += 2;
        t += 2;
      }
      rows--;
      dst += 0x80;
      src += src_stride;
    } while (0 < rows);
  }
  if (right != 0) {
    uint dst = G<uint>(d + 8) + y * 0x80 + right_x * 2 + 0x2000;
    uint src = G<uint>(d + 0xc) + left * 2;
    int rows = h;
    do {
      uint s = src;
      uint t = dst;
      for (int i = 0; i < right; i++) {
        G<ushort>(t) = (ushort)(G<ushort>(s) + add);
        s += 2;
        t += 2;
      }
      dst += 0x80;
      rows--;
      src += src_stride;
    } while (0 < rows);
  }
}

// 0x0602a682: clear a block of cells (param_4 x param_5 at param_1, param_2) of the scroll maps at param_3, with
// 0x0602a55a's layout
void f_0602a682(int param_1, int param_2, int param_3, int param_4, int param_5)
{
  for (; 0x7f < param_1; param_1 -= 0x80) {
    param_3 += 0x4000;
  }
  int left;
  int right;
  int right_x = 0;
  if (0x3f < param_1) {
    right_x = param_1 - 0x40;
    left = 0;
    right = param_4;
  }
  else if (0x40 < param_1 + param_4) {
    right_x = 0;
    left = 0x40 - param_1;
    right = param_4 - left;
  }
  else {
    left = param_4;
    right = 0;
  }
  if (left != 0) {
    uint row = (uint)param_1 * 2 + (uint)param_2 * 0x80 + (uint)param_3;
    for (int r = 0; r < param_5; r++) {
      uint t = row;
      for (int i = 0; i < left; i++) {
        G<undefined2>(t) = 0;
        t += 2;
      }
      row += 0x80;
    }
  }
  if (right != 0) {
    uint row = (uint)right_x * 2 + (uint)param_2 * 0x80 + (uint)param_3 + 0x2000;
    for (int r = 0; r < param_5; r++) {
      uint t = row;
      for (int i = 0; i < right; i++) {
        G<undefined2>(t) = 0;
        t += 2;
      }
      row += 0x80;
    }
  }
}

// 0x0602a750: show (param_2 nonzero) or hide a screen (1 sprite, 4/8/0x10/0x20 NBG0-3) in the BGON shadow at
// 0x06047258, marked for upload
void f_0602a750(int param_1, int param_2)
{
  ushort bit;
  if (param_1 == 1) {
    bit = 0x10;
  }
  else if (param_1 == 4) {
    bit = 1;
  }
  else if (param_1 == 8) {
    bit = 2;
  }
  else if (param_1 == 0x10) {
    bit = 4;
  }
  else if (param_1 == 0x20) {
    bit = 8;
  }
  else {
    G<short>(0x06041854) = 1;
    return;
  }
  if (param_2 == 0) {
    G<ushort>(0x06047258) = G<ushort>(0x06047258) & (ushort)~bit;
  }
  else {
    G<ushort>(0x06047258) = G<ushort>(0x06047258) | bit;
  }
  G<short>(0x06041854) = 1;
}

// 0x0602a7e4: the loading screen: display off, screens reset and reconfigured, VRAM cleared, NOWLOAD.BIN loaded
// (param_1 1) and drawn on NBG0 (0x0602a9c8), display on
void f_0602a7e4(int param_1)
{
  f_0602a49a(0);
  f_0602a750(4, 0);
  f_0602a750(8, 0);
  f_0602a750(0x10, 0);
  f_0602a750(0x20, 0);
  f_0603af04(0xff00, 0);
  f_06039174(3, 0, 3);
  f_0603ad5c(4, 7, 0);
  f_0603ad5c(8, 0, 0);
  f_0603ad5c(0x10, 7, 0);
  f_0603ad5c(0x20, 0, 0);
  f_0603a0f2(4);
  f_0603a140(0, 0, 0);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  f_0603a106();
  f_06039f40(0x060412d4);
  SatStack frame;
  const Ptr<undefined1> config = frame.alloc<undefined1>(0x4c);  // 0x06039774 clears 0x4c bytes
  const uint c = config.addr;
  f_06039774(config);
  G<undefined1>(c + 0) = 0;
  G<undefined1>(c + 2) = 1;
  G<undefined1>(c + 1) = 0;
  G<undefined1>(c + 6) = 0;
  G<undefined1>(c + 8) = 1;
  G<undefined1>(c + 5) = 0;
  G<undefined1>(c + 3) = 0;
  set_pages(c, 0xc, 0x25e40000, 0x25e42000, 0x25e44000, 0x25e46000);
  f_060397b2(4, Ptr<byte>(c));
  set_pages(c, 0xc, 0x25e50000, 0x25e52000, 0x25e54000, 0x25e56000);
  f_060397b2(0x10, Ptr<byte>(c));
  G<undefined1>(c + 5) = 1;
  set_pages(c, 0, 0x25e48000, 0x25e4a000, 0x25e4c000, 0x25e4e000);
  f_060397b2(8, Ptr<byte>(c));
  set_pages(c, 4, 0x25e58000, 0x25e5a000, 0x25e5c000, 0x25e5e000);
  f_060397b2(0x20, Ptr<byte>(c));
  f_0602a4bc();
  if (param_1 == 1) {
    f_060200c0(0x0603e5b0, 0x0027a000);
  }
  f_0602a9c8();
  f_0603ac04();
  f_0602a750(4, 1);
  f_0602a49a(1);
}

// 0x0602a9c8: draw the loading picture at 0x0027a000 (its colours, cell patterns and map at the offsets in its
// header) on NBG0
void f_0602a9c8()
{
  f_0603aa30(0x7f0, 0x10, 0x0027a004 + G<int>(0x0027a004));
  const uint table = 0x0027a000 + G<int>(0x0027a008);
  const int words = (int)(G<uint>(table) >> 2);
  uint src = table + 4;
  uint dst = 0x25e78000;
  for (int i = 0; i < words; i++) {
    G<undefined4>(dst) = G<undefined4>(src);
    src += 4;
    dst += 4;
  }
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  set_blit(blit, 0, 0x2d, 0x58, 9, 0x25e40000, 0x0027a004 + G<int>(0x0027a00c), 0xc00, 0xf);
  f_0602a55a(Ptr<short>(blit));
}

// 0x0602aa54: set the text cursor (x, y in cells) at 0x06046008
void f_0602aa54(undefined2 param_1, undefined2 param_2)
{
  G<undefined2>(0x06046008) = param_1;
  G<undefined2>(0x0604600a) = param_2;
}

// 0x0602aa5e: load the font cells (MOJICG.BIN) and its colours (MOJIPAL.BIN) into VDP2
void f_0602aa5e()
{
  f_060200c0(0x0603e5bc, 0x25e7f700);
  f_060200c0(0x0603e5c8, 0x25f00fe0);
}

// 0x0602aa74: draw the string param_1 at the text cursor on NBG0, one 2x1-cell glyph per character
void f_0602aa74(int param_1)
{
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  for (int i = 0; G<sbyte>(param_1 + i) != 0; i++) {
    const int glyph = f_0602aaf4(0x060412f4, G<char>(param_1 + i));
    set_blit(blit, (short)(i * 2 + G<short>(0x06046008)), G<short>(0x0604600a), 2, 1, 0x25e40000,
             glyph * 4 + 0x0604131e, 0xfb8, 0xf);
    f_0602a55a(Ptr<short>(blit));
  }
}

// 0x0602aaf4: index of character param_2 in the glyph list param_1 (lower case as upper case; '.' 37, '-' 38), -1
// when missing
int f_0602aaf4(int param_1, char param_2)
{
  const int c = param_2;
  if (c == 0x2e) {
    return 0x25;
  }
  if (c == 0x2d) {
    return 0x26;
  }
  for (int i = 0; G<sbyte>(param_1 + i) != 0; i++) {
    const int g = G<sbyte>(param_1 + i);
    if (c == g) {
      return i;
    }
    if (0x61 <= c && c <= 0x7a && c - 0x20 == g) {
      return i;
    }
  }
  return -1;
}

// 0x0602ab74: format param_1 in decimal into the 11-character buffer at 0x0604600c from digit place param_3 (0-9 of
// the table at 0x060413bc), with a '-' when param_2 is 1 and leading zeros when param_4 is set; returns its length
int f_0602ab74(int param_1, int param_2, int param_3, int param_4)
{
  for (int i = 0; i < 0xb; i++) {
    G<char>(0x0604600c + i) = ' ';
  }
  G<char>(0x0604600c + 0xb) = '\0';
  int n = 0;
  if (param_1 == 0) {
    G<char>(0x0604600c) = '0';
    return 1;
  }
  if (param_1 < 0 && param_2 == 1) {
    n = 1;
    G<char>(0x0604600c) = '-';
  }
  uint v = (uint)param_1;
  if (param_1 < 0) {
    v = 0u - v;
  }
  for (; param_3 < 10; param_3++) {
    const uint place = G<uint>(0x060413bc + param_3 * 4);
    int digit = 0;
    for (uint m = 1; 0 <= (int)(v - place * m); m++) {
      digit++;
    }
    if (digit == 0) {
      if (param_4 != 0) {
        G<char>(0x0604600c + n) = '0';
        n++;
      }
    }
    else {
      param_4 = 1;
      G<char>(0x0604600c + n) = (char)(digit + '0');
      v = v - place * (uint)digit;
      n++;
    }
  }
  return n;
}

// 0x0602ac24: draw param_1 in decimal at the text cursor; returns its length
undefined4 f_0602ac24(undefined4 param_1)
{
  const int n = f_0602ab74((int)param_1, 1, 0, 0);
  f_0602aa74(0x0604600c);
  return (undefined4)n;
}

// 0x0602ac4c: draw the 16.16 value param_1 as "<integer><0x0603e5d4><3 decimals>" at the text cursor (left as it was)
void f_0602ac4c(uint param_1)
{
  const short saved_x = G<short>(0x06046008);
  const int n = f_0602ab74((short)(param_1 >> 16), 1, 0, 0);
  f_0602aa74(0x0604600c);
  G<short>(0x06046008) = (short)(G<short>(0x06046008) + n * 2);
  f_0602aa74(0x0603e5d4);
  G<short>(0x06046008) = (short)(G<short>(0x06046008) + 2);
  f_0602ab74((short)(((param_1 & 0xffff) * 1000) >> 16), 0, 7, 1);
  f_0602aa74(0x0604600c);
  G<short>(0x06046008) = saved_x;
}

// 0x0602acc4: show the course map screen: display off, screens reconfigured, the map (0x0602ae14) drawn, display on;
// for the championship courses (0x06004e39 4-6) wait up to 75 frame pairs for a press of 0x800
void f_0602acc4(undefined4 param_1, undefined4 param_2)
{
  f_0602a49a(0);
  f_0603af04(0xff00, 0);
  frame_hook(2);
  f_0602a544();
  f_0602a352();
  f_0602b36a(0, 0);
  f_0603a0f2(4);
  f_0603a140(0, 0, 0);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  f_0603a0f2(8);
  f_0603a140(0, 0, 0);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  f_0603a106();
  f_0602ae14((int)param_1, (int)param_2);
  f_0602a750(4, 1);
  f_0602a750(8, 1);
  f_0602a750(0x10, 0);
  f_0602a750(0x20, 0);
  f_0602a49a(1);
  frame_hook(1);
  const uint mode = G<uchar>(0x06004e39);
  if (mode == 4 || mode == 5 || mode == 6) {
    for (int t = 0; t < 0x96; t += 2) {
      frame_hook(2);
      const uint pad = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1cc)}();
      if ((int)f_060217ac((int)pad, 0) != -1 && (~(uint)G<ushort>(pad + 2) & 0x800) != 0) {
        course_map_up();
        return;
      }
    }
  }
  course_map_up();
}

// 0x0602ae14: draw the course map param_1 (EYE*.MFD by mode 0x06004e39) on NBG1, the championship badge (0x0602af96)
// and, outside the championship, the two-digit number param_2 (-1: a blank) on NBG0
void f_0602ae14(int param_1, int param_2)
{
  const uint mode = G<uchar>(0x06004e39);
  uint name;
  if (mode == 4) {
    name = G<uint>(0x06041408);
  }
  else if (mode == 5) {
    name = G<uint>(0x0604140c + (param_1 - 1) * 4);
  }
  else if (mode == 6) {
    name = G<uint>(0x06041418);
  }
  else {
    name = G<uint>(0x060413e4 + param_1 * 4);
  }
  f_06020078(name);
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  set_blit(blit, 0, 0, 0x58, 0x1c, 0x25e48000, 0x060c0004 + G<int>(0x060c0004), 2, 7);
  f_0602a55a(Ptr<short>(blit));
  uint m = G<uchar>(0x06004e39);
  if (m == 4 || m == 5 || m == 6) {
    f_0602af96(param_1);
  }
  f_06020078(0x0603e5ec);
  f_060204ba(P<undefined4>(0x25f00e00), P<undefined4>(0x0604a000), 2);
  m = G<uchar>(0x06004e39);
  if (m == 4 || m == 5 || m == 6) {
    return;
  }
  uint tens;
  uint units;
  if (param_2 == -1) {
    tens = 10;
    units = 0xb;
  }
  else {
    tens = (uint)f_06018d60(10, param_2) & 0xf;
    units = (uint)f_06018e44(10, param_2) & 0xf;
  }
  G<short>(blit + 2) = 0x13;
  G<uint>(blit + 8) = 0x25e40000;
  G<short>(blit + 0x10) = 2;
  G<short>(blit + 0x12) = 0xf;
  G<short>(blit + 4) = 8;
  G<short>(blit + 6) = 4;
  if (tens != 0) {
    G<short>(blit + 0) = 0x32;
    G<uint>(blit + 0xc) = 0x060c0004 + tens * 0x40;
    f_0602a55a(Ptr<short>(blit));
  }
  G<short>(blit + 0) = 0x3a;
  G<uint>(blit + 0xc) = 0x060c0004 + units * 0x40;
  f_0602a55a(Ptr<short>(blit));
}

// 0x0602af96: draw the championship badge for course param_1 (cell block from 0x0602b00c, placement from the tables
// at 0x0603e5d8-0x0603e5e8) on NBG1; returns its height, or 0 when there is none
undefined4 f_0602af96(int param_1)
{
  const int badge = (int)f_0602b00c(G<char>(0x06004e39));
  if (badge == 0) {
    return 0;
  }
  const uint mode = G<uchar>(0x06004e39);
  uint place;
  if (mode == 4) {
    place = 0x0603e5d8;
  }
  else if (mode == 5) {
    place = 0x0603e5dc + (param_1 - 1) * 4;
  }
  else {
    place = 0x0603e5e8;
  }
  SatStack frame;
  const uint blit = frame.alloc<undefined1>(0x14).addr;
  const int h = G<sbyte>(place + 3);
  set_blit(blit, G<sbyte>(place), G<sbyte>(place + 1), G<sbyte>(place + 2), h, 0x25e48000,
           0x060c0004 + G<int>(0x060c0000 + (badge + 1) * 4), 2, 7);
  f_0602a55a(Ptr<short>(blit));
  return (undefined4)h;  // r0 as 0x0602a55a leaves it: the height
}

}  // namespace spe::game
