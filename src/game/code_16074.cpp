// Ported from the decompiled tagged overlay 0STC/SRCSCARU.BIN (tag 1): functions at 0x16074000-0x16074FFF, in address
// order (SH-2 addresses 0x06074000-0x06074FFF).
#include "game/functions.h"

namespace spe::game {

// 0x1607405c: put the low bits of the byte param_1 into the bit-packed buffer at param_3 at the current bit offset
// (0x0607aba4), param_2 bits wide; returns the advanced buffer pointer
Ptr<byte> f_1607405c(undefined4 param_1, int param_2, Ptr<byte> param_3)
{
  const int value = int(param_1 & 0xff);
  if (8 - param_2 < G<int>(0x0607aba4)) {
    const int high = f_1606e6e4(value, 8 - G<int>(0x0607aba4));
    *param_3 = byte(*param_3 | high);
    param_3 = param_3 + 1;
  }
  const int low = int(f_1606e624(uint(value), G<int>(0x0607aba4)));
  *param_3 = byte(*param_3 | low);
  if (G<int>(0x0607aba4) == 0) {
    param_3 = param_3 + 1;
  }
  G<int>(0x0607aba4) = f_1606e46c(8, G<int>(0x0607aba4) - param_2 + 8);
  return param_3;
}

// 0x160740b0: advance the bit offset at 0x0607aba4 by param_1 - param_2 (wrapped into 0-7)
void f_160740b0(int param_1, int param_2)
{
  G<int>(0x0607aba4) = G<int>(0x0607aba4) + (param_1 - param_2);
  if (G<int>(0x0607aba4) < 0) {
    G<int>(0x0607aba4) = G<int>(0x0607aba4) + 8;
  }
  else {
    G<int>(0x0607aba4) = f_1606e46c(8, G<int>(0x0607aba4));
  }
}

// 0x160744d2: build the 16-byte scrambled key of a record at 0x06007f80 (clear it when param_1 is null): pack the
// record's name, flags and param_2 into a bit string with a checksum, mask, reorder and repack it 5 bits a byte, then
// translate it through a table
void f_160744d2(Ptr<int> param_1, char param_2)
{
  const Ptr<byte> key(0x06007f80);
  if (param_1.addr == 0) {
    f_1606e96c(key, 0, 0x10);
    return;
  }
  SatStack frame;
  const Ptr<byte> buf = frame.alloc<byte>(44);
  const Ptr<byte> copy = buf + 8;     // 10 bytes of the table at 0x06000c16
  const Ptr<byte> permuted = buf + 20;  // 10 bytes of the key reordered, then 0
  const Ptr<byte> order = buf + 32;   // 10 indices, smallest table byte first
  const uint record = param_1.addr;

  f_1606e96c(key, 0, 10);
  int sum = *param_1;
  G<uint>(0x06007f80) = uint(sum) << 4;
  Ptr<byte> out(0x06007f83);
  G<int>(0x0607aba4) = 7;
  for (int i = 0; i < 7; i++) {
    const char c = G<char>(record + 4 + uint(i));
    const int value = ((c == '.') ? 0x1f : (int(c) + 0xbf)) & 0x1f;
    out = f_1607405c(uint(value), 5, out);
    sum += value;
  }
  f_160740b0(5, 6);
  const int course = int(G<char>(record + 12)) & 0x3f;
  out = f_1607405c(uint(course), 6, out);
  sum += course;
  f_160740b0(6, 1);
  const int flag = int(G<char>(record + 14)) & 1;
  out = f_1607405c(uint(flag), 1, out);
  sum += flag;
  f_160740b0(1, 3);
  const int kind = int(G<char>(0x0606e178 + uint(G<byte>(record + 15)))) & 7;
  out = f_1607405c(uint(kind), 3, out);
  sum += kind;
  f_160740b0(3, 4);
  const int extra = int(param_2) & 0xf;
  out = f_1607405c(uint(extra), 4, out);
  sum += extra;
  f_160740b0(4, 3);
  f_1607405c(uint(sum & 7), 3, out);

  for (int i = 0; i < 10; i++) {
    key[i] = byte(key[i] ^ 0xff);
  }
  for (int i = 0; i < 10; i++) {
    key[i] = byte(key[i] + G<char>(0x06000c10 - uint(i)) + 0x20);
  }

  f_1606e928(copy, Ptr<byte>(0x06000c16), 10);
  for (int k = 0; k < 10; k++) {
    int best = 0;
    byte smallest = 0xff;
    for (int i = 0; i < 10; i++) {
      if (copy[i] < smallest) {
        smallest = copy[i];
        best = i;
      }
    }
    order[k] = byte(best);
    copy[best] = 0xff;
  }
  for (int i = 0; i < 10; i++) {
    permuted[i] = key[order[i]];
  }
  permuted[10] = 0;

  f_1606e96c(key, 0, 0x10);
  int bit = 3;
  int pos = 0;
  int src = 0;
  do {
    if (bit >= 3) {
      key[pos] = byte(key[pos] | (f_1606e6e4(permuted[src], bit) & 0x1f));
      pos++;
    }
    key[pos] = byte(key[pos] | (byte(f_1606e624(permuted[src], 8 - bit)) >> 3));
    if (bit >= 5) {
      pos++;
    }
    else {
      src++;
    }
    bit = f_1606e46c(8, bit + 3);
  } while (pos < 16);
  for (int i = 0; i < 16; i++) {
    key[i] = G<byte>(0x0606e157 + uint(key[i]));
  }
}

// 0x160747f4: run the routine chosen by the index at 0x0600693c (table at 0x060766ec; a null entry restarts the index at
// 0), then advance the counter at 0x060778b0 by 2
void f_160747f4()
{
  uint routine = G<uint>(0x060766ec + (G<uint>(0x0600693c) & 7) * 4);
  if (routine == 0) {
    G<uint>(0x0600693c) = 0;
  } else {
    CodeRef{routine}();
  }
  G<int>(0x060778b0) = G<int>(0x060778b0) + 2;
}

// 0x16074828: set up the results screen: pick the kind (0x0607abb4) from the mode byte 0x06004e39, clear the layers,
// draw the page, set the row count (0x0607abae) and scroll (0x0607abac), clamp the saved row fields and draw the lines
void f_16074828()
{
  G<byte>(0x0607abb6) = 0;
  const byte mode = G<byte>(0x06004e39);
  if (mode == 0) {
    G<char>(0x0607abb4) = (G<int>(0x060066c4) == 0) ? 0 : 3;
  }
  else if (mode == 2) {
    G<char>(0x0607abb4) = 1;
  }
  else if (mode == 3) {
    G<char>(0x0607abb4) = 2;
  }
  else if (mode == 7) {
    G<char>(0x0607abb4) = 4;
  }
  else {
    G<char>(0x0607abb4) = 5;
  }
  G<byte>(0x0607abb5) = byte(G<int>(0x06006228));
  if (G<int>(0x06006228) >= 0xc) {
    G<int>(0x06006228) = 0xb;
  }
  else if (G<int>(0x06006228) >= 6) {
    G<int>(0x06006228) = G<int>(0x06006228) - 6;
  }
  CodeRef{G<uint>(0x0600611c)}();
  f_160725a0(Ptr<undefined2>(0x25e00000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e20000), 0, 0x20);
  f_160725a0(Ptr<undefined2>(0x25e60000), 0, 0x20);
  f_16074a9c();
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  f_0603b960(0, 0, 0x20, 0x20, 0, 0xd0, 0x2bf, 399);  // the hook at 0x06006114 (eight arguments)
  f_16074c08();
  f_16074cb4();
  f_160759fc(0x670, 0x25f00d20, Ptr<undefined2>(0x0607abb8));
  G<uint>(0x0607abb0) = 0x20;
  G<uint>(0x06006b58) = 2;
  G<uint>(0x06006944) = 0;
  G<uint>(0x06006858) = G<uint>(0x06006858) & 3;
  G<byte>(0x0607abaf) = 0;
  G<char>(0x0607abae) = (G<int>(0x06006938) == -1) ? 11 : 10;
  if (G<char>(0x0607abb4) != 1) {
    if (G<int>(0x06006938) == -1) {
      G<short>(0x0607abac) = short((G<char>(0x0607abae) - 6) * 0x20);
    }
    else if (G<int>(0x06006938) < 3) {
      G<short>(0x0607abac) = 0;
    }
    else if (G<int>(0x06006938) < 7) {
      G<short>(0x0607abac) = short((G<short>(0x0600693a) - 2) * 0x20);
    }
    else {
      G<short>(0x0607abac) = short((G<char>(0x0607abae) - 6) * 0x20);
    }
    CodeRef{G<uint>(0x06006028)}(0x20);
    CodeRef{G<uint>(0x06006030)}(0, uint((G<short>(0x0607abac) - 0xd0) * 0x10000));
    CodeRef{G<uint>(0x0600602c)}();
  }
  for (int i = 0; i < 10; i++) {
    G<byte>(0x06006870 + uint(i)) = G<byte>(0x06006870 + uint(i)) & 7;
    G<byte>(0x0600685c + uint(i)) = G<byte>(0x0600685c + uint(i)) & 1;
    G<byte>(0x06006884 + uint(i)) = G<byte>(0x06006884 + uint(i)) & 0x7f;
    if (G<char>(0x06006884 + uint(i)) > 11) {
      G<byte>(0x06006884 + uint(i)) = 11;
    }
  }
  G<uint>(0x0607abdc) = uint(CodeRef{G<uint>(0x06006168)}());
  f_16074d0c();
  CodeRef{G<uint>(0x06006074)}(0x0607579a);
  CodeRef{G<uint>(0x06006018)}(1);
  G<uint>(0x06006944) = 1;
  G<int>(0x0600693c) = G<int>(0x0600693c) + 1;
}

// 0x16074a9c: configure the three scroll layers of the results screen: hooks at 0x0600606c/0x06006070/0x06006028/
// 0x06006030/0x06006064, then a layer descriptor with the VDP2 map addresses for layers 4, 0x20 and 0x10
void f_16074a9c()
{
  CodeRef{G<uint>(0x0600606c)}(3, 0, 3);  // Ghidra drops r6 = 3 (0x16074AA2): 704-wide hi-res, as the oracle shows
  if (G<int>(0x06006618) == 1) {
    CodeRef{G<uint>(0x06006070)}(4, 7, 0);
    CodeRef{G<uint>(0x06006070)}(0x10, 0, 0);
    CodeRef{G<uint>(0x06006070)}(0x20, 6, 0);
  }
  else {
    CodeRef{G<uint>(0x06006070)}(0x20, 7, 0);
  }
  CodeRef{G<uint>(0x06006028)}(4);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006028)}(8);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006064)}(0x10000, 0x10000);
  CodeRef{G<uint>(0x06006028)}(0x10);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x06006028)}(0x20);
  CodeRef{G<uint>(0x06006030)}(0, 0);
  CodeRef{G<uint>(0x0600602c)}();
  CodeRef{G<uint>(0x06006020)}(8, 1);
  CodeRef{G<uint>(0x0600603c)}(0x10, 2);
  CodeRef{G<uint>(0x06006108)}(0x0606e1b2);
  SatStack frame;
  const Ptr<byte> layer = frame.alloc<byte>(28);
  layer[0] = 1;
  layer[2] = 1;
  layer[1] = 0;
  layer[6] = 0;
  layer[8] = 1;
  layer[5] = 0;
  layer[3] = 0;
  G<ushort>(layer.addr + 10) = 0xc;
  G<uint>(layer.addr + 12) = 0x25e40000;
  G<uint>(layer.addr + 16) = 0x25e42000;
  G<uint>(layer.addr + 20) = 0x25e44000;
  G<uint>(layer.addr + 24) = 0x25e46000;
  CodeRef{G<uint>(0x06006068)}(4, layer.addr);
  G<ushort>(layer.addr + 10) = 0xc;
  G<uint>(layer.addr + 12) = 0x25e58000;
  G<uint>(layer.addr + 16) = 0x25e5a000;
  G<uint>(layer.addr + 20) = 0x25e5c000;
  G<uint>(layer.addr + 24) = 0x25e5e000;
  CodeRef{G<uint>(0x06006068)}(0x20, layer.addr);
  layer[5] = 1;
  G<ushort>(layer.addr + 10) = 4;
  G<uint>(layer.addr + 12) = 0x25e50000;
  G<uint>(layer.addr + 16) = 0x25e52000;
  G<uint>(layer.addr + 20) = 0x25e54000;
  G<uint>(layer.addr + 24) = 0x25e56000;
  CodeRef{G<uint>(0x06006068)}(0x10, layer.addr);
}

