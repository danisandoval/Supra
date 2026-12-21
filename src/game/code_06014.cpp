// Ported from the decompiled main program (docs/porting.md): functions at 0x06014000-0x06014FFF, in address order.
#include "game/adx_pair.h"
#include "game/functions.h"

namespace spe::game {

// 0x06014088: two-channel ADX to 16-bit samples: blocks alternate between the outputs param_3 (left, history
// param_7[0] / param_8[0]) and param_4 (right, history param_7[1] / param_8[1]); returns the blocks decoded
int f_06014088(Ptr<ushort> param_1, int param_2, Ptr<short> param_3, Ptr<short> param_4, short param_5,
               short param_6, Ptr<short> param_7, Ptr<short> param_8)
{
  return adx::decode_pair(param_1, param_2, param_3.addr, param_4.addr, param_5, param_6, param_7, param_8, true);
}

}  // namespace spe::game
