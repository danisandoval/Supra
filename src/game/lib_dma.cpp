// Stand-ins for 0.BIN's SH-2 DMA controller library (the SDK span 0x06014396-0x060144A0, src/game/remaining.tsv).
// The port has no on-chip DMAC: a copy the game hands it is done at once (decision 0001), so every channel reads as
// finished.
#include "game/functions.h"
#include "game/port.h"

namespace spe::game {

// 0x060143d8: the transfer-end flag (TE, bit 1) of CPU DMA channel param_1's CHCR (0xFFFFFF8C + 16 * channel). The
// port's transfers end when they start: always 2.
uint f_060143d8(int param_1)
{
  (void)param_1;
  return 2;
}

}  // namespace spe::game
