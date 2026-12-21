// The mixed sound of a headless run, written to a WAV file (supra run --wav FILE): for listening, not for gates.
// Each field: the sound chip's samples of the field (snd::Driver::take), CD-DA included: the CD-DA under the CD drive
// goes into the chip's CD-DA inputs (CddaFeed below, as the play path does it, host_audio.cpp), which mix it as the
// Saturn's does: straight out at EFSDL/EFPAN of slots 16/17 and the master volume, and as EXTS0/1 through the DSP
// program, returning through its EFREG's slot. 44.1 kHz, 16-bit stereo. The recorder reads the machine and feeds the
// chip's CD-DA inputs; it changes nothing the game sees.
#pragma once

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace spe::cd {
class ChdDisc;
}
namespace spe::sat {
class Machine;
}

namespace spe::app {

// The CD-DA the drive plays, queued into the sound chip's CD-DA inputs (snd::Driver::cdda_push), for the play path and
// the recorder alike. The machine renders a field's sound (sat::Machine::vblank, after the drive advanced) before
// field() runs, so the sectors from the drive's position up to snd::Driver::kCddaAhead past it are queued for the next
// field; the drive and the chip both take 588 frames a sector, 75 sectors a second, so the frames go in whole, in disc
// order and unresampled. A pause, or the drive more than kResync sectors from the queue (a seek), flushes the queue.
class CddaFeed {
public:
    explicit CddaFeed(cd::ChdDisc& disc) : disc_(disc) {}
    void field(sat::Machine& m);
    std::uint32_t queued_sectors() const { return queued_sectors_; }  // after the last field
    std::uint64_t resyncs() const { return resyncs_; }               // queues flushed while playing

    static constexpr std::uint32_t kResync = 5;

private:
    // The 2352 bytes of CD-DA at disc frame address `fad`; false when it is no audio track's stored frame.
    bool read_sector(const sat::Machine& m, std::uint32_t fad, std::array<std::uint8_t, 2352>& out);

    cd::ChdDisc& disc_;
    std::uint32_t cursor_ = 0;  // the next sector to queue
    bool queued_ = false;
    std::uint32_t queued_sectors_ = 0;
    std::uint64_t resyncs_ = 0;
};

class AudioRecorder {
public:
    explicit AudioRecorder(cd::ChdDisc& disc) : feed_(disc) {}
    ~AudioRecorder();
    AudioRecorder(const AudioRecorder&) = delete;
    AudioRecorder& operator=(const AudioRecorder&) = delete;

    bool open(const std::string& path, std::string& error);
    // Once per field, after the machine's vblank (its on_field hook): writes the field's samples, then queues the
    // CD-DA for the next field.
    void field(sat::Machine& m);
    // Writes the WAV header's sizes and closes the file, and writes FILE.wav.cd.tsv (the drive's play changes).
    bool close(std::string& error);

    std::uint64_t frames() const { return frames_; }

private:
    CddaFeed feed_;
    std::string path_;
    std::FILE* f_ = nullptr;
    // The CD drive's play changes (field, state, track, FAD, CD-DA sends of slots 16 and 17), for FILE.wav.cd.tsv.
    std::string cd_log_;
    int last_state_ = -1, last_track_ = -1, last_sends_ = -1;
    std::uint64_t frames_ = 0;
    std::vector<std::int16_t> driver_;
};

}  // namespace spe::app
