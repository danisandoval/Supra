// Ported from the decompiled main program (docs/porting.md): functions at 0x0603C000-0x0603CFFF, in address order.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x0603c090: SCL: for each screen selected in param_2, OR param_4 into its window control byte (of the eight at
// param_3) when the screen is also in param_1, else AND it with param_5
void f_0603c090(uint param_1, uint param_2, Ptr<byte> param_3, byte param_4, byte param_5)
{
  const auto apply = [&](uint byte_index, bool on) {
    Ref<byte> b = param_3[(int)byte_index];
    if (on) {
      b = (byte)(b | param_4);
    } else {
      b = (byte)(b & param_5);
    }
  };
  if ((param_2 & 4) != 0 || (param_2 & 2) != 0) {
    apply(1, (param_1 & 4) != 0 || (param_1 & 2) != 0);
  }
  if ((param_2 & 8) != 0 || (param_2 & 0x80) != 0) {
    apply(0, (param_1 & 8) != 0 || (param_1 & 0x80) != 0);
  }
  if ((param_2 & 0x10) != 0) {
    apply(3, (param_1 & 0x10) != 0);
  }
  if ((param_2 & 0x20) != 0) {
    apply(2, (param_1 & 0x20) != 0);
  }
  if ((param_2 & 1) != 0) {
    apply(5, (param_1 & 1) != 0);
  }
  if ((param_2 & 0x100) != 0) {
    apply(4, (param_1 & 0x100) != 0);
  }
  if ((param_2 & 0x10000) != 0) {
    apply(7, (param_1 & 0x10000) != 0);
  }
  if ((param_2 & 0x20000) != 0) {
    apply(6, (param_1 & 0x20000) != 0);
  }
}

}  // namespace spe::game
