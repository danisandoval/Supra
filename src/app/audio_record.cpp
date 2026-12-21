#include "app/audio_record.h"

#include <algorithm>
#include <span>

#include "cd/chd_disc.h"
#include "sat/machine.h"

namespace spe::app {

namespace {

constexpr std::uint32_t kSamplesPerSector = 588;  // 2352 bytes of 16-bit stereo

void put_u32(std::FILE* f, std::uint32_t v)
{
    const std::uint8_t b[4] = {std::uint8_t(v), std::uint8_t(v >> 8), std::uint8_t(v >> 16), std::uint8_t(v >> 24)};
    std::fwrite(b, 1, 4, f);
}

void put_u16(std::FILE* f, std::uint16_t v)
{
    const std::uint8_t b[2] = {std::uint8_t(v), std::uint8_t(v >> 8)};
    std::fwrite(b, 1, 2, f);
}

void write_header(std::FILE* f, std::uint32_t data_bytes)
{
    std::fwrite("RIFF", 1, 4, f);
    put_u32(f, 36 + data_bytes);
    std::fwrite("WAVEfmt ", 1, 8, f);
    put_u32(f, 16);
    put_u16(f, 1);                      // PCM
    put_u16(f, 2);                      // stereo
    put_u32(f, 44100);
    put_u32(f, 44100 * 4);
    put_u16(f, 4);
    put_u16(f, 16);
    std::fwrite("data", 1, 4, f);
    put_u32(f, data_bytes);
}

}  // namespace

void CddaFeed::field(sat::Machine& m)
{
    const sat::Machine::CdDrive& cd = m.cd;
    snd::Driver& d = m.sound;
    const bool playing = cd.state == 3;
    if (!playing || cd.fad + kResync < cursor_ || cd.fad > cursor_ + kResync) {
        if (d.cdda_queued() || queued_) {
            d.cdda_flush();
            if (playing && queued_) ++resyncs_;
            queued_ = false;
        }
        cursor_ = cd.fad;
        if (!playing) {
            queued_sectors_ = 0;
            return;
        }
    }
    std::array<std::uint8_t, 2352> raw{};
    std::array<std::int16_t, 2 * kSamplesPerSector> pcm{};
    while (cursor_ < cd.fad + snd::Driver::kCddaAhead && cursor_ < cd.play_end) {
        if (!read_sector(m, cursor_, raw)) raw.fill(0);
        for (std::size_t i = 0; i < pcm.size(); ++i)  // little-endian 16-bit, L then R
            pcm[i] = std::int16_t(std::uint16_t(raw[2 * i] | raw[2 * i + 1] << 8));
        d.cdda_push(pcm.data(), kSamplesPerSector);
        queued_ = true;
        ++cursor_;
    }
    queued_sectors_ = std::uint32_t(d.cdda_queued() / kSamplesPerSector);
}

bool CddaFeed::read_sector(const sat::Machine& m, std::uint32_t fad, std::array<std::uint8_t, 2352>& out)
{
    const std::uint8_t n = m.cd.track_at(fad);
    for (const cd::Track& t : disc_.tracks()) {
        if (t.number != n || !t.is_audio()) continue;
        const std::uint32_t first = m.cd.toc[n].start - t.stored_pregap();  // FAD of the track's first stored frame
        if (fad < first || fad - first >= t.frames) return false;
        return disc_.read_track_raw(t, fad - first, std::span<std::uint8_t, 2352>(out));
    }
    return false;
}

AudioRecorder::~AudioRecorder()
{
    std::string ignored;
    close(ignored);
}

bool AudioRecorder::open(const std::string& path, std::string& error)
{
    f_ = std::fopen(path.c_str(), "wb");
    if (!f_) return error = "cannot write " + path, false;
    path_ = path;
    cd_log_ = "field\tstate\ttrack\tfad\tsend16\tsend17\treg401\n";
    write_header(f_, 0);
    return true;
}

void AudioRecorder::field(sat::Machine& m)
{
    if (!f_) return;
    // The chip's samples of this field, CD-DA included (the machine advanced the driver at vblank; silence when it is
    // not running).
    driver_.resize(m.sound.available() * 2);
    const std::size_t n = m.sound.take(driver_.data(), driver_.size() / 2);
    std::fwrite(driver_.data(), sizeof(std::int16_t), n * 2, f_);
    frames_ += n;

    const snd::Scsp& chip = m.sound.chip();
    const int sends = chip.read8(0x401) << 16 | chip.read8(0x20 * 16 + 0x17) << 8 | chip.read8(0x20 * 17 + 0x17);
    if (m.cd.state != last_state_ || m.cd.track != last_track_ || sends != last_sends_) {
        last_state_ = m.cd.state;
        last_track_ = m.cd.track;
        last_sends_ = sends;
        char line[96];
        std::snprintf(line, sizeof line, "%llu\t%s\t%d\t%u\t%02X\t%02X\t%02X\n", (unsigned long long)m.field,
                      m.cd.state == 3 ? "play" : "pause", m.cd.track, m.cd.fad, sends >> 8 & 0xff, sends & 0xff,
                      sends >> 16);
        cd_log_ += line;
    }

    // The CD-DA the chip plays in the next field.
    feed_.field(m);
}

bool AudioRecorder::close(std::string& error)
{
    if (!f_) return true;
    const std::uint64_t bytes = frames_ * 4;
    std::fseek(f_, 0, SEEK_SET);
    write_header(f_, std::uint32_t(std::min<std::uint64_t>(bytes, 0xFFFFFFF0u)));
    const bool ok = std::fclose(f_) == 0;
    f_ = nullptr;
    if (!ok) error = "cannot finish the WAV file";
    if (std::FILE* c = std::fopen((path_ + ".cd.tsv").c_str(), "w")) {
        std::fputs(cd_log_.c_str(), c);
        std::fclose(c);
    }
    return ok;
}

}  // namespace spe::app