// 0x16074c08: set the table pointer at 0x0607aba8, then draw 0x500 x 0x100 of the picture row chosen by the byte at
// 0x0607abb5 (plus one for 11) and call the hooks at 0x06006024 and 0x0600607c(2)
void f_16074c08()
{
  G<uint>(0x0607aba8) = 0x0607670c;
  CodeRef{G<uint>(0x060060f8)}(0x06076804);
  int row = int(G<char>(0x060767f8 + uint(int(G<char>(0x0607abb5)))));
  if (G<char>(0x0607abb5) == '\v') {
    row = row + 1;
  }
  CodeRef{G<uint>(0x06006038)}(0x500, 0x100, 0x060a0000 + uint(row) * 0x200);
  CodeRef{G<uint>(0x06006024)}();
  CodeRef{G<uint>(0x0600607c)}(2);
}

// 0x16074cb4: halve each 5-bit channel of 64 colours at 0x25f00d00 (15-bit) into 0x25f00d80
void f_16074cb4()
{
  for (int i = 0; i < 0x40; i++) {
    const uint colour = G<ushort>(0x25f00d00 + uint(i) * 2);
    const uint red = (colour & 0x1f) >> 1;
    const uint green = (((colour & 0x3e0) >> 5) >> 1) << 5;
    const uint blue = ((uint(f_1606e8d2(int(colour & 0x7c00))) & 0xffff) >> 1) << 10;
    G<ushort>(0x25f00d80 + uint(i) * 2) = ushort(red | green | blue);
  }
}

