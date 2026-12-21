// Ported from the decompiled main program (docs/porting.md): functions at 0x0600F000-0x0600FFFF, in address order.
#include "game/functions.h"

namespace spe::game {

namespace {
// SMPC registers (memory-mapped; src/sat/devices.cpp answers them).
constexpr uint kIreg0 = 0x20100001;
constexpr uint kComreg = 0x2010001f;
constexpr uint kOreg0 = 0x20100021;  // OREGn at kOreg0 + 2n
constexpr uint kSr = 0x20100061;     // just past OREG31: the parser's end of the output registers
constexpr uint kSf = 0x20100063;

// One peripheral record: a 2-byte header (type, size) and the data, size bytes (0x06017a6c) wide.
uint record_stride() { return uint(G<byte>(0x06017a6c)) + 2; }
}  // namespace

// 0x0600f02e: 1 when any of the given CD HIRQ bits is set
undefined4 f_0600f02e(uint param_1)
{
  uint hirq = f_0600c456();
  if ((hirq & param_1) != 0) {
    return 1;
  }
  return 0;
}

// 0x0600f05e: clear the CD library's state block (pointer at 0x060179c4)
void f_0600f05e()
{
  uint base = G<uint>(0x060179c4);
  for (int i = 0; i < 0x17; i++) {
    G<undefined1>(base + i) = 0;
    G<undefined1>(base + 0x18 + i) = 0;
  }
  G<undefined4>(G<uint>(0x060179c4) + 0x30) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x34) = 0xffffffff;
  G<undefined4>(G<uint>(0x060179c4) + 0x38) = 0xffffffff;
  G<undefined4>(G<uint>(0x060179c4) + 0x3c) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x4c) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x50) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x54) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x58) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x304) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x30c) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x328) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x338) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x348) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x360) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x1dc) = 0;
  G<undefined4>(G<uint>(0x060179c4) + 0x1e0) = 0;
}

// 0x0600f0d6: read the CD status into a local report (through 0x0600b89a) and keep its status byte at state+0x40
int f_0600f0d6()
{
  SatStack frame;
  Ptr<char> report = frame.alloc<char>(12);
  f_0600b89a(report.addr);
  G<char>(G<uint>(0x060179c4) + 0x40) = report[0];
  return int(sbyte(char(report[0])));
}

// 0x0600f108: 1 when the CD HIRQ bit 0x400 is set
undefined4 f_0600f108()
{
  uint hirq = f_0600c456();
  if ((hirq & 0x400) != 0) {
    return 1;
  }
  return 0;
}

// 0x0600f124: clear the CD HIRQ bit 0x400
void f_0600f124()
{
  f_0600c45e(0xfffffbff);
}

// 0x0600f12c: poll for the CD HIRQ bit 0x400 (a bounded number of tries) and clear it; 0 when seen, 1 on timeout
undefined4 f_0600f12c()
{
  int tries = 0;
  do {
    if (f_0600f108() == 1) {
      f_0600f124();
      return 0;
    }
    tries = tries + 1;
  } while (tries < 0x5f34);
  return 1;
}

// 0x0600f170: poll the CD status until it reports state 1 or 2, the library flags an error, or a try limit
void f_0600f170()
{
  SatStack frame;
  Ptr<byte> status = frame.alloc<byte>(12);
  int tries = 0;
  do {
    f_0600e13c(status);
    if ((status[0] & 0xf) == 1) {
      return;
    }
    if ((status[0] & 0xf) == 2) {
      return;
    }
    if (G<int>(0x060179c0) != 0) {
      return;
    }
    tries = tries + 1;
  } while (tries < 0x69cb5);
}

// 0x0600f1c8: install an interrupt handler: keep it in the table at 0x060179cc and point the BIOS vector at the
// library's stub for that vector (0 when the handler is 0)
void f_0600f1c8(int param_1, int param_2)
{
  G<int>(0x060179cc + 4 * uint(param_1 - 0x40)) = param_2;
  uint stub;
  if (param_2 == 0) {
    stub = 0;
  } else {
    stub = G<uint>(0x06014750 + 4 * uint(param_1 - 0x40));
  }
  CodeRef{G<uint>(0x06000300)}(param_1, stub);
}

