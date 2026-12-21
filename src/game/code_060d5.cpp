// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D5000-0x060D5FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/wide.h"

namespace spe::game {

// 0x060d5eec: one VDP1 command staged at the batch pointer 0x060D9190 for a screen quad (4 packed x:y words, then
// their absolute values): none (returns 0) once 0x5FC commands are in the list (0x060D9198). The x's are negated
// when the mirror flag 0x060D919E is set. A quad inside the clip half sizes (0x060D91A8) gets mode bits 0x880 and its
// points in order; one outside, 0x480 and its points rotated to start from the one nearest the centre (|x| + |y|,
// the last on a tie) with the matching flip bits (0x10, 0x30, 0x20). Attribute low byte 0: a polygon (0x1004, mode
// |= 0x40); else a distorted sprite (0x1002 | flip) with the attribute's texture words (mask 0xFFFC1FFF) and mode
// bits from the halfword 0x060D6078 (attribute bit 17 clear) or 0x060D607A (set), both written by 0x060D604A. Mode
// (0x060D91A4 | bits) and colour (0x060D91A2) at +4. Returns the command's VDP1 index (0x060D91A0, then += 4).
int f_060d5eec(uint attr, Ptr<uint> quad)
{
  if (G<int>(0x060d9198) >= 0x5fc) return 0;
  uint mode = G<ushort>(0x060d91a4);
  const int clip = G<int>(0x060d91a8);
  const uint clip_y = uint(clip) & 0xffff;
  if (G<short>(0x060d919e) != 0) {
    for (uint k = 0; k < 4; ++k) G<ushort>(quad.addr + k * 4) = ushort(0 - int(G<short>(quad.addr + k * 4)));
  }
  bool inside = true;
  for (uint k = 0; k < 4; ++k) {
    const int a = G<int>(quad.addr + 16 + k * 4);
    if (a > clip || (uint(a) & 0xffff) > clip_y) {
      inside = false;
      break;
    }
  }
  const uint cmd = G<uint>(0x060d9190);
  uint flip = 0;
  if (!inside) {
    mode |= 0x480;
    const auto reach = [&](uint k) {
      const uint a = G<uint>(quad.addr + 16 + k * 4);
      return int((a >> 16) + (a & 0xffff));
    };
    int best = reach(0);
    int r = reach(1);
    if (!(r > best)) {
      best = r;
      flip = 0x10;
    }
    r = reach(2);
    if (!(r > best)) {
      best = r;
      flip = 0x30;
    }
    if (!(reach(3) > best)) flip = 0x20;
  } else {
    mode |= 0x880;
  }
  // The points at +0x0C (A), +0x10 (B), +0x14 (C), +0x18 (D), by flip.
  static constexpr uint kOrder[4][4] = {{0, 1, 2, 3}, {1, 0, 3, 2}, {3, 2, 1, 0}, {2, 3, 0, 1}};
  const uint* order = kOrder[flip >> 4];
  for (uint k = 0; k < 4; ++k) G<uint>(cmd + 12 + k * 4) = quad[int(order[k])];
  if ((attr & 0xff) == 0) {
    G<ushort>(cmd) = 0x1004;
    mode |= 0x40;
  } else {
    G<ushort>(cmd) = ushort(0x1002 | flip);
    mode |= ((attr >> 16) & 2) == 0 ? G<ushort>(0x060d6078) : G<ushort>(0x060d607a);
    G<uint>(cmd + 8) = attr & 0xfffc1fff;
  }
  G<uint>(cmd + 4) = (mode << 16) | G<ushort>(0x060d91a2);
  G<uint>(0x060d9190) = cmd + 0x20;
  G<int>(0x060d9188) = G<int>(0x060d9188) + 1;
  G<int>(0x060d9198) = G<int>(0x060d9198) + 1;
  const int index = G<short>(0x060d91a0);
  G<ushort>(0x060d91a0) = ushort(index + 4);
  wide::command_made(uint(index), cmd);  // (host capture only, read-only: the enhanced renderer)
  return index;
}

}  // namespace spe::game
