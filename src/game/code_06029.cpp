// Ported from the decompiled main program (docs/porting.md): functions at 0x06029000-0x06029FFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

namespace {

// The service table's entry at +0x1c4 (a wait of n fields).
void service_wait(uint fields)
{
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1c4)}(fields);
}

// A packed BCD byte as its value.
uint bcd(uint b)
{
  return (b >> 4) * 10 + (b & 0xf);
}

}  // namespace

// 0x06029024: find the records save (TOURINGC_01) on the backup devices at boot: 2 when a device reports an error;
// found: read it (0x0602950a, asking which device when both hold one) and return 0; not found: reset the records
// (BUPINIT.BIN), and write a new save where there is room (asking which device when both have room), 0 when written
undefined4 f_06029024(undefined4 param_1, undefined4 param_2, undefined4 param_3)
{
  SatStack frame;
  const uint base = frame.alloc<undefined1>(0x4c).addr;
  const uint status = base + 4;   // two devices, 4 bytes each
  const uint dir = base + 0x10;   // directory entry of the save
  const uint info = base + 0x34;  // device status (+0x14: free blocks)
  f_06028fea(param_1, param_2, (int)status);
  for (uint device = 0; device < 2; device++) {
    if (G<short>(status + device * 4) != 0 && f_0603be48(device, 0x3728, info) == 2) {
      return 2;
    }
  }
  G<int>(0x06045ed4) = 0;
  undefined4 found = f_0603bf10(0, 0x06041220, 1, dir);
  if (found == 0) {
    G<int>(0x06045ed4) = 1;
    found = f_0603bf10(1, 0x06041220, 1, dir);
  }
  else if (f_0603bf10(1, 0x06041220, 1, dir) == 1) {
    G<undefined4>(0x06045ed4) = f_0602985c(1);
  }
  if (found != 0) {
    f_0602950a(G<undefined4>(0x06045ed4), (int)param_3);
    return 0;
  }
  f_06029650(param_3);
  G<undefined1>(0x06004e42) = 0xff;
  G<int>(0x06045ed4) = 0;
  if (f_0603be48(0, 0x3728, info) != 0) {
    return 1;
  }
  if (G<int>(info + 0x14) != 0) {
    if (G<ushort>(status + 4) == 2 && f_0603be48(1, 0x3728, info) == 0 && G<int>(info + 0x14) != 0) {
      G<undefined4>(0x06045ed4) = f_0602985c(0);
    }
    return f_06029228(G<undefined4>(0x06045ed4), (int)dir, (int)param_3) != 0 ? 1 : 0;
  }
  if (G<ushort>(status + 4) == 2) {
    G<int>(0x06045ed4) = 1;
    if (f_0603be48(1, 0x3728, info) == 0 && G<int>(info + 0x14) != 0) {
      return f_06029228(G<undefined4>(0x06045ed4), (int)dir, (int)param_3) != 0 ? 1 : 0;
    }
  }
  return 1;
}

// 0x0602918a: add the value from 0x06021d52 to counter param_1 (0-3) of the table at 0x06004e6c, capped at 0x5a0
void f_0602918a(int param_1)
{
  if (param_1 < 4) {
    const uint slot = 0x06004e6c + param_1 * 4;
    const int add = (int)f_06021d52();
    G<int>(slot) = G<int>(slot) + add;
    if (0x5a0 < G<int>(slot)) {
      G<int>(slot) = 0x5a0;
    }
  }
}

// 0x060291ec: count the finished mode (0x06006b90: 1-3) with 0x0602918a, then save the records to the device chosen
// at 0x06045ed4
undefined4 f_060291ec(undefined4 param_1)
{
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x24).addr;
  const sbyte mode = G<sbyte>(0x06006b90);
  if (mode == 1) {
    f_0602918a(0);
  }
  else if (mode == 2) {
    f_0602918a(1);
  }
  else if (mode == 3) {
    f_0602918a(2);
  }
  return f_06029228(G<undefined4>(0x06045ed4), (int)dir, (int)param_1);
}

