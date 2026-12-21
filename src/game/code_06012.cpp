// Ported from the decompiled main program (docs/porting.md): functions at 0x06012000-0x06012FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0601200e: pick how much to request (limited by the space left and, with several blocks, by the free blocks), and
// start the transfer through the table when none is running
void f_0601200e(int param_1)
{
  int iVar1;
  int iVar2;

  iVar2 = *(Ptr<int>)(param_1 + 0x80);
  iVar1 = *(Ptr<int>)(param_1 + 0x84) - *(Ptr<int>)(param_1 + 0x88);
  if (iVar1 < iVar2) {
    iVar2 = iVar1;
  }
  if (1 < *(Ptr<int>)(param_1 + 0x98)) {
    if (*(Ptr<int>)(param_1 + 0x78) != 0) {
      iVar2 = f_060093d4(*(Ptr<int>)(param_1 + 0x98),
                         *(Ptr<int>)(*(Ptr<int>)(param_1 + 0x78) + 8) - *(Ptr<int>)(param_1 + 0x8c));
    }
    iVar1 = f_060093d4(*(Ptr<int>)(param_1 + 0x98), f_0601244c(param_1 + 0x6c));
    if (iVar1 <= iVar2) {
      iVar2 = iVar1;
    }
  }
  if (*(Ptr<int>)(param_1 + 0x78) == 0) {
    iVar2 = int(f_06011cb0(param_1, iVar2));
    *(Ptr<int>)(param_1 + 0x78) = iVar2;
    if (iVar2 != 0) {
      *(Ptr<undefined4>)(param_1 + 0x8c) = 0;
    }
  }
  return;
}

// 0x0601208a: claim a request slot for the lesser of what is left in the current record and the free space
void f_0601208a(int param_1)
{
  int iVar1;
  int iVar3;

  if (*(Ptr<int>)(param_1 + 0x2c) < 2) {
    iVar3 = *(Ptr<int>)(*(Ptr<int>)(param_1 + 0xc) + 8) - *(Ptr<int>)(param_1 + 0x20);
    iVar1 = f_0601244c(param_1);
    if (iVar1 <= iVar3) {
      iVar3 = f_0601244c(param_1);
    }
  }
  else {
    iVar3 = *(Ptr<int>)(*(Ptr<int>)(param_1 + 0xc) + 8);
  }
  *(Ptr<undefined4>)(param_1 + 0x10) = f_06012480(Ptr<int>(param_1), iVar3).addr;
  return;
}

// 0x060120cc: a copy by CPU DMA channel param_1 (by hand): param_6 >> 2 longwords from param_4 to param_2, each
// address stepping by 4 in the direction of its step's sign (param_5 for the source, param_3 for the destination;
// 0 = fixed). On the Saturn it stops the channel (0x060143A8), sets the DMAC up (0x06014270, 0x060142B8: long units,
// auto-request), starts it (0x06014396) and purges the destination from the cache (0x0601447E); the port has no
// DMAC and copies at once (decision 0001), so the wait 0x060121C2 finds it ended. Either way the 0-3 trailing bytes
// are left for that wait: their count, the source and the destination after the words (at the steps' full size) go
// to 0x06017C04, 0x06017C08 and 0x06017C0C.
void f_060120cc(undefined4 param_1, int param_2, int param_3, int param_4, int param_5, uint param_6)
{
  (void)param_1;
  const int words = int(param_6 >> 2);
  const auto dir = [](int step) { return step > 0 ? 4 : step < 0 ? -4 : 0; };
  uint src = uint(param_4);
  uint dst = uint(param_2);
  for (int i = 0; i < words; ++i) {
    G<uint>(dst) = G<uint>(src).get();
    src += uint(dir(param_5));
    dst += uint(dir(param_3));
  }
  G<uint>(0x06017c04) = param_6 & 3;
  G<uint>(0x06017c0c) = uint(param_2) + (uint(words) * uint(param_3) << 2);
  G<uint>(0x06017c08) = uint(param_4) + (uint(words) * uint(param_5) << 2);
}