// 0x0600f220: peripheral library init: mode 0 = SMPC status only, 1 = peripherals, 2 = status then peripherals;
// sets the record buffers (records x (size + 2) bytes, three of them at work), installs the SMPC handler on vector
// 0x47, unmasks it and issues the first INTBACK. 0 when INTBACK was issued, 1 when the SMPC was busy.
int f_0600f220(char mode, ushort records, uint size, int work, undefined1 interval)
{
  // The SH-2 code masks interrupts (SR I = 15) around the handler install; the port has nothing to mask.
  G<byte>(0x06017a61) = 0;
  G<byte>(0x06017a4c) = 0;
  G<int>(0x06017ac0) = 0;
  G<byte>(0x06017a63) = 0;
  G<byte>(0x06017a64) = 0;
  G<byte>(0x06017a65) = 0xf0;
  G<byte>(0x20100079) = 0;
  G<byte>(0x2010007b) = 0;
  G<byte>(0x2010007f) = 0;
  G<byte>(0x2010007d) = 0;
  G<char>(0x06017a67) = mode;
  byte m = G<byte>(0x06017a67);
  if (m == 0) {
    G<byte>(0x06017a63) = 1;
    G<byte>(0x06017a64) = 0;
    G<byte>(0x06017a60) = 0;
    f_0600f1c8(0x47, 0x0600f5fe);
    CodeRef{G<uint>(0x06000344)}(0xffffff7f, 0);
    G<byte>(0x06017ad0) = 0;
    return f_0600fce6();
  }
  if (m == 1) {
    G<byte>(0x06017a63) = 0;
    G<byte>(0x06017a64) = 8;
  } else if (m == 2) {
    G<byte>(0x06017a63) = 1;
    G<byte>(0x06017a64) = 8;
    G<byte>(0x06017a98) = 0;
  }
  G<byte>(0x06017a6c) = byte(size);
  G<ushort>(0x06017a6a) = records;
  G<byte>(0x06017a68) = interval;
  G<int>(0x06017a70) = work;
  G<int>(0x06017a78) = 0;
  if (G<byte>(0x06017a6c) > 0xf) {
    G<byte>(0x06017a64) = byte(G<byte>(0x06017a64) | 0x50);
  }
  G<uint>(0x06017aa8) = 0x06017a99;
  G<uint>(0x06017a50) = 0x06017aa0;
  G<uint>(0x06017ab8) = 0x06017aac;
  G<uint>(0x06017ab4) = 0x06017ab0;
  G<byte>(0x06017ab0) = 0xf0;
  G<byte>(G<uint>(0x06017ab4) + 1) = 0;
  G<byte>(G<uint>(0x06017ab4) + 2) = 0xf0;
  G<byte>(G<uint>(0x06017ab4) + 3) = 0;
  G<int>(0x06017a7c) = G<int>(0x06017a70);
  uint bytes = record_stride() * uint(G<ushort>(0x06017a6a));
  G<uint>(0x06017a80) = G<uint>(0x06017a70) + bytes;
  G<uint>(0x06017a88) = bytes * 2 + G<uint>(0x06017a70);
  G<byte>(0x06017a62) = 0;
  f_0600fc92();
  f_0600f1c8(0x47, 0x0600f5fe);
  CodeRef{G<uint>(0x06000344)}(0xffffff7f, 0);
  G<byte>(0x06017ad0) = 0;
  return f_0600fce6();
}