// 0x06029228: stamp the records block param_3 with its CRC (at +0x3724), fill the directory entry param_2
// (TOURINGC_01 / RECORDS, 0x3728 bytes) and write it to device param_1
undefined4 f_06029228(undefined4 param_1, int param_2, int param_3)
{
  const int crc = f_06028f18(Ptr<undefined1>(param_3), 0x3724, 0);
  G<ushort>(param_3 + 0x3724) = (ushort)crc;
  f_06029622(Ptr<undefined1>(param_2), P<undefined1>(0x06041220), 0xc);
  f_06029622(Ptr<undefined1>(param_2 + 0xc), P<undefined1>(0x0604122c), 0xb);
  G<undefined1>(param_2 + 0x17) = 1;
  G<uint>(param_2 + 0x1c) = 0x3728;
  G<uint>(param_2 + 0x18) = 0;
  return f_06029550(param_1, param_2, (undefined4)param_3);
}

// 0x06029276: read the records save from the device at 0x06045ed4 into param_1
undefined4 f_06029276(undefined4 param_1)
{
  return f_0602950a(G<undefined4>(0x06045ed4), (int)param_1);
}

// 0x06029284: save ghost param_2 (0-4) from the block param_1 (CRC at +0, entry count at +0x14): look for a device
// that has the save or room for it (4 when none), stamp the CRC and write TOURINGC_03.. / GHOST..; 5 for a bad index
undefined4 f_06029284(Ptr<undefined2> param_1, int param_2)
{
  if (4 < param_2 || param_2 < 0) {
    return 5;
  }
  SatStack frame;
  const uint base = frame.alloc<undefined1>(0x4c).addr;
  const uint info = base + 0x10;  // device status (+0xc: free size, +0x14: free blocks)
  const uint dir = base + 0x28;   // directory entry
  const int count = G<int>(param_1.addr + 0x14);
  const uint size = count * 8 + 0xe4;
  const int name_offset = (sbyte)(param_2 * 12);
  const uint name = 0x06041237 + name_offset;
  undefined4 ok = 0;
  uint device_used = 0;
  for (uint device = 0; device < 2; device++) {
    if (ok == 0) {
      ok = f_0603bf10(device, name, 1, dir);
      device_used = device;
      if (ok == 0) {
        if (f_0603be48(device, size, info) == 0 && G<int>(info + 0x14) != 0) {
          ok = 1;
        }
      }
      else if (f_0603be48(device, size, info) != 0) {
        ok = 0;
      }
      else if (G<int>(info + 0x14) == 0 && (uint)(G<int>(info + 0xc) + G<int>(dir + 0x1c)) < size) {
        ok = 0;
      }
    }
  }
  if (ok == 0) {
    return 4;
  }
  *param_1 = (undefined2)f_06028f18(Ptr<undefined1>(param_1.addr + 4), size - 4, 0);
  f_06029622(Ptr<undefined1>(dir), Ptr<undefined1>(0x06041237 + name_offset), 0xc);
  f_06029622(Ptr<undefined1>(dir + 0xc), Ptr<undefined1>(0x06041273 + (sbyte)(param_2 * 11)), 0xb);
  G<undefined1>(dir + 0x17) = 1;
  G<uint>(dir + 0x1c) = size;
  G<uint>(dir + 0x18) = 0;
  return f_06029550(device_used, (int)dir, param_1.addr);
}

// 0x060293cc: with a cartridge, count the ghost saves on it; when fewer than 5 and the free blocks plus that count
// make 0-4, ask whether to copy them (0x060298f8) and on yes call the service table's +0x204 entry with 1
void f_060293cc()
{
  if (f_0602966e() == 0) {
    return;
  }
  SatStack frame;
  const uint base = frame.alloc<undefined1>(0x3c).addr;
  const uint info = base;
  const uint dir = base + 0x18;
  int total = 0;
  for (uint name = 0x06041237; name < 0x06041273; name += 0xc) {
    total += (int)f_0603bf10(1, name, 1, dir);
  }
  if (4 < total) {
    return;
  }
  const undefined4 result = f_0603be48(1, 0xeb44, info);
  const int n = G<int>(info + 0x14) + total;
  if (result == 0 && n < 5 && -1 < n && f_060298f8(n) == 1) {
    CodeRef{G<uint>(G<uint>(0x06002000) + 0x204)}(1);
  }
}

