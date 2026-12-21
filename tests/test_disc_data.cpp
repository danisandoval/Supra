// Question: does the kit read the owner's Saturn disc (the first .chd in local/) and boot-load it as the BIOS does?
// Any game: a data track first, an ISO9660 root with files, an IP.BIN that says SEGA SEGASATURN, and the first program
// file loaded at the IP's first-read address in work RAM-H, byte for byte as the file. Skips (77) without a disc.
// A port adds its own disc test with its image's track layout and SHA-1s (Stratos's tests/test_disc_data.cpp).
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "cd/chd_disc.h"
#include "cd/iso9660.h"
#include "check.h"
#include "sat/bios.h"
#include "sat/devices.h"
#include "sat/machine.h"

using namespace spe::cd;
namespace fs = std::filesystem;

int main() {
    std::vector<fs::path> found;
    std::error_code ec;
    for (const auto& e : fs::directory_iterator(fs::path(SPE_SOURCE_DIR) / "local", ec))
        if (e.is_regular_file() && e.path().extension() == ".chd") found.push_back(e.path());
    if (found.empty()) {
        std::printf("skipped: no .chd in local/\n");
        return 77;
    }
    std::sort(found.begin(), found.end());
    const std::string path = found.front().string();
    std::string error;
    auto disc = ChdDisc::open(path, error);
    CHECK(disc != nullptr);
    if (!disc) {
        std::fprintf(stderr, "open %s: %s\n", path.c_str(), error.c_str());
        return 1;
    }
    CHECK(!disc->tracks().empty());
    CHECK_EQ(disc->tracks().front().number, 1);
    CHECK(disc->tracks().front().type.rfind("MODE1", 0) == 0);

    auto iso = Iso9660::mount(*disc, error);
    CHECK(iso.has_value());
    if (!iso) {
        std::fprintf(stderr, "mount: %s\n", error.c_str());
        return 1;
    }
    CHECK(!iso->files().empty());

    spe::sat::Machine& m = spe::sat::machine();  // the one machine the BIOS stand-ins write through
    spe::sat::map_default_devices(m.mem);
    spe::sat::BootInfo info;
    CHECK(spe::sat::boot_load(m, *disc, *iso, info, error));
    std::string hw;
    for (std::uint32_t i = 0; i < 15; ++i) hw += char(m.mem.r8(0x06002000 + i));
    CHECK_EQ(hw, std::string("SEGA SEGASATURN"));
    CHECK(info.first_read_address >= 0x06000000 && info.first_read_address < 0x06100000);
    const FileEntry* f = iso->find(info.first_file);
    CHECK(f != nullptr);
    if (f) {
        std::vector<std::uint8_t> body;
        CHECK(iso->read(*f, body, error));
        bool same = body.size() == info.first_file_size;
        for (std::size_t i = 0; same && i < body.size(); ++i)
            same = m.mem.r8(info.first_read_address + std::uint32_t(i)) == body[i];
        CHECK(same);
    }
    std::printf("%s: first program %s at 0x%08X\n", path.c_str(), info.first_file.c_str(), info.first_read_address);
    return spe::test::result();
}