// 0x060121c2: the CPU-DMA copy's wait (by hand): while channel param_1 has not ended (0x060143D8 gives 0) returns 1;
// once it has, the trailing 0-3 bytes the word transfer left (count, destination and source kept at 0x06017C04,
// 0x06017C0C and 0x06017C08) are copied by 0x06012422 and it returns 0. The other parameters are not read.
undefined4 f_060121c2(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  if (f_060143d8(int(param_1)) == 0) {
    return 1;
  }
  f_06012422(G<int>(0x06017c04), Ptr<undefined1>(G<uint>(0x06017c0c)), Ptr<undefined4>(G<uint>(0x06017c08)));
  return 0;
}

// 0x060121f2: always returns 1
undefined4 f_060121f2()
{
  return 1;
}

// 0x060121f6: DMA copy on channel 0 (the stack argument is the byte count)
void f_060121f6(int param_1, int param_2, int param_3, int param_4, uint param_5)
{
  f_060120cc(0, param_1, param_2, param_3, param_4, param_5);
}

// 0x0601221c: tail call of 0x060121c2 with r4 = 0 (it reads nothing else)
undefined4 f_0601221c()
{
  return f_060121c2(0, 0, 0, 0);
}

// 0x06012220: always returns 1
undefined4 f_06012220()
{
  return 1;
}

// 0x06012224: DMA copy on channel 1 (the stack argument is the byte count)
void f_06012224(int param_1, int param_2, int param_3, int param_4, uint param_5)
{
  f_060120cc(1, param_1, param_2, param_3, param_4, param_5);
}

// 0x0601224a: tail call of 0x060121c2 with r4 = 1 (it reads nothing else)
undefined4 f_0601224a()
{
  return f_060121c2(1, 0, 0, 0);
}

// 0x0601224e: always returns 1
undefined4 f_0601224e()
{
  return 1;
}

// 0x06012252: copy param_5 bytes from param_3 to param_1, a word at a time with the two strides (in words), then the
// remaining bytes; does nothing when param_1 is null
void f_06012252(Ptr<undefined4> param_1, int param_2, Ptr<undefined4> param_3, int param_4, uint param_5)
{
  if (param_1.addr != 0) {
    int iVar1 = 0;
    if (param_5 >> 2 != 0) {
      do {
        iVar1 = iVar1 + 1;
        *param_1 = param_3[0];
        param_1 = param_1 + param_2;
        param_3 = param_3 + param_4;
      } while (iVar1 < int(param_5 >> 2));
    }
    f_06012422(int(param_5 & 3), Ptr<undefined1>(param_1.addr), param_3);
  }
}

// 0x06012290: always returns 0
undefined4 f_06012290()
{
  return 0;
}

// 0x060122b0: call the handler chosen by the word at +0x38 (4 returns 1 at once; 0 becomes 3 when the first word
// of the buffer at +0x10 points into the 0x200000 or 0x2000000 ranges), through the 12-byte table at 0x06014808,
// with the buffer pointer and its first word
undefined4 f_060122b0(int param_1)
{
  int iVar3 = *(Ptr<int>)(param_1 + 0x38);
  const uint buffer = G<uint>(uint(param_1) + 0x10);
  const uint first = G<uint>(buffer);
  if (iVar3 == 0) {
    const uint addr = first & 0xfffffff;
    if ((addr >= 0x200000 && addr < 0x300000) || (addr >= 0x2000000 && addr < 0x5900000)) {
      iVar3 = 3;
    }
  }
  else if (iVar3 == 4) {
    return 1;
  }
  return call(G<uint>(0x06014808 + uint(iVar3) * 12), buffer, first);
}

// The copy routines of the table at 0x0601480c take five arguments, the last on the stack; the registry carries
// r4-r7 only, so the three copy routines the table holds are called natively.
static void copy_through_table(uint routine, uint dst, uint dst_step, uint src, uint src_step, uint count)
{
  switch (routine) {
    case 0x06012252:
      f_06012252(Ptr<undefined4>(dst), int(dst_step), Ptr<undefined4>(src), int(src_step), count);
      break;
    case 0x060121f6:
      f_060121f6(int(dst), int(dst_step), int(src), int(src_step), count);
      break;
    case 0x06012224:
      f_06012224(int(dst), int(dst_step), int(src), int(src_step), count);
      break;
    default:
      call(routine, dst, dst_step, src, src_step);
      break;
  }
}

