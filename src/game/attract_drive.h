// The title's attract demo at tick 60, modes 0-2 (D0009; the owner's choice of 2026-12-17: closed loop, as Stratos
// D0007 point 5). At 30 the four cars of 0x0606F6C8 are posed from key animations: a car's slot record (0x60 bytes,
// as 0x06032FA6 writes it for a racing car: position, speeds, angles, steering, wheel turn, springs, wheel heights,
// type bytes, segment) every 4 ticks, the game drawing the linear blend of two keys between them (0x06023E7C). At 60
// each car runs the converted player physics (0x06033948, as the race at 60) every step, steered and throttled live
// towards the key blend at the step's time, and is drawn from its own slot record. The cameras keep reading the key
// blend (hook 0xA8), so the shots stay framed on the recorded line; the cars are steered to stay on it.
// Enhanced mode only: nothing here runs unless the steps are half ticks (tick 60), so 30, the original mode and every
// oracle run are unchanged. Game RAM between passes is the title's as at 30: each pass's physics runs in a sandbox
// (work RAM-H saved and put back, the course's collision swapped in), the cars' own state kept host side.
#pragma once

#include "game/port.h"

namespace spe::game::attract {

// The course's files were loaded for the mode (0x0606F010 / F08C / F12C after hook 0xE0): at tick 60 the part of
// work RAM-L the course load wrote (its road pieces, 0x00287000..) is kept host side before the title's own data
// overwrites it, and the cars start again.
void course_loaded();

// Whether car slot `slot` of the mode's five objects is driven by physics this pass (tick 60, modes 0-2).
bool driven(int slot);

// One step of the cars (0x0606F6C8 on both passes, before the objects are drawn): each driven car's controls
// towards the key blend at the time this pass draws, then its physics.
void step_cars();

// A shot camera's record of object `slot` (hook 0xA8 in 0x0606D918, 0x0606DD68, 0x0606DF8A): for a driven car the
// pose it will be drawn at this pass in place of the key blend, so the camera frames the car it shows (aiming at the
// blend, whose chords bend every 4 ticks where the physics drives a smooth line, swayed the car across the picture
// with an 8-field period: the owner's attract, 2026-12-18). Not driven: the record is left as it is.
void aim(int slot, uint rec);

// The drawn record of driven car `slot`: its slot record in place of the key blend in `rec` (0x60 bytes; the type
// bytes +0x4C..+0x53 kept from the key).
void pose(int slot, uint rec);

}  // namespace spe::game::attract
