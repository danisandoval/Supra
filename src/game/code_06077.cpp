// Ported from SRPBRAIN.BIN (overlay at 0x06077000, loaded by 1.BIN's 0x06029650): functions at 0x06077000-0x06077FFF,
// in address order. The overlay links its own copy of 1.BIN's fixed-point library (0x06018B08-0x06018D60 there,
// 0x5F2D8 bytes lower than here, the same SH-2 code): each routine here calls 1.BIN's port of its twin.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x06077de0: 16.16 multiply (dmuls.l, the middle word); a result of exactly -1 is returned as 0 (1.BIN's
// 0x06018B08).
int f_06077de0(int param_1, int param_2)
{
  return (int)f_06018b08(param_1, param_2);
}

// 0x06077e6c: 16.16 divide param_1 / param_2 in the divide unit (1.BIN's 0x06018B94).
int f_06077e6c(int param_1, int param_2)
{
  return f_06018b94(param_1, param_2);
}

// 0x06077e80: 16.16 divide as 0x06077E6C, a quotient of -0x80000000 returned as -0x7FFFFFFF (1.BIN's 0x06018BA8).
int f_06077e80(int param_1, int param_2)
{
  return f_06018ba8(param_1, param_2);
}

// 0x06077efa: 16.16 dot product of the 3-vectors param_1 and param_2 (1.BIN's 0x06018C22).
int f_06077efa(uint param_1, uint param_2)
{
  return (int)f_06018c22(Ptr<uint>(param_1), Ptr<uint>(param_2));
}

// 0x06077fda: 16.16 cross product of param_2 and param_3 into param_1 (each term of exactly -1 counts as 0; the
// inputs are read before param_1 is written, so param_1 may be param_2) (1.BIN's 0x06018D02).
void f_06077fda(uint param_1, uint param_2, uint param_3)
{
  f_06018d02(Ptr<int>(param_1), Ptr<uint>(param_2), Ptr<uint>(param_3));
}

}  // namespace spe::game