// 0x06012302: move the next chunk of the transfer of object param_1 (record at +0x78 is the destination buffer,
// +0x7c the source): in the callback mode (word +0xa4 = 4) the function at +0x94 supplies the size; otherwise the
// chunk is copied through the table at 0x0601480c (type 0 becomes 3 when the source lies in the 0x200000 or
// 0x2000000 ranges). Returns 1 when done a step, 0 when it could not start
undefined4 f_06012302(int param_1)
{
  const uint dest = G<uint>(uint(param_1) + 0x78);
  const uint src = G<uint>(uint(param_1) + 0x7c);
  const int mode = *(Ptr<int>)(param_1 + 0xa4);
  if (mode == 4) {
    const int size = int(call(G<uint>(uint(param_1) + 0x94), G<uint>(uint(param_1) + 0x90), G<uint>(dest + 12)));
    if (size < 0) {
      G<int>(dest + 8) = size;
      return 0;
    }
    G<int>(dest + 12) = size;
    G<int>(src + 12) = size;
    const int total = size * *(Ptr<int>)(param_1 + 0x98);
    G<int>(dest + 8) = total;
    G<int>(src + 8) = total;
    *(Ptr<int>)(param_1 + 0x8c) = total;
    return 1;
  }
  if (*(Ptr<int>)(param_1 + 0x8c) == 0 && f_06011cce(int(dest), param_1 + 0xc) == 0) {
    return 0;
  }
  const uint chunk = G<uint>(src + 8);
  const uint first = G<uint>(src);
  int type = mode;
  if (type == 0) {
    const uint addr = first & 0xfffffff;
    if ((addr >= 0x200000 && addr < 0x300000) || (addr >= 0x2000000 && addr < 0x5900000)) {
      type = 3;
    }
  }
  const uint step = G<uint>(dest + 4);
  const uint target = step * G<uint>(uint(param_1) + 0x8c) + G<uint>(dest);
  copy_through_table(G<uint>(0x0601480c + uint(type) * 12), first, G<uint>(src + 4), target, step, chunk);
  *(Ptr<int>)(param_1 + 0x8c) = *(Ptr<int>)(param_1 + 0x8c) + int(chunk);
  return 1;
}

// 0x060123c2: state of the transfer of object param_1: mode 4 gives 1 when the word at +0xc of the buffer at +0x10 is
// negative, else 0; other modes call the third routine of the table at 0x06014808 (type 0 becomes 3 as above)
undefined4 f_060123c2(int param_1)
{
  int type = *(Ptr<int>)(param_1 + 0x38);
  if (type == 0) {
    const uint addr = G<uint>(G<uint>(uint(param_1) + 0x10)) & 0xfffffff;
    if ((addr >= 0x200000 && addr < 0x300000) || (addr >= 0x2000000 && addr < 0x5900000)) {
      type = 3;
    }
  }
  else if (type == 4) {
    return G<int>(G<uint>(uint(param_1) + 0x10) + 0xc) < 0 ? 1 : 0;
  }
  return call(G<uint>(0x06014810 + uint(type) * 12));
}

// 0x06012422: copy the first param_1 bytes (in memory order) of the word at param_3 to param_2
void f_06012422(int param_1, Ptr<undefined1> param_2, Ptr<undefined4> param_3)
{
  if (0 < param_1) {
    SatStack stack;
    Ptr<undefined4> local_4 = stack.alloc<undefined4>();
    *local_4 = *param_3;
    Ptr<undefined1> bytes = Ptr<undefined1>(local_4);
    int iVar2 = 0;
    do {
      *param_2 = bytes[iVar2];
      iVar2 = iVar2 + 1;
      param_2 = param_2 + 1;
    } while (iVar2 < param_1);
  }
  return;
}

// 0x0601244c: word at +4 times word at +0x2c, minus word at +8
int f_0601244c(int param_1)
{
  return *(Ptr<int>)(param_1 + 4) * *(Ptr<int>)(param_1 + 0x2c) - *(Ptr<int>)(param_1 + 8);
}