// 0x06029446: read ghost save param_2 (0-4) into param_1 (CRC at +0, data from +4): 5 for a
// bad index or no save, 8 when the save's size is not 0xeb44 or its CRC fails, else the read's result
int f_06029446(Ptr<short> param_1, int param_2)
{
  if (param_2 >= 5 || param_2 < 0) {
    return 5;
  }
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x28).addr;  // directory entry (size at +0x1c)
  const uint name = 0x06041237 + (sbyte)(param_2 * 12);
  uint found = 0;
  uint device_used = 0;
  for (uint device = 0; device < 2; device++) {
    if (found == 0) {
      found = f_0603bf10(device, name, 1, dir);
      if (found == 1) {
        if (G<uint>(dir + 0x1c) != 0xeb44) {
          return 8;
        }
        device_used = device;
      }
    }
  }
  if (found == 0) {
    return 5;
  }
  int result = (int)f_0603beb0(device_used, name, param_1.addr);
  if (result == 0 && (ushort)f_06028f18(Ptr<undefined1>(param_1.addr + 4), 0xeb40, (uint)(int)G<short>(param_1.addr)) != 0) {
    result = 8;
  }
  return result;
}

// 0x0602950a: read the records save from device param_1 into param_2; a CRC mismatch resets the records (8)
undefined4 f_0602950a(undefined4 param_1, int param_2)
{
  undefined4 result = f_0603beb0(param_1, 0x06041220, param_2);
  const int crc = f_06028f18(Ptr<undefined1>(param_2), 0x3724, (uint)(int)G<short>(param_2 + 0x3724));
  if ((ushort)crc != 0) {
    result = 8;
    f_06029650(param_2);
  }
  return result;
}

// 0x06029550: date the directory entry param_2 (from the clock service at +0x1d4, when it has none yet) and write
// the data param_3 to device param_1 (0x0603be7a)
undefined4 f_06029550(undefined4 param_1, int param_2, undefined4 param_3)
{
  SatStack frame;
  const uint date = frame.alloc<undefined1>(8).addr;
  if (G<int>(param_2 + 0x18) == 0) {
    const uint clock = CodeRef{G<uint>(G<uint>(0x06002000) + 0x1d4)}();
    const uint b6 = G<uchar>(clock + 6);
    const uint b5 = G<uchar>(clock + 5);
    G<uchar>(date + 0) = (uchar)((b6 >> 4) * 0xe8 + (b6 & 0xf) * 100 + (b5 >> 4) * 10 + (b5 & 0xf) + 0x44);
    G<uchar>(date + 1) = (uchar)(G<uchar>(clock + 4) & 0xf);
    G<uchar>(date + 2) = (uchar)bcd(G<uchar>(clock + 3));
    G<uchar>(date + 3) = (uchar)bcd(G<uchar>(clock + 2));
    G<uchar>(date + 4) = (uchar)bcd(G<uchar>(clock + 1));
    G<undefined4>(param_2 + 0x18) = f_0603bfc2(date);
  }
  return f_0603be7a(param_1, (undefined4)param_2, param_3, 0);
}

// 0x06029622: copy param_3 bytes from param_2 to param_1
void f_06029622(Ptr<undefined1> param_1, Ptr<undefined1> param_2, uint param_3)
{
  for (uint i = 0; i < param_3; i++) {
    *param_1 = *param_2;
    param_1++;
    param_2++;
  }
}

// 0x06029650: reset the records: load BUPINIT.BIN to param_1 and SRPBRAIN.BIN to 0x06077000, then enter the routine
// whose address is its first word
void f_06029650(undefined4 param_1)
{
  f_060200c0(0x0603e564, param_1);
  f_060200c0(0x0603e570, 0x06077000);
  CodeRef{G<uint>(0x06077000)}();
}

// 0x0602966e: 1 when a cartridge was found (0x06045ed0)
undefined4 f_0602966e()
{
  if (G<int>(0x06045ed0) != 0) {
    return 1;
  }
  return 0;
}

