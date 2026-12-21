// The sound driver's side of the SH-2's waits (D0002 "Open"; docs/decisions/0005-sound-driver-stckssd.md). The game's
// driver (STCKSD.DAT, "Ver3.4.4|97 6/1 |StV&Sat byHiroF") runs natively in src/snd (stckssd.h), started by the SMPC's
// SNDON (snd::Driver::start: its reset writes the "OK") and run each field. The game's waits on it (the "OK", the
// command word, the transfer's ready word 0x3EFE) call this, which runs the driver's command take and main loop as
// the 68000 would during the SH-2's loop. The game's wait 0x06020486 (the CD music's fade-out: the effect level
// 0x407A falling to 0) passes fields itself (wait_field), so the driver's fade runs as on the Saturn.
#include "game/functions.h"
#include "game/lib.h"
#include "game/port.h"
#include "sat/machine.h"

namespace spe::game {

void sound_cpu_poll()
{
  sat::machine().sound.service();
}

}  // namespace spe::game