// 0x0600f3e4: per-field peripheral read: track the SMPC reset button, every interval fields swap the record
// buffers, hand the finished ones to the caller (data and status), and issue the next INTBACK (its result);
// 0 between intervals, 1 (data = 0) in status-only mode
undefined4 f_0600f3e4(Ptr<undefined4> param_1, Ptr<int> param_2)
{
  byte mode = G<byte>(0x06017a67);
  if (mode != 1 && mode != 2) {
    *param_1 = 0;
    return 1;
  }
  if ((G<byte>(kSr) & 0x10) == 0x10) {
    G<int>(0x06017ac0) = G<int>(0x06017ac0) + 1;
    if (G<int>(0x06017ac0) >= 3) {
      G<byte>(0x06017a4c) = 1;
      G<int>(0x06017ac0) = G<int>(0x06017ac0) - 1;
    }
  } else {
    G<byte>(0x06017a4c) = 0;
    G<int>(0x06017ac0) = 0;
  }
  if (G<int>(0x06017a78) < int(G<byte>(0x06017a68))) {
    G<int>(0x06017a78) = G<int>(0x06017a78) + 1;
    return 0;
  }
  G<int>(0x06017a78) = 0;
  byte state = G<byte>(0x06017ad0);
  if (G<int>(0x06017a74) == 0 || G<byte>(0x06017ad0) == 2 || G<byte>(0x06017ad0) == 3) {
    if (state == 4) {
      G<byte>(0x06017ad0) = 0;
    } else {
      G<byte>(0x06017ad0) = 4;
    }
    if (G<byte>(0x06017ad0) == 0) {
      G<byte>(0x06017a61) = byte(G<byte>(0x06017a61) + 1);
    }
    if (G<byte>(0x06017a61) < 3) {
      f_0600fe08();
    } else {
      if (G<byte>(0x06017ae1) == 1) {
        f_0600fdec(0xf);
      }
      if (G<int>(0x06017ad4) > 0) {
        G<int>(0x06017ac8) = G<int>(0x06017ac8) + 1;
      }
      f_0600fd8e();
      for (; G<int>(0x06017ac8) < 2; G<int>(0x06017ac8) = G<int>(0x06017ac8) + 1) {
        G<byte>(uint(G<int>(0x06017ac8)) * 2 + G<uint>(0x06017ab8)) = 0xf0;
        G<byte>(uint(G<int>(0x06017ac8)) * 2 + G<uint>(0x06017ab8) + 1) = 0;
      }
      G<byte>(0x06017a61) = byte(G<byte>(0x06017a61) - 1);
    }
  } else {
    if (state != 4) {
      G<byte>(0x06017a61) = 0;
    }
    G<byte>(0x06017ad0) = 0;
  }
  if (G<byte>(0x06017a98) == 1) {
    G<byte>(0x06017a62) = 1;
    G<uint>(0x06017a84) = G<uint>(0x06017aa8);
    G<uint>(0x06017aa8) = G<uint>(0x06017a50);
    G<uint>(0x06017a50) = G<uint>(0x06017a84);
  } else {
    G<byte>(0x06017a62) = 0;
  }
  G<uint>(0x06017abc) = G<uint>(0x06017ab8);
  G<uint>(0x06017ab8) = G<uint>(0x06017ab4);
  G<uint>(0x06017ab4) = G<uint>(0x06017abc);
  G<uint>(0x06017a84) = G<uint>(0x06017a80);
  G<uint>(0x06017a80) = G<uint>(0x06017a7c);
  G<uint>(0x06017a7c) = G<uint>(0x06017a84);
  *param_1 = G<uint>(0x06017a84);
  *param_2 = G<int>(0x06017ab4);
  f_0600fc92();
  return f_0600fce6();
}