// 0x06029680: show backup message 2 and wait for a press
void f_06029680()
{
  f_060297aa(2);
}

// 0x06029684: show backup message 3 and wait for a press
void f_06029684()
{
  f_060297aa(3);
}

// 0x060296ac: show backup message param_1 (0-8, BUPERRE<n>.MFD) on NBG1 with the cell page param_2 selected
void f_060296ac(int param_1, int param_2)
{
  if (8 < param_1) {
    return;
  }
  f_0602a49a(0);
  service_wait(1);
  f_0603ba90(0, 0x13c, 0, 0, 0);
  f_06039174(3, 0, 3);
  f_0603a0f2(8);
  f_0603a2c8(P<undefined>(0x10000), P<undefined>(0x10000));
  f_0603a140(0, 0x100000, 0);
  f_0603a106();
  SatStack frame;
  const Ptr<undefined1> config = frame.alloc<undefined1>(0x4c);  // 0x06039774 clears 0x4c bytes
  const uint c = config.addr;
  f_06039774(config);
  G<undefined1>(c + 0) = 1;
  G<undefined1>(c + 2) = 1;
  G<undefined1>(c + 1) = 0;
  G<undefined1>(c + 6) = 0;
  G<undefined1>(c + 8) = 1;
  G<undefined1>(c + 5) = 1;
  G<undefined1>(c + 3) = 0;
  G<undefined2>(c + 0xa) = 0;
  G<uint>(c + 0xc) = 0x25e48000 + param_2 * 0x4000;
  G<uint>(c + 0x10) = 0x25e4a000 + param_2 * 0x4000;
  G<uint>(c + 0x14) = 0x25e48000 + param_2 * 0x4000;
  G<uint>(c + 0x18) = 0x25e4a000 + param_2 * 0x4000;
  f_060397b2(8, Ptr<byte>(c));
  G<undefined1>(0x060412bc) = (undefined1)(param_1 + '1');
  CodeRef{G<uint>(G<uint>(0x06002000) + 0x1a4)}(0x060412b5);
  f_0603ad5c(8, 7, 0);
  f_0602a682(0, 0, 0x25e40000, 0x58, 0x38);
  f_0602a750(8, 1);
  f_0603af04(8, 7);
  f_0602a49a(1);
}

// 0x060297aa: show backup message param_1 and wait for a press of button 0x800 (message 0 also marks 0x060412b4;
// once marked, other messages are skipped)
void f_060297aa(int param_1)
{
  if (param_1 == 0) {
    G<undefined1>(0x060412b4) = 1;
  }
  else if (G<sbyte>(0x060412b4) != 0) {
    return;
  }
  f_060296ac(param_1, 0);
  for (;;) {
    f_060219cc(0, 1);
    if ((G<ushort>(0x06006614) & 0x800) != 0) {
      break;
    }
    service_wait(1);
  }
}

// 0x0602985c: ask which device to use (message 4 for param_1 0, 8 for 1): 0x1000 / 0x2000 move the cursor (0 / 1),
// 0xe00 confirms; returns the choice (0 for any other param_1)
undefined4 f_0602985c(int param_1)
{
  if (param_1 == 0) {
    f_060296ac(4, 0);
  }
  else if (param_1 == 1) {
    f_060296ac(8, 0);
  }
  else {
    return 0;
  }
  undefined4 choice = 0;
  for (;;) {
    f_060219cc(0, 1);
    const uint pad = G<ushort>(0x06006614);
    if ((pad & 0xe00) != 0) {
      break;
    }
    if ((pad & 0x1000) != 0) {
      choice = 0;
      f_0603ad5c(8, 7, 0);
    }
    else if ((pad & 0x2000) != 0) {
      choice = 1;
      f_0603ad5c(8, 6, 0);
    }
    service_wait(1);
  }
  return choice;
}