// 0x06012480: claim the request slot at +0x44c of the object at G(0x060179b4); returns it, or 0 if it is busy
Ptr<int> f_06012480(Ptr<int> param_1, undefined4 param_2)
{
  int iVar1 = G<int>(0x060179b4);
  Ptr<int> piVar2 = (Ptr<int>)(iVar1 + 0x44c);
  if (*(Ptr<int>)(iVar1 + 0x45c) != 0) {
    return (Ptr<int>)0x0;
  }
  *piVar2 = *param_1 + param_1[2];
  *(Ptr<undefined4>)(iVar1 + 0x450) = 1;
  *(Ptr<undefined4>)(iVar1 + 0x454) = param_2;
  *(Ptr<undefined4>)(iVar1 + 0x45c) = 1;
  return piVar2;
}

// 0x060124a8: add param_2's +8 to param_1's +8 unless param_1's +0x38 is 4; clear param_2's +0x10
void f_060124a8(int param_1, int param_2)
{
  if (*(Ptr<int>)(param_1 + 0x38) != 4) {
    *(Ptr<int>)(param_1 + 8) = *(Ptr<int>)(param_1 + 8) + *(Ptr<int>)(param_2 + 8);
  }
  *(Ptr<undefined4>)(param_2 + 0x10) = 0;
  return;
}

// 0x060124cc: set words 0, 1 and 0xb of the record, clear word 2
void f_060124cc(Ptr<undefined4> param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  *param_1 = param_2;
  param_1[1] = param_3;
  param_1[0xb] = param_4;
  param_1[2] = 0;
  return;
}

// 0x060124d8: set the words at +0x90, +0x94 and +0xa4 (to 4)
void f_060124d8(int param_1, undefined4 param_2, undefined4 param_3)
{
  *(Ptr<undefined4>)(param_1 + 0x90) = param_3;
  *(Ptr<undefined4>)(param_1 + 0x94) = param_2;
  *(Ptr<undefined4>)(param_1 + 0xa4) = 4;
  return;
}

// 0x0601265a: set the size wanted (+0x54); the size read so far (+0x58) is what the file reports, or all of it,
// which also marks the transfer complete (+0x50 = 4)
void f_0601265a(int param_1, int param_2)
{
  *(Ptr<int>)(param_1 + 0x54) = param_2;
  int iVar1 = f_06012e20(param_1, 0x7fffffff, Ptr<int>(0));
  if (iVar1 < 0) {
    iVar1 = 0;
  }
  if (iVar1 < param_2) {
    *(Ptr<int>)(param_1 + 0x58) = iVar1;
  }
  else {
    *(Ptr<int>)(param_1 + 0x58) = param_2;
    *(Ptr<undefined4>)(param_1 + 0x50) = 4;
  }
}

// 0x06012696: read fields of the 28-byte record param_1 into the outputs that are not null: words 0 and 1, bytes 14
// and 15, words 4 and 5, and in param_6 the word 4 minus word 6 (0 when flag bits 8 and 0x10 of byte 15 are both set)
void f_06012696(Ptr<undefined4> param_1, Ptr<undefined4> param_2, Ptr<undefined4> param_3, Ptr<undefined4> param_4,
                Ptr<undefined4> param_5, Ptr<int> param_6, Ptr<uint> param_7, Ptr<uint> param_8)
{
  const uint rec = param_1.addr;
  if (param_2.addr != 0) {
    *param_2 = param_1[0];
  }
  if (param_3.addr != 0) {
    *param_3 = param_1[1];
  }
  if (param_7.addr != 0) {
    *param_7 = uint(G<uchar>(rec + 0xe).get());
  }
  if (param_4.addr != 0) {
    *param_4 = param_1[4];
  }
  if (param_5.addr != 0) {
    *param_5 = param_1[5];
  }
  if (param_8.addr != 0) {
    *param_8 = uint(G<uchar>(rec + 0xf).get());
  }
  if (param_6.addr != 0) {
    const uint flags = G<uchar>(rec + 0xf).get();
    if ((flags & 8) == 0 || (flags & 0x10) == 0) {
      *param_6 = int(param_1[4].get()) - int(param_1[6].get());
    }
    else {
      *param_6 = 0;
    }
  }
}

