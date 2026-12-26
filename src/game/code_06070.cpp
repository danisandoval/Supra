// Ported from TITLEUSA.BIN (the front end, overlay at 0x06063000, loaded by 1.BIN's 0x06021BEC): functions at
// 0x06070000-0x06070FFF, in address order.
#include "game/extras.h"
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06070026: encode the record param_1 (with the nibble param_2) into the 16-character code at 0x06007F80: pack
// its fields as bit groups (0x0606FBB0/0x0606FC04) with a 3-bit checksum, invert the 10 bytes and add the key bytes
// read down from 0x06000C10, reorder them by the ascending key bytes at 0x06000C16, spread them into 16 5-bit
// characters and map each through the table at 0x0606349B. A null param_1 clears the 16 bytes. (r0 at the rts is
// left over: no result.)
void f_06070026(Ptr<int> param_1, char param_2)
{
  const uint kCode = 0x06007f80;
  if (to_u32(param_1) == 0) {
    f_060642b8(P<undefined1>(kCode), 0, 0x10);
    return;
  }
  const uint record = to_u32(param_1);
  f_060642b8(P<undefined1>(kCode), 0, 10);
  int sum = G<int>(record);
  G<int>(kCode) = sum << 4;
  G<int>(0x06076624) = 7;
  Ptr<byte> bits = P<byte>(kCode + 3);
  for (int i = 0; i < 7; i++) {
    const char c = G<char>(record + 4 + i);
    const uint letter = (c == '.' ? 0x1fu : (uint)((int)c + 0xbf)) & 0x1f;
    bits = f_0606fbb0(letter, 5, bits);
    sum += (int)letter;
  }
  f_0606fc04(5, 6);
  const int field_c = G<char>(record + 0xc) & 0x3f;
  bits = f_0606fbb0((uint)field_c, 6, bits);
  sum += field_c;
  f_0606fc04(6, 1);
  const int field_e = G<char>(record + 0xe) & 1;
  bits = f_0606fbb0((uint)field_e, 1, bits);
  sum += field_e;
  f_0606fc04(1, 3);
  const int field_f = G<char>(0x060634bc + G<byte>(record + 0xf)) & 7;
  bits = f_0606fbb0((uint)field_f, 3, bits);
  sum += field_f;
  f_0606fc04(3, 4);
  const int nibble = param_2 & 0xf;
  bits = f_0606fbb0((uint)nibble, 4, bits);
  sum += nibble;
  f_0606fc04(4, 3);
  f_0606fbb0((uint)(sum & 7), 3, bits);

  for (uint a = kCode; a < kCode + 10; a++) {
    G<byte>(a) = (byte)(G<byte>(a) ^ 0xff);
  }
  uint key = 0x06000c10;
  for (uint a = kCode; a < kCode + 10; a++, key--) {
    G<byte>(a) = (byte)(G<byte>(a) + G<byte>(key) + 0x20);
  }

  SatStack frame;
  Ptr<byte> keys = frame.alloc<byte>(12);
  f_06064274(as<Ptr<undefined1>>(keys), P<undefined1>(0x06000c16), 10);
  byte order[10];
  for (int n = 0; n < 10; n++) {
    int lowest_index = 0;
    byte lowest = 0xff;
    for (int i = 0; i < 10; i++) {
      const byte k = keys[i];
      if (k < lowest) {
        lowest = k;
        lowest_index = i;
      }
    }
    order[n] = (byte)lowest_index;
    keys[lowest_index] = (byte)0xff;
  }
  byte packed[11];
  for (int i = 0; i < 10; i++) {
    packed[i] = G<byte>(kCode + order[i]);
  }
  packed[10] = 0;

  f_060642b8(P<undefined1>(kCode), 0, 0x10);
  int bit = 3;
  int out = 0;
  int in = 0;
  do {
    if (bit >= 3) {
      G<byte>(kCode + out) = (byte)(G<byte>(kCode + out) | (f_06063f70(packed[in], (uint)bit) & 0x1f));
      out++;
    }
    const uint high = f_06063eb0(packed[in], (uint)(8 - bit));
    G<byte>(kCode + out) = (byte)(G<byte>(kCode + out) | ((high & 0xff) >> 3));
    if (bit >= 5) {
      out++;
    } else {
      in++;
    }
    bit = f_06063c38(8, bit + 3);
  } while (out < 16);
  for (uint a = kCode; a < kCode + 16; a++) {
    G<byte>(a) = G<byte>(0x0606349b + G<byte>(a));
  }
}

