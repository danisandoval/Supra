// Question: does Iso9660 walk a small hand-built image correctly: root and subdirectory files, ";1" stripped,
// a record list that continues in the directory's next sector, case-insensitive find, file bodies, and
// clean errors for a missing volume descriptor and an extent past the end of the track?
#include <cstring>
#include <string>
#include <vector>

#include "cd/iso9660.h"
#include "check.h"

using namespace spe::cd;

namespace {

class MemoryImage final : public SectorSource {
public:
    explicit MemoryImage(std::uint32_t sectors) : data(std::size_t(sectors) * kUserSectorBytes) {}
    std::uint32_t user_sector_count() const override { return std::uint32_t(data.size() / kUserSectorBytes); }
    bool read_user_sector(std::uint32_t lba, std::span<std::uint8_t, kUserSectorBytes> out) override {
        if (lba >= user_sector_count()) return false;
        std::memcpy(out.data(), data.data() + std::size_t(lba) * kUserSectorBytes, kUserSectorBytes);
        return true;
    }
    std::uint8_t* at(std::uint32_t lba, std::uint32_t offset = 0) {
        return data.data() + std::size_t(lba) * kUserSectorBytes + offset;
    }
    std::vector<std::uint8_t> data;
};

void put32(std::uint8_t* p, std::uint32_t v) {  // both-endian field: little then big
    for (int i = 0; i < 4; ++i) {
        p[i] = std::uint8_t(v >> (8 * i));
        p[7 - i] = std::uint8_t(v >> (8 * i));
    }
}

// Writes one directory record at p and returns its length.
std::uint32_t record(std::uint8_t* p, const std::string& name, std::uint32_t lba, std::uint32_t size, bool dir) {
    const std::uint32_t len = (33 + std::uint32_t(name.size()) + 1) & ~1u;
    std::memset(p, 0, len);
    p[0] = std::uint8_t(len);
    put32(p + 2, lba);
    put32(p + 10, size);
    p[25] = dir ? 2 : 0;
    p[32] = std::uint8_t(name.size());
    std::memcpy(p + 33, name.data(), name.size());
    return len;
}

std::uint32_t dots(std::uint8_t* p, std::uint32_t self, std::uint32_t parent) {
    std::uint32_t n = record(p, std::string(1, '\0'), self, kUserSectorBytes, true);
    return n + record(p + n, std::string(1, '\1'), parent, kUserSectorBytes, true);
}

}  // namespace

int main() {
    // Layout: 16 PVD, 18-19 root (two sectors), 20 SUB dir, 21 A.BIN, 22-23 BIG.DAT, 24 SUB/C.TXT.
    MemoryImage img(25);
    std::uint8_t* pvd = img.at(16);
    pvd[0] = 1;
    std::memcpy(pvd + 1, "CD001", 5);
    record(pvd + 156, std::string(1, '\0'), 18, 2 * kUserSectorBytes, true);

    std::uint32_t pos = dots(img.at(18), 18, 18);
    pos += record(img.at(18, pos), "A.BIN;1", 21, 5, false);
    pos += record(img.at(18, pos), "SUB", 20, kUserSectorBytes, true);
    record(img.at(19), "BIG.DAT;1", 22, 3000, false);  // second root sector

    pos = dots(img.at(20), 20, 18);
    record(img.at(20, pos), "C.TXT;1", 24, 3, false);

    std::memcpy(img.at(21), "hello", 5);
    for (std::uint32_t i = 0; i < 3000; ++i) *img.at(22, i) = std::uint8_t(i * 7);
    std::memcpy(img.at(24), "sub", 3);

    std::string error;
    auto iso = Iso9660::mount(img, error);
    CHECK(iso.has_value());
    if (!iso) {
        std::fprintf(stderr, "mount: %s\n", error.c_str());
        return 1;
    }
    CHECK_EQ(iso->files().size(), std::size_t(3));
    if (iso->files().size() == 3) {
        CHECK_EQ(iso->files()[0].path, "A.BIN");
        CHECK_EQ(iso->files()[1].path, "SUB/C.TXT");
        CHECK_EQ(iso->files()[2].path, "BIG.DAT");
    }

    const FileEntry* c = iso->find("sub\\c.txt");
    CHECK(c != nullptr);
    std::vector<std::uint8_t> body;
    if (c) {
        CHECK(iso->read(*c, body, error));
        CHECK_EQ(std::string(body.begin(), body.end()), "sub");
    }
    const FileEntry* big = iso->find("/BIG.DAT");
    CHECK(big != nullptr);
    if (big) {
        CHECK(iso->read(*big, body, error));
        CHECK_EQ(body.size(), std::size_t(3000));
        bool same = body.size() == 3000;
        for (std::uint32_t i = 0; same && i < 3000; ++i) same = body[i] == std::uint8_t(i * 7);
        CHECK(same);
    }
    CHECK(iso->find("MISSING.BIN") == nullptr);

    // A file whose extent runs past the end of the track fails cleanly.
    FileEntry bad{"BAD", 24, 3 * kUserSectorBytes};
    CHECK(!iso->read(bad, body, error));
    CHECK(error.find("past the end") != std::string::npos);

    // No "CD001" at sector 16.
    MemoryImage blank(17);
    CHECK(!Iso9660::mount(blank, error).has_value());
    CHECK(error.find("volume descriptor") != std::string::npos);
    return spe::test::result();
}