// 0x0600f5fe: SMPC interrupt handler (vector 0x47): parse the INTBACK output registers into the status block (mode
// 0), the 7 status bytes (mode 2, first phase) or the peripheral records (port headers, peripheral headers and data,
// continued across phases), then answer the SMPC with continue or break in IREG0
void f_0600f5fe()
{
  Ref<byte> state = G<byte>(0x06017ad0);
  Ref<uint> cursor = G<uint>(0x06017ac4);  // the OREG being read (a Saturn address)
  Ref<int> left = G<int>(0x06017ad4);      // peripherals left on the current port
  Ref<uint> last_left = G<uint>(0x06017ad8);
  Ref<int> port = G<int>(0x06017ac8);
  Ref<byte> data_size = G<byte>(0x06017add);
  Ref<byte> keep_size = G<byte>(0x06017adc);
  Ref<byte> skip = G<byte>(0x06017adf);
  Ref<byte> carry = G<byte>(0x06017ade);
  Ref<byte> want_header = G<byte>(0x06017ae0);
  Ref<byte> want_size = G<byte>(0x06017ae1);
  Ref<byte> have_size = G<byte>(0x06017ae2);
  Ref<byte> copying = G<byte>(0x06017ae3);
  Ref<byte> store_data = G<byte>(0x06017ae4);
  Ref<byte> skipping = G<byte>(0x06017ae5);
  byte mode = 0;
  uint end = 0;
  byte s = state;
  if (s == 4) goto reply;
  if (s == 1 || s == 0 || s == 3) {
    state = 3;
    goto reply;
  }
  mode = G<byte>(0x06017a67);
  if (mode == 0) {
    G<byte>(0x06017a54) = G<byte>(0x20100031);
    G<byte>(0x06017a55) = G<byte>(0x20100033);
    G<ushort>(0x06017a56) = ushort((uint(G<byte>(0x20100035)) << 8) | G<byte>(0x20100037));
    G<uint>(0x06017a58) = (uint(G<byte>(0x20100039)) << 24) | (uint(G<byte>(0x2010003b)) << 16) |
                          (uint(G<byte>(0x2010003d)) << 8) | uint(G<byte>(0x2010003f));
    G<byte>(0x06017a5c) = G<byte>(kOreg0);
    G<byte>(0x06017a60) = 1;
    return;
  }
  if (mode == 2) {
    if (G<byte>(0x06017a98) == 0) {
      if ((G<byte>(kSr) & 0x80) == 0x80) goto fail;
      for (uint i = 0; i < 7; i++) {
        G<byte>(G<uint>(0x06017aa8) + i) = G<byte>(kOreg0 + (7 - i) * 2);
      }
      G<byte>(0x06017a98) = 1;
      state = 2;
      goto reply;
    }
  } else if (mode != 1) {
    goto reply;
  }

  // Peripheral data: the first phase (SR 0xc0 with no port read yet) or a continued one (SR 0x80).
  if (!(((G<byte>(kSr) & 0xc0) == 0xc0 && G<int>(0x06017acc) == 0) ||
        ((G<byte>(kSr) & 0xc0) == 0x80 && G<int>(0x06017acc) != 0))) {
    goto fail;
  }
  state = 0;
  cursor = kOreg0;
  while (port < 2) {
    if (left <= 0) {
      // Port header: connected count in the low nibble.
      left = int(G<byte>(cursor) & 0xf);
      G<byte>(uint(port.get()) * 2 + G<uint>(0x06017ab8)) = byte(G<byte>(cursor) & 0xf0);
      G<byte>(uint(port.get()) * 2 + G<uint>(0x06017ab8) + 1) = byte(G<byte>(cursor) & 0xf);
      G<int>(0x06017acc) = G<int>(0x06017acc) + 1;
      if (left != 0) {
        want_header = 1;
      } else if (G<byte>(cursor) != 0xff) {
        G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
      }
      cursor = cursor + 2;
      f_0600fbc8();
      if (state == 2) goto reply;
    }
    last_left = 0;
    while (left > 0) {
      if (uint(left.get()) == last_left.get()) {
        state = 3;
        break;
      }
      last_left = uint(left.get());
      if (want_header == 1) {
        want_header = 0;
        if ((G<byte>(cursor) & 0xf0) == 0xf0) {
          f_0600fdd2(byte(G<byte>(cursor) & 0xf0));
          f_0600fdec(byte(G<byte>(cursor) & 0xf));
          G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
          f_0600fbb0();
          if (state == 1) break;
          want_header = 1;
          left = left - 1;
        } else {
          byte type;
          if ((G<byte>(cursor) & 0xf0) == 0xe0 && G<byte>(cursor) == 0xe3) {
            type = 0x20;
          } else {
            type = byte(G<byte>(cursor) & 0xf0);
          }
          f_0600fdd2(type);
          if ((G<byte>(cursor) & 0xf) == 0) {
            want_size = 1;
          } else {
            data_size = byte(G<byte>(cursor) & 0xf);
          }
          have_size = 1;
        }
        cursor = cursor + 2;
        f_0600fbc8();
        if (state == 2) break;
      }
      if (want_size == 1) {
        want_size = 0;
        data_size = G<byte>(cursor);
        cursor = cursor + 2;
        f_0600fbc8();
        if (state == 2) break;
      }
      if (have_size == 1) {
        have_size = 0;
        f_0600fdec(data_size);
        if (data_size < G<byte>(0x06017a6c)) {
          keep_size = data_size.get();
        } else {
          keep_size = G<byte>(0x06017a6c);
        }
        // An unsigned compare of the sign-extended bytes in the SH-2 code (always true: keep <= size).
        if (uint(int(sbyte(data_size.get()))) >= uint(int(sbyte(keep_size.get())))) {
          if (cursor + uint(data_size) * 2 <= kSr) {
            G<byte>(0x06017a8c) = 2;
            G<uint>(0x06017a90) = cursor.get();
            cursor = cursor + uint(data_size) * 2;
            store_data = 1;
          } else {
            skipping = 1;
            if (cursor + uint(keep_size) * 2 > kSr) {
              copying = 1;
              skip = byte(data_size - keep_size);
              carry = byte(keep_size - byte(int(kSr - cursor) / 2));
              f_0600fc14(kSr);
              state = 2;
              break;
            }
            store_data = 1;
            skip = byte(data_size - byte(int(kSr - cursor) / 2));
            G<byte>(0x06017a8c) = 2;
            G<uint>(0x06017a90) = cursor.get();
            cursor = kSr;
          }
        }
      }
      if (copying == 1) {
        copying = 0;
        if (carry > 0x20) {
          copying = 1;
          carry = byte(carry - 0x20);
          end = kSr;
        } else {
          store_data = 1;
          end = kOreg0 + uint(carry) * 2;
          carry = 0;
        }
        while (cursor < end) {
          G<byte>(G<uint>(0x06017a94)) = G<byte>(cursor);
          G<uint>(0x06017a94) = G<uint>(0x06017a94) + 1;
          cursor = cursor + 2;
        }
        if (copying == 1) {
          f_0600fbc8();
          if (state == 2) break;
        }
      }
      if (store_data == 1) {
        store_data = 0;
        f_0600fc4a();
        G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
        f_0600fbb0();
        if (state == 1) break;
        if (skipping == 0) {
          left = left - 1;
          want_header = 1;
        }
        f_0600fbc8();
        if (state == 2) break;
      }
      if (skipping == 1) {
        skipping = 0;
        if (cursor + uint(skip) * 2 > kSr) {
          skipping = 1;
          skip = byte(skip - byte(int(kSr - cursor) / 2));
          cursor = kSr;
        } else {
          cursor = cursor + uint(skip) * 2;
          want_header = 1;
          left = left - 1;
          skip = 0;
        }
        f_0600fbc8();
        if (state == 2) break;
      }
    }
    if (left <= 0) {
      port = port + 1;
    }
    if (state != 0) goto reply;
  }
  goto reply;

fail:
  state = 3;
reply:
  s = state;
  if (s == 2) {
    // More data: continue (IREG0 bit 7 toggled each phase).
    G<byte>(0x06017a66) = byte(~G<byte>(0x06017a66));
    G<byte>(kIreg0) = byte(G<byte>(0x06017a66) & 0x80);
  } else if (s <= 4) {
    // Done or failed: break.
    G<byte>(kIreg0) = byte((G<byte>(0x06017a66) & 0x80) | 0x40);
  }
}

