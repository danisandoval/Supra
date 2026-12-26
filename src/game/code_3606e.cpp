#include "game/extras.h"
#include "game/functions.h"

namespace spe::game {

// 0x3606e044: 16.16 fixed multiply (the middle 32 bits of the 64-bit product); the result 0xffffffff reads as 0
uint f_3606e044(int param_1, int param_2)

{
  const long long product = (long long)param_2 * (long long)param_1;
  const uint result = (uint)((unsigned long long)product >> 16);
  if (result != 0xffffffff) {
    return result;
  }
  return 0;
}

// 0x3606e80c: update the two button latches, then run the handler picked by the step counter at 0x06006210
void f_3606e80c()

{
  if (G<uint>(0x06006210) == 0) {
    f_3606e852();
  }
  else {
    f_3606e89e();
    G<int>(0x06074048) = G<int>(0x06074048) + 2;
  }
  Ptr<Ptr<undefined>> handlers = P<Ptr<undefined>>(0x06073200);
  if ((Ptr<code>)handlers[G<uint>(0x06006210) & 0xf] == (Ptr<code>)0x0) {
    G<uint>(0x06006210) = 0;
  }
  else {
    CodeRef{to_u32((Ptr<code>)handlers[G<uint>(0x06006210) & 0xf])}();
  }
}

// 0x3606e852: reset the pad edge/mask words to their start values
void f_3606e852()

{
  G<undefined2>(0x06073fac) = 0;
  G<undefined2>(0x06073fae) = 0;
  G<undefined2>(0x06074008) = 0xffff;
  G<undefined2>(0x0607400a) = 0xffff;
  G<undefined2>(0x06073fb0) = 0xe00;
  G<undefined2>(0x06073fb2) = 0x100;
  G<undefined2>(0x06073fb4) = 0x1000;
  G<undefined2>(0x06073fb6) = 0x2000;
  G<undefined2>(0x06073fba) = 0x4000;
  G<undefined2>(0x06073fb8) = 0x8000;
  G<undefined2>(0x06073fbe) = 8;
  G<undefined2>(0x06073fbc) = 0x80;
  G<undefined2>(0x06073fc0) = 0xf000;
}

// 0x3606e89e: debounce two pads: a masked bit change held for 5 reads is merged into the result word
void f_3606e89e()

{
  ushort local_20[2];

  const ushort mask = G<ushort>(0x06073fc0);
  for (int i = 0; i < 2; i++) {
    local_20[i] = G<ushort>(0x06006610 + i * 2);
    G<ushort>(0x06073fac + i * 2) = G<ushort>(0x06006614 + i * 2);
    if ((G<ushort>(0x06073fc0) & G<ushort>(0x06073fac + i * 2)) == 0) {
      if ((local_20[i] & mask) == (G<ushort>(0x06074008 + i * 2) & mask)) {
        int count = G<int>(0x06074000 + i * 4) + 1;
        G<int>(0x06074000 + i * 4) = count;
        if (count > 4) {
          G<int>(0x06074000 + i * 4) = 0;
          G<ushort>(0x06073fac + i * 2) = G<ushort>(0x06073fac + i * 2) | (local_20[i] & G<ushort>(0x06073fc0));
        }
      }
    }
    else {
      G<int>(0x06074000 + i * 4) = 0;
    }
    G<ushort>(0x06074008 + i * 2) = local_20[i];
  }
}

// 0x3606e9ba: draw the 78x18 menu picture at (5, 15) from the table at 0x060a8000 (entry 2 with palette 5, or entry 3
// with palette 6 when the choice at 0x06073fc4 is 1), and when the second line is on (0x06073fd0) the one at (5, 34)
// (entry 5 with palette 6, or entry 4 with palette 5)
void f_3606e9ba()

{
  const bool second = G<int>(0x06073fc4) != 0;
  const int firstPicture = second ? 3 : 2;
  const int firstPalette = second ? 6 : 5;
  const int secondPicture = second ? 4 : 5;
  const int secondPalette = second ? 5 : 6;

  int entry = f_360711b8(0x060a8000, firstPicture);
  f_360711e6(5, 0xf, 0x25e48000, as<Ptr<short>>(entry + 4), 2, firstPalette, 0x4e, 0x12);
  if (G<int>(0x06073fd0) != 0) {
    entry = f_360711b8(0x060a8000, secondPicture);
    f_360711e6(5, 0x22, 0x25e48000, as<Ptr<short>>(entry + 4), 2, secondPalette, 0x4e, 0x12);
  }
}

// 0x3606ea64: hand three palettes to the loader at 0x06006038 (entry 0 of the table at 0x060ae000 to 0x400, entries 0
// and 1 of 0x060a8000 to 0x500 and 0x600), run the hook at 0x06006024, draw the 88x56 picture of entry 1 of 0x060ae000
// (from offset 0x164) at the map 0x25e50000, then tail-call 0x3606e9ba
void f_3606ea64()

{
  int entry;

  entry = f_360711b8(0x060ae000, 0);
  CodeRef{G<uint>(0x06006038)}(0x400, 0x100, entry + 4);
  entry = f_360711b8(0x060a8000, 0);
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, entry + 4);
  entry = f_360711b8(0x060a8000, 1);
  CodeRef{G<uint>(0x06006038)}(0x600, 0x100, entry + 4);
  CodeRef{G<uint>(0x06006024)}();
  entry = f_360711b8(0x060ae000, 1);
  f_360711e6(0, 0, 0x25e50000, as<Ptr<short>>(entry + 0x164), 2, 4, 0x58, 0x38);
  f_3606e9ba();
}

