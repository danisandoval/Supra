// The frame log (D0004, after Kamata's render/present/plan/frame_log.h and host/frame_log_sink): one CSV row per
// field of the windowed run, every number a whole count of nanoseconds on the presenter's steady clock (0 = the
// presenter's start), so a log reads the same everywhere and a script can check pacing from it. The record and its
// text are pure; FrameLog writes the rows to a file.
#pragma once

#include <cstdint>
#include <fstream>
#include <memory>
#include <string>

namespace spe::host {

// Version 1. Columns, in order:
//   field        the field just run (sat::Machine::field)
//   start_ns     on_field entered: the game's work for the field is done
//   game_ns      the game's work for the field: from the previous on_field's return to start_ns (0 for the first)
//   events_ns    window events, sound and pads
//   present_ns   compose and present of the field's picture (CPU time of the calls)
//   deadline_ns  when the field was due (the pacer's deadline)
//   wake_ns      when the wait for the deadline returned
//   late_ns      wake_ns - deadline_ns (scheduler lateness; negative: woke early)
//   interval_ns  wake_ns - the previous field's wake_ns (0 for the first): ~16683333 when paced
//   resync       1 when the pacer restarted after a stall (the game or the system held the field > 100 ms)
// Version 2 (D0005, the steady present; worker AQ 2026-12-04) adds:
//   shown_ns     when the field's picture was handed to the display (the swap chain's present called); with the beam
//                simulation, its first refresh
//   spin_ns      CPU time spun to hit the present time exactly (after the high-resolution sleep)
//   missed       1 when the picture was ready after its present time (steady present), or, with the beam simulation,
//                the number of refreshes that repeated a picture (a gap between presents over 1.5 refreshes)
//   presents     pictures handed to the display for the field (1; with the beam simulation 2 or 4, one more for a
//                decay-only refresh)
// With the beam simulation as reworked (D0005 "CRT beam, rework", worker AR 2026-12-04; same columns, version 2): the
// display is the clock, so deadline_ns is when refresh 0's wait returned (the flip it waited for; start_ns when the
// wait did not block), wake_ns when the presenter returned to the game after the field's last present, late_ns 0,
// spin_ns the time blocked in the field's waits, missed the refreshes missed found in the field (each joined to the next
// refresh's span), presents the field's refreshes (Nf: 4 or 5 at 240 Hz, 2 or 3 at 120 Hz), resync 1 after a stall.
// Version 3 (D0005 "CRT beam, integer lock", worker AT 2026-12-06): with the beam asked (crt_beam = on, display = crt,
// an enhanced resolution) five more columns; the log without the beam is version 2's, unchanged. With the integer lock
// `presents` is N (4 at 240 Hz) bar episodes, and `missed` the refreshes missed found in the field (the miss rule).
//   lock         refreshes a field when the clock is locked (4 at 240 Hz); 0 for the fractional clock (and before the
//                start check, and after the beam turned off)
//   phase        the field's first present's phase in the field, in refreshes (4 decimals); every later phase is it
//                plus whole spans (or 0 after a restart), so a whole `phase` means every refresh of the field was whole
//   span         the largest span of the field's presents (1; 2 after one missed refresh; 0: nothing drawn)
//   restart      1 when the field started again at phase 0 after two or more missed refreshes, or a stall
//   audio_q      the sound driver's XAudio2 buffers queued after the field's submit (a field each; level when pitched)
// Version 4 (kit, 2026-12-13; docs/PERFORMANCE.md): one more column after `presents`, before the beam's, in every log:
//   gpu_ns       the GPU time of the latest picture whose timestamps were read back (gfx::Renderer::last_gpu_ms, from
//                the scaled picture's two timestamps: usually the field before's picture), whole nanoseconds; -1 when
//                not measured (the original picture, a renderer without timestamps, the first fields). Without it the
//                Deck's GPU cost was found only by a one-off developer's build (Hornet, D0005).
constexpr unsigned kFrameLogVersion = 4;

struct FrameLogRecord {
    std::uint64_t field = 0;
    std::int64_t start_ns = 0, game_ns = 0, events_ns = 0, present_ns = 0;
    std::int64_t deadline_ns = 0, wake_ns = 0, late_ns = 0, interval_ns = 0;
    bool resync = false;
    std::int64_t shown_ns = 0, spin_ns = 0;
    int missed = 0, presents = 0;
    std::int64_t gpu_ns = -1;  // version 4: the GPU time of the latest measured picture; -1 none
    // Version 3, the beam's columns (written only by a beam log).
    int lock = 0;
    double phase = 0, span = 0;
    bool restart = false;
    int audio_queued = 0;
};

// The header line (column names), no newline; `beam`: with version 3's beam columns.
std::string frame_log_header(bool beam = false);
// One row, no newline; `beam`: with version 3's beam columns.
std::string format_frame_log_row(const FrameLogRecord& r, bool beam = false);

class FrameLog {
public:
    // Creates (truncates) `path` and writes the header; null and `error` set on failure. `beam`: the rows carry the
    // beam's columns (version 3).
    static std::unique_ptr<FrameLog> open(const std::string& path, std::string& error, bool beam = false);
    // Appends one row; flushed every 60 rows and when closed, so a crash loses at most a second.
    void append(const FrameLogRecord& r);
    ~FrameLog();

private:
    std::ofstream file_;
    unsigned unflushed_ = 0;
    bool beam_ = false;
};

}  // namespace spe::host