// 0x0600fbb0: flag the records full (state 1) once the record count reaches the buffer's capacity
void f_0600fbb0()
{
  if (int(uint(G<ushort>(0x06017a6a))) <= G<int>(0x06017a74)) {
    G<byte>(0x06017ad0) = 1;
  }
}

// 0x0600fbc8: past the last output register with more data pending (SR PDE): state 2 (ask for the next phase)
void f_0600fbc8()
{
  if (G<uint>(0x06017ac4) >= kSr && (G<byte>(kSr) & 0x20) == 0x20) {
    G<byte>(0x06017ad0) = 2;
  }
}

// 0x0600fc14: start a peripheral's data that spans phases: copy the output registers up to end into the carry
// buffer (0x06017a88), one byte per register
void f_0600fc14(uint end)
{
  G<uint>(0x06017a90) = G<uint>(0x06017a88);
  G<uint>(0x06017a94) = G<uint>(0x06017a88);
  G<byte>(0x06017a8c) = 1;
  for (; G<uint>(0x06017ac4) < end; G<uint>(0x06017ac4) = G<uint>(0x06017ac4) + 2) {
    G<byte>(G<uint>(0x06017a94)) = G<byte>(G<uint>(0x06017ac4));
    G<uint>(0x06017a94) = G<uint>(0x06017a94) + 1;
  }
}