// 0x3606eae2: run the hook at 0x06006018 (0) and 0x0600607c (2), then clear the 88x64 block at (0, 0) of the layers
// 4, 8, 0x10 and 0x20 with 0x36071516
void f_3606eae2()

{
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x0600607c)}(2);
  f_36071516(4, 0, 0, 0x58, 0x40);
  f_36071516(8, 0, 0, 0x58, 0x40);
  f_36071516(0x10, 0, 0, 0x58, 0x40);
  f_36071516(0x20, 0, 0, 0x58, 0x40);
}

// 0x3606eb36: start the screen: copy the VDP2 block (0x3606ed44), set up the layers (0x360715e8 with 0), clear the word
// at 0x060065c4, clear the layers (0x3606ed5c), run 0x3606ee1c and 0x3606eae2, scroll with 0x36071158 (0), hand the
// block at 0x0607327c to the hook at 0x060060f8, load the palettes and picture (0x3606ea64), run the hook at 0x06006018
// (1) and count one more in 0x06006210
void f_3606eb36()

{
  f_3606ed44();
  f_360715e8(0);
  G<int>(0x060065c4) = 0;
  f_3606ed5c();
  f_3606ee1c();
  f_3606eae2();
  f_36071158(0);
  CodeRef{G<uint>(0x060060f8)}(0x0607327c);
  f_3606ea64();
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x3606ebc0: the two-line menu's input: up (0x1000) and down (0x2000) move the choice at 0x06073fc4 between 0 and 1
// with sound 0x79 (down only when the second line is on), the start buttons (mask 0x06073fb0) play sound 100, clear
// the layers, go to the next step and pick the mode byte 0x06004e39 (1 or 8), the cancel buttons (mask 0x06073fb2)
// play sound 0x62 and go back; the pictures are redrawn when the choice changed
void f_3606ebc0()

{
  const uint pressed = G<ushort>(0x06006614);
  if ((pressed & 0x1000) == 0) {
    if ((pressed & 0x2000) == 0) {
      if ((G<ushort>(0x06073fb0) & pressed) == 0) {
        if ((G<ushort>(0x06073fb2) & pressed) != 0) {
          CodeRef{G<uint>(0x06006078)}(0x62);
          CodeRef{G<uint>(0x06006018)}(0);
          CodeRef{G<uint>(0x0600607c)}(10);
          G<int>(0x06006724) = 1;
          G<int>(0x06006204) = 0;
          G<int>(0x06006200) = 0;
          CodeRef{G<uint>(0x0600614c)}(1);
        }
      }
      else {
        CodeRef{G<uint>(0x06006078)}(100);
        f_3606eae2();
        G<int>(0x06006210) = G<int>(0x06006210) + 1;
        if (G<int>(0x06073fc4) == 0) {
          G<uchar>(0x06004e39) = 1;
        }
        else {
          G<uchar>(0x06004e39) = 8;
        }
      }
    }
    else if (G<int>(0x06073fd0) != 0) {
      G<int>(0x06073fc4) = G<int>(0x06073fc4) + 1;
      if (G<int>(0x06073fc4) < 2) {
        CodeRef{G<uint>(0x06006078)}(0x79);
      }
      else {
        G<int>(0x06073fc4) = 1;
      }
    }
  }
  else if (G<int>(0x06073fcc) != 0) {
    G<int>(0x06073fc4) = G<int>(0x06073fc4) - 1;
    if (G<int>(0x06073fc4) < 0) {
      G<int>(0x06073fc4) = 0;
    }
    else {
      CodeRef{G<uint>(0x06006078)}(0x79);
    }
  }
  if (G<int>(0x06073fc4) != G<int>(0x06073fc8)) {
    f_3606e9ba();
  }
  G<int>(0x06073fc8) = G<int>(0x06073fc4);
}

// 0x3606ecec: set the byte at 0x06074029 when the byte at 0x06004e39 is 8 and the byte at 0x06004e17 is 2 or more,
// clear the bytes 0x0607402a-0x0607402d, draw the screen (0x360700b0 with 0, 0x36070106), run the hooks at 0x06006060
// and 0x06006018 (1) and count one more in 0x06006210
void f_3606ecec()

{
  G<uchar>(0x06074029) = 0;
  if ((G<uchar>(0x06004e39) == 8) && (1 < extras::unlock_saturn())) {
    G<uchar>(0x06074029) = 1;
  }
  G<uchar>(0x0607402a) = 0;
  G<uchar>(0x0607402b) = 0;
  G<uchar>(0x0607402c) = 0;
  G<uchar>(0x0607402d) = 0;
  f_360700b0(0);
  f_36070106();
  CodeRef{G<uint>(0x06006060)}();
  CodeRef{G<uint>(0x06006018)}(1);
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x3606ed44: copy 0x700 units from work RAM 0x060a0000 to 0x25f00000 and clear a flag byte
void f_3606ed44()

{
  f_36072370(as<Ptr<undefined2>>(P<undefined1>(0x060a0000)), as<Ptr<undefined2>>(P<undefined1>(0x25f00000)), 0x700);
  G<undefined1>(0x06006b00) = 0;
}

// 0x3606ed5c: clear the 88x64 blocks at (0, 0) and (0, 0x40) of the layers 4, 8, 0x10 and 0x20 with 0x36071516
void f_3606ed5c()

{
  f_36071516(4, 0, 0, 0x58, 0x40);
  f_36071516(8, 0, 0, 0x58, 0x40);
  f_36071516(0x10, 0, 0, 0x58, 0x40);
  f_36071516(0x20, 0, 0, 0x58, 0x40);
  f_36071516(4, 0, 0x40, 0x58, 0x40);
  f_36071516(8, 0, 0x40, 0x58, 0x40);
  f_36071516(0x10, 0, 0x40, 0x58, 0x40);
  f_36071516(0x20, 0, 0x40, 0x58, 0x40);
}

// 0x3606ee1c: reset the menu state: flags, counters and timers, the second line on (0x06073fd0) when the byte at
// 0x06004e17 is 2 or more or the word at 0x06006610 holds all of 0x588, the starting choice (1 when the long at
// 0x06006958 is -1 and the second line is on), and the per-player bytes
void f_3606ee1c()

{
  G<uchar>(0x0607402e) = 0;
  G<uchar>(0x0607402f) = 0;
  G<uint>(0x060740b0) = 0xfffffe01;
  G<int>(0x06073ff8) = 1;
  G<int>(0x0600621c) = 0;
  G<int>(0x06006214) = 0;
  G<uint>(0x0600620c) = G<uint>(0x0600620c) & 7;
  G<int>(0x0607400c) = 0;
  G<int>(0x06074010) = 0;
  G<int>(0x06074014) = 0;
  G<int>(0x06074018) = 0;
  G<int>(0x0607401c) = 0;
  G<int>(0x06074020) = 0;
  G<int>(0x06073fd0) = (1 < extras::unlock_saturn()) ? 1 : 0;
  if ((G<int>(0x06006958) == -1) && (G<int>(0x06073fd0) == 1)) {
    G<int>(0x06073fc4) = 1;
    G<int>(0x06073fc8) = 1;
    G<int>(0x06073fcc) = 0;
  }
  else {
    G<int>(0x06073fc4) = 0;
    G<int>(0x06073fc8) = 0;
    G<int>(0x06073fcc) = 1;
  }
  if ((G<ushort>(0x06006610) & 0x588) == 0x588) {
    G<int>(0x06073fd0) = 1;
  }
  G<uchar>(0x06074025) = 0;
  G<uchar>(0x06074026) = 0;
  G<uchar>(0x06074027) = G<uchar>(0x06074025);
  G<uchar>(0x06074028) = G<uchar>(0x06074026);
  for (int i = 0; i < 2; i++) {
    G<uchar>(0x06074030 + i) = 0;
    G<uchar>(0x06074032 + i) = G<uchar>(0x06074030 + i);
    G<uchar>(0x06006bac + i) = 0xff;
  }
  G<int>(0x06006b80) = 0;
  G<int>(0x06006b84) = 0;
}

// 0x3606eef2: call 0x06070136 with 0x14; when it returns 2, count one more in 0x06006210
int f_3606eef2()

{
  int iVar1;

  iVar1 = f_36070136(0x14);
  if (iVar1 == 2) {
    G<int>(0x06006210) = G<int>(0x06006210) + 1;
  }
  return iVar1;
}

// 0x3606ef0e: run the empty hook at 0x0606ef20 and count one more in 0x06006210
void f_3606ef0e()

{
  f_3606ef20();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}

// 0x3606ef20: empty
void f_3606ef20()

{
}

// 0x3606ef84: set up the run: the step words at 0x06006218 (0x352), 0x06006224 and 0x06006248 (with their copies at
// 0x06073fdc/0x06073fe0), the count byte at 0x06074024 (3, one more for each of the two flags at 0x0606e014 and
// 0x0606e013), the course index at 0x06073fd8 (the byte at 0x06004e3a less one, or picked by the tick word), its
// entry of the table at 0x0607324c, the flags for mode 1 at 0x06073fc4; then draw the screen and count one more in
// 0x06006210
void f_3606ef84()

{
  G<int>(0x06006218) = 0x352;
  G<int>(0x06006224) = 0;
  G<int>(0x06006248) = 0;
  G<int>(0x06073fdc) = G<int>(0x06006224);
  G<int>(0x06073fe0) = G<int>(0x06006248);
  G<char>(0x06074024) = 3;
  G<uchar>(0x0606e014) = 0;
  if (1 <= extras::unlock_saturn()) {
    G<uchar>(0x0606e014) = 1;
    G<char>(0x06074024) = G<char>(0x06074024) + 1;
  }
  G<uchar>(0x0606e013) = 0;
  if (extras::unlock_saturn_course() == 1) {
    G<uchar>(0x0606e013) = 1;
    G<char>(0x06074024) = G<char>(0x06074024) + 1;
  }
  const uint course = G<uchar>(0x06004e3a);
  G<uint>(0x06073fd8) = course;
  if (course == 0) {
    G<uint>(0x06073fd8) = (G<uint>(0x06074048) >> 1) & 3;
  }
  else {
    G<uint>(0x06073fd8) = G<uint>(0x06073fd8) - 1;
  }
  G<uint>(0x06073fd8) = G<uint>(0x06073fd8) & 7;
  G<int>(0x06006228) = G<int>(0x0607324c + G<uint>(0x06073fd8) * 4);
  G<int>(0x0600624c) = G<int>(0x0607324c + G<uint>(0x06073fd8) * 4);
  G<int>(0x06073fe4) = G<int>(0x06006228);
  G<int>(0x06073fe8) = G<int>(0x0600624c);
  if (G<int>(0x06073fc4) == 1) {
    G<uchar>(0x0607402b) = 1;
    G<uchar>(0x06074026) = 1;
  }
  G<int>(0x0600622c) = -1;
  G<int>(0x0607400c) = G<int>(0x0607400c) - 0x180;
  f_3607026a();
  f_36070290();
  CodeRef{G<uint>(0x060060f8)}(0x06073288);
  CodeRef{G<uint>(0x060060f8)}(0x06073294);
  CodeRef{G<uint>(0x06006078)}(0x2d);
  f_3606fd08();
  G<int>(0x06073ff0) = 0;
  G<int>(0x06073ff4) = 0;
  f_360715c4();
  G<int>(0x06006210) = G<int>(0x06006210) + 1;
}


}  // namespace spe::game
