// The I/O devices of the port's Saturn (register files, with behaviour where the game needs it).
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

#include "sat/memory.h"

namespace spe::sat {

void map_default_devices(Memory& mem);

class Machine;
// The SMPC's INTBACK phases that are ready, each with its interrupt (devices.cpp); Machine::vblank_out runs it first.
void smpc_service(Machine& m);

// VDP1 registers and its frame timing. The VDP1 itself is drawn by the host's renderer (decision 0002) from a
// snapshot of VDP1 VRAM taken when the hardware would start drawing: at a PTMR write of 1 (draw now), and at a
// frame change while PTMR is 2 (draw at each frame change). A frame change is requested by writing FBCR with
// FCM and FCT set (manual change) and happens at the next vblank-out, after its handler (Machine::vblank_out; the
// race requests it from that handler and the oracle shows the new buffer in that field): the buffer drawn last
// becomes the one shown. With FCM clear (automatic change) the frame changes at every vblank-out.
// A draw ends within the field it started in: its sprite-draw-end interrupt (SCU vector 0x4D) is delivered before
// the next vblank-in (Machine::vblank; M2E_STCF's "drawing" flag 0x060D6125 is cleared by it, D0002).
class Vdp1Device final : public Device {
public:
    explicit Vdp1Device(Memory& mem) : Device("VDP1 regs", 0x18), mem_(mem) {}
    void write(std::uint32_t offset, int size, std::uint32_t value) override;
    // Start of a field's display (after the vblank-out handler): carries out a requested frame change.
    void vblank();
    // True once for each draw started since the last call: its sprite-draw-end interrupt is due.
    bool take_draw_end() { return std::exchange(draw_end_pending_, false); }

    struct Frame {
        std::vector<std::uint8_t> vram;  // VDP1 VRAM as it was when drawing started (empty: nothing drawn)
        std::uint16_t erase_word = 0;    // EWDR then
    };
    const Frame& shown() const { return shown_; }  // the framebuffer the VDP2 displays
    const Frame& drawn() const { return drawn_; }  // the framebuffer being drawn
    std::uint64_t changes = 0;

    // Everything above, for snapshots (sat/snapshot.h).
    struct State {
        Frame shown, drawn;
        bool change_requested = false;
        std::uint64_t changes = 0;
        bool draw_end_pending = false;
    };
    State state() const { return {shown_, drawn_, change_requested_, changes, draw_end_pending_}; }
    void set_state(const State& s) {
        shown_ = s.shown, drawn_ = s.drawn, change_requested_ = s.change_requested, changes = s.changes;
        draw_end_pending_ = s.draw_end_pending;
    }

private:
    void draw();
    Memory& mem_;
    Frame shown_, drawn_;
    bool change_requested_ = false;
    bool draw_end_pending_ = false;
    static constexpr std::uint32_t kFbcr = 0x02, kPtmr = 0x04, kEwdr = 0x06;
};

}  // namespace spe::sat
