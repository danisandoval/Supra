// The owner's CD image (CHD v5), read through libchdr. Mirrors tools/chd.py:
// - a frame is 2448 bytes in the CHD: 2352 bytes of sector, then 96 of subcode;
// - tracks come from CHT2 metadata, in order, each padded to a multiple of 4 frames;
// - audio is stored big-endian (raw reads swap it to the little-endian of a .bin);
// - when PGTYPE starts with "V" the pregap is stored in the CHD before the track's INDEX 01.
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "cd/sector_source.h"

struct _chd_file;

namespace spe::cd {

constexpr std::uint32_t kRawSectorBytes = 2352;

struct Track {
    int number = 0;
    std::string type;          // MODE1_RAW, AUDIO, ...
    std::uint32_t frames = 0;  // stored frames, including a stored pregap
    std::uint32_t pregap = 0;
    std::string pgtype;
    std::uint32_t start_frame = 0;  // first stored frame inside the CHD

    bool is_audio() const { return type == "AUDIO"; }
    std::uint32_t stored_pregap() const { return !pgtype.empty() && pgtype[0] == 'V' ? pregap : 0; }
};

class ChdDisc final : public SectorSource {
public:
    // Returns null and sets error when the file cannot be opened or is not a CD image.
    static std::unique_ptr<ChdDisc> open(const std::string& path, std::string& error);
    ~ChdDisc() override;
    ChdDisc(const ChdDisc&) = delete;
    ChdDisc& operator=(const ChdDisc&) = delete;

    const std::vector<Track>& tracks() const { return tracks_; }
    std::uint32_t hunk_bytes() const { return hunk_bytes_; }
    std::uint32_t hunk_count() const { return hunk_count_; }

    // Stored frame `index` of `track` as 2352 bytes, audio in little-endian (byte-identical to the
    // trackNN.bin that tools/extract_disc.py writes).
    bool read_track_raw(const Track& track, std::uint32_t index, std::span<std::uint8_t, kRawSectorBytes> out);

    // SectorSource over the first data track (MODE1): LBA 0 is its INDEX 01.
    std::uint32_t user_sector_count() const override;
    bool read_user_sector(std::uint32_t lba, std::span<std::uint8_t, kUserSectorBytes> out) override;

    const std::string& last_error() const { return error_; }

private:
    ChdDisc() = default;
    const std::uint8_t* frame(std::uint32_t absolute_frame);  // 2448 bytes, or null

    _chd_file* chd_ = nullptr;
    std::vector<Track> tracks_;
    const Track* data_track_ = nullptr;
    std::uint32_t hunk_bytes_ = 0;
    std::uint32_t hunk_count_ = 0;
    std::uint32_t frames_per_hunk_ = 0;
    std::vector<std::uint8_t> hunk_;
    std::uint32_t cached_hunk_ = UINT32_MAX;
    std::string error_;
};

}  // namespace spe::cd