// 0x0607029a: 0 when the string param_3 is longer than 64; else copy it to 0x06007F40 and the string at 0x06063478
// to 0x06007F00 (64 each), encode param_1/param_2 into 0x06007F80 (0x06070026; cleared for a null param_1), run
// 0x0606FAFA and the service +0x1C0 (0x0607506C, 0x06018000, 16), and return 1.
undefined4 f_0607029a(int param_1, char param_2, undefined4 param_3)
{
  if (0x40 < (uint)f_06064650(as<Ptr<char>>(param_3))) {
    return 0;
  }
  f_06064660(P<char>(0x06007f40), as<Ptr<char>>(param_3), 0x40);
  f_06064660(P<char>(0x06007f00), P<char>(0x06063478), 0x40);
  if (param_1 == 0) {
    f_060642b8(P<undefined1>(0x06007f80), 0, 0x10);
  } else {
    f_06070026(as<Ptr<int>>(param_1), param_2);
  }
  f_0606fafa();
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c0)}(0x0607506c, 0x06018000, 0x10);
  return 1;
}

// 0x06070348: run the three set-up steps of the title scene in turn.
void f_06070348()
{
  f_06072816();
  f_06071fd8();
  f_06072144();
}

// 0x0607035c: the 16-byte record before the one numbered by the short at +0x2c of param_1 in the table at
// *param_1; with the number 0, the fixed record at 0x06063560.
Ptr<undefined> f_0607035c(Ptr<int> param_1)
{
  int index = *(Ptr<short>)((uint)param_1 + 0x2c);
  if (index == 0) {
    return P<undefined1>(0x06063560);
  }
  return (Ptr<undefined>)((uint)((index - 1) * 0x10 + (int)*param_1));
}

// 0x0607037c: count the first four 16-byte records of the table at *param_1 whose first byte is not -1.
int f_0607037c(Ptr<int> param_1)
{
  int count = 0;
  int offset = 0;
  for (int i = 0; i < 4; i++) {
    if (*(Ptr<char>)((uint)(offset + (int)*param_1)) != -1) {
      count++;
    }
    offset += 0x10;
  }
  return count;
}

// 0x0607039c: copy 14 bytes from param_2 to param_1.
void f_0607039c(Ptr<undefined1> param_1, Ptr<undefined1> param_2)
{
  for (int i = 0; i < 14; i++) {
    param_1[i] = param_2[i];
  }
}

// 0x060703d6: read the clock (service +0x1D4 returns its record) into the 6 bytes at param_1 + 0xC: bytes 6, 5, the
// low nibble of byte 4 (10 or more becomes (n - 10) | 0x10), 3, 2 and 1; then copy the 14-byte record chosen by
// 0x0607035c to param_1 + 4 and tail-call 0x060672E0.
void f_060703d6(int param_1)
{
  const uint clock = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1d4)}();
  const uint nibble_src = clock + 4;
  G<byte>(param_1 + 0xc) = G<byte>(clock + 6);
  G<byte>(param_1 + 0xd) = G<byte>(clock + 5);
  byte value;
  if ((G<byte>(nibble_src) & 0xf) < 10) {
    value = G<byte>(nibble_src) & 0xf;
  } else {
    value = ((G<byte>(nibble_src) & 0xf) - 10) | 0x10;
  }
  G<byte>(param_1 + 0xe) = value;
  G<byte>(param_1 + 0xf) = G<byte>(clock + 3);
  G<byte>(param_1 + 0x10) = G<byte>(clock + 2);
  G<byte>(param_1 + 0x11) = G<byte>(clock + 1);
  f_0607039c(f_0607035c(as<Ptr<int>>(param_1)), as<Ptr<undefined1>>(param_1 + 4));
  f_060672e0();
}

// 0x0607043c: set slots 1-4 to 11 where the 16-byte record of the table at *param_1 is empty (first byte -1), else
// 10; slot 0 to 11 when all four are used, else 10; then slot 0 of the second set (0x06071E50) to 6.
void f_0607043c(Ptr<int> param_1)
{
  int used = 0;
  for (int slot = 1; slot < 5; slot++) {
    int state;
    if (G<char>((uint)((slot - 1) * 0x10 + *param_1)) == -1) {
      state = 0xb;
    } else {
      used++;
      state = 10;
    }
    f_06071df4(slot, state);
  }
  f_06071df4(0, used < 4 ? 10 : 0xb);
  f_06071e50(0, 6);
}

