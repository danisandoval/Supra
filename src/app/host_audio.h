// Sound output for supra play, through XAudio2: the sound chip's output (sat::Machine::sound) on one voice. CD-DA: the
// audio sectors under the CD drive's position (sat::Machine::cd), read from the owner's disc image as the drive
// advances, go into the chip's CD-DA inputs (app::CddaFeed, snd::Driver::cdda_push), which mix them as the Saturn's
// does: at the driver's EFSDL/EFPAN of the CD-DA inputs and its master volume, and as EXTS0/1 through the DSP.
#pragma once

#include <memory>
#include <string>

#include "cd/chd_disc.h"
#include "sat/machine.h"

namespace spe::app {

class HostAudio {
public:
    virtual ~HostAudio() = default;
    // Null with `error` set when there is no audio device; the game then runs silent.
    static std::unique_ptr<HostAudio> create(cd::ChdDisc& disc, std::string& error);
    // Once per field: submit the samples the sound chip rendered, and queue into the chip the CD-DA the drive plays
    // next (or flush it after a pause or a seek).
    virtual void field(sat::Machine& m) = 0;
    // The settings menu's hold (D0006): the voice stops where it is (what is queued stays) and starts again on
    // release; no field runs in between.
    virtual void hold(bool on) = 0;
    // The playback rate of the voice as a ratio to its own (D0005 "CRT beam, integer lock", worker AT): it is fed per
    // field (the chip's samples of the field, CD-DA included, which advances per field), so when the beam's locked
    // fields run faster than 59.94 a second it plays that much faster (and higher) to keep its queue level. 1
    // otherwise. Set rarely: each call is an audible pitch step.
    virtual void set_rate(double ratio) = 0;
    // The queues and what went wrong, for the beam's exit line (the guard: the queued depth must not drift).
    struct Stats {
        std::uint32_t driver_queued = 0;  // driver buffers queued after the last field's submit (a field each)
        std::uint32_t cd_queued = 0;      // CD-DA sectors queued in the chip's inputs after the last field
        std::uint64_t driver_dropped = 0; // driver buffers dropped because the queue was full (XAudio2 behind)
        std::uint64_t driver_empty = 0;   // fields whose submit found the driver queue empty (an underrun before it)
        std::uint64_t cd_resyncs = 0;     // CD-DA queues flushed while playing (a seek or a repeat)
    };
    virtual Stats stats() const = 0;
};

}  // namespace spe::app