// 0x06012700: check the state of the read of the file object param_1 (record at +0x1c) and decide how it goes on.
// Reads the status (0x06012a2e: position into 0x06017c14, class into 0x06017c10) and asks 0x06012b1e for a result
// code; with the record idle it takes the next chunk (0x06012bf0) and, when it can be put in the destination
// (0x060131fa, 0x060131c6 and the copy 0x0600df78 of a 16-byte request), adds the bytes to +0x58 and sets the
// position words at +0xac / +0xb0 of the object at 0x060179b4 and returns 1, else 8; with it busy it returns 2
// until the wanted size (+0x54) has been read and the position reached, then copies +0xb0 to +0xac and returns 4.
// Returns the result code (1, 2, 4, 8 or what 0x06012b1e wrote).
undefined4 f_06012700(int param_1)
{
  SatStack frame;
  Ptr<int> local = frame.alloc<int>(9);  // [0] result, [1] end position, [2] chunk size, [3] raw status,
                                         // [4..8] the 17-byte request passed to 0x0600df78
  const int record = param_1 + 0x1c;
  const int status = int(f_06012a2e(Ptr<undefined4>((local + 1).addr), Ptr<undefined4>((local + 3).addr)));
  G<int>(0x06017c14) = local[1];
  G<int>(0x06017c10) = status;
  const int busy = int(f_06013222(record));
  const Ptr<undefined4> result(local.addr);
  if (f_06012b1e(param_1, status, busy, result) == 0) return local[0];
  const uint object = G<uint>(0x060179b4);
  if (busy == 0) {
    if (f_06012bf0(param_1, local + 2, result) == 0) return local[0];
    if (f_060131fa(record) != 0 && f_060131c6(record) != 0) {
      const int start = *(Ptr<int>)(param_1 + 0x44);
      local[4] = 1;
      local[5] = start;
      local[6] = 1;
      local[7] = *(Ptr<int>)(param_1 + 0x48) - start;
      *(Ptr<undefined1>)(local.addr + 32) = 0;
      local[0] = int(f_0600df78(local.addr + 16, *(Ptr<undefined4>)(param_1 + 0x38)));
      if (local[0] == 0) {
        *(Ptr<int>)(param_1 + 0x58) = *(Ptr<int>)(param_1 + 0x58) + local[2];
        G<int>(object + 0xac) = start;
        G<int>(object + 0xb0) = *(Ptr<int>)(param_1 + 0x48);
        return 1;
      }
    }
    return 8;
  }
  if (local[1] < *(Ptr<int>)(param_1 + 0x48)) return 2;
  if ((local[3] & 4) == 0 && status != 0) return 2;
  f_0601322e(record);
  if (*(Ptr<int>)(param_1 + 0x54) != *(Ptr<int>)(param_1 + 0x58)) return 2;
  if (local[1] < G<int>(object + 0xb0) || status == 2) return 2;
  G<int>(object + 0xac) = G<int>(object + 0xb0).get();
  return 4;
}

// 0x0601285e: reset the two position words (+0xac, +0xb0) of the object at 0x060179b4, start the request through
// 0x060131b4 (a 3 and param_2 in the 12-byte block), and, when the status read shows the end position at or past
// +0xb0, copy +0xb0 to +0xac
void f_0601285e(int param_1, int param_2)
{
  SatStack frame;
  Ptr<int> block = frame.alloc<int>(4);  // local_1c, iStack_18, then the 8 bytes passed on
  const int record = param_1 + 0x1c;
  const uint object = G<uint>(0x060179b4);
  G<int>(object + 0xb0) = 0;
  G<int>(object + 0xac) = 0;
  block[2] = 3;
  block[1] = param_2;
  f_060131b4(record, (block + 2).addr);
  if (block[1] != 0) {
    f_0600f170();
  }
  f_06012f12(record);
  if (f_06013222(record) != 0) {
    f_0601322e(record);
    f_06012a2e(Ptr<undefined4>(block.addr), Ptr<undefined4>(0));
    if (G<int>(G<uint>(0x060179b4) + 0xb0) <= block[0]) {
      G<int>(G<uint>(0x060179b4) + 0xac) = G<int>(G<uint>(0x060179b4) + 0xb0).get();
    }
  }
}

// 0x06012940: tail call of 0x06012f2a on the record at +0x1c
int f_06012940(int param_1)
{
  return f_06012f2a(param_1 + 0x1c);
}

