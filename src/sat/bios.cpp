#include "sat/bios.h"

#include <cstdio>
#include <cstring>

namespace spe::sat {

namespace {

constexpr std::uint32_t kIpAddress = 0x06002000;
constexpr std::uint32_t kSystemIdAddress = 0x06000C00, kSystemIdBytes = 0x100;
constexpr std::uint32_t kTableFirst = 0x06000200, kTableEnd = 0x06000400;
constexpr std::uint32_t kScuIms = 0x25FE00A0;

[[noreturn]] void unsupported(std::uint32_t slot, std::uint32_t r4) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "BIOS routine at table slot 0x%08X is not ported (r4=0x%X)", slot, r4);
    fatal(buf);
}

// Every slot gets a routine; slots the game is not known to use report themselves.
template <std::uint32_t Slot>
std::uint32_t bios_unsupported(std::uint32_t r4, std::uint32_t, std::uint32_t, std::uint32_t) {
    unsupported(Slot, r4);
}

// SYS_SETSINT (0x300) and SYS_SETUINT (0x310): install a handler for an SH-2 vector number. A null handler
// restores the BIOS default, which for the vectors the game uses is "do nothing".
std::uint32_t set_vector(std::uint32_t vec, std::uint32_t handler, std::uint32_t, std::uint32_t) {
    if (vec < machine().vectors.size()) machine().vectors[vec] = handler;
    return 0;
}
std::uint32_t get_vector(std::uint32_t vec, std::uint32_t, std::uint32_t, std::uint32_t) {
    return vec < machine().vectors.size() ? machine().vectors[vec] : 0;
}
// SYS_SETSCUIM (0x340) and SYS_CHGSCUIM (0x344): the SCU interrupt mask, kept by the BIOS and written to IMS.
std::uint32_t set_mask(std::uint32_t mask, std::uint32_t, std::uint32_t, std::uint32_t) {
    machine().scu_mask = mask;
    machine().mem.w32(kScuIms, mask);
    return 0;
}
std::uint32_t change_mask(std::uint32_t and_mask, std::uint32_t or_mask, std::uint32_t, std::uint32_t) {
    return set_mask((machine().scu_mask & and_mask) | or_mask, 0, 0, 0);
}
// SYS_EXIT (0x26C): leave the game for the system menu (CD player, "Start Application"; oracle run sreset1:
// A+B+C+Start on the title). There is no system menu on the PC: the runner ends the game and the host starts it
// again from power-on (Machine::SystemExit).
std::uint32_t sys_exit(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) { throw Machine::SystemExit{}; }
// SYS_CHGSYSCK (0x320): change the system clock (26/28 MHz). Timing is native: nothing to do.
std::uint32_t change_clock(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) { return 0; }

template <std::uint32_t... Slots>
void register_unsupported(Machine& m, std::integer_sequence<std::uint32_t, Slots...>) {
    (m.register_code(bios_routine_address(kTableFirst + Slots * 4), &bios_unsupported<kTableFirst + Slots * 4>,
                     "bios-unported"),
     ...);
}

}  // namespace

bool boot_load(Machine& m, cd::SectorSource& disc, const cd::Iso9660& fs, BootInfo& info, std::string& error) {
    // IP.BIN: the first 16 sectors of the data track; its header gives its size (0xE0) and the first-read
    // address (0xF0). The BIOS copies it to 0x06002000.
    std::uint8_t sector[cd::kUserSectorBytes];
    if (!disc.read_user_sector(0, sector) || std::memcmp(sector, "SEGA SEGASATURN ", 16) != 0) {
        error = "sector 0 of the data track is not a Saturn IP.BIN";
        return false;
    }
    auto be32 = [](const std::uint8_t* p) {
        return (std::uint32_t(p[0]) << 24) | (std::uint32_t(p[1]) << 16) | (std::uint32_t(p[2]) << 8) | p[3];
    };
    info.ip_size = be32(sector + 0xE0);
    info.first_read_address = be32(sector + 0xF0);
    if (info.ip_size == 0 || info.ip_size > 16 * cd::kUserSectorBytes) {
        error = "IP.BIN size out of range";
        return false;
    }
    for (std::uint32_t s = 0; s * cd::kUserSectorBytes < info.ip_size; ++s) {
        if (!disc.read_user_sector(s, sector)) {
            error = "cannot read IP.BIN sector " + std::to_string(s);
            return false;
        }
        const std::uint32_t n = std::min<std::uint32_t>(cd::kUserSectorBytes, info.ip_size - s * cd::kUserSectorBytes);
        std::uint8_t* dst = m.mem.host(kIpAddress + s * cd::kUserSectorBytes, n);
        std::memcpy(dst, sector, n);
        // The BIOS also keeps the system ID (IP.BIN's first 0x100 bytes: maker, product number, version, date,
        // areas, peripherals, title) at 0x06000C00, where games read it (Supra's results code mixes in its bytes).
        if (s == 0) std::memcpy(m.mem.host(kSystemIdAddress, kSystemIdBytes), sector, kSystemIdBytes);
    }

    // The first program file: the first file of the root directory (the BIOS reads the file whose record comes
    // first; the ISO walk lists root files in record order).
    const cd::FileEntry* first = nullptr;
    for (const cd::FileEntry& f : fs.files())
        if (f.path.find('/') == std::string::npos) {
            first = &f;
            break;
        }
    if (!first) {
        error = "no file in the root directory";
        return false;
    }
    std::vector<std::uint8_t> body;
    if (!fs.read(*first, body, error)) return false;
    std::uint8_t* dst = m.mem.host(info.first_read_address, std::uint32_t(body.size()));
    if (!dst) {
        error = "first-read address does not fit in work RAM";
        return false;
    }
    std::memcpy(dst, body.data(), body.size());
    info.first_file = first->path;
    info.first_file_size = first->size;

    // The BIOS function table: every slot points at a native routine.
    register_unsupported(m, std::make_integer_sequence<std::uint32_t, (kTableEnd - kTableFirst) / 4>{});
    for (std::uint32_t slot = kTableFirst; slot < kTableEnd; slot += 4) m.mem.w32(slot, bios_routine_address(slot));
    m.register_code(bios_routine_address(0x0600026C), &sys_exit, "bios-sys-exit");
    m.register_code(bios_routine_address(0x06000300), &set_vector, "bios-set-scu-vector");
    m.register_code(bios_routine_address(0x06000304), &get_vector, "bios-get-scu-vector");
    m.register_code(bios_routine_address(0x06000310), &set_vector, "bios-set-cpu-vector");
    m.register_code(bios_routine_address(0x06000314), &get_vector, "bios-get-cpu-vector");
    m.register_code(bios_routine_address(0x06000320), &change_clock, "bios-change-clock");
    m.register_code(bios_routine_address(0x06000340), &set_mask, "bios-set-scu-mask");
    m.register_code(bios_routine_address(0x06000344), &change_mask, "bios-change-scu-mask");
    set_mask(0xFFFFFFFF, 0, 0, 0);  // everything masked until the game unmasks
    return true;
}

}  // namespace spe::sat