// 0x16074d0c: draw the results page for the kind at 0x0607abb4: its title, the course and car lines, then either the
// five best laps and the record times (kind 1) or the result table (0x160750d8, the rows by 0x160752d0, numbered by
// equal times), and the closing prompt; returns what the last draw call left in r0
undefined4 f_16074d0c()
{
  SatStack frame;
  Ptr<int> when = frame.alloc<int>(4);
  f_16075bea(0, 0, 0x2c, 0);
  const char kind = G<char>(0x0607abb4);
  int title;
  if (kind == '\0') {
    title = 0x12;
  }
  else if (kind == '\x01') {
    title = 0x14;
  }
  else if (kind == '\x02') {
    title = 0x13;
  }
  else if (kind == '\x03') {
    title = 0x15;
  }
  else if (kind == '\x04') {
    title = 0x16;
  }
  else {
    title = 0x17;
  }
  f_16075b0a(3, 2, title, 0);
  f_16075b0a(0x38, 9, 0x19, 0);
  f_16075b7a(5, 8, G<char>(0x060767f8 + G<char>(0x0607abb5)) + 0x2d, 0);
  f_16075b0a(4, 0x11, G<char>(0x06076694 + G<char>(0x0607abb5)) + 0xb, 0);
  f_16075b0a(0x20, 0x11, G<int>(0x06006224) + 0x1f, 0);
  if (G<char>(0x0607abb4) == '\x01') {
    f_16075b0a(0x32, 0x10, G<char>(0x06004e60), 0);
    f_16075b0a(4, 0x16, 0x1d, 0);
    f_16075b0a(0x1c, 0x1e, 0x1b, 0);
    f_16075b0a(0x3c, 0x1a, 0x1e, 0);
    f_16075b0a(0x3a, 0x24, 0x1c, 0);
    for (int lap = 0; lap < 5; lap++) {
      const int row = lap * 4 + 0x1b;
      if (lap < G<int>(0x06006430)) {
        const int colour = (lap == G<int>(0x06006bf4)) ? 0x3a : 0x22;
        f_160758fa(4, row, G<uint>(0x06006438 + uint(lap) * 4), colour);
      }
      else {
        f_16075434(4, row);
      }
    }
    if (G<int>(0x06006688) == 0) {
      f_16075434(0x1c, 0x23);
    }
    else {
      const int colour = (G<int>(0x06006bf0) == 1) ? 0x3a : 0x22;
      const uint time = uint(CodeRef{G<uint>(0x060d01e4)}(G<int>(0x06006688)));
      f_160758fa(0x1c, 0x23, time, colour);
    }
    f_160754d2(when, when + 1, as<Ptr<undefined4>>(when + 2), as<Ptr<undefined4>>(when + 3));
    const int a = when[0];
    const int b = when[1];
    const int c = when[2];
    const int d = when[3];
    int colour = (G<int>(0x06006bf4) < 0) ? 0x22 : 0x3a;
    uint record = 0x06002478 + uint(int(short(a * 0xf0))) + uint((b * 0x30) & 0xff) + uint(int(int8_t(c * 0x18))) +
                  uint(int(int8_t(d * 0xc)));
    uint time = uint(CodeRef{G<uint>(0x060d01e4)}(G<uint>(record)));
    f_160758fa(0x3b, 0x1f, time, colour);
    colour = (G<int>(0x06006bf0) == 1) ? 0x3a : 0x22;
    record = 0x060034b8 + uint(int(short(a * 0x4b0))) + uint(int(short(b * 0xf0))) + uint((c * 0x78) & 0xff) +
             uint(int(int8_t(d * 0x3c)));
    time = uint(CodeRef{G<uint>(0x060d01e4)}(G<uint>(record)));
    f_160758fa(0x3b, 0x29, time, colour);
  }
  else {
    f_160750d8();
    if (G<char>(0x0607abb4) == '\0') {
      if (G<char>(0x06004e5b) == '\0' && G<char>(0x06004e3c) == '\0' && G<uchar>(0x06004e37) == 1 &&
          G<int>(0x06006938) == 0) {
        f_16075810(0x32, 0x10, 0x2b, P<char>(0x06007f80), 4);
      }
    }
    else if (G<char>(0x0607abb4) == '\x05') {
      if (G<int>(0x06006938) == 0) {
        f_16075810(0x32, 0x10, 0x2b, P<char>(0x06007f80), 4);
      }
      G<char>(0x0607abb6) = char(f_16075162());
    }
    else if (G<char>(0x0607abb4) == '\x01') {
      int course = G<int>(0x0600622c);
      if (course == 6) {
        course = 3;
      }
      f_16075b0a(0x32, 0x10, course, 0);
    }
    f_16075b0a(3, 0x15, 5, 0);
    f_16075b0a(0xc, 0x15, 6, 0);
    f_16075b0a(0x22, 0x15, 7, 0);
    f_16075b0a(0x3a, 0x15, 8, 0);
    f_16075b0a(0x46, 0x15, 9, 0);
    G<int>(0x0607abd8) = int(CodeRef{G<uint>(0x060d01e4)}(0x7fff0000));
    int place = 0;
    for (int row = 0; row < G<char>(0x0607abae); row++) {
      if (G<int>(0x06006898 + uint(row) * 4) != G<int>(0x0607abd8)) {
        place = place + 1;
      }
      f_160752d0(row, place);
      G<int>(0x0607abd8) = G<int>(0x06006898 + uint(row) * 4);
    }
  }
  if (G<int>(0x0607abdc) == 1) {
    const int x = (G<char>(0x0607abb6) == '\x01') ? 0x3a : 0x20;
    return f_16075b0a(x, 0x32, 0x1a, 0);
  }
  return undefined4(f_16075810(0x18, 0x32, 0x2b, P<char>(0x06076810), 4));
}

}  // namespace spe::game
