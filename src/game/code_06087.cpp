#include "game/functions.h"

namespace spe::game {

// 0x06087ac4: draw one of the eight game-over strips for a fade step (0..0x95): clamp, build the source address in the
// table at 0x0608402c, hand the strip's first word to the 0x060d0078 service with 0x400
void f_06087ac4(int param_1, int param_2)
{
  if (param_2 < 0) return;
  if (param_2 >= 0x96) {
    param_2 = 0x95;
  }
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  CodeRef{G<uint>(0x060d0110)}(0x0608402c + (param_2 * 0x30 + param_1 * 6) * 2);
  const uint strip = G<uint>(0x0608400c + param_1 * 4);
  CodeRef{G<uint>(0x060d0078)}(G<uint>(strip), 0x400);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x06087b36: reset the game-over fade state (step, phase, position) and call the two services at 0x060d0054/0x060d0060
void f_06087b36()
{
  G<ushort>(0x06087d26) = 0;
  G<ushort>(0x06087d24) = 0;
  G<uint>(0x06087d28) = 0;
  CodeRef{G<uint>(0x060d0054)}(0x1999);
  CodeRef{G<uint>(0x060d0060)}(0);
}

// 0x06087b5c: per-field game-over fade: phase 0 draws the strips at the position's high half and advances it by
// param_1 (16.16) until 0x96, phase 1 draws them once fully and ends, phase 2 draws them and calls 0x060d0054(0)
void f_06087b5c(int param_1)
{
  CodeRef{G<uint>(0x06006004)}();
  if (G<uchar>(0x06004e35) == 1) {
    CodeRef{G<uint>(0x060d0018)}(0xaccccd, 0xd80000);
  } else {
    CodeRef{G<uint>(0x060d0018)}(0xaccccd, 0xa49249);
  }
  const int pos = (short)(G<uint>(0x06087d28) >> 0x10);
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  const short phase = G<short>(0x06087d24);
  if (phase == 0) {
    G<ushort>(0x06087d26) = 1;
    CodeRef{G<uint>(0x060d0074)}(0x95);
    for (int i = 0; i < 8; i++) f_06087ac4(i, pos);
    CodeRef{G<uint>(0x060d007c)}();
    G<int>(0x06087d28) = G<int>(0x06087d28) + param_1;
    if ((short)(G<uint>(0x06087d28) >> 0x10) >= 0x96) {
      G<short>(0x06087d24) = G<short>(0x06087d24) + 1;
    }
  } else if (phase == 1) {
    G<ushort>(0x06087d26) = 2;
    G<short>(0x06087d24) = 2;
    CodeRef{G<uint>(0x060d0074)}(0x95);
    for (int i = 0; i < 8; i++) f_06087ac4(i, 0x95);
    CodeRef{G<uint>(0x060d007c)}();
  } else if (phase == 2) {
    CodeRef{G<uint>(0x060d0074)}(0x95);
    for (int i = 0; i < 8; i++) f_06087ac4(i, 0x95);
    CodeRef{G<uint>(0x060d007c)}();
    CodeRef{G<uint>(0x060d0054)}(0);
  }
  CodeRef{G<uint>(0x060d00cc)}();
}

}  // namespace spe::game
