// Ported from the decompiled main program (docs/porting.md): functions at 0x06011000-0x06011FFF, in address order.
#include "game/functions.h"

namespace spe::game {

// 0x06011160: parse an ADX header (CRI: 0x8000 magic, the data offset - 4, encoding, block size, bits per sample,
// channels, sample rate, total samples); also the samples per block ((block size - 2) * 8 / bits). 0, or -1 when
// fewer than 16 bytes are given, -2 without the magic
int f_06011160(Ptr<ushort> header, int size, Ptr<short> data_offset, Ptr<undefined1> encoding, Ptr<undefined1> bits,
               Ptr<undefined1> block_size, Ptr<undefined1> channels, Ptr<undefined4> rate, Ptr<undefined4> samples,
               Ptr<undefined4> block_samples)
{
  if (size < 16) {
    return -1;
  }
  if (*header != 0x8000) {
    return -2;
  }
  const uint h = header.addr;
  *data_offset = short(G<short>(h + 2) + 4);
  *encoding = G<uchar>(h + 4).get();
  *block_size = G<uchar>(h + 5).get();
  *bits = G<uchar>(h + 6).get();
  *channels = G<uchar>(h + 7).get();
  *rate = G<uint>(h + 8).get();
  *samples = G<uint>(h + 12).get();
  *block_samples = uint(f_060093d4(int(sbyte(*bits)), (int(sbyte(*block_size)) - 2) * 8));
  return 0;
}

// 0x06011224: decode ADX blocks to 16-bit samples with the predictor history at param_4[0..1] (0x06013f7c)
int f_06011224(Ptr<ushort> src, int blocks, uint dst, Ptr<short> history, short coef1, short coef2)
{
  return f_06013f7c(src, blocks, Ptr<short>(dst), 0, coef1, coef2, history, history + 1);
}

// 0x0601124a: decode stereo ADX blocks to two 16-bit sample streams (0x06014088); each channel has its own predictor
// history pair, which the decoder wants as one array [l0, r0, l1, r1] and gets back afterwards
int f_0601124a(Ptr<ushort> src, int blocks, Ptr<short> dst_left, Ptr<short> history_left, Ptr<short> dst_right,
               Ptr<short> history_right, short coef1, short coef2)
{
  SatStack frame;
  Ptr<short> joined = frame.alloc<short>(4);
  joined[0] = *history_left;
  joined[1] = *history_right;
  joined[2] = history_left[1];
  joined[3] = history_right[1];
  const int result = f_06014088(src, blocks, dst_left, dst_right, coef1, coef2, joined, joined + 2);
  *history_left = joined[0];
  *history_right = joined[1];
  history_left[1] = joined[2];
  history_right[1] = joined[3];
  return result;
}

// 0x060112cc: decode ADX blocks to 8-bit samples (0x06013c58)
int f_060112cc(Ptr<ushort> src, int blocks, uint dst, Ptr<short> history, short coef1, short coef2)
{
  return f_06013c58(src, blocks, Ptr<undefined1>(dst), 0, coef1, coef2, history, history + 1);
}

// 0x060112f2: decode stereo ADX blocks to two 8-bit sample streams (0x06013d74), the histories joined as in 0x0601124a
int f_060112f2(Ptr<ushort> src, int blocks, Ptr<undefined1> dst_left, Ptr<short> history_left,
               Ptr<undefined1> dst_right, Ptr<short> history_right, short coef1, short coef2)
{
  SatStack frame;
  Ptr<short> joined = frame.alloc<short>(4);
  joined[0] = *history_left;
  joined[1] = *history_right;
  joined[2] = history_left[1];
  joined[3] = history_right[1];
  const int result = f_06013d74(src, blocks, dst_left, dst_right, coef1, coef2, joined, joined + 2);
  *history_left = joined[0];
  *history_right = joined[1];
  history_left[1] = joined[2];
  history_right[1] = joined[3];
  return result;
}

// 0x06011384: empty function
void f_06011384()
{
  return;
}

// 0x06011438: copy a 5-byte header from param_1 to param_2 and a 24-bit field at +4 into a word at +8
void f_06011438(Ptr<undefined1> param_1, Ptr<undefined1> param_2)
{
  *param_2 = *param_1;
  param_2[4] = param_1[1];
  param_2[5] = param_1[2];
  param_2[6] = param_1[3];
  param_2[7] = param_1[4];
  *(Ptr<uint>)(param_2 + 8) = *(Ptr<uint>)(param_1 + 4) & 0xffffff;
  return;
}

// 0x06011456: a busy delay loop counting param_1 down (nothing to wait for in the port)
void f_06011456(int param_1)
{
  (void)param_1;
}

// 0x06011538: index into a table of 12-byte entries (address of entry param_1 at base param_2)
int f_06011538(int param_1, int param_2)
{
  return param_1 * 0xc + param_2;
}

// 0x06011546: index into a table of 24-byte entries (address of entry param_1 at base param_2)
int f_06011546(int param_1, int param_2)
{
  return param_1 * 0x18 + param_2;
}

// 0x06011556: read byte 11 of 12-byte entry param_1 at base param_2
undefined1 f_06011556(int param_1, int param_2)
{
  return *(Ptr<undefined1>)(param_1 * 0xc + param_2 + 0xb);
}

// 0x06011568: read byte 11 of 24-byte entry param_1 at base param_2
undefined1 f_06011568(int param_1, int param_2)
{
  return *(Ptr<undefined1>)(param_1 * 0x18 + param_2 + 0xb);
}

// 0x0601157c: 0x06011580 with the first argument -1
void f_0601157c()
{
  f_06011580(0xffffffff);
}

// 0x06011580: a CD block command (0x0600e2f4, code 0x17) on param_1, repeated while it returns nonzero, then the
// outcome mapped to a result: the first word it returns on success, else -7, -22, -2, -23, -25 or -1
undefined4 f_06011580(undefined4 param_1)
{
  SatStack frame;
  Ptr<undefined4> reply = frame.alloc<undefined4>();
  f_0600e6ec(0x00030000);
  for (;;) {
    const int r = f_0600e2f4(int(param_1), 0x17, reply.addr);
    if (r == -5) {
      return 0xfffffff9;
    }
    if (r == 0) {
      break;
    }
  }
  const int status = f_0600e6f4();
  if (status == 3) {
    return 0xffffffea;
  }
  if (status != 2) {
    if (status == 0) {
      return *reply;
    }
    return 0xffffffff;
  }
  const int code = G<int>(0x060179c0);
  if (code != -0x10) {
    if (code == -0xe) {
      return 0xfffffffe;
    }
    if (code == -0xd) {
      return 0xffffffe9;
    }
  }
  return 0xffffffe7;
}

// 0x06011738: initialise a 5-word record: source param_2, a field of the object at G(0x060179b4)+0x460, -1, 0, param_2's +0x20
void f_06011738(Ptr<int> param_1, int param_2)
{
  *param_1 = param_2;
  param_1[1] = *(Ptr<int>)(G<int>(0x060179b4) + 0x460);
  param_1[2] = -1;
  param_1[4] = *(Ptr<int>)(param_2 + 0x20);
  param_1[3] = 0;
  return;
}

// 0x06011c58: copy two words and four bytes (with a byte shuffle) from param_2 to param_1
void f_06011c58(Ptr<undefined4> param_1, Ptr<undefined4> param_2)
{
  *param_1 = *param_2;
  param_1[1] = param_2[1];
  *(Ptr<undefined1>)((int)param_1 + 10) = *(Ptr<undefined1>)((int)param_2 + 0x19);
  *(Ptr<undefined1>)((int)param_1 + 0xb) = *(Ptr<undefined1>)((int)param_2 + 9);
  *(Ptr<undefined1>)(param_1 + 2) = *(Ptr<undefined1>)((int)param_2 + 10);
  *(Ptr<undefined1>)((int)param_1 + 9) = *(Ptr<undefined1>)((int)param_2 + 0xb);
  return;
}

// 0x06011cb0: tail call through the 16-byte table at 0x060147dc, indexed by the word at +0x28; the callee
// gets +0xc and the second argument unchanged, and its result is returned
undefined4 f_06011cb0(int param_1, undefined4 param_2)
{
  const int index = G<int>(uint(param_1) + 0x28);
  return call(G<uint>(0x060147dc + uint(index) * 16), uint(param_1) + 0xc, param_2);
}

// 0x06011cce: tail call through the 16-byte table at 0x060147e0, indexed by the word at param_2 + 0x1c; the callee
// gets param_1 and param_2 + 0x1c, and its result is returned
int f_06011cce(undefined4 param_1, int param_2)
{
  const int index = G<int>(uint(param_2) + 0x1c);
  return int(call(G<uint>(0x060147e0 + uint(index) * 16), param_1, uint(param_2) + 0x1c));
}

// 0x06011cea: tail call through the 16-byte table at 0x060147e4, indexed by the word at +0x28; the callee gets +0xc
void f_06011cea(int param_1)
{
  const int index = G<int>(uint(param_1) + 0x28);
  call(G<uint>(0x060147e4 + uint(index) * 16), uint(param_1) + 0xc);
}

// 0x06011d56: replace the word at +0x38 of the object, clear +0x24 and +0x28, return the old value
undefined4 f_06011d56(int param_1, undefined4 param_2)
{
  undefined4 old = *(Ptr<undefined4>)(param_1 + 0x38);
  *(Ptr<undefined4>)(param_1 + 0x38) = param_2;
  *(Ptr<undefined4>)(param_1 + 0x24) = 0;
  *(Ptr<undefined4>)(param_1 + 0x28) = 0;
  return old;
}

// 0x06011d62: set the word at +0x2c of the object
void f_06011d62(int param_1, undefined4 param_2)
{
  *(Ptr<undefined4>)(param_1 + 0x2c) = param_2;
  return;
}

// 0x06011d66: set the words +0x18 (param_2) and +0x1c (0) of the object; when its state at +0x34 was 6, clear it and,
// for a kind at +0x38 of 1, 2 or 3, round the word at +0x8 (plus 3) down to a multiple of 4; returns the last value
// held in r0 (+0x34, or +0x38, or the rounded quotient)
int f_06011d66(int param_1, undefined4 param_2)
{
  *(Ptr<undefined4>)(param_1 + 0x18) = param_2;
  *(Ptr<undefined4>)(param_1 + 0x1c) = 0;
  int result = *(Ptr<int>)(param_1 + 0x34);
  if (result == 6) {
    *(Ptr<undefined4>)(param_1 + 0x34) = 0;
    result = *(Ptr<int>)(param_1 + 0x38);
    if (result == 1 || result == 2 || result == 3) {
      const int sum = *(Ptr<int>)(param_1 + 8) + 3;
      *(Ptr<int>)(param_1 + 8) = sum;
      result = int(f_06009f28(4, uint(sum)));
      *(Ptr<int>)(param_1 + 8) = result * 4;
    }
  }
  return result;
}

// 0x06011db0: replace the word at +0x14 of the object, return the old value
undefined4 f_06011db0(int param_1, undefined4 param_2)
{
  undefined4 old = *(Ptr<undefined4>)(param_1 + 0x14);
  *(Ptr<undefined4>)(param_1 + 0x14) = param_2;
  return old;
}

// 0x06011db6: set the word at +0x30 of the object to 1
void f_06011db6(int param_1)
{
  *(Ptr<undefined4>)(param_1 + 0x30) = 1;
  return;
}

// 0x06011e5c: run the transfer step 0x06011f3a once, or twice when the mode at +0xa4 is 0-2 and a job is in progress
// (+0xa0 not 0), until it reports something other than 0 (idle) or 6 (finished); 7 is returned as it is. The status
// of the last step is returned (6 when it never ran).
int f_06011e5c(int param_1, undefined4 param_2)
{
  int status = 6;
  const int mode = *(Ptr<int>)(param_1 + 0xa4);
  int steps = 1;
  if (mode == 0 || mode == 1 || mode == 2) {
    steps = *(Ptr<int>)(param_1 + 0xa0) == 0 ? 1 : 2;
  }
  for (int i = 0; i < steps; ++i) {
    status = int(f_06011f3a(param_1, Ptr<undefined4>(param_2)));
    if (status == 7) return 7;
    if (status != 0 && status != 6) return status;
  }
  return status;
}

// 0x06011f3a: one step of the transfer object (the same words as 0x06011ed0, the record at +0x6c): returns 6 with
// *param_2 = 0 when the total at +0x84 is not positive. When active (+0x9c), the state at +0xa0 runs through 0 (pick
// a job, 0x0601200e), 1 (claim a slot, 0x0601208a), 2 (0x060122b0), 3 (move a chunk, 0x06012302), 4 (0x060123c2, done
// when it is not positive: *param_2 = 1) and 5 (complete the job: hand it to 0x06011cea when its +8 matches +0x8c,
// add its length, release the slot with 0x060124a8, state 0 or 6 when the total is reached); each state falls on to
// the next when its step succeeds, else the step returns the state. Returns the state; *param_2 = 1 only on finishing.
undefined4 f_06011f3a(int param_1, Ptr<undefined4> param_2)
{
  const int record = param_1 + 0x6c;
  undefined4 finished = 0;
  if (*(Ptr<int>)(param_1 + 0x84) < 1) {
    *param_2 = 0;
    return 6;
  }
  if (*(Ptr<int>)(param_1 + 0x9c) != 0) {
    int state = *(Ptr<int>)(param_1 + 0xa0);
    bool complete = false;
    do {
      if (state == 0) {
        f_0601200e(param_1);
        if (*(Ptr<int>)(param_1 + 0x78) == 0) break;
        *(Ptr<undefined4>)(param_1 + 0xa0) = state = 1;
      }
      if (state == 1) {
        f_0601208a(record);
        if (*(Ptr<int>)(param_1 + 0x7c) == 0) break;
        *(Ptr<undefined4>)(param_1 + 0xa0) = state = 2;
      }
      if (state == 2) {
        if (f_060122b0(record) == 0) break;
        *(Ptr<undefined4>)(param_1 + 0xa0) = state = 3;
      }
      if (state == 3) {
        if (f_06012302(param_1) == 0) break;
        *(Ptr<undefined4>)(param_1 + 0xa0) = state = 4;
      }
      if (state == 4) {
        if (int(f_060123c2(record)) > 0) break;
        finished = 1;
        *(Ptr<undefined4>)(param_1 + 0xa0) = state = 5;
      }
      if (state == 5) complete = true;
    } while (false);
    if (complete) {
      const int job = *(Ptr<int>)(param_1 + 0x78);
      if (*(Ptr<int>)(param_1 + 0x8c) == *(Ptr<int>)(job + 8)) {
        f_06011cea(param_1);
        *(Ptr<int>)(param_1 + 0x88) = *(Ptr<int>)(param_1 + 0x88) + *(Ptr<int>)(job + 0xc);
        *(Ptr<undefined4>)(param_1 + 0x78) = 0;
      }
      f_060124a8(record, *(Ptr<int>)(param_1 + 0x7c));
      *(Ptr<undefined4>)(param_1 + 0x7c) = 0;
      *(Ptr<undefined4>)(param_1 + 0xa0) = *(Ptr<int>)(param_1 + 0x88) < *(Ptr<int>)(param_1 + 0x84) ? 0 : 6;
    }
  }
  *param_2 = finished;
  return *(Ptr<undefined4>)(param_1 + 0xa0);
}

// 0x06011ed0: step the transfer object (its words from +0x6c: +0x84 total, +0x88 done, +0x9c active flag, +0xa0 state,
// +0x78 current job): 6 (finished) when the total is not positive; when active and idle (0) it runs 0x0601200e and
// takes a job, then a job in progress (state 5) is handed to 0x06011cea, its length at +0xc added to the done count
// and the job cleared, state 0 until the total is reached, then 6; returns the state
undefined4 f_06011ed0(int param_1)
{
  if (*(Ptr<int>)(param_1 + 0x84) < 1) return 6;
  if (*(Ptr<int>)(param_1 + 0x9c) != 0) {
    bool run = true;
    if (*(Ptr<int>)(param_1 + 0xa0) == 0) {
      f_0601200e(param_1);
      if (*(Ptr<int>)(param_1 + 0x78) == 0) run = false;
      else *(Ptr<undefined4>)(param_1 + 0xa0) = 5;
    } else if (*(Ptr<int>)(param_1 + 0xa0) != 5) {
      run = false;
    }
    if (run) {
      f_06011cea(param_1);
      const int job = *(Ptr<int>)(param_1 + 0x78);
      *(Ptr<int>)(param_1 + 0x88) = *(Ptr<int>)(param_1 + 0x88) + *(Ptr<int>)(job + 0xc);
      *(Ptr<undefined4>)(param_1 + 0x78) = 0;
      *(Ptr<undefined4>)(param_1 + 0xa0) = *(Ptr<int>)(param_1 + 0x88) < *(Ptr<int>)(param_1 + 0x84) ? 0 : 6;
    }
  }
  return *(Ptr<undefined4>)(param_1 + 0xa0);
}

}  // namespace spe::game
