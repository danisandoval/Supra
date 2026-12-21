// Snapshots of the port's Saturn, in memory, for searches over inputs (spe run --search) and their checks.
//
// The game runs as native code, so the native call stack is part of its state. A snapshot is therefore taken only
// at a frame point: in the host hook (Machine::on_field) of a field after which a scene loop's frame wait ends
// (Machine::frame_point, game::at_frame_point()). Then nothing but memory and device state carries into the next
// frame. A restore throws RestoreRun out of the hook; game::run_game catches it once the native stack has unwound,
// loads the snapshot and re-enters that scene loop after its wait.
//
// What a snapshot holds: every memory image, every device's register file and the VDP1 frame state, the Machine's
// own state (vectors, interrupt mask, field, pads, CD drive, sound driver, the logic rate's loop and sub-step
// parity; the host's choice of rate is not restored), and the parts registered with
// add_state_part (library stand-ins in src/game, the host's own state). The renderer needs none: it draws from
// these. Machine::display (the field's VDP2 latch) is not saved: the next field's vblank-out latches it again
// before the host hook draws.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "sat/devices.h"
#include "sat/machine.h"

namespace spe::sat {

// State kept outside Machine: save() returns a copy, load() puts a copy back.
struct StatePart {
    const char* name = "";
    std::function<std::shared_ptr<const void>()> save;
    std::function<void(const void*)> load;
};
// Registers a part (once per part, at start-up; a part registered again by name replaces the first).
void add_state_part(StatePart part);

// A part that is a copy of the object `ref` (copy-assignable, living as long as the program).
template <class T>
void add_state_value(const char* name, T& ref) {
    add_state_part({name, [&ref] { return std::shared_ptr<const void>(std::make_shared<const T>(ref)); },
                    [&ref](const void* p) { ref = *static_cast<const T*>(p); }});
}

struct Snapshot {
    std::vector<std::vector<std::uint8_t>> images;  // the Memory images, in images() order
    std::vector<std::vector<std::uint8_t>> regs;    // each device's register file, in mapping order
    Vdp1Device::State vdp1;
    std::vector<MemoryFault> faults;
    std::array<std::uint32_t, 0x80> vectors{};
    std::uint32_t scu_mask = 0;
    std::uint64_t field = 0;
    std::array<std::uint16_t, 2> pad{};
    std::array<bool, 2> pad_connected{};
    Machine::CdDrive cd;
    std::optional<snd::Driver> sound;
    std::uint64_t sound_phase = 0;
    std::uint32_t port_sp = 0;
    std::uint32_t frame_point = 0;
    bool rate_one_field = false;  // Machine::rate's running state (D0007): the loop and the sub-step parity
    std::uint8_t rate_sub = 0;
    bool rate_contacts = false;
    Machine::RoundTransition round_transition;
    std::vector<std::shared_ptr<const void>> parts;  // in registration order
};

Snapshot save_snapshot(Machine& m);
void load_snapshot(Machine& m, const Snapshot& s);

// Thrown from Machine::on_field to restore `snap` (game::run_game catches it).
struct RestoreRun {
    std::shared_ptr<const Snapshot> snap;
};

}  // namespace spe::sat