// 0x060298f8: ask yes/no (message 5 on cell page param_1; 0x4000 / 0x8000 move the cursor, 0xe00 confirms); on yes
// show message 6 and wait for 0x800. 0 when 0x060412b4 is marked
int f_060298f8(undefined4 param_1)
{
  if (G<sbyte>(0x060412b4) != 0) {
    return 0;
  }
  f_060296ac(5, (int)param_1);
  int choice = 0;
  for (;;) {
    f_060219cc(0, 1);
    const uint pad = G<ushort>(0x06006614);
    if ((pad & 0xe00) != 0) {
      break;
    }
    if ((pad & 0x4000) != 0) {
      choice = 0;
      f_0603ad5c(8, 7, 0);
    }
    else if ((pad & 0x8000) != 0) {
      choice = 1;
      f_0603ad5c(8, 6, 0);
    }
    service_wait(1);
  }
  if (choice == 1) {
    f_060296ac(6, 0);
    for (;;) {
      f_060219cc(0, 1);
      if ((G<ushort>(0x06006614) & 0x800) != 0) {
        break;
      }
      service_wait(1);
    }
  }
  return choice;
}

// 0x060299d4: show backup message param_1 + 2 and wait for a press
void f_060299d4(int param_1)
{
  f_060297aa(param_1 + 2);
}

// 0x060299de: whether a Sega Rally save (either name in 0x060412ac) is on a device; noted at 0x06006950
bool f_060299de()
{
  int found = 0;
  for (int i = 0; i < 2; i++) {
    found = f_06029a40(i);
    if (found != 0) {
      break;
    }
  }
  G<int>(0x06006950) = (found != 0) ? 1 : 0;
  return found != 0;
}

// 0x06029a40: look for save name param_1 of the table at 0x060412ac on device 0, then device 1
int f_06029a40(int param_1)
{
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x24).addr;
  int found = (int)f_0603bf10(0, G<uint>(0x060412ac + param_1 * 4), 1, dir);
  if (found == 0) {
    found = (int)f_0603bf10(1, G<uint>(0x060412ac + param_1 * 4), 1, dir);
  }
  return found;
}

// 0x06029a80: -3 when device param_1 is not connected (status from 0x06028fea with the work area param_2), else 0
undefined4 f_06029a80(int param_1, int param_2)
{
  SatStack frame;
  const uint status = frame.alloc<undefined1>(0xc).addr;
  f_06028fea(param_2, param_2 + 0x4000, (int)status);
  if (G<short>(status + param_1 * 4) == 0) {
    return 0xfffffffd;
  }
  return 0;
}

// 0x06029ab6: copy the zero-terminated string param_2 to param_1
void f_06029ab6(Ptr<char> param_1, Ptr<char> param_2)
{
  char c;
  do {
    c = *param_2;
    param_2++;
    *param_1 = c;
    param_1++;
  } while (c != '\0');
}

// 0x06029ac6: fill the directory entry param_1 for the VS AI save (TOURINGC_02, 0xc20 bytes, no date)
void f_06029ac6(int param_1)
{
  G<undefined4>(param_1 + 0x18) = 0;
  G<undefined1>(param_1 + 0x17) = 1;
  G<undefined4>(param_1 + 0x1c) = 0xc20;
  f_06029ab6(Ptr<char>(param_1), P<char>(0x0603e580));
  f_06029ab6(Ptr<char>(param_1 + 0xc), P<char>(0x0603e58c));
}

// 0x06029aec: room for a 0xc20-byte save on device param_1: 0, or -3 (not connected), -4 (unformatted), -2 (full)
undefined4 f_06029aec(undefined4 param_1, undefined4 param_2, undefined4 param_3, undefined4 param_4)
{
  SatStack frame;
  const uint info = frame.alloc<undefined1>(0x18).addr;
  const undefined4 result = f_0603be48(param_1, 0xc20, info);
  if (result == 1) {
    return 0xfffffffd;
  }
  if (result == 2) {
    return 0xfffffffc;
  }
  if (G<uint>(info + 0x14) != 0) {
    return 0;
  }
  return 0xfffffffe;
}

// 0x06029b34: whether the VS AI save can be written to device param_1 (work area param_2): 0 when it exists, else
// 0x06029aec's answer (-1 when that is 0), -3 when the device is not connected
int f_06029b34(undefined4 param_1, int param_2)
{
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x6c).addr;
  if (f_06029a80((int)param_1, param_2) != 0) {
    return -3;
  }
  if (f_0603bf10(param_1, 0x0603e580, 3, dir) != 0) {
    return 0;
  }
  const int result = (int)f_06029aec(param_1, 0, 0, 0);
  if (result != 0) {
    return result;
  }
  return -1;
}