// 0x060704be: for a slot number above 4 set slot 0 to 6 when param_2 is 10, else 5; otherwise pass both on to
// 0x06071DF4.
void f_060704be(int param_1, short param_2)
{
  if (4 < param_1) {
    f_06071e50(0, param_2 == 10 ? 6 : 5);
    return;
  }
  f_06071df4(param_1, param_2);
}

// 0x060704ee: switch the selection (short at +0x2c of param_1) to param_2, calling 0x060704BE for the old one with
// param_3 and for the new one with 12.
void f_060704ee(int param_1, undefined2 param_2, short param_3)
{
  f_060704be((int)*(Ptr<short>)(param_1 + 0x2c), (int)param_3);
  *(Ptr<undefined2>)(param_1 + 0x2c) = param_2;
  f_060704be((int)*(Ptr<short>)(param_1 + 0x2c), 0xc);
}

// 0x06070518: set up the two tables at 0x060635D8 and 0x060635DC for the signed byte at param_1.
void f_06070518(Ptr<char> param_1)
{
  f_06071f40((int)*param_1, P<short>(0x060635d8), 1);
  f_06072050((int)*param_1, P<short>(0x060635dc));
}

// 0x06070536: set up the two tables at 0x060635E0 and 0x060635E4 for slots 0 and 1, the values chosen by the byte
// at +1 of param_1.
void f_06070536(int param_1)
{
  undefined4 value0;
  undefined4 value1;

  if (*(Ptr<char>)(param_1 + 1) == '\0') {
    value1 = 4;
    value0 = 1;
  } else {
    value1 = 2;
    value0 = 3;
  }
  f_06071ec2(0, value0, P<short>(0x060635e0));
  f_06071ec2(1, value1, P<short>(0x060635e4));
}

// 0x06070560: with param_3 = 0 first run 0x06072408 (param_1, 9) and 0x0607247A, then draw the list 0x06072606 at
// param_2 + 5 (a tail call; r6 = 1).
void f_06070560(undefined4 param_1, int param_2, int param_3)
{
  if (param_3 == 0) {
    f_06072408((int)param_1, 9);
    f_0607247a((int)param_1);
  }
  f_06072606((int)param_1, param_2 + 5);
}

// 0x0607058e: with param_2 = 0 set slots 1 and (the short at +0x2c of param_1) + 1 to param_3 and use pair 0, else
// the pair numbered by the word at +0x34; then slots 6 and 7 get the two shorts of that pair in the table at
// 0x060635E8.
void f_0607058e(int param_1, int param_2, undefined2 param_3)
{
  const int state = (ushort)param_3;
  int pair;
  if (param_2 == 0) {
    f_06071e50(1, state);
    f_06071e50(G<short>(param_1 + 0x2c) + 1, state);
    pair = 0;
  } else {
    pair = G<int>(param_1 + 0x34);
  }
  const uint entry = 0x060635e8 + (uint)(pair * 4);
  f_06071e50(6, G<ushort>(entry));
  f_06071e50(7, G<ushort>(entry + 2));
}

// 0x060705ea: draw the page of the record param_1: the record to show is param_1 + 4 (param_2 = 0) or the one
// chosen by 0x0607035c; then the tables, the list and slot 7 are set up.
void f_060705ea(int param_1, int param_2)
{
  int record;
  if (param_2 == 0) {
    record = param_1 + 4;
  } else {
    record = (int)to_u32(f_0607035c(as<Ptr<int>>(param_1)));
  }
  f_06071d6c();
  f_0607043c(as<Ptr<int>>(param_1));
  f_06070518(as<Ptr<char>>(record));
  f_06070536(record);
  f_0607230c(record);
  f_060704be((int)*(Ptr<short>)(param_1 + 0x2c), 0xc);
  f_06071da2(0, 7);
}

