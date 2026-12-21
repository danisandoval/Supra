#include "host/frame_log.h"

#include <cstdio>

namespace spe::host {

std::string frame_log_header(bool beam) {
    std::string s =
        "field,start_ns,game_ns,events_ns,present_ns,deadline_ns,wake_ns,late_ns,interval_ns,resync,shown_ns,spin_ns,"
        "missed,presents,gpu_ns";
    if (beam) s += ",lock,phase,span,restart,audio_q";
    return s;
}

std::string format_frame_log_row(const FrameLogRecord& r, bool beam) {
    std::string s = std::to_string(r.field);
    for (std::int64_t v : {r.start_ns, r.game_ns, r.events_ns, r.present_ns, r.deadline_ns, r.wake_ns, r.late_ns,
                           r.interval_ns})
        s += ',' + std::to_string(v);
    s += r.resync ? ",1" : ",0";
    for (std::int64_t v : {r.shown_ns, r.spin_ns, std::int64_t(r.missed), std::int64_t(r.presents), r.gpu_ns})
        s += ',' + std::to_string(v);
    if (beam) {
        char tail[96];
        std::snprintf(tail, sizeof tail, ",%d,%.4f,%.4f,%d,%d", r.lock, r.phase, r.span, r.restart ? 1 : 0,
                      r.audio_queued);
        s += tail;
    }
    return s;
}

std::unique_ptr<FrameLog> FrameLog::open(const std::string& path, std::string& error, bool beam) {
    std::unique_ptr<FrameLog> log(new FrameLog());
    log->beam_ = beam;
    log->file_.open(path, std::ios::binary | std::ios::trunc);
    if (!log->file_) return error = "cannot create the frame log " + path, nullptr;
    log->file_ << frame_log_header(beam) << '\n';
    log->file_.flush();
    if (!log->file_) return error = "cannot write the frame log " + path, nullptr;
    return log;
}

void FrameLog::append(const FrameLogRecord& r) {
    file_ << format_frame_log_row(r, beam_) << '\n';
    if (++unflushed_ >= 60) {
        file_.flush();
        unflushed_ = 0;
    }
}

FrameLog::~FrameLog() { file_.flush(); }

}  // namespace spe::host