// 0x06029b9c: whether device param_1 holds the VS AI save at its size: 0, -1 (none) or -5 (wrong size)
undefined4 f_06029b9c(undefined4 param_1)
{
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x6c).addr;
  if (f_0603bf10(param_1, 0x0603e580, 1, dir) == 0) {
    return 0xffffffff;
  }
  if (G<int>(dir + 0x1c) == 0xc20) {
    return 0;
  }
  return 0xfffffffb;
}

// 0x06029bd4: write the VS AI data param_2 (CRC stamped at +0xc1c) to device param_1 (work area param_3); -2 after
// showing message 7 when there is no room
undefined4 f_06029bd4(undefined4 param_1, int param_2, undefined4 param_3, undefined4 param_4)
{
  const int check = f_06029b34(param_1, (int)param_3);
  if (check == -2 || check == -3 || check == -4) {
    f_060297aa(7);
    return 0xfffffffe;
  }
  SatStack frame;
  const uint dir = frame.alloc<undefined1>(0x24).addr;
  G<uint>(param_2 + 0xc1c) = (ushort)f_06028f18(Ptr<undefined1>(param_2), 0xc1c, 0);
  f_06029ac6((int)dir);
  f_06029550(param_1, (int)dir, (undefined4)param_2);
  return 0;
}

// 0x06029c40: read the VS AI data from device param_1 (work area param_3) into param_2: 0, or -3 (not connected),
// -4 (unformatted), -1 (read error) or -5 (missing, wrong size or bad CRC), each after its message
undefined4 f_06029c40(undefined4 param_1, int param_2, undefined4 param_3, undefined4 param_4)
{
  if (f_06029a80((int)param_1, (int)param_3) != 0) {
    return 0xfffffffd;
  }
  if (f_06029b9c(param_1) == 0) {
    const undefined4 result = f_0603beb0(param_1, 0x0603e580, (undefined4)param_2);
    if (result == 1) {
      f_060299d4(0);
      return 0xfffffffd;
    }
    if (result == 2) {
      f_060297aa(1);
      return 0xfffffffc;
    }
    if (result == 5) {
      f_060299d4(0);
      return 0xffffffff;
    }
    if (result != 8 &&
        (ushort)f_06028f18(Ptr<undefined1>(param_2), 0xc1c, G<uint>(param_2 + 0xc1c)) == 0) {
      return 0;
    }
  }
  f_060299d4(0);
  return 0xfffffffb;
}

// 0x06029cc2: call the hook at 0x060060fc (0x0604a000, 0x0604e000, a 12-byte work area), then save the records
// with the block at 0x06002400
undefined4 f_06029cc2()
{
  SatStack frame;
  const uint work = frame.alloc<undefined1>(12).addr;
  CodeRef{G<uint>(0x060060fc)}(0x0604a000, 0x0604e000, work);
  return f_060291ec(0x06002400);
}

// 0x06029cfc: copy 16 bytes (four words) from param_2 to param_1
void f_06029cfc(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  param_1[0] = param_2[0];
  param_1[1] = param_2[1];
  param_1[2] = param_2[2];
  param_1[3] = param_2[3];
}

// 0x06029d0e: the word of the table at 0x06002478 picked by the four indices 0x0602848a returns (strides 0xf0, 0x30,
// 0x18, 0xc)
undefined4 f_06029d0e()
{
  SatStack frame;
  const uint a = frame.alloc<undefined1>(16).addr;
  f_0602848a(Ptr<int>(a), Ptr<int>(a + 4), Ptr<undefined4>(a + 8), Ptr<undefined4>(a + 12));
  const uint i0 = (uint)(int)(short)(G<short>(a + 2) * 0xf0);
  const uint i1 = (uint)(uchar)(G<sbyte>(a + 7) * 0x30);
  const uint i2 = (uint)(int)(sbyte)(G<sbyte>(a + 11) * 0x18);
  const uint i3 = (uint)(int)(sbyte)(G<sbyte>(a + 15) * 0xc);
  return G<undefined4>(0x06002478 + i0 + i1 + i2 + i3);
}