// 0x06070670: move the camera and light triples at 0x06063588 and 0x0606359C by fixed offsets through the
// vector routine at 0x060D0160, then run the title's three set-up hooks and hand 0x06063570 to 0x06006094.
void f_06070670()
{
  SatStack frame;
  Ptr<int> local = frame.alloc<int>(3);
  const uint kScratch = 0x060cd830;

  local[0] = 0;
  local[1] = (int)0xfffff334;
  local[2] = 0;
  G<int>(kScratch) = G<int>(0x06063588);
  G<int>(kScratch + 4) = G<int>(0x0606358c);
  G<int>(kScratch + 8) = G<int>(0x06063590);
  G<int>(kScratch) += (int)local[0];
  G<int>(kScratch + 4) += (int)local[1];
  G<int>(kScratch + 8) += (int)local[2];
  CodeRef{G<uint>(0x060d0160)}(4, 4);
  G<int>(0x06063588) = G<int>(kScratch);
  G<int>(0x0606358c) = G<int>(kScratch + 4);
  G<int>(0x06063590) = G<int>(kScratch + 8);
  G<int>(0x06063598) += 0x9999;
  G<int>(kScratch + 4) = G<int>(0x06063598);
  CodeRef{G<uint>(0x060d0160)}(4, 4);
  G<int>(0x06063598) = G<int>(kScratch + 4);
  G<uint>(0x06006778) = 1;
  CodeRef{G<uint>(0x060d00c8)}();
  CodeRef{G<uint>(0x060d00d0)}();
  local[0] = G<int>(0x060635f4);
  local[1] = G<int>(0x060635f8);
  local[2] = G<int>(0x060635fc);
  CodeRef{G<uint>(0x060d00e0)}(local);
  CodeRef{G<uint>(0x06006094)}(0x06063570);
  CodeRef{G<uint>(0x060d00cc)}();
}

// 0x0607073a: start the picture of the menu block param_1 (its byte at +4 picks it, 0x06071B8E with the record at
// 0x06063570): clear the cursor highlight (0x060727B6(-1)), play the one-time palette load (0x06071CAA), then
// clear the step counter at +0x38 and set the frame count at +0x3c to 1.
void f_0607073a(int param_1)
{
  f_060727b6(-1);
  f_06071caa();
  f_06071b8e((uint)G<char>(param_1 + 4), 0x06063570);
  G<int>(param_1 + 0x38) = 0;
  G<int>(param_1 + 0x3c) = 1;
}

// 0x06070764: one step of the record page's draw sequence (the step counter at +0x38 of param_1, the frame count at
// +0x3c incremented): steps 2 and 3 draw a picture into the map at 0x25E50000, 5 clears two areas and loads 0x100
// colours at 0x0023E600 into colour RAM 0x500, 6 draws the record's fields, 9-14 the list lines; true after step 15.
bool f_06070764(int param_1)
{
  SatStack frame;
  Ptr<short> pos = frame.alloc<short>(2);
  const uint record = (uint)param_1 + 4;

  G<int>(param_1 + 0x3c) = G<int>(param_1 + 0x3c) + 1;
  const int step = G<int>(param_1 + 0x38);
  if (step == 2) {
    f_06069680(0x2f, 0x2e, 0x25e50000, 0, 0x23, 5);
  } else if (step == 3) {
    f_06069680(0x31, 0x2a, 0x25e50000, 0, 0x1e, 5);
  } else if (step == 5) {
    f_0606989a(0x10, 0, 0, 0x58, 0x33);
    f_0606989a(0x20, 0, 0, 0x58, 0x38);
    CodeRef{G<uint>(0x06006038)}(0x500, 0x100, 0x0023e600);
  } else if (step == 6) {
    f_06072750(1);
    pos[0] = (short)0x31;
    pos[1] = (short)6;
    f_06072050(G<char>(record), pos);
    pos[1] = (short)0xf;
    f_06071f40(G<char>(record), pos, 0);
    pos[0] = (short)(pos[0] + 0x1c);
    const int selected = G<char>(param_1 + 5);
    f_06071ec2((uint)selected, selected + 1, pos);
  } else if (8 < step && step < 0xf) {
    f_06070560(step - 9, G<char>(record + (uint)(step - 7)), 0);
  }
  return 0xf < G<int>(param_1 + 0x38);
}

// 0x060708b0: clear the two words at +0x38 and +0x3c of param_1 and set slots 1, 2, 6 and 7 to -1.
void f_060708b0(int param_1)
{
  *(Ptr<undefined4>)(param_1 + 0x38) = 0;
  *(Ptr<undefined4>)(param_1 + 0x3c) = 0;
  f_06071e50(1, -1);
  f_06071e50(2, -1);
  f_06071e50(6, -1);
  f_06071e50(7, -1);
}

