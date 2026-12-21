// ISO9660 file system on a SectorSource: the primary volume descriptor at sector 16, directories walked from
// the root record. Same reading as tools/extract_disc.py (names without ";1", paths joined with '/').
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cd/sector_source.h"

namespace spe::cd {

struct FileEntry {
    std::string path;  // e.g. "0RALLY.DAT" or "DIR/FILE.BIN", as on the disc
    std::uint32_t lba = 0;
    std::uint32_t size = 0;
};

class Iso9660 {
public:
    // Reads the volume descriptor and every directory; returns nullopt and sets error on failure.
    static std::optional<Iso9660> mount(SectorSource& source, std::string& error);

    const std::vector<FileEntry>& files() const { return files_; }  // disc order (directory walk order)
    const FileEntry* find(const std::string& path) const;           // case-insensitive, '/' or '\' separators
    bool read(const FileEntry& entry, std::vector<std::uint8_t>& out, std::string& error) const;

private:
    explicit Iso9660(SectorSource& source) : source_(&source) {}
    bool walk(std::uint32_t lba, std::uint32_t size, const std::string& prefix, int depth, std::string& error);

    SectorSource* source_;
    std::vector<FileEntry> files_;
};

}  // namespace spe::cd