// 0x06029d6e: convert an angle: param_1's word through 0x060349bc, from param_2's +0x90 word when param_1's byte at
// +5 is 1, else its +0xa2 word (12 bits); returns the converted word
int f_06029d6e(Ptr<short> param_1, int param_2)
{
  SatStack frame;
  const uint a = frame.alloc<undefined1>(4).addr;
  if (G<sbyte>(param_1.addr + 5) == 1) {
    G<ushort>(a) = G<ushort>(param_2 + 0x90);
  }
  else {
    G<ushort>(a) = G<ushort>(param_2 + 0xa2) & 0xfff;
  }
  G<short>(a + 2) = G<short>(param_1.addr);
  f_060349bc(Ptr<short>(a));
  return G<short>(a + 2);
}

// 0x06029da2: when slot param_3 (+0x18, 4 bytes each) of both records is set, note their difference of the tables at
// 0x06045f40 / 0x06045fac in 0x06045f38 and return 1
undefined4 f_06029da2(int param_1, int param_2, int param_3)
{
  const uint off = (uint)param_3 * 4;
  if (G<int>(param_1 + 0x18 + off) != 0 && G<int>(param_2 + 0x18 + off) != 0) {
    G<int>(0x06045f38) = G<int>(0x06045f40 + off) - G<int>(0x06045fac + off);
    return 1;
  }
  return 0;
}

// 0x06029dde: store the value at the pointer in +0x14 into the slot of record param_1 chosen by its byte at +4, set
// its difference from record param_2 (+0x10) and, when param_2 had one, the 0x5a timer (+0xc) if 0x06046000 is set;
// returns the flag it tested
int f_06029dde(int param_1, int param_2)
{
  const uint off = (uint)(G<sbyte>(param_1 + 4) * 4);
  G<uint>(param_1 + 0x18 + off) = G<uint>(G<uint>(param_1 + 0x14));
  G<int>(param_1 + 0x10) = G<int>(param_1 + 0x18 + off) - G<int>(param_2 + 0x18 + off);
  int result = 0;
  if (G<int>(param_2 + 0x18 + off) != 0) {
    result = G<int>(0x06046000);
    if (result != 0) {
      G<uint>(param_1 + 0xc) = 0x5a;
    }
  }
  return result;
}

// 0x06029e40: record param_3 as slot (byte +7 * 4 + byte +4) of record param_1 (against param_2): in mode 8 through
// 0x06029da2, else its difference (+0x10); a first improvement starts the 0x5a timer
void f_06029e40(int param_1, int param_2, undefined4 param_3)
{
  const int slot = G<sbyte>(param_1 + 7) * 4 + G<sbyte>(param_1 + 4);
  const uint off = (uint)slot * 4;
  G<undefined4>(param_1 + 0x18 + off) = param_3;
  if (G<int>(param_1 + 8) == 8) {
    if (f_06029da2(param_1, param_2, slot) == 1) {
      G<undefined4>(0x06045f34) = 0x5a;
    }
  }
  else {
    const int diff = G<int>(param_1 + 0x18 + off) - G<int>(param_2 + 0x18 + off);
    G<int>(param_1 + 0x10) = diff;
    if (-1 < diff && G<int>(0x06046000) != 0 && G<int>(param_2 + 0x18 + off) != 0) {
      G<undefined4>(param_1 + 0xc) = 0x5a;
    }
  }
}

// 0x06029eac: record param_3 as the total (+0x24) of record param_1 and its difference (+0x10) from param_2's; when
// it is worse, copy the slots back (0x06029cfc) to param_2 and to the record at +0x68
void f_06029eac(int param_1, int param_2, int param_3)
{
  G<int>(param_1 + 0x24) = param_3;
  G<int>(param_1 + 0x10) = param_3 - G<int>(param_2 + 0x24);
  if (G<int>(0x06046000) != 0) {
    G<undefined4>(param_1 + 0xc) = 0x32;
  }
  if (G<int>(param_1 + 0x10) < 0) {
    f_06029cfc(Ptr<undefined4>(param_2 + 0x18), Ptr<undefined4>(param_1 + 0x18));
    if (G<int>(param_1 + 0x68) != 0) {
      f_06029cfc(Ptr<undefined4>(G<uint>(param_1 + 0x68)), Ptr<undefined4>(param_1 + 0x18));
    }
  }
}