// 0x060708da: one step of the menu page's draw sequence (the step counter at +0x38 of param_1): steps 2-7 draw and
// fill list line 7 - step, 9 clears two areas and loads 0x100 colours at 0x0023E400 into colour RAM 0x500, 10 sets
// up the record tables, 11 draws the title picture, 12 the slots and the selection; the frame count at +0x3c is
// incremented; true after step 13.
bool f_060708da(int param_1)
{
  const int record = param_1 + 4;
  const int step = G<int>(param_1 + 0x38);
  if (step < 2 || 7 < step) {
    if (step == 9) {
      f_06072750(0);
      f_0606989a(0x10, 0, 0, 0x58, 0x33);
      f_0606989a(0x20, 0, 0, 0x58, 0x38);
      CodeRef{G<uint>(0x06006038)}(0x500, 0x100, 0x0023e400);
    } else if (step == 10) {
      f_06070518(as<Ptr<char>>(record));
      f_06070536(record);
    } else if (step == 0xb) {
      f_06071d6c();
      f_06071da2(0, 7);
    } else if (step == 0xc) {
      f_0607043c(as<Ptr<int>>(param_1));
      f_060704be(G<short>(param_1 + 0x2c), 0xc);
      f_0607230c(record);
      f_06071e50(0, 6);
    }
  } else {
    f_06072408(7 - G<int>(param_1 + 0x38), -1);
    f_06072520(7 - G<int>(param_1 + 0x38));
  }
  G<int>(param_1 + 0x3c) = G<int>(param_1 + 0x3c) + 1;
  return 0xd < G<int>(param_1 + 0x38);
}

// 0x060709e0: how many of the first 4 slots (16 bytes apart, the table pointed to by the word at +0 of param_1)
// are in use up to the param_2'th entry: the byte at 0x06063600 + the row picked by param_1's byte at +0x2f
// (times 6) + param_2 is the wanted count; 0 and 5 are returned as they are, else the number of slots scanned until
// that many in-use ones (first byte not -1) were found.
uint f_060709e0(Ptr<int> param_1, int param_2)
{
  uint remaining = G<byte>(0x06063600 + param_2 + (char)(G<char>(to_u32(param_1) + 0x2f) * 6));
  if (remaining == 0 || remaining == 5) {
    return remaining;
  }
  uint scanned = 0;
  while ((int)scanned < 4 && (int)remaining > 0) {
    const int offset = (int)scanned * 0x10;
    scanned++;
    if (G<char>(*param_1 + offset) != -1) {
      remaining--;
    }
  }
  return scanned;
}

// 0x06070a50: the number (1 to 4) of the first free slot (first byte -1) of the table pointed to by the word at +0
// of param_1, slots 16 bytes apart; -1 when none.
int f_06070a50(Ptr<int> param_1)
{
  int offset = 0;
  for (int slot = 1; slot < 5; slot++, offset += 0x10) {
    if (G<char>(*param_1 + offset) == -1) {
      return slot;
    }
  }
  return -1;
}

// 0x06070a70: set the flag at +0x16 of param_1 when the short at +0x2e is 4 or more; store the signed byte param_2
// at +0x18.
void f_06070a70(int param_1, char param_2)
{
  *(Ptr<ushort>)(param_1 + 0x16) = (ushort)(3 < *(Ptr<short>)(param_1 + 0x2e));
  *(Ptr<short>)(param_1 + 0x18) = (short)param_2;
}

// 0x06070a88: the number of the current entry (the short at +0x2c of param_1) less the number of the entries before
// it (up to four of the 16-byte records at *param_1) whose first byte is -1; entries 0 and 5 count as they are.
int f_06070a88(Ptr<int> param_1)
{
  const uint base = to_u32(param_1);
  const int current = G<short>(base + 0x2c);
  if (current != 0 && current != 5) {
    int skipped = 0;
    for (int i = 0; i < 4 && i < current - 1; i++) {
      if (G<char>(G<uint>(base) + i * 0x10) == -1) {
        skipped++;
      }
    }
    return current - skipped;
  }
  return current;
}