// 0x0600fc4a: copy the current peripheral's data (keep_size bytes, every a8c-th byte from 0x06017a90) into its record
void f_0600fc4a()
{
  for (uint i = 0; i < G<byte>(0x06017adc); i++) {
    G<undefined1>(record_stride() * uint(G<int>(0x06017a74)) + G<uint>(0x06017a80) + i + 2) =
        G<undefined1>(G<uint>(0x06017a90) + uint(G<byte>(0x06017a8c)) * i);
  }
}

// 0x0600fc92: reset the parser for a new INTBACK (flags, counts, both port headers to "nothing connected")
void f_0600fc92()
{
  G<byte>(0x06017ae0) = 1;
  G<byte>(0x06017ae1) = 0;
  G<byte>(0x06017ae2) = 0;
  G<byte>(0x06017ae3) = 0;
  G<byte>(0x06017ae4) = 0;
  G<byte>(0x06017ae5) = 0;
  G<byte>(0x06017a98) = 0;
  G<int>(0x06017a74) = 0;
  G<int>(0x06017ac8) = 0;
  G<int>(0x06017acc) = 0;
  G<int>(0x06017ad4) = 0;
  G<byte>(0x06017a66) = 0;
  G<byte>(G<uint>(0x06017ab8)) = 0xf0;
  G<byte>(G<uint>(0x06017ab8) + 1) = 0;
  G<byte>(G<uint>(0x06017ab8) + 2) = 0xf0;
  G<byte>(G<uint>(0x06017ab8) + 3) = 0;
}

// 0x0600fce6: issue INTBACK (IREG0-2 from 0x06017a63..65) unless one is pending or the SMPC is busy; 0 when issued
undefined4 f_0600fce6()
{
  if (G<byte>(0x06017ad0) == 4) {
    return 1;
  }
  G<byte>(0x06017ad0) = 3;
  if ((G<byte>(kSf) & 1) == 1) {
    return 1;
  }
  G<byte>(kSf) = 1;
  G<byte>(kIreg0) = G<byte>(0x06017a63);
  G<byte>(0x20100003) = G<byte>(0x06017a64);
  G<byte>(0x20100005) = G<byte>(0x06017a65);
  G<byte>(kComreg) = 0x10;
  G<byte>(0x06017ad0) = 2;
  return 0;
}

// 0x0600fd8e: fill the current port's remaining peripherals with "nothing connected" records (0xf0, 0x0f)
void f_0600fd8e()
{
  while (G<int>(0x06017ad4) > 0 && G<int>(0x06017a74) < int(uint(G<ushort>(0x06017a6a)))) {
    f_0600fdd2(0xf0);
    f_0600fdec(0xf);
    G<int>(0x06017ad4) = G<int>(0x06017ad4) - 1;
    G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
  }
}

// 0x0600fdd2: set the current record's type byte
void f_0600fdd2(undefined1 param_1)
{
  G<undefined1>(record_stride() * uint(G<int>(0x06017a74)) + G<uint>(0x06017a80)) = param_1;
}

// 0x0600fdec: set the current record's size byte
void f_0600fdec(undefined1 param_1)
{
  G<undefined1>(record_stride() * uint(G<int>(0x06017a74)) + G<uint>(0x06017a80) + 1) = param_1;
}

