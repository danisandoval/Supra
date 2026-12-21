#include "game/functions.h"

namespace spe::game {

// 0x060890a8: step the selected entry (0x06006408) on the left/right pad bits and redraw it
void f_060890a8() {
  if (G<int>(0x06006330) != 0) return;
  if ((G<ushort>(0x0608a4a2) & G<ushort>(0x06006614)) != 0) {
    G<int>(0x06006408) = G<int>(0x06006408) - 1;
    if (G<int>(0x06006408) < 1) {
      G<int>(0x06006408) = (int)G<char>(0x0608a4e0);
    }
    f_06089140(G<int>(0x06006408));
    return;
  }
  if ((G<ushort>(0x0608a4a0) & G<ushort>(0x06006614)) != 0) {
    G<int>(0x06006408) = G<int>(0x06006408) + 1;
    if (G<char>(0x0608a4e0) < G<int>(0x06006408)) {
      G<int>(0x06006408) = 1;
    }
    f_06089140(G<int>(0x06006408));
  }
}

// 0x06089114: reset the scroll value (0x0608a4e4) to its start and clear its companion
void f_06089114() {
  G<uint>(0x0608a4e4) = 0xfe400000;
  G<int>(0x0608a4e8) = 0;
}

// 0x06089122: start the slide-in state if idle; returns 3 once it has finished (state 2), else -1
undefined4 f_06089122() {
  undefined4 result = 0xffffffff;
  if (G<int>(0x0608a4fc) == 0) {
    G<int>(0x0608a4fc) = 1;
  }
  if (G<int>(0x0608a4fc) == 2) {
    result = 3;
  }
  return result;
}

// 0x0608913c: empty
void f_0608913c() {}

// 0x06089140: clamp the entry number to 0..count and draw its two label strips
void f_06089140(int param_1) {
  if (param_1 < 0) {
    param_1 = 0;
  } else if (G<char>(0x0608a4e0) < param_1) {
    param_1 = (int)G<char>(0x0608a4e0);
  }
  if (param_1 == 1) {
    f_060891ca(0x3f, 0x2d, 0x1f, 0, 4);
  } else if (param_1 != 0) {
    f_06089264(0x3f, 0x2d, 0x1f, 0, 4);
    f_060891ca(0x42, 0x2d, 0x20, param_1 - 2, 4);
  }
}

// 0x060891ca: forward its five arguments to f_060891dc and return 0
undefined4 f_060891ca(undefined4 param_1, undefined4 param_2, int param_3, int param_4, int param_5) {
  f_060891dc(param_1, param_2, param_3, param_4, param_5);
  return 0;
}

// 0x060891dc: draw frame param_4 of table entry param_3 (width, height and cell offset from the table at 0x0608a4f0,
// cells from the data at 0x060c0000) on the plane chosen by param_5 (4, 8, 0x10, else 0x20 plane)
void f_060891dc(undefined4 param_1, undefined4 param_2, int param_3, int param_4, int param_5) {
  int plane;
  if (param_5 == 4) {
    plane = 0x25e40000;
  } else if (param_5 == 8) {
    plane = 0x25e48000;
  } else if (param_5 == 0x10) {
    plane = 0x25e50000;
  } else {
    plane = 0x25e58000;
  }
  const uint entry = (uint)(param_3 * 4 + G<int>(0x0608a4f0));
  const int width = (int)(signed char)G<byte>(entry);
  const int height = (int)(signed char)G<byte>(entry + 1);
  const int offset = (int)(short)G<ushort>(entry + 2);
  const uint cells = (uint)(G<int>(0x060c0000 + (uint)(param_3 + 1) * 4) + 0x060c0000);
  f_06089330((int)param_1, (int)param_2, plane, Ptr<short>(cells + 4 + (uint)(width * height * param_4 * 2)), 2,
             offset, width, height);
}

// 0x06089264: clear the cells of one table entry (size from the table at 0x0608a4f0) on the plane chosen by param_5
undefined4 f_06089264(undefined4 param_1, undefined4 param_2, int param_3, undefined4 param_4, int param_5) {
  int plane;
  if (param_5 == 4) {
    plane = 0x25e40000;
  } else if (param_5 == 8) {
    plane = 0x25e48000;
  } else if (param_5 == 0x10) {
    plane = 0x25e50000;
  } else {
    plane = 0x25e58000;
  }
  Ptr<char> entry = Ptr<char>((uint)(param_3 * 4 + G<int>(0x0608a4f0)));
  f_0608947e((int)param_1, (int)param_2, plane, (int)entry[0], (int)entry[1]);
  return 0;
}

// 0x06089330: copy a width x height block of 16-bit cells into the 64x64 plane pages, adding a cell offset
// (param_5) and a palette number in the top nibble (param_6); the block wraps over the page at column 64
void f_06089330(int param_1, int param_2, int param_3, Ptr<short> param_4, int param_5, int param_6, int param_7,
                int param_8) {
  int col2 = 0;
  while (param_1 > 0x7f) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  int width1;
  int width2;
  int col1 = 0;
  if (param_1 < 0x40) {
    col1 = param_1;
    if (param_1 + param_7 < 0x41) {
      width2 = 0;
      width1 = param_7;
    } else {
      col2 = 0;
      width2 = param_7 - (0x40 - param_1);
      width1 = 0x40 - param_1;
    }
  } else {
    col2 = param_1 - 0x40;
    width2 = param_7;
    width1 = 0;
  }
  short bias = (short)(param_6 << 12);
  if (width1 != 0) {
    uint dst = (uint)(col1 * 2 + param_2 * 0x80 + param_3);
    Ptr<short> src = param_4;
    for (int row = 0; row < param_8; row++) {
      for (int i = 0; i < width1; i++) {
        G<ushort>(dst + (uint)i * 2) = (ushort)((short)(bias + src[i] + param_5));
      }
      dst += 0x80;
      src = src + param_7;
    }
  }
  if (width2 != 0) {
    uint dst = (uint)(col2 * 2 + param_2 * 0x80 + param_3 + 0x2000);
    Ptr<short> src = param_4 + width1;
    for (int row = 0; row < param_8; row++) {
      for (int i = 0; i < width2; i++) {
        G<ushort>(dst + (uint)i * 2) = (ushort)((short)(src[i] + (short)param_5 + (short)(param_6 * 0x1000)));
      }
      dst += 0x80;
      src = src + param_7;
    }
  }
}

// 0x0608947e: clear a width x height block of 16-bit cells in the 64x64 plane pages at base (wraps at column 64)
void f_0608947e(int param_1, int param_2, int param_3, int param_4, int param_5) {
  int col2 = 0;
  while (param_1 > 0x7f) {
    param_3 += 0x4000;
    param_1 -= 0x80;
  }
  int width1;
  int width2;
  int col1 = 0;
  if (param_1 < 0x40) {
    col1 = param_1;
    if (param_1 + param_4 < 0x41) {
      width1 = param_4;
      width2 = 0;
    } else {
      col2 = 0;
      width1 = 0x40 - param_1;
      width2 = param_4 - width1;
    }
  } else {
    col2 = param_1 - 0x40;
    width1 = 0;
    width2 = param_4;
  }
  if (width1 != 0) {
    uint dst = (uint)(col1 * 2 + param_2 * 0x80 + param_3);
    for (int row = 0; row < param_5; row++) {
      for (int i = 0; i < width1; i++) G<ushort>(dst + (uint)i * 2) = 0;
      dst += 0x80;
    }
  }
  if (width2 != 0) {
    uint dst = (uint)(col2 * 2 + param_2 * 0x80 + param_3 + 0x2000);
    for (int row = 0; row < param_5; row++) {
      for (int i = 0; i < width2; i++) G<ushort>(dst + (uint)i * 2) = 0;
      dst += 0x80;
    }
  }
}

// 0x0608954c: set up the result screen's layers (clear the planes, set the layer registers and scroll values);
// param_1 picks the second variant
void f_0608954c(int param_1) {
  CodeRef{G<uint>(0x06006018)}(0);
  CodeRef{G<uint>(0x0600607c)}(1);
  CodeRef{G<uint>(0x060d0020)}();
  CodeRef{G<uint>(0x0600607c)}(1);
  CodeRef{G<uint>(0x060d0020)}();
  if (param_1 == 0) {
    f_060897b4(4, 0, 0, 0x58, 0x38);
    f_060897b4(0x10, 0, 0, 0x58, 0x38);
    f_060897b4(0x20, 0, 0, 0x58, 0x38);
    CodeRef{G<uint>(0x0600603c)}(0xff00, 0);
  }
  CodeRef{G<uint>(0x0600607c)}(2);
  f_06089674(param_1);
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006028)}(8);
  if ((param_1 == 0) && (G<int>(0x06006330) == 0)) {
    CodeRef{G<uint>(0x06006064)}(0x10000, 0x20000);
  } else {
    CodeRef{G<uint>(0x06006030)}(0, 0);
    CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  }
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, param_1 == 0 ? 0xfe400000u : 0u);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x0600602c)}();
}