// 0x0601294c: tail call of 0x06012f7a (seek) with param_3 = 0
int f_0601294c(int param_1, int param_2)
{
  return f_06012f7a(param_1, param_2, 0);
}

// 0x060129d8: param_2 split by the byte at +0xc: remainder plus (byte at +0xd + byte at +0xc) times the quotient;
// param_2 unchanged when that byte is 0
int f_060129d8(int param_1, int param_2)
{
  const int divisor = int(G<uchar>(uint(param_1) + 0xc).get());
  if (divisor == 0) {
    return param_2;
  }
  const int quotient = f_060093d4(divisor, param_2);
  const int rest = (int(G<uchar>(uint(param_1) + 0xd).get()) + divisor) * quotient;
  return f_0600a300(divisor, param_2) + rest;
}

// 0x06012a2e: read the status through 0x0600e13c into a 12-byte buffer: outputs its return value (param_2) and its
// third word (param_1) when not null; returns a status class: from the error code at 0x060179c0 when it is set,
// else from the low nibble of the first byte (0, 1, 2, 3, 4, 5, 6 as the cases below)
undefined4 f_06012a2e(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  SatStack frame;
  Ptr<byte> status = frame.alloc<byte>(12);
  const undefined4 uVar1 = f_0600e13c(status);
  if (param_2.addr != 0) {
    *param_2 = uVar1;
  }
  if (param_1.addr != 0) {
    *param_1 = G<undefined4>(status.addr + 8).get();
  }
  const int error = G<int>(0x060179c0);
  if (error != 0) {
    if (error == -0xd) {
      return 3;
    }
    if (error != -0xe) {
      if (error != -0x10) {
        return 5;
      }
      return 6;
    }
    return 4;
  }
  const uint nibble = G<uchar>(status.addr).get() & 0xf;
  if (nibble == 0) {
    return 2;
  }
  if (nibble != 1 && nibble != 2) {
    if (nibble != 3) {
      if (nibble == 4) {
        return 2;
      }
      if (nibble != 5 && nibble != 8) {
        return 5;
      }
    }
    return 1;
  }
  return 0;
}

// 0x06012ade: map a status flag set to a constant (0x40: 0x930; else 0x10 clear: 0x800; else 8 clear: 0x914; else 0)
undefined4 f_06012ade(uint param_1)
{
  undefined4 uVar1;

  if ((param_1 & 0x40) == 0) {
    if ((param_1 & 0x10) == 0) {
      uVar1 = 0x800;
    }
    else if ((param_1 & 8) == 0) {
      uVar1 = 0x914;
    }
    else {
      uVar1 = 0;
    }
  }
  else {
    uVar1 = 0x930;
  }
  return uVar1;
}

// 0x06012b1e: status code for the request param_2 (0 start/check, 1 run, 2 read the state at +0x50, 3, 4, 6 and others
// give fixed codes) written to param_4; returns 1 when the request may proceed (case 0/1), else 0
undefined4 f_06012b1e(int param_1, int param_2, int param_3, Ptr<undefined4> param_4)
{
  undefined4 uVar2;
  bool proceed = false;

  if (param_2 == 0) {
    if (f_0600e50e() != 0) {
      if (param_3 != 0 && G<int>(0x06017c14) < G<int>(G<uint>(0x060179b4) + 0xb0)) {
        *param_4 = 8;
        return 0;
      }
      proceed = true;
    }
    else {
      uVar2 = 3;
      *param_4 = uVar2;
      return 0;
    }
  }
  else if (param_2 == 1) {
    proceed = true;
  }
  if (proceed) {
    if (*(Ptr<int>)(param_1 + 0x4c) != 1 && *(Ptr<int>)(param_1 + 0x50) == 0) {
      f_06012f12(param_1 + 0x1c);
      *(Ptr<undefined4>)(param_1 + 0x58) = 0;
      const uint object = G<uint>(0x060179b4);
      G<int>(object + 0xb0) = 0;
      G<int>(object + 0xac) = 0;
    }
    *param_4 = 1;
    return 1;
  }
  if (param_2 == 2) {
    uVar2 = *(Ptr<undefined4>)(param_1 + 0x50);
  }
  else if (param_2 == 3) {
    uVar2 = 5;
  }
  else if (param_2 == 4) {
    uVar2 = 6;
  }
  else if (param_2 == 6) {
    uVar2 = 9;
  }
  else {
    uVar2 = 8;
  }
  *param_4 = uVar2;
  return 0;
}