// 0x06070ace: when 0x060708DA finishes param_1's page: cursor record at +0x14 reset with the current entry's
// number (0x06070A88) at +0x1a, its limits from the byte at +0x2f + 1 (0x06070A70), the selection redrawn, the pulse
// at 0x060716C6 reset, and the phase at +0x30 stepped.
void f_06070ace(int param_1)
{
  if (f_060708da(param_1) == 1) {
    G<short>(param_1 + 0x14) = 0;
    G<short>(param_1 + 0x1a) = (short)f_06070a88(as<Ptr<int>>(param_1));
    G<byte>(param_1 + 0x1c) = 0;
    f_06070a70(param_1, (char)(G<char>(param_1 + 0x2f) + 1));
    f_060704be(G<short>(param_1 + 0x2c), 0xc);
    f_060716c6(0);
    G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) + 1);
  }
}

// 0x06070b16: run the slot-menu block param_1 (slot count from 0x060709E0 for the cursor at +0x1a, compared with the
// short at +0x2c): when it changed, play 0x79, update the selection through 0x060704EE and, unless the count is 5,
// redraw the line text (0x0607035C); when unchanged, accept (byte at +0x1c is 1: play 100, add a slot at count 0
// through the first free one of 0x06070A50 while fewer than 4 are used, or step on to the text at count 1-4; at count
// 5 play 0x62 and reset the phase and step counter) or cancel (2: play 0x62, reset). Ends with 0x060716C6(1) when
// the phase at +0x30 is unchanged, else 2.
void f_06070b16(int param_1)
{
  const short phase = G<short>(param_1 + 0x30);
  const int count = (int)f_060709e0(as<Ptr<int>>(param_1), G<short>(param_1 + 0x1a));
  if (G<short>(param_1 + 0x2c) == count) {
    if (G<byte>(param_1 + 0x1c) == 1) {
      int sound = 100;
      if (count == 0) {
        if (G<short>(param_1 + 0x2e) < 4) {
          G<short>(param_1 + 0x2e) = G<short>(param_1 + 0x2e) + 1;
          G<short>(param_1 + 0x30) = G<short>(param_1 + 0x30) + 1;
          f_0607039c(P<undefined1>(param_1 + 4), P<undefined1>(0x06063560));
          f_060704ee(param_1, (undefined2)f_06070a50(as<Ptr<int>>(param_1)), 10);
        }
      } else if (count == 5) {
        sound = 0x62;
        G<short>(param_1 + 0x30) = 0;
        G<int>(param_1 + 0x38) = 0;
      } else {
        G<short>(param_1 + 0x30) = G<short>(param_1 + 0x30) + 1;
        const Ptr<undefined> text = f_0607035c(as<Ptr<int>>(param_1));
        f_0607039c(P<undefined1>(param_1 + 4), as<Ptr<undefined1>>(text));
      }
      CodeRef{G<uint>(0x06006078)}(sound);
    } else if (G<byte>(param_1 + 0x1c) == 2) {
      CodeRef{G<uint>(0x06006078)}(0x62);
      G<short>(param_1 + 0x30) = 0;
      G<int>(param_1 + 0x38) = 0;
    }
  } else {
    CodeRef{G<uint>(0x06006078)}(0x79);
    f_060704ee(param_1, (undefined2)count, 10);
    if (count != 5) {
      const Ptr<undefined> text = f_0607035c(as<Ptr<int>>(param_1));
      f_06070518(as<Ptr<char>>(text));
      f_06070536((int)to_u32(text));
      f_0607230c((int)to_u32(text));
    }
  }
  f_060716c6(phase == G<short>(param_1 + 0x30) ? 1 : 2);
}

// 0x06070c2c: lay out the choice tables at 0x0606361E and 0x06063626 for the two counters at 0x06004E16/0x06004E17
// (each counted when above 2) and return the number of rows (3 to 6).
undefined4 f_06070c2c()
{
  undefined4 rows = 3;
  const int e17 = extras::unlock_saturn();
  int over = 2 < extras::unlock_arcade() ? 1 : 0;
  if (2 < e17) {
    over++;
  }
  if (over == 2 && 1 < e17) {
    G<byte>(0x0606362f) = 4;
    G<byte>(0x06063630) = 5;
    G<byte>(0x06063631) = 6;
    G<byte>(0x06063622) = 9;
    G<byte>(0x06063623) = 10;
    G<byte>(0x06063624) = 0xb;
    G<byte>(0x06063625) = 0xc;
    rows = 6;
  } else if (over == 2) {
    G<byte>(0x0606362f) = 4;
    G<byte>(0x06063630) = 5;
    G<byte>(0x06063622) = 9;
    G<byte>(0x06063623) = 10;
    G<byte>(0x06063624) = 0xc;
    rows = 5;
  } else if (e17 < 2) {
    G<byte>(0x06063622) = 0xc;
  } else {
    G<byte>(0x06063631) = 4;
    G<byte>(0x06063622) = 0xb;
    G<byte>(0x06063623) = 0xc;
    rows = 4;
  }
  return rows;
}