// 0x06029efe: as 0x06029e40 for slot (byte +7 * 4 + 3), with the 0x32 timer
void f_06029efe(int param_1, int param_2, undefined4 param_3)
{
  const int slot = G<sbyte>(param_1 + 7) * 4 + 3;
  const uint off = (uint)slot * 4;
  G<undefined4>(param_1 + 0x18 + off) = param_3;
  if (G<int>(param_1 + 8) == 8) {
    if (f_06029da2(param_1, param_2, slot) == 1) {
      G<undefined4>(0x06045f34) = 0x32;
    }
  }
  else {
    const int diff = G<int>(param_1 + 0x18 + off) - G<int>(param_2 + 0x18 + off);
    G<int>(param_1 + 0x10) = diff;
    if (-1 < diff && G<int>(param_2 + 0x18 + off) != 0 && G<int>(0x06046000) != 0) {
      G<undefined4>(param_1 + 0xc) = 0x32;
    }
  }
}

// 0x06029f68: set up the two lap-record work records at 0x06045f28 / 0x06045f94 for the race (param_1: byte +7 the
// player, byte +4 the course; the record filled is the first, or the second for player 1 unless mode 2 (then only its
// +5 byte is set to 0xff)); mode 1/8 take the player, other modes the entry from 0x0602848a and the table at 0x06045ed8
void f_06029f68(int param_1)
{
  const uint first = 0x06045f28;
  const uint second = 0x06045f94;
  uint rec;    // the record filled
  uint other;  // the other one
  if (G<sbyte>(param_1 + 7) == 0) {
    rec = first;
    other = second;
  }
  else {
    rec = second;
    other = first;
    if (G<uchar>(0x06004e39) == 2) {
      G<undefined1>(second + 5) = 0xff;
      return;
    }
  }
  G<undefined1>(rec + 5) = G<uchar>(param_1 + 4) != 0xc ? 1 : 0;
  G<undefined2>(rec) = 0;
  G<undefined2>(rec + 2) = 0x50;
  G<undefined1>(rec + 4) = 0;
  G<uint>(rec + 0x14) = 0x0600666c + G<uchar>(param_1 + 7) * 4;
  G<uint>(rec + 0x10) = 0;
  G<uint>(rec + 0xc) = 0;
  G<undefined1>(rec + 7) = 0;
  for (uint off = 0x18; off <= 0x58; off += 0x10) {
    f_06029cfc(Ptr<undefined4>(rec + off), Ptr<undefined4>(0x060412c4));
  }
  const uint mode = G<uchar>(0x06004e39);
  G<uint>(rec + 8) = mode;
  if (mode == 1 || mode == 8) {
    G<undefined1>(rec + 6) = G<uchar>(param_1 + 7);
    G<uint>(rec + 0x68) = 0;
    G<uint>(0x06046000) = 1;
  }
  else {
    SatStack frame;
    const uint a = frame.alloc<undefined1>(16).addr;
    f_0602848a(Ptr<int>(a), Ptr<int>(a + 4), Ptr<undefined4>(a + 8), Ptr<undefined4>(a + 12));
    G<uint>(0x06046000) = 1;
    G<uint>(rec + 0x68) = 0x06045ed8 + (G<uint>(a) << 4);
    G<undefined1>(rec + 6) = 0xff;
    f_06029cfc(Ptr<undefined4>(other + 0x18), Ptr<undefined4>(0x060412c4));
    G<undefined4>(other + 0x24) = f_06029d0e();
  }
  G<uint>(0x06046000) = G<sbyte>(0x06004e65) == 1 ? 1 : 0;
  G<uint>(0x06046004) = 0;
}

}  // namespace spe::game