// 0x06012bf0: work out the next piece of the read: *param_2 gets the size to read now (the wanted size less what
// is read, at most the limit at +0x5c); *param_3 the state: 1 a piece to fetch, 2 under way, 4 all read; returns 1
// when the positions do not allow the fetch
undefined4 f_06012bf0(int param_1, Ptr<int> param_2, Ptr<undefined4> param_3)
{
  int iVar2 = *(Ptr<int>)(param_1 + 0x54) - *(Ptr<int>)(param_1 + 0x58);
  *param_2 = iVar2;
  int iVar3 = *(Ptr<int>)(param_1 + 0x5c);
  if (iVar2 < iVar3) {
    iVar3 = iVar2;
  }
  *param_2 = iVar3;
  iVar3 = f_060129d8(param_1, f_06012f2a(param_1 + 0x1c));
  iVar3 = *(Ptr<int>)(param_1 + 4) + iVar3;
  if (*(Ptr<int>)(param_1 + 0x4c) == 1) {
    iVar2 = f_06012e20(param_1, 0x7fffffff, Ptr<int>(0));
    if (iVar2 < 0) {
      iVar2 = 0;
    }
    if (0 < iVar2 && iVar3 < G<int>(G<uint>(0x060179b4) + 0xac)) {
      iVar2 = iVar2 - (G<int>(G<uint>(0x060179b4) + 0xac) - iVar3);
    }
  }
  else {
    iVar2 = 0;
  }
  if (iVar2 < *param_2) {
    *param_2 = *param_2 - iVar2;
    *(Ptr<int>)(param_1 + 0x44) = iVar3;
    iVar3 = f_060129d8(param_1, f_06012f2a(param_1 + 0x1c) + *param_2 + -1);
    *(Ptr<int>)(param_1 + 0x48) = iVar3 + *(Ptr<int>)(param_1 + 4) + 1;
    const int object = G<int>(0x060179b4);
    if (*(Ptr<int>)(param_1 + 0x44) < G<int>(object + 0xac) || G<int>(object + 0xb0) <= *(Ptr<int>)(param_1 + 0x44) ||
        *(Ptr<int>)(param_1 + 0x48) <= G<int>(object + 0xac) || G<int>(object + 0xb0) < *(Ptr<int>)(param_1 + 0x48)) {
      return 1;
    }
    G<int>(object + 0xac) = *(Ptr<int>)(param_1 + 0x44);
    *param_3 = 1;
  }
  else {
    iVar2 = *(Ptr<int>)(param_1 + 0x58) + *param_2;
    *(Ptr<int>)(param_1 + 0x58) = iVar2;
    if (*(Ptr<int>)(param_1 + 0x54) == iVar2) {
      *param_3 = 4;
      G<int>(G<uint>(0x060179b4) + 0xac) = G<int>(G<uint>(0x060179b4) + 0xb0).get();
    }
    else {
      *param_3 = 2;
      G<int>(G<uint>(0x060179b4) + 0xac) = iVar3;
    }
  }
  return 0;
}

// 0x06012e08: pass the words at +4 and +0xc to 0x0600dc98 and 0x0600dc3e (tail call: its result is returned)
undefined4 f_06012e08(int param_1)
{
  f_0600dc98(*(Ptr<int>)(param_1 + 4));
  return f_0600dc3e(*(Ptr<int>)(param_1 + 0xc));
}

