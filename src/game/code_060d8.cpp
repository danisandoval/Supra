// Ported from M2E_STCF.BIN (docs/porting.md): functions at 0x060D8000-0x060D8FFF, in address order.
#include "game/functions.h"
#include "game/port.h"
#include "game/wide.h"

namespace spe::game {

namespace {
// The on-chip divide unit in 32/32 mode (DVSR, DVDNT; the registers are not written, the port computes the results as
// the unit does): the quotient, saturated on overflow or divide by zero, and the remainder.
inline void div32(int dividend, int divisor, int& quotient, int& remainder)
{
  if (divisor == 0) {
    quotient = dividend < 0 ? int(0x80000000u) : 0x7fffffff;
    remainder = dividend;
  } else if (dividend == int(0x80000000u) && divisor == -1) {
    quotient = 0x7fffffff;
    remainder = 0;
  } else {
    quotient = dividend / divisor;
    remainder = dividend % divisor;
  }
}
}  // namespace

// 0x060d8d70: posts a job to the slave SH-2: the function and its argument at 0x060D02C0 / 0x060D02C4, then the
// slave's FRT input capture (a write to 0x21000000). The slave's loop (0x060D2FEA) purges the job words from its
// cache, runs the job, and signals the master's FRT input capture (0x21800000). In the port the job runs here, where
// it is posted (decision 0001), and the master's capture flag (0xFFFFFE11 bit 0x80) is set as the slave's signal
// sets it.
void f_060d8d70(undefined4 job, undefined4 arg)
{
  G<uint>(0x060d02c0) = job;
  G<uint>(0x060d02c4) = arg;
  G<ushort>(0x21000000) = 0;
  f_060d3e24(0x060d02c0, 8);
  call(job, arg);
  G<byte>(0xfffffe11) = byte(G<byte>(0xfffffe11) | 0x80);
}

// 0x060d8d88: waits for the slave's last job (the master's FRT input capture flag, 0xFFFFFE11 bit 0x80), then clears
// the flags. The port's slave jobs have run when they were posted, so there is nothing to wait for; the flags are
// cleared as the game clears them (also before the first job, when the SH-2 would find the flag the slave's start
// left).
void f_060d8d88()
{
  G<byte>(0xfffffe11) = 0;
}

// 0x060d8d98: the model draw list reset, after the slave's last job (0x060D8D88): count 0 (0x060D93E8), next record
// 0x060CE100 (0x060D93EC).
void f_060d8d98()
{
  f_060d8d88();
  wide::model_list_reset();  // (host capture only: the best detail's list tags)
  G<uint>(0x060d93e8) = 0;
  G<uint>(0x060d93ec) = 0x060ce100;
}

// 0x060d8de2 (Ghidra found no function here; from the disassembly): one model put in the draw list (at most 120): a
// 56-byte record of the colour halfword (its high half 0: 0x060D8DAC / 0x060D8DC8 set 1 or 0 there), the model and the
// current matrix in 0x060D6434's order.
static void put_model(undefined4 model, uint first)
{
  const int count = G<int>(0x060d93e8);
  if (count == 120) return;
  G<int>(0x060d93e8) = count + 1;
  const uint rec = G<uint>(0x060d93ec);
  G<undefined4>(rec + 4) = model;
  G<uint>(rec) = first;
  f_060d6434(P<undefined4>(rec + 8));
  G<uint>(0x060d93ec) = rec + 56;
}

void f_060d8de2(undefined4 model, uint colour)
{
  put_model(model, colour & 0xffff);
}

// 0x060d8dac / 0x060d8dc8 (Ghidra found no functions here: the M2E service slots 0x060D01F8 / 0x060D01FC; from the
// disassembly): as 0x060D8DE2 with the record's high half 1 (the mirrored draw) or 0.
void f_060d8dac(undefined4 model, uint colour)
{
  put_model(model, 0x01000000 | (colour & 0xffff));
}

void f_060d8dc8(undefined4 model, uint colour)
{
  put_model(model, colour & 0xffff);
}

// 0x060d8e0c (Ghidra found no function here; from the disassembly): the draw list's models drawn by the slave
// (0x060D3DAC posted with the list's header 0x060D93E8).
void f_060d8e0c()
{
  f_060d8d70(0x060d3dac, 0x060d93e8);
}

// 0x060d8e30: the 32/32 signed quotient dividend / divisor on the divide unit (the divisor in r0, the dividend in r1);
// the overflow interrupt is off (DVCR = 0).
int f_060d8e30(int divisor, int dividend)
{
  int q, r;
  div32(dividend, divisor, q, r);
  return q;
}

// 0x060d8f46: the value (in r0) shifted right by 8, arithmetic: the tail of a run of shifts (8 at 0x060D8F46 .. 0x060D8F56).
int f_060d8f46(int v)
{
  return v >> 8;
}

// 0x060d8f98: the absolute value.
int f_060d8f98(int param_1)
{
  if (0 < param_1) {
    return param_1;
  }
  return int(0u - uint(param_1));
}

// 0x060d8fa8: the 32/32 signed remainder of dividend / divisor on the divide unit (the divisor in r0, the dividend in
// r1; DVDNTH after the division).
int f_060d8fa8(int divisor, int dividend)
{
  int q, r;
  div32(dividend, divisor, q, r);
  return r;
}

}  // namespace spe::game
