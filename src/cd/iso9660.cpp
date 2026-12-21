#include "cd/iso9660.h"

#include <cctype>
#include <cstring>

namespace spe::cd {

namespace {

std::uint32_t le32(const std::uint8_t* p) {
    return std::uint32_t(p[0]) | (std::uint32_t(p[1]) << 8) | (std::uint32_t(p[2]) << 16) |
           (std::uint32_t(p[3]) << 24);
}

std::string normalise(const std::string& path) {
    std::string s;
    for (char c : path) s += c == '\\' ? '/' : char(std::toupper(static_cast<unsigned char>(c)));
    while (!s.empty() && s.front() == '/') s.erase(s.begin());
    return s;
}

bool read_sectors(SectorSource& src, std::uint32_t lba, std::uint32_t bytes, std::vector<std::uint8_t>& out,
                  std::string& error) {
    const std::uint32_t count = (bytes + kUserSectorBytes - 1) / kUserSectorBytes;
    if (std::uint64_t(lba) + count > src.user_sector_count()) {
        error = "sectors " + std::to_string(lba) + "+" + std::to_string(count) + " are past the end of the track";
        return false;
    }
    out.resize(std::size_t(count) * kUserSectorBytes);
    for (std::uint32_t i = 0; i < count; ++i) {
        std::span<std::uint8_t, kUserSectorBytes> dst(out.data() + std::size_t(i) * kUserSectorBytes,
                                                      kUserSectorBytes);
        if (!src.read_user_sector(lba + i, dst)) {
            error = "cannot read sector " + std::to_string(lba + i);
            return false;
        }
    }
    out.resize(bytes);
    return true;
}

}  // namespace

std::optional<Iso9660> Iso9660::mount(SectorSource& source, std::string& error) {
    std::vector<std::uint8_t> pvd;
    if (!read_sectors(source, 16, kUserSectorBytes, pvd, error)) return std::nullopt;
    if (pvd[0] != 1 || std::memcmp(pvd.data() + 1, "CD001", 5) != 0) {
        error = "no ISO9660 primary volume descriptor at sector 16";
        return std::nullopt;
    }
    const std::uint8_t* root = pvd.data() + 156;
    Iso9660 fs(source);
    if (!fs.walk(le32(root + 2), le32(root + 10), "", 0, error)) return std::nullopt;
    return fs;
}

bool Iso9660::walk(std::uint32_t lba, std::uint32_t size, const std::string& prefix, int depth,
                   std::string& error) {
    if (depth > 8) {
        error = "directory nesting deeper than 8 at " + prefix;
        return false;
    }
    std::vector<std::uint8_t> data;
    if (!read_sectors(*source_, lba, size, data, error)) return false;
    std::uint32_t pos = 0;
    while (pos < size) {
        const std::uint8_t n = data[pos];
        if (n == 0) {  // records never cross a sector: skip to the next one
            pos = (pos / kUserSectorBytes + 1) * kUserSectorBytes;
            continue;
        }
        if (n < 34 || pos + n > size) {
            error = "bad directory record at sector " + std::to_string(lba) + " offset " + std::to_string(pos);
            return false;
        }
        const std::uint8_t* rec = data.data() + pos;
        pos += n;
        const std::uint8_t name_len = rec[32];
        if (33u + name_len > n) {
            error = "bad name length in a directory record at sector " + std::to_string(lba);
            return false;
        }
        if (name_len == 1 && (rec[33] == 0 || rec[33] == 1)) continue;  // "." and ".."
        std::string name(reinterpret_cast<const char*>(rec + 33), name_len);
        if (const auto semi = name.find(';'); semi != std::string::npos) name.resize(semi);
        const std::string path = prefix.empty() ? name : prefix + "/" + name;
        const std::uint32_t ext = le32(rec + 2), len = le32(rec + 10);
        if (rec[25] & 2) {
            if (!walk(ext, len, path, depth + 1, error)) return false;
        } else {
            files_.push_back({path, ext, len});
        }
    }
    return true;
}

const FileEntry* Iso9660::find(const std::string& path) const {
    const std::string want = normalise(path);
    for (const FileEntry& f : files_)
        if (normalise(f.path) == want) return &f;
    return nullptr;
}

bool Iso9660::read(const FileEntry& entry, std::vector<std::uint8_t>& out, std::string& error) const {
    return read_sectors(*source_, entry.lba, entry.size, out, error);
}

}  // namespace spe::cd
