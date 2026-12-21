#include "cd/chd_disc.h"

#include <libchdr/chd.h>

#include <cstring>
#include <map>
#include <sstream>

namespace spe::cd {

namespace {

constexpr std::uint32_t kFrameBytes = 2448;
constexpr std::uint32_t kTrackPadding = 4;

std::map<std::string, std::string> parse_fields(const std::string& text) {
    std::map<std::string, std::string> fields;
    std::istringstream in(text);
    std::string kv;
    while (in >> kv) {
        const auto colon = kv.find(':');
        if (colon != std::string::npos) fields[kv.substr(0, colon)] = kv.substr(colon + 1);
    }
    return fields;
}

std::uint32_t to_u32(const std::map<std::string, std::string>& f, const char* key) {
    const auto it = f.find(key);
    return it == f.end() ? 0u : std::uint32_t(std::stoul(it->second));
}

}  // namespace

std::unique_ptr<ChdDisc> ChdDisc::open(const std::string& path, std::string& error) {
    std::unique_ptr<ChdDisc> disc(new ChdDisc());
    chd_error err = chd_open(path.c_str(), CHD_OPEN_READ, nullptr, &disc->chd_);
    if (err != CHDERR_NONE) {
        error = "cannot open " + path + ": " + chd_error_string(err);
        disc->chd_ = nullptr;
        return nullptr;
    }
    const chd_header* h = chd_get_header(disc->chd_);
    disc->hunk_bytes_ = h->hunkbytes;
    disc->hunk_count_ = h->totalhunks;
    if (h->hunkbytes % kFrameBytes != 0) {
        error = "hunk size " + std::to_string(h->hunkbytes) + " is not a whole number of CD frames";
        return nullptr;
    }
    disc->frames_per_hunk_ = h->hunkbytes / kFrameBytes;
    disc->hunk_.resize(h->hunkbytes);

    std::uint32_t start = 0;
    for (std::uint32_t index = 0;; ++index) {
        char meta[256] = {};
        std::uint32_t len = 0, tag = 0;
        std::uint8_t flags = 0;
        if (chd_get_metadata(disc->chd_, CDROM_TRACK_METADATA2_TAG, index, meta, sizeof meta - 1, &len, &tag,
                             &flags) != CHDERR_NONE)
            break;
        const auto f = parse_fields(std::string(meta, strnlen(meta, sizeof meta)));
        Track t;
        t.number = int(to_u32(f, "TRACK"));
        t.type = f.count("TYPE") ? f.at("TYPE") : "";
        t.frames = to_u32(f, "FRAMES");
        t.pregap = to_u32(f, "PREGAP");
        t.pgtype = f.count("PGTYPE") ? f.at("PGTYPE") : "";
        t.start_frame = start;
        start += (t.frames + kTrackPadding - 1) / kTrackPadding * kTrackPadding;
        disc->tracks_.push_back(t);
    }
    if (disc->tracks_.empty()) {
        error = "no CHT2 track metadata (not a CD image?)";
        return nullptr;
    }
    if (std::uint64_t(start) * kFrameBytes != h->logicalbytes) {
        error = "track layout (" + std::to_string(start) + " frames) does not match the logical size";
        return nullptr;
    }
    for (const Track& t : disc->tracks_)
        if (t.type.rfind("MODE1", 0) == 0) {
            disc->data_track_ = &t;
            break;
        }
    return disc;
}

ChdDisc::~ChdDisc() {
    if (chd_) chd_close(chd_);
}

const std::uint8_t* ChdDisc::frame(std::uint32_t absolute_frame) {
    const std::uint32_t hunk = absolute_frame / frames_per_hunk_;
    if (hunk >= hunk_count_) {
        error_ = "frame " + std::to_string(absolute_frame) + " is past the end of the disc";
        return nullptr;
    }
    if (hunk != cached_hunk_) {
        const chd_error err = chd_read(chd_, hunk, hunk_.data());
        if (err != CHDERR_NONE) {
            cached_hunk_ = UINT32_MAX;
            error_ = "hunk " + std::to_string(hunk) + ": " + chd_error_string(err);
            return nullptr;
        }
        cached_hunk_ = hunk;
    }
    return hunk_.data() + (absolute_frame % frames_per_hunk_) * kFrameBytes;
}

bool ChdDisc::read_track_raw(const Track& track, std::uint32_t index, std::span<std::uint8_t, kRawSectorBytes> out) {
    if (index >= track.frames) {
        error_ = "frame " + std::to_string(index) + " is past the end of track " + std::to_string(track.number);
        return false;
    }
    const std::uint8_t* src = frame(track.start_frame + index);
    if (!src) return false;
    if (track.is_audio()) {
        for (std::uint32_t i = 0; i < kRawSectorBytes; i += 2) {
            out[i] = src[i + 1];
            out[i + 1] = src[i];
        }
    } else {
        std::memcpy(out.data(), src, kRawSectorBytes);
    }
    return true;
}

std::uint32_t ChdDisc::user_sector_count() const {
    return data_track_ ? data_track_->frames - data_track_->stored_pregap() : 0;
}

bool ChdDisc::read_user_sector(std::uint32_t lba, std::span<std::uint8_t, kUserSectorBytes> out) {
    if (!data_track_) {
        error_ = "the disc has no MODE1 data track";
        return false;
    }
    std::uint8_t raw[kRawSectorBytes];
    if (!read_track_raw(*data_track_, data_track_->stored_pregap() + lba, raw)) return false;
    if (raw[15] != 1) {
        error_ = "sector " + std::to_string(lba) + " is not MODE1";
        return false;
    }
    std::memcpy(out.data(), raw + 16, kUserSectorBytes);
    return true;
}

}  // namespace spe::cd