// 0x0600fe08: after a failed read, rebuild the new records from the previous ones (both ports, through 0x0600fe4e)
undefined1 f_0600fe08()
{
  SatStack frame;
  Ptr<int> ctx = frame.alloc<int>(6);
  ctx[0] = G<int>(0x06017a80);
  ctx[1] = G<int>(0x06017a7c);
  ctx[2] = G<int>(0x06017ab8);
  ctx[3] = G<int>(0x06017ab4);
  ctx[4] = G<int>(0x06017a74);
  ctx[5] = G<int>(0x06017acc);
  undefined1 result = undefined1(f_0600fe4e(ctx));
  if (result != 0) {
    result = undefined1(f_0600fe4e(ctx));
  }
  return result;
}

// 0x0600fe4e: one port of 0x0600fe08: ctx = {new records, old records, new port header, old port header, records
// already done, ports read}; copy the old port's records, pad with "nothing connected"; 0 when the buffer is full
undefined4 f_0600fe4e(Ptr<int> param_1)
{
  uint src_index;
  uint dst_index;
  int copy;
  int fill;
  if (param_1[5] < 1) {
    G<undefined1>(uint(param_1[2].get())) = G<undefined1>(uint(param_1[3].get()));
    G<undefined1>(uint(param_1[2].get()) + 1) = G<undefined1>(uint(param_1[3].get()) + 1);
  } else {
    param_1[5] = param_1[5] - 1;
  }
  uint new_count = G<byte>(uint(param_1[2].get()) + 1);
  if (param_1[4] < int(new_count)) {
    dst_index = uint(param_1[4].get());
    uint old_count = G<byte>(uint(param_1[3].get()) + 1);
    if (old_count < new_count) {
      if (param_1[4] < int(old_count)) {
        src_index = uint(param_1[4].get());
        copy = int(old_count - src_index);
        fill = int(new_count - old_count);
      } else {
        copy = 0;
        fill = int(new_count - uint(param_1[4].get()));
        src_index = old_count;
      }
    } else {
      fill = 0;
      src_index = uint(param_1[4].get());
      copy = int(new_count - src_index);
    }
    param_1[4] = 0;
  } else {
    copy = 0;
    fill = 0;
    src_index = G<byte>(uint(param_1[3].get()) + 1);
    dst_index = new_count;
    param_1[4] = param_1[4] - int(dst_index);
  }
  for (;;) {
    if (copy < 1) {
      for (;;) {
        if (fill < 1) {
          param_1[0] = int(uint(param_1[0].get()) + record_stride() * uint(G<byte>(uint(param_1[2].get()) + 1)));
          param_1[1] = int(uint(param_1[1].get()) + record_stride() * uint(G<byte>(uint(param_1[3].get()) + 1)));
          param_1[2] = param_1[2] + 2;
          param_1[3] = param_1[3] + 2;
          return 1;
        }
        G<undefined1>(record_stride() * dst_index + uint(param_1[0].get())) = 0xf0;
        G<undefined1>(record_stride() * dst_index + uint(param_1[0].get()) + 1) = 0xf;
        G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
        if (int(uint(G<ushort>(0x06017a6a))) <= G<int>(0x06017a74)) break;
        fill = fill - 1;
        dst_index = dst_index + 1;
      }
      return 0;
    }
    G<undefined1>(record_stride() * dst_index + uint(param_1[0].get())) =
        G<undefined1>(record_stride() * src_index + uint(param_1[1].get()));
    G<undefined1>(record_stride() * dst_index + uint(param_1[0].get()) + 1) =
        G<undefined1>(record_stride() * src_index + uint(param_1[1].get()) + 1);
    for (int i = 0; i < int(uint(G<byte>(0x06017a6c))); i++) {
      G<undefined1>(uint(param_1[0].get()) + record_stride() * dst_index + uint(i) + 2) =
          G<undefined1>(uint(param_1[1].get()) + record_stride() * src_index + uint(i) + 2);
    }
    G<int>(0x06017a74) = G<int>(0x06017a74) + 1;
    if (int(uint(G<ushort>(0x06017a6a))) <= G<int>(0x06017a74)) break;
    src_index = src_index + 1;
    dst_index = dst_index + 1;
    copy = copy - 1;
  }
  return 0;
}

}  // namespace spe::game