// 0x06070ce4: open the character grid of param_1: lay out the tables (0x06070C2C, its row count at +0x18), the
// cursor records at +0x14 and +0x20 placed at the signed byte at +4 (through the tables at 0x06063626 and
// 0x06063632), the pulse 0x06071AD0 reset, 0x060726FE(1), and the phase at +0x30 stepped.
void f_06070ce4(int param_1)
{
  const undefined4 rows = f_06070c2c();
  const int current = G<char>(param_1 + 4);
  G<short>(param_1 + 0x14) = 3;
  G<ushort>(param_1 + 0x1a) = G<byte>(0x06063626 + (uint)current);
  G<byte>(param_1 + 0x1c) = 0;
  G<short>(param_1 + 0x16) = 0;
  G<short>(param_1 + 0x18) = (short)rows;
  G<short>(param_1 + 0x20) = 2;
  G<ushort>(param_1 + 0x26) = G<byte>(0x06063632 + (uint)current);
  G<byte>(param_1 + 0x28) = 0;
  G<short>(param_1 + 0x22) = 0;
  G<short>(param_1 + 0x24) = 1;
  f_06071ad0(0);
  f_060726fe(1);
  G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) + 1);
}

// 0x06070d64: run the character grid of param_1: the cell under the cursors (the table at 0x0606361E at +0x1a, plus
// the column at +0x26 below 6) is stored at +4 and drawn when it moved (sound 0x79); decide (1) on cell 12 restores
// the record from 0x06063560 and clears it, on another cell ends with step 15; cancel (2) goes back three phases.
// The pulse 0x06071AD0 runs (2 and 0x060726FE(0) when the phase changed).
void f_06070d64(int param_1)
{
  const uint record = (uint)param_1 + 4;
  const short phase = G<short>(param_1 + 0x30);
  int cell = G<byte>(0x0606361e + (uint)(int)G<short>(param_1 + 0x1a));
  if (cell < 6) {
    cell += G<short>(param_1 + 0x26);
  }
  if (G<char>(record) == cell) {
    if (G<byte>(param_1 + 0x1c) == 1) {
      CodeRef{G<uint>(0x06006078)}(100);
      if (G<char>(record) == 0xc) {
        const uint entry = to_u32(f_0607035c(as<Ptr<int>>(param_1)));
        f_0607039c(P<undefined1>(entry), P<undefined1>(0x06063560));
        G<byte>(entry) = 0xff;
        f_06070518(P<char>(0x06063560));
        f_060704ee(param_1, 0, 0xb);
        G<short>(param_1 + 0x2e) = (short)(G<short>(param_1 + 0x2e) - 1);
        G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) - 3);
      } else {
        G<int>(param_1 + 0x38) = 0xf;
        G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) + 1);
      }
    } else if (G<byte>(param_1 + 0x1c) == 2) {
      CodeRef{G<uint>(0x06006078)}(0x62);
      if (G<char>(param_1 + 0xc) == 0) {
        f_060704ee(param_1, 0, 0xb);
        f_06070518(P<char>(0x06063560));
        G<short>(param_1 + 0x2e) = (short)(G<short>(param_1 + 0x2e) - 1);
      } else {
        f_06070518(as<Ptr<char>>(f_0607035c(as<Ptr<int>>(param_1))));
      }
      G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) - 3);
    }
  } else {
    G<char>(record) = (char)cell;
    f_06070518(P<char>(record));
    CodeRef{G<uint>(0x06006078)}(0x79);
  }
  if (phase != G<short>(param_1 + 0x30)) {
    f_06071ad0(2);
    f_060726fe(0);
    return;
  }
  f_06071ad0(1);
}