// 0x06012e20: read through 0x0600dfc6 and return the amount read (0 on an error); when param_3 is given and the read
// reached the end of the record, take the unused part of the last block off *param_3
int f_06012e20(int param_1, undefined4 param_2, Ptr<int> param_3)
{
  SatStack frame;
  Ptr<int> local_28 = frame.alloc<int>();
  Ptr<int> iStack_24 = frame.alloc<int>();
  Ptr<int> iStack_20 = frame.alloc<int>();
  Ptr<int> iStack_1c = frame.alloc<int>();

  int iVar1 = int(f_0600dfc6(*(Ptr<undefined4>)(param_1 + 0x20), *(Ptr<undefined4>)(param_1 + 0x40), param_2,
                             local_28.addr, param_3.addr));
  if (iVar1 == 0 && f_0600e6f4() == 0) {
    if (param_3.addr != 0) {
      f_06012696(Ptr<undefined4>(param_1), Ptr<undefined4>(0u), Ptr<undefined4>(0u), Ptr<undefined4>(iStack_20.addr),
                 Ptr<undefined4>(iStack_1c.addr), iStack_24, Ptr<uint>(0u), Ptr<uint>(0u));
      iVar1 = f_06012f2a(param_1 + 0x1c);
      if (*iStack_1c <= iVar1 + *local_28 && *iStack_24 != 0 && 0 < *local_28) {
        *param_3 = *param_3 - (*iStack_20 - *iStack_24);
      }
    }
  }
  else {
    *local_28 = 0;
  }
  return *local_28;
}

// 0x06012f12: ask 0x0600e0d0 about the word at +4 (0, all ones), then tail call 0x0600e6f4
int f_06012f12(int param_1)
{
  f_0600e0d0(*(Ptr<int>)(param_1 + 4), 0, 0xffffffff);
  return f_0600e6f4();
}

// 0x06012f2a: sum of the words at +0x20 and +0x24
int f_06012f2a(int param_1)
{
  return *(Ptr<int>)(param_1 + 0x20) + *(Ptr<int>)(param_1 + 0x24);
}

// 0x06012f32: read through 0x0600dfc6 (0, 0xffff) and return the amount (never below 0); -1 on an error
int f_06012f32(int param_1)
{
  SatStack frame;
  Ptr<int> local_c = frame.alloc<int>();

  int iVar1 = int(f_0600dfc6(*(Ptr<undefined4>)(param_1 + 4), 0, 0xffff, local_c.addr, 0));
  if (iVar1 == 0 && f_0600e6f4() == 0) {
    if (*local_c < 0) {
      *local_c = 0;
    }
    return *local_c;
  }
  return -1;
}

// 0x06012f7a: move the read position of the record to param_2 (negative becomes 0; with param_3 = 1 relative to the
// current position) for the file kind at +0x4c (0: discard what is in between, 1: refill the buffer when the position
// leaves it); returns the new position, or -1 on an error
int f_06012f7a(int param_1, int param_2, int param_3)
{
  int iVar1;
  int iVar2;
  const int iVar3 = param_1 + 0x1c;

  if (param_2 < 0) {
    param_2 = 0;
  }
  if (param_3 == 1) {
    iVar1 = f_06012f2a(iVar3);
    iVar2 = param_2;
    param_2 = iVar1 + param_2;
  }
  else {
    iVar2 = f_06012f2a(iVar3);
    if (iVar2 == param_2) {
      return param_2;
    }
    iVar2 = f_06012f32(iVar3);
    if (iVar2 < 0) {
      return -1;
    }
  }
  if (*(Ptr<int>)(param_1 + 0x4c) == 0) {
    if (*(Ptr<int>)(param_1 + 0x3c) <= param_2 && param_2 < f_06012f2a(iVar3)) {
      iVar2 = param_2 - *(Ptr<int>)(param_1 + 0x3c);
    }
    if (0 < iVar2) {
      f_0600e0d0(*(Ptr<int>)(param_1 + 0x20), 0, iVar2);
      if (f_0600e6f4() != 0) {
        return -1;
      }
    }
    *(Ptr<int>)(param_1 + 0x3c) = param_2;
    *(Ptr<undefined4>)(param_1 + 0x40) = 0;
  }
  else if (*(Ptr<int>)(param_1 + 0x4c) == 1) {
    if (param_3 == 1 && (iVar2 = f_06012f32(iVar3), iVar2 < 0)) {
      return -1;
    }
    if (param_2 < *(Ptr<int>)(param_1 + 0x3c) || iVar2 + *(Ptr<int>)(param_1 + 0x3c) < param_2) {
      if (f_06012f12(iVar3) != 0) {
        return -1;
      }
      *(Ptr<int>)(param_1 + 0x3c) = param_2;
    }
    *(Ptr<int>)(param_1 + 0x40) = param_2 - *(Ptr<int>)(param_1 + 0x3c);
  }
  return f_06012f2a(iVar3);
}

}  // namespace spe::game
