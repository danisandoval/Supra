// Starting the ported game (after Hornet's src/game/game.cpp; D0002 "Boot in the port"). The port boots like the
// BIOS (IP.BIN, 0.BIN at 0x06009000) and runs 0.BIN's own code from its entry, so its set-up (the service table at
// 0x06002000, the interrupt vectors, the 0x06000CCC parameters) happens as in the game. 0.BIN's library calls are
// native stand-ins (lib_*.cpp); 0.BIN then loads 0STC/1.BIN to 0x06018000 and calls it (0x0600AF64).
#include "game/game.h"

#include <utility>

#include "game/functions.h"
#include "game/lib.h"
#include "sat/bios.h"
#include "sat/devices.h"

namespace spe::game {

namespace {

// 0.BIN's interrupt entry stubs (0x06013254 + 6 k: `mov #k,r0; bra common; shll2 r0`), installed as the SH-2 vectors
// 0x40..0x5F through BIOS slot 0x300 by 0x0600F1C8: the common part saves the registers and calls the handler 0.BIN
// keeps at 0x060179CC + 4 k, if any. The port calls that handler.
constexpr std::uint32_t kStubTable = 0x06014750;  // the stub of each vector 0x40..0x5F
constexpr std::uint32_t kHandlers = 0x060179CC;

template <std::uint32_t K>
std::uint32_t interrupt_stub(std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) {
    const std::uint32_t handler = mem().r32(kHandlers + 4 * K);
    if (handler != 0) call(handler);
    return 0;
}

template <std::size_t... K>
void register_stubs(sat::Machine& m, std::index_sequence<K...>) {
    constexpr sat::Thunk stubs[] = {&interrupt_stub<std::uint32_t(K)>...};
    for (std::uint32_t v = 0; v < 0x20; ++v) {
        const std::uint32_t stub = m.mem.r32(kStubTable + 4 * v);
        const std::uint32_t k = m.mem.r8(stub + 1);  // the stub's own `mov #k,r0`
        if (k < sizeof...(K)) m.register_code(stub, stubs[k], "0.BIN interrupt stub");
    }
}

}  // namespace

void fill_toc(sat::Machine::CdDrive& cd, const cd::ChdDisc& disc) {
    std::uint32_t fad = 150;
    for (const cd::Track& t : disc.tracks()) {
        if (t.number <= 0 || std::size_t(t.number) >= cd.toc.size()) continue;
        const std::uint32_t start = fad + t.pregap;
        const std::uint32_t end = start + (t.frames - t.stored_pregap());
        cd.toc[std::size_t(t.number)] = {start, end};
        fad = end;
    }
}

bool run_game(sat::Machine& m, cd::ChdDisc& disc, const cd::Iso9660& fs, std::string& error) {
    sat::map_default_devices(m.mem);
    fill_toc(m.cd, disc);
    sat::BootInfo info;
    if (!sat::boot_load(m, disc, fs, info, error)) return false;
    if (info.first_read_address != 0x06009000 || info.first_file != "0.BIN") {
        error = "unexpected first program " + info.first_file + " (this port is for Sega Touring Car Championship, USA)";
        return false;
    }
    register_ported(m);
    // The tagged overlays' images (remaining.tsv `overlay` lines, generated into overlays.inc): a call into their
    // range goes to the one whose bytes the game loaded there (sat::Machine::resolve_code; D0002).
    m.overlays.clear();
#define SPE_OVERLAY(tag, file, base)                                                              \
    if (const cd::FileEntry* f = fs.find(file)) {                                                 \
        sat::Machine::CodeImage o{tag, base, {}, file};                                           \
        if (!fs.read(*f, o.bytes, error)) return false;                                           \
        m.overlays.push_back(std::move(o));                                                       \
    } else {                                                                                      \
        error = std::string("no ") + file + " on the disc";                                       \
        return false;                                                                             \
    }
#include "overlays.inc"  // generated into the build tree (src/game/CMakeLists.txt)
#undef SPE_OVERLAY
    register_stubs(m, std::make_index_sequence<0x20>{});
    // 0x0600ABC6: `rts`, the handler 0x0600ADFC installs while the peripheral library starts (not a Ghidra function).
    m.register_code(0x0600abc6, [](std::uint32_t, std::uint32_t, std::uint32_t, std::uint32_t) -> std::uint32_t { return 0; },
                    "0.BIN rts");
    // The BIOS's backup-library init (slot 0x358) is native (lib_bup.cpp).
    m.register_code(m.mem.r32(0x06000358), &bup_init_slot, "bios-bup-init");
    gfs_attach(disc, fs);
    bup_state_part();  // (the saves and the odd steps' pads go with a snapshot)
    m.left_to_system = false;
    try {
        f_06009000();
    } catch (const sat::Machine::StopRun&) {
    } catch (const sat::Machine::SystemExit&) {
        m.left_to_system = true;  // SYS_EXIT: the host starts the game again (sat/bios.cpp)
    }
    return true;
}

// 0x06000678 (BIOS work RAM): 0.BIN's 0x0600B060 calls it after the file load, which itself already entered
// 0x06018000 and never returns; kept as D0002 describes, entering 1.BIN's crt0.
void f_06000678() { f_06018000(); }

}  // namespace spe::game