// 0x06070e6e: when 0x060708DA accepts param_1: the short at +0x14 = 1, +0x1a = the signed byte at +5, the byte at
// +0x1c and the short at +0x16 cleared, +0x18 = 1, the short at +0x30 incremented, and 0x060717AC(0) as a tail call.
void f_06070e6e(int param_1)
{
  if (f_060708da(param_1) == 1) {
    G<short>(param_1 + 0x14) = 1;
    G<short>(param_1 + 0x1a) = G<char>(param_1 + 5);
    G<byte>(param_1 + 0x1c) = 0;
    G<short>(param_1 + 0x16) = 0;
    G<short>(param_1 + 0x18) = 1;
    G<short>(param_1 + 0x30) = G<short>(param_1 + 0x30) + 1;
    f_060717ac(0);
  }
}

// 0x06070eaa: run the confirm block param_1: when the byte at +5 equals the short at +0x1a, accept (byte at +0x1c is
// 1: play 100 and the routine at +0x1c4 of the table at 0x06002000 with 30, set +0x32 to 2, step the phase at +0x30,
// 0x06071E50(0, -1) and 0x0607073A) or cancel (2: play 0x62 and step the phase back by 3); otherwise play 0x79, copy
// the byte at +0x1b to +5 and update through 0x06070536. Ends with 0x060717AC(1) when the phase is unchanged, else 2.
void f_06070eaa(int param_1)
{
  const short phase = G<short>(param_1 + 0x30);
  if (G<char>(param_1 + 5) == G<short>(param_1 + 0x1a)) {
    if (G<byte>(param_1 + 0x1c) == 1) {
      CodeRef{G<uint>(0x06006078)}(100);
      CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(0x1e);
      G<short>(param_1 + 0x32) = 2;
      G<short>(param_1 + 0x30) = G<short>(param_1 + 0x30) + 1;
      f_06071e50(0, -1);
      f_0607073a(param_1);
    } else if (G<byte>(param_1 + 0x1c) == 2) {
      CodeRef{G<uint>(0x06006078)}(0x62);
      G<short>(param_1 + 0x30) = G<short>(param_1 + 0x30) - 3;
    }
  } else {
    CodeRef{G<uint>(0x06006078)}(0x79);
    G<byte>(param_1 + 5) = G<byte>(param_1 + 0x1b);
    f_06070536(param_1 + 4);
  }
  f_060717ac(phase == G<short>(param_1 + 0x30) ? 1 : 2);
}

// 0x06070f72: when 0x06070764 finishes param_1's record page: the cursor records at +0x14 and +0x20 set for the
// field numbered by the short at +0x32 (the second at that field's signed byte of the record at +4, range -5..5),
// the phase at +0x30 stepped, state (0, 6) through 0x0607058E, then 0x060727B6(field - 2) and 0x060718DA(0).
void f_06070f72(int param_1)
{
  if (f_06070764(param_1) == 1) {
    G<short>(param_1 + 0x14) = 0;
    G<short>(param_1 + 0x1a) = G<short>(param_1 + 0x32);
    G<byte>(param_1 + 0x1c) = 0;
    G<short>(param_1 + 0x16) = 2;
    G<short>(param_1 + 0x18) = 8;
    G<short>(param_1 + 0x20) = 1;
    G<short>(param_1 + 0x26) = G<char>((uint)param_1 + 4 + (uint)(int)G<short>(param_1 + 0x32));
    G<byte>(param_1 + 0x28) = 0;
    G<short>(param_1 + 0x22) = -5;
    G<short>(param_1 + 0x24) = 5;
    G<short>(param_1 + 0x30) = (short)(G<short>(param_1 + 0x30) + 1);
    f_0607058e(param_1, 0, 6);
    f_060727b6(G<short>(param_1 + 0x32) - 2);
    f_060718da(0);
  }
}

// 0x06070fe6: store the short at param_3 + 6 at +0x32 of param_1, then the signed byte param_2[that index] at
// param_4 + 6.
void f_06070fe6(int param_1, int param_2, int param_3, int param_4)
{
  *(Ptr<undefined2>)(param_1 + 0x32) = *(Ptr<undefined2>)(param_3 + 6);
  *(Ptr<short>)(param_4 + 6) = (short)*(Ptr<char>)(param_2 + *(Ptr<short>)(param_1 + 0x32));
}

}  // namespace spe::game
