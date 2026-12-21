// Ported from the decompiled main program (docs/porting.md): functions at 0x06010000-0x06010FFF, in address order.
#include "game/functions.h"

#include <optional>

namespace spe::game {

namespace {

// The LZ decoder's state (0x06017aec-0x06017b17), shared by 0x06010080, 0x0601071c and 0x0601075a.
Ref<uint> lz_out() { return G<uint>(0x06017aec); }      // write position
Ref<uint> lz_end() { return G<uint>(0x06017af0); }      // end of the output
Ref<ushort> lz_mode() { return G<ushort>(0x06017af4); } // header bit 0: 1 = lengths +1 with a long form, 0 = +2
Ref<ushort> lz_groups() { return G<ushort>(0x06017af6); } // 16-item groups left
Ref<int> lz_item() { return G<int>(0x06017af8); }       // item in the current group
Ref<int> lz_last() { return G<int>(0x06017afc); }       // items in the last group - 1
Ref<int> lz_state() { return G<int>(0x06017b00); }
Ref<int> lz_trim() { return G<int>(0x06017b04); }       // bytes taken back off the end
Ref<int> lz_final() { return G<int>(0x06017b08); }      // set while the last group runs
Ref<ushort> lz_flags() { return G<ushort>(0x06017b10); }
Ref<ushort> lz_bit() { return G<ushort>(0x06017b12); }
Ref<ushort> lz_word() { return G<ushort>(0x06017b14); }
Ref<ushort> lz_count() { return G<ushort>(0x06017b16); }

// A back reference of `length` bytes (cut to the room left) from the distance in the item word's low 12 bits,
// copied a byte at a time so that it may overlap what it writes.
void lz_copy(int length)
{
  const int room = int(lz_end() - lz_out());
  lz_count() = ushort(length < room ? length : room);
  uint from = lz_out() - (lz_word() & 0xfffu);
  uint to = lz_out();
  for (ushort n = lz_count(); n != 0; --n) G<uchar>(to++) = G<uchar>(from++).get();
  lz_out() = lz_out() + lz_count();
}

// After an item: the end of the last group (the trim taken off when `trim`), else the next item or group.
std::optional<int> lz_next(bool trim)
{
  if (lz_final() != 0 && lz_item() == lz_last()) {
    if (trim) lz_out() = lz_out() - uint(lz_trim().get());
    return 0;
  }
  lz_bit() = ushort(lz_bit() << 1);
  lz_item() = lz_item() + 1;
  if (lz_item() < 16) {
    lz_state() = 0;
    return std::nullopt;
  }
  lz_groups() = ushort(lz_groups() - 1);
  lz_state() = lz_groups() != 0 ? 2 : 11;
  return std::nullopt;
}

// One item from the item word (0x060101a6 and 0x06010472): a literal byte pair when its flag bit is set, a run of
// the last byte (word + 3) when the top nibble is 0, else a back reference of nibble + `extra` bytes.
std::optional<int> lz_item_body(int extra)
{
  if ((lz_flags() & lz_bit()) != 0) {
    G<uchar>(lz_out()) = uchar(lz_word() >> 8);
    lz_out() = lz_out() + 1;
    if (lz_out() >= lz_end()) {
      if (lz_item() != lz_last()) return -1;
      if (lz_trim() == 0) return -1;
      return 0;
    }
    G<uchar>(lz_out()) = uchar(lz_word());
    lz_out() = lz_out() + 1;
  } else if ((lz_word() & 0xf000) == 0) {
    const int room = int(lz_end() - lz_out());
    const int length = int(lz_word()) + 3;
    lz_count() = ushort(length < room ? length : room);
    f_06009174(Ptr<undefined1>(lz_out().get()), G<uchar>(lz_out() - 1), lz_count());
    lz_out() = lz_out() + lz_count();
  } else {
    lz_copy(int(lz_word() >> 12) + extra);
  }
  return lz_next(true);
}

}  // namespace

// 0x06010080: the resumable LZ decoder: decodes param_2 bytes from param_1 to the write position at 0x06017aec
// (state kept between calls, so the input may come in pieces); returns the room left in the output, 0 at the end
// of the data, -1 when busy or on an overflow. Header: a mode word (bit 0) and a group count; each group is a flag
// word (LSB first) and 16 items; then a trim byte and the item count of a last group.
int f_06010080(Ptr<ushort> param_1, int param_2)
{
  if (G<int>(0x06017b0c) != 0) {
    return -1;
  }
  G<int>(0x06017b0c) = 1;
  SatStack frame;
  Ptr<uint> cursor = frame.alloc<uint>();  // its address goes to the fast decoders
  *cursor = param_1.addr;
  const uint end = param_1.addr + uint(param_2);
  for (;;) {
    const int remaining = int(end - *cursor);
    if (remaining < 1) {
      G<int>(0x06017b0c) = 0;
      return int(lz_end() - lz_out());
    }
    const uint c = *cursor;
    std::optional<int> done;
    switch (uint(lz_state().get())) {
    case 0:  // an item word
      if (remaining == 1) {
        lz_word() = ushort(G<uchar>(c) << 8);
        *cursor = c + 1;
        lz_state() = 4;
        break;
      }
      lz_word() = ushort((G<uchar>(c) << 8) | G<uchar>(c + 1));
      *cursor = c + 2;
      if (lz_mode() == 0) {
        done = lz_item_body(2);
      } else if ((lz_word() & 0xf000) == 0x1000 && (lz_flags() & lz_bit()) == 0) {
        lz_state() = 3;
      } else {
        done = lz_item_body(1);
      }
      break;
    case 1:
      done = lz_item_body(1);
      break;
    case 2:  // a group's flag word, or whole groups at once while 50 bytes or more are left
      if (remaining >= 50) {
        const int groups = lz_groups();
        const uint limit = end - 50;
        int left;
        if (lz_mode() != 0) {
          left = f_06017d60(P<undefined4>(0x06017aec), Ptr<undefined4>(cursor), Ptr<char>(limit), groups);
        } else {
          left = f_06017e1e(P<undefined4>(0x06017aec), Ptr<undefined4>(cursor), Ptr<char>(limit), groups);
        }
        lz_groups() = ushort(left);
        if (lz_groups() == 0) {
          lz_state() = 11;
        }
      } else if (remaining == 1) {
        lz_flags() = ushort(G<uchar>(c) << 8);
        *cursor = c + 1;
        lz_state() = 6;
      } else {
        lz_flags() = ushort((G<uchar>(c) << 8) | G<uchar>(c + 1));
        lz_item() = 0;
        lz_bit() = 1;
        *cursor = c + 2;
        lz_state() = 0;
      }
      break;
    case 3:  // the long form's length byte: byte + 17
      *cursor = c + 1;
      lz_copy(int(G<uchar>(c)) + 17);
      done = lz_next(false);
      break;
    case 4:  // the item word's second byte
      lz_word() = ushort(lz_word() | G<uchar>(c));
      *cursor = c + 1;
      if (lz_mode() == 0) {
        done = lz_item_body(2);
      } else if ((lz_word() & 0xf000) == 0x1000 && (lz_flags() & lz_bit()) == 0) {
        lz_state() = 3;
      } else {
        done = lz_item_body(1);
      }
      break;
    case 5:
      done = lz_item_body(2);
      break;
    case 6:  // the flag word's second byte
      lz_flags() = ushort(lz_flags() | G<uchar>(c));
      lz_item() = 0;
      lz_bit() = 1;
      *cursor = c + 1;
      lz_state() = 0;
      break;
    case 7:  // the mode word
      if (remaining == 1) {
        lz_mode() = ushort(G<uchar>(c) << 8);
        *cursor = c + 1;
        lz_state() = 9;
        break;
      }
      lz_mode() = ushort(((G<uchar>(c) << 8) | G<uchar>(c + 1)) & 1);
      *cursor = c + 2;
      if (int(end - *cursor) <= 0) {
        lz_state() = 8;
        break;
      }
      [[fallthrough]];
    case 8: {  // the group count
      const uint g = *cursor;
      if (int(end - g) == 1) {
        lz_groups() = ushort(G<uchar>(g) << 8);
        *cursor = g + 1;
        lz_state() = 10;
        break;
      }
      lz_groups() = ushort((G<uchar>(g) << 8) | G<uchar>(g + 1));
      *cursor = g + 2;
      lz_state() = lz_groups() != 0 ? 2 : 11;
      break;
    }
    case 9:
      lz_mode() = ushort(lz_mode() | G<uchar>(c));
      *cursor = c + 1;
      lz_state() = 8;
      lz_mode() = ushort(lz_mode() & 1);
      break;
    case 10:
      lz_groups() = ushort(lz_groups() | G<uchar>(c));
      *cursor = c + 1;
      lz_state() = lz_groups() != 0 ? 2 : 11;
      break;
    case 11:  // the trim byte
      lz_trim() = int(G<uchar>(c));
      *cursor = c + 1;
      if (int(end - *cursor) <= 0) {
        lz_state() = 12;
        break;
      }
      [[fallthrough]];
    case 12: {  // the last group's item count: none ends the data
      const uint g = *cursor;
      lz_last() = int(G<uchar>(g)) - 1;
      *cursor = g + 1;
      if (lz_last() < 0) {
        lz_out() = lz_out() - uint(lz_trim().get());
        return 0;
      }
      lz_final() = 1;
      lz_state() = 2;
      break;
    }
    default:  // no state above 12 is ever set; the game spins here
      break;
    }
    if (done) {
      return *done;
    }
  }
}

// 0x0601071c: set up the stream parser state (read position, end position, mode 7) and parse the first block
void f_0601071c(Ptr<ushort> param_1, int param_2, int param_3, int param_4)
{
  G<int>(0x06017aec) = param_3;
  G<int>(0x06017af0) = param_4 + param_3;
  G<undefined2>(0x06017af6) = 0x7fff;
  G<undefined4>(0x06017b04) = 0;
  G<undefined4>(0x06017afc) = 0xf;
  G<undefined4>(0x06017b08) = 0;
  G<undefined4>(0x06017b0c) = 0;
  G<undefined4>(0x06017b00) = 7;
  G<int>(0x06017ae8) = param_3;
  f_06010080(param_1, param_2);
  return;
}

// 0x0601074e: the decoder's write position rounded up to a multiple of 4
uint f_0601074e()
{
  return (G<uint>(0x06017aec) + 3U) & 0xfffffffc;
}

// 0x0601075a: read the stream position word at 0x06017aec
undefined4 f_0601075a()
{
  return G<undefined4>(0x06017aec);
}

// 0x06010760: bytes decoded so far (write position minus the start at 0x06017ae8)
int f_06010760()
{
  return G<int>(0x06017aec) - G<int>(0x06017ae8);
}

// 0x06010794: consume the next block header fields from the cursor param_1, by stage (word counter at 0x06017b2c
// counts in bytes, limit at 0x06017b30)
void f_06010794(Ptr<int> param_1)
{
  uint stage = G<uint>(0x06017b20);
  if (stage == 0) {
    G<int>(0x06017b60) = *param_1;
    G<uint>(0x06017b64) = (G<int>(0x06017b60) + 3U) & 0xfffffffc;
    G<int>(0x06017b20) = 1;
    G<int>(0x06017b2c) = G<int>(0x06017b2c) + 4;
    if (G<int>(0x06017b30) <= G<int>(0x06017b2c)) {
      return;
    }
    param_1 = param_1 + 1;
    stage = 1;
  }
  if (stage == 1) {
    G<undefined1>(0x06017b68) = *(Ptr<undefined1>)param_1;
    G<undefined1>(0x06017b69) = *(Ptr<undefined1>)((int)param_1 + 1);
    G<int>(0x06017b20) = 2;
    G<int>(0x06017b2c) = G<int>(0x06017b2c) + 4;
    if (G<int>(0x06017b30) <= G<int>(0x06017b2c)) {
      return;
    }
    param_1 = param_1 + 1;
    stage = 2;
  }
  if (stage != 2) {
    return;
  }
  Ptr<undefined4> entry = P<undefined4>(0x06017b74) + G<int>(0x06017b58);
  if (*entry != 0) {
    G<undefined4>(0x06017b6c) = *entry;
  } else {
    G<undefined4>(0x06017b6c) = *param_1;
  }
  G<undefined4>(0x06017b70) = 0;
  G<uint>(0x06017b64) = G<uint>(0x06017b64) - 8;
  G<int>(0x06017b60) = G<int>(0x06017b60) - 8;
  G<int>(0x06017b2c) = G<int>(0x06017b2c) + 4;
  G<undefined4>(0x06017b20) = 4;
  return;
}

// 0x06010834: advance the slot counter; remember the last slot, and flag the end of the run when past the limit
void f_06010834()
{
  if (G<int>(0x06017b50) <= G<int>(0x06017b58)) {
    G<int>(0x06017b5c) = G<int>(0x06017b58);
  }
  G<int>(0x06017b58) = G<int>(0x06017b58) + 1;
  if (G<int>(0x06017b54) < G<int>(0x06017b58)) {
    G<undefined4>(0x06017b18) = 8;
    G<undefined4>(0x06014aa4) = 1;
  }
  return;
}

// 0x06010864: copy param_3 bytes from param_2 to param_1 in the widest units the alignment allows
void f_06010864(Ptr<undefined4> param_1, Ptr<undefined4> param_2, uint param_3)
{
  uint n;

  if ((((uint)param_1 & 1) == 0) && (((uint)param_2 & 1) == 0)) {
    if ((((uint)param_1 & 2) == 0) || (((uint)param_2 & 2) == 0)) {
      n = 0;
      if (param_3 >> 2 != 0) {
        do {
          n = n + 1;
          *param_1 = *param_2;
          param_1 = param_1 + 1;
          param_2 = param_2 + 1;
        } while (n < param_3 >> 2);
      }
      if ((param_3 & 2) != 0) {
        *(Ptr<undefined2>)param_1 = *(Ptr<undefined2>)param_2;
        param_2 = (Ptr<undefined4>)((int)param_2 + 2);
        param_1 = (Ptr<undefined4>)((int)param_1 + 2);
      }
      if ((param_3 & 1) != 0) {
        *(Ptr<undefined1>)param_1 = *(Ptr<undefined1>)param_2;
      }
    }
    else {
      n = 0;
      if (param_3 >> 1 != 0) {
        do {
          n = n + 1;
          *(Ptr<undefined2>)param_1 = *(Ptr<undefined2>)param_2;
          param_1 = (Ptr<undefined4>)((int)param_1 + 2);
          param_2 = (Ptr<undefined4>)((int)param_2 + 2);
        } while (n < param_3 >> 1);
      }
      if ((param_3 & 1) != 0) {
        *(Ptr<undefined1>)param_1 = *(Ptr<undefined1>)param_2;
      }
    }
    return;
  }
  f_060095b0(as<Ptr<undefined1>>(param_1), as<Ptr<undefined1>>(param_2), param_3);
  return;
}

// 0x060108e6: a block's decoder by its type byte: 1 the LZ decoder (restarted at the destination on the block's
// first piece), 2 the ADX sound bank reader, else a copy; returns the new destination (0 when the slot is before
// the selected range or there is no destination)
int f_060108e6(char param_1, undefined4 param_2, int param_3, int param_4, int param_5)
{
  if (G<int>(0x06017b58) < G<int>(0x06017b50) || param_3 == 0) {
    return 0;
  }
  switch (uchar(param_1)) {
  case 1:
    if (param_5 != 0) {
      f_0601071c(Ptr<ushort>(param_2), param_4, param_3, 0x7fffffff);
    } else {
      f_06010080(Ptr<ushort>(param_2), param_4);
    }
    return int(f_0601075a());
  case 2:
    return f_06013adc(param_2, param_3, param_4, param_5);
  default:
    f_06010864(Ptr<undefined4>(param_3), Ptr<undefined4>(param_2), uint(param_4));
    return param_4 + param_3;
  }
}

// 0x060109c8: parse the buffered bytes (0x06017b2c read, 0x06017b30 filled, buffer at 0x06017b24): the slot
// count (state 2), each slot's header (state 3) and its data through the block decoder (state 6)
void f_060109c8()
{
  for (;;) {
    const int pos = G<int>(0x06017b2c);
    if (G<int>(0x06017b30) <= pos) {
      G<int>(0x06017b2c) = 0;
      G<int>(0x06017b30) = 0;
      return;
    }
    const int at = pos + G<int>(0x06017b24);
    const int state = G<int>(0x06017b18);
    if (state == 2) {
      G<int>(0x06017b4c) = G<int>(G<uint>(0x06017b24)).get();
      int last = G<int>(0x06017b4c) - 1;
      if (G<int>(0x06017b54) < last) {
        last = G<int>(0x06017b54);
      }
      G<int>(0x06017b54) = last;
      G<int>(0x06017b2c) = G<int>(0x06017b2c) + (G<int>(0x06017b4c) + 1) * 4;
      G<int>(0x06017b20) = 0;
      G<int>(0x06017b18) = 3;
    } else if (state == 3) {
      if (G<int>(0x06017b54) < G<int>(0x06017b58)) {
        return;
      }
      f_06010794(Ptr<int>(at));
      if (G<int>(0x06017b20) == 4) {
        G<int>(0x06014aa8) = 1;
        G<int>(0x06017b18) = 6;
      }
    } else if (state == 6) {
      const int left = G<int>(0x06017b30) - G<int>(0x06017b2c);
      const char type = char(G<uchar>(0x06017b68).get());
      if (left < G<int>(0x06017b64)) {
        G<int>(0x06017b6c) = f_060108e6(type, uint(at), G<int>(0x06017b6c), left, G<int>(0x06014aa8));
        G<int>(0x06017b2c) = G<int>(0x06017b30).get();
        G<int>(0x06017b60) = G<int>(0x06017b60) - left;
        G<int>(0x06017b64) = G<int>(0x06017b64) - left;
      } else {
        G<int>(0x06017b6c) = f_060108e6(type, uint(at), G<int>(0x06017b6c), G<int>(0x06017b60), G<int>(0x06014aa8));
        G<int>(0x06017b2c) = G<int>(0x06017b2c) + G<int>(0x06017b64);
        G<int>(0x06017b64) = 0;
        G<int>(0x06017b60) = 0;
        G<int>(0x06017b20) = 0;
        G<int>(0x06017b18) = 3;
        f_06010834();
      }
      G<int>(0x06014aa8) = 0;
    } else {
      return;
    }
  }
}

// 0x06010b28: reset the stream state and its slot table, remembering the two callbacks param_1 and param_2
undefined4 f_06010b28(undefined4 param_1, undefined4 param_2)
{
  f_06010f5e();
  G<undefined4>(0x06017b2c) = 0;
  G<undefined4>(0x06017b30) = 0;
  G<undefined4>(0x06017b34) = 1;
  G<undefined4>(0x06017b38) = 0x800;
  G<undefined4>(0x06017b18) = 0;
  G<undefined4>(0x06017b1c) = 0;
  G<undefined4>(0x06014aa4) = 0;
  G<undefined4>(0x06017b4c) = 0;
  G<undefined4>(0x06017b50) = 0;
  G<undefined4>(0x06017b54) = 0;
  G<undefined4>(0x06017b58) = 0;
  G<undefined4>(0x06017b5c) = 0xffffffff;
  G<undefined4>(0x06017b24) = param_1;
  G<undefined4>(0x06017b28) = param_2;
  f_06010f9c();
  return 0;
}

// 0x06010b86: callback of the read run (param_2 is the state it is called with): sets the flag at 0x06017bf4 when
// that is -1; returns param_2
int f_06010b86(undefined4 param_1, int param_2)
{
  (void)param_1;
  if (param_2 == -1) {
    G<int>(0x06017bf4) = 1;
  }
  return param_2;
}

// 0x06010b96: start a run over all slots and pump the parser until the end is reached, a key bit is seen or 11 idle rounds pass
// The port's disc reads are instant; on the Saturn the seek alone spans fields, and the game's vblank work (the SCL
// write queue 0x0603AAD2 and its flip) runs before the first bytes land. One field here keeps that order (debt B0006).
int f_06010b96(undefined4 param_1)
{
  int iVar1;
  uint uVar2;
  int iVar3;

  wait_field();
  iVar1 = f_06010c58(param_1, 1);
  if ((iVar1 == 0) && (iVar1 = f_06010cf0(0, 0x7fffffff), iVar1 == 0)) {
    f_0600d12c(as<undefined4>(Ptr<code>(0x06010b86)), 0);
    iVar1 = 0;
    do {
      iVar3 = f_06010f42();
      if (iVar3 != 0) {
        return 0;
      }
      G<int>(0x06017bf4) = 0;
      f_06010d78();
      if (G<int>(0x06017bf4) == 1) {
        iVar1 = iVar1 + 1;
      }
      else {
        iVar1 = 0;
      }
      uVar2 = f_0600c456();
    } while (((uVar2 & 0x20) == 0) && (iVar1 < 0xb));
    iVar1 = -100;
  }
  return iVar1;
}

// 0x06010c58: open the named file and start reading it to the CD buffer (its size at 0x06017b3c), param_2
// sectors a round; 0 and the stream in state 1, or the name's error, -101 (no handle), -102 (a read error)
int f_06010c58(undefined4 param_1, int param_2)
{
  const int fid = f_0600c808(param_1);
  if (fid < 0) {
    return fid;
  }
  f_06010f5e();
  G<int>(0x06014aa0) = f_0600c8d4(fid);
  if (G<int>(0x06014aa0) == 0) {
    return -101;
  }
  G<int>(0x06017b3c) = f_06010ed4();
  // GFS_NwCdRead: the game goes on when it returns 0 or more; the stand-in completes the read and does not fail.
  f_0600cdc0(G<int>(0x06014aa0), G<int>(0x06017b3c));
  G<int>(0x06017b34) = param_2;
  G<int>(0x06017b38) = param_2 << 11;
  if (f_0600d0c8(G<int>(0x06014aa0), 1) < 0) {
    return -102;
  }
  G<int>(0x06017b2c) = 0;
  G<int>(0x06017b30) = 0;
  G<int>(0x06017b40) = 0;
  G<int>(0x06017b44) = 0;
  G<int>(0x06017b48) = 0;
  G<int>(0x06017b18) = 1;
  G<int>(0x06017b1c) = 1;
  G<int>(0x06014aa4) = 0;
  return 0;
}

// 0x06010cf0: select the slot range 0..param_2 (capped at 31) starting at param_1; 0 on success, -103 when the state forbids it
undefined4 f_06010cf0(int param_1, int param_2)
{
  if ((param_2 < param_1) || (0x1f < param_1)) {
    return 0xffffff99;
  }
  if (G<int>(0x06017b18) == 1) {
    if (G<int>(0x06017b1c) != 1) {
      return 0xffffff99;
    }
    if (0x1f < param_2) {
      param_2 = 0x1f;
    }
    G<int>(0x06017b58) = 0;
    G<int>(0x06017b18) = 2;
    G<int>(0x06017b1c) = 2;
    G<int>(0x06017b54) = param_2;
  }
  else {
    if ((G<int>(0x06017b18) != 8) || (param_1 < G<int>(0x06017b58))) {
      return 0xffffff99;
    }
    if (0x1f < param_2) {
      param_2 = 0x1f;
    }
    G<undefined4>(0x06014aa4) = 0;
    G<undefined4>(0x06017b20) = 0;
    G<int>(0x06017b18) = 3;
    G<int>(0x06017b54) = param_2;
  }
  G<undefined4>(0x06017b5c) = 0xffffffff;
  G<int>(0x06017b50) = param_1;
  return 0;
}

// 0x06010d78: the read pump: up to 0x06017b34 rounds of read a sector to the buffer (state 2), wait for it (3) and
// parse it (4); state 0 is the end of the file, 1 (opened, no range selected yet) only runs the read a step
void f_06010d78()
{
  const int stage = G<int>(0x06017b1c);
  if (stage == 0) {
    return;
  }
  if (stage == 1) {
    f_0600ced8(G<int>(0x06014aa0));
    return;
  }
  SatStack frame;
  Ptr<undefined4> stat = frame.alloc<undefined4>(3);  // [0] bytes read, [2] the read's state
  for (int round = 0; round < G<int>(0x06017b34); ++round) {
    int s = G<int>(0x06017b1c);
    if (s == 2) {
      f_0600cce2(G<int>(0x06014aa0), 1, G<int>(0x06017b30) + G<int>(0x06017b24), 0x800);
      G<int>(0x06017b1c) = 3;
      s = 3;
    }
    if (s == 3) {
      f_0600ced8(G<int>(0x06014aa0));
      f_0600ce4c(G<int>(0x06014aa0), stat + 2, stat);
      const int bytes = int(stat[0].get());
      if (bytes < 0x800 && G<int>(0x06017b40) + bytes < G<int>(0x06017b3c)) {
        return;
      }
      G<int>(0x06017b40) = G<int>(0x06017b40) + bytes;
      if (G<int>(0x06017b3c) <= G<int>(0x06017b40)) {
        f_0600c980(G<int>(0x06014aa0));
        G<int>(0x06014aa0) = 0;
      }
      G<int>(0x06017b30) = G<int>(0x06017b30) + bytes;
      G<int>(0x06017b1c) = 4;
      s = 4;
    }
    if (s == 4) {
      f_060109c8();
      if (G<int>(0x06017b2c) < G<int>(0x06017b30)) {
        return;
      }
      G<int>(0x06017b44) = G<int>(0x06017b44) + G<int>(0x06017b30);
      if (G<int>(0x06017b3c) <= G<int>(0x06017b44)) {
        G<int>(0x06017b1c) = 0;
        return;
      }
      G<int>(0x06017b1c) = 2;
    }
  }
}

// 0x06010ed4: size of the open item: (count - 1) * unit + remainder, or -103 when none is open
int f_06010ed4()
{
  if (G<int>(0x06014aa0) == 0) {
    return -0x67;
  }
  SatStack frame;
  Ptr<int> info = frame.alloc<int>(3);
  f_0600ca84(G<int>(0x06014aa0), info, info + 1, info + 2);
  return ((int)info[1].get() - 1) * (int)info[0].get() + (int)info[2].get();
}

// 0x06010f42: true when the slot limit has been passed by the last slot
undefined4 f_06010f42()
{
  if (G<int>(0x06017b54) <= G<int>(0x06017b5c)) {
    return 1;
  }
  return 0;
}

// 0x06010f58: the last slot seen (0x06017b5c)
undefined4 f_06010f58()
{
  return G<undefined4>(0x06017b5c);
}

// 0x06010f5e: close the open item (if any) and clear the state at 0x06017b1c
undefined4 f_06010f5e()
{
  if (G<int>(0x06014aa0) != 0) {
    f_0600c980(G<int>(0x06014aa0));
    G<int>(0x06014aa0) = 0;
  }
  G<undefined4>(0x06017b1c) = 0;
  return 0;
}

// 0x06010f82: store param_2 in slot param_1 (0..31) of the table at 0x06017b74; 0, or -103 for a bad slot
undefined4 f_06010f82(int param_1, undefined4 param_2)
{
  if (param_1 >= 0 && param_1 < 0x20) {
    P<undefined4>(0x06017b74)[param_1] = param_2;
    return 0;
  }
  return 0xffffff99;
}

// 0x06010f9c: clear the 32-word slot table at 0x06017b74
void f_06010f9c()
{
  Ptr<undefined4> puVar1 = P<undefined4>(0x06017b74);
  do {
    *puVar1 = 0;
    puVar1 = puVar1 + 1;
  } while (puVar1 < P<undefined4>(0x06017bf4));
  return;
}

// 0x06010fd0: two shorts from an angle count and a divisor, in the library's double arithmetic (the compiler's calls
// leave each operand pair on the stack; the second of a pair of operands comes first in the call's argument list).
// With a = 0x06009e98(2.0) and t = 0x060094ec(2 pi * param_1 / param_2): s = a - t, b = a - 1, root =
// 0x06009e98((s - b) * (b + s)), q = (s - root) / b; *param_3 = (short)(8192 * q) and *param_4 = (short)-(4096 * q * q)
void f_06010fd0(short param_1, int param_2, Ptr<short> param_3, Ptr<short> param_4)
{
  SatStack frame;
  Ptr<uint> two = frame.alloc<uint>(2);
  Ptr<uint> angle = frame.alloc<uint>(2);
  Ptr<uint> turn = frame.alloc<uint>(2);
  Ptr<uint> divisor = frame.alloc<uint>(2);
  Ptr<uint> ratio = frame.alloc<uint>(2);
  Ptr<uint> trig = frame.alloc<uint>(2);
  Ptr<uint> s = frame.alloc<uint>(2);
  Ptr<uint> two_again = frame.alloc<uint>(2);
  Ptr<uint> b = frame.alloc<uint>(2);
  Ptr<uint> sum = frame.alloc<uint>(2);
  Ptr<uint> diff = frame.alloc<uint>(2);
  Ptr<uint> prod = frame.alloc<uint>(2);
  Ptr<uint> root = frame.alloc<uint>(2);
  Ptr<uint> rem = frame.alloc<uint>(2);
  Ptr<uint> q = frame.alloc<uint>(2);
  Ptr<uint> scaled = frame.alloc<uint>(2);
  Ptr<uint> q2 = frame.alloc<uint>(2);
  Ptr<uint> scaled2 = frame.alloc<uint>(2);
  Ptr<uint> neg = frame.alloc<uint>(2);

  f_06009e98(two, 0x40000000, 0);
  f_06009c10(int(param_1), angle);
  f_06009d08(turn, 0x401921fb, 0x54442d11, angle[0], angle[1]);  // 2 pi * param_1
  f_06009c10(param_2, divisor);
  f_06009a10(ratio, divisor[0], divisor[1], turn[0], turn[1]);
  f_060094ec(trig, ratio[0], ratio[1]);
  f_0600960c(s, trig[0], trig[1], two[0], two[1]);  // two - trig
  f_06009e98(two_again, 0x40000000, 0);
  f_060096c4(b, 0xbff00000, 0, two_again[0], two_again[1]);  // two_again - 1.0
  f_060096c4(sum, b[0], b[1], s[0], s[1]);
  f_0600960c(diff, b[0], b[1], s[0], s[1]);  // s - b
  f_06009d08(prod, diff[0], diff[1], sum[0], sum[1]);
  f_06009e98(root, prod[0], prod[1]);
  f_0600960c(rem, root[0], root[1], s[0], s[1]);  // s - root
  f_06009a10(q, b[0], b[1], rem[0], rem[1]);  // rem / b
  f_06009d08(scaled, 0x40c00000, 0, q[0], q[1]);
  *param_3 = short(f_06009b84(scaled[0], scaled[1]));
  f_06009d08(q2, q[0], q[1], q[0], q[1]);
  f_06009d08(scaled2, 0x40b00000, 0, q2[0], q2[1]);
  f_06009e78(neg, scaled2[0], scaled2[1]);
  *param_4 = short(f_06009b84(neg[0], neg[1]));
}

}  // namespace spe::game