// 0x06089674: set up the two scroll planes (0x10 and 0x20) and their layer registers; param_1 picks the variant
void f_06089674(int param_1) {
  uint a;       // first argument of the 0x06006070 pair is fixed; these are the per-variant register values
  uint b;
  uint c;
  uint d;
  uint e;
  if (param_1 != 0) {
    a = 0;
    b = 0;
    c = 7;
    d = 4;
    e = 1;
  } else {
    a = 3;
    b = 7;
    c = 4;
    d = 3;
    e = 0;
  }
  CodeRef{G<uint>(0x0600606c)}(a, 0, 3);
  CodeRef{G<uint>(0x06006070)}(0x10, b, 0);
  CodeRef{G<uint>(0x06006070)}(0x20, b, 0);
  CodeRef{G<uint>(0x06006108)}(0x06088030);

  SatStack frame;
  Ptr<uchar> cfg = frame.alloc<uchar>(40);  // plane set-up record handed to 0x06006068
  uint p = cfg.addr;
  G<uchar>(p + 0) = 1;
  G<uchar>(p + 2) = 1;
  G<uchar>(p + 1) = 0;
  G<uchar>(p + 6) = 0;
  G<uchar>(p + 8) = 1;
  G<uchar>(p + 3) = 0;
  G<uchar>(p + 5) = (uchar)e;
  G<ushort>(p + 10) = 4;
  G<uint>(p + 12) = 0x25e50000;
  G<uint>(p + 16) = 0x25e52000;
  G<uint>(p + 20) = 0x25e54000;
  G<uint>(p + 24) = 0x25e56000;
  CodeRef{G<uint>(0x06006068)}(0x10, p);
  G<ushort>(p + 10) = 4;
  G<uint>(p + 12) = 0x25e58000;
  G<uint>(p + 16) = 0x25e5a000;
  G<uint>(p + 20) = 0x25e5c000;
  G<uint>(p + 24) = 0x25e5e000;
  CodeRef{G<uint>(0x06006068)}(0x20, p);
  CodeRef{G<uint>(0x0600603c)}(4, 6);
  CodeRef{G<uint>(0x0600603c)}(8, 2);
  CodeRef{G<uint>(0x0600603c)}(0x20, 5);
  CodeRef{G<uint>(0x0600603c)}(0xff00, d);
  CodeRef{G<uint>(0x0600603c)}(0x10, c);
}

// 0x060897b4: like f_06089264 with the plane chosen by param_1 and the size given directly
void f_060897b4(int param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4, undefined4 param_5) {
  int plane;
  if (param_1 == 4) {
    plane = 0x25e40000;
  } else if (param_1 == 8) {
    plane = 0x25e48000;
  } else if (param_1 == 0x10) {
    plane = 0x25e50000;
  } else {
    plane = 0x25e58000;
  }
  f_0608947e((int)param_2, (int)param_3, plane, (int)param_4, (int)param_5);
}

// 0x06089824: fill param_3 16-bit cells at param_1 with param_2
void f_06089824(Ptr<undefined2> param_1, undefined2 param_2, int param_3) {
  for (int i = 0; i < param_3; i++) {
    *param_1 = param_2;
    param_1 = param_1 + 1;
  }
}

}  // namespace spe::game
