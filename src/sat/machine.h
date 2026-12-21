// The port's Saturn: the memory image, interrupt vectors set through the BIOS, the registry of ported code
// addresses (for calls through pointers) and the field clock. One instance, reached through machine().
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "sat/memory.h"
#include "snd/driver.h"

namespace spe::sat {

struct Snapshot;  // sat/snapshot.h

// A ported function as seen through a code address: SH-2 arguments r4..r7 in, r0 out.
using Thunk = std::uint32_t (*)(std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7);

struct CodeEntry {
    Thunk fn = nullptr;
    const char* name = "";
};

class Machine {
public:
    Machine();

    Memory mem;

    // Interrupt vectors installed through the BIOS (index = SH-2 vector number, value = code address).
    std::array<std::uint32_t, 0x80> vectors{};
    std::uint32_t scu_mask = 0xFFFFFFFF;

    // Code addresses the port can call indirectly: ported functions (registered at start-up) and native stand-ins
    // for BIOS routines.
    std::map<std::uint32_t, CodeEntry> code;
    void register_code(std::uint32_t address, Thunk fn, const char* name);
    std::uint32_t call(std::uint32_t address, std::uint32_t r4, std::uint32_t r5, std::uint32_t r6, std::uint32_t r7);

    // Code overlays that share addresses (Supra D0002 "Overlays in the port"): a program with tag T registers its
    // functions at (T << 28) | address. A call to an address inside any listed image goes to the program whose bytes
    // are in RAM there (the one the game loaded last); with none matching, to the plain registration if there is one.
    struct CodeImage {
        std::uint32_t tag = 0, base = 0;
        std::vector<std::uint8_t> bytes;
        const char* name = "";
    };
    std::vector<CodeImage> overlays;
    // The registry key a call to `address` resolves to (address itself outside the overlays).
    std::uint32_t resolve_code(std::uint32_t address) const;

    // Fields (vblanks) since the game's entry point ran. One field = vblank-out handler, VDP1 frame change and the
    // display latch (below), vblank-in handler, then the host hook (present, input, frame limit).
    std::uint64_t field = 0;
    void vblank();
    // Wait for the next vblank-out only. On the Saturn vblank-out comes at the end of the vertical blank, a few
    // lines after vblank-in, so a wait for it right after a vblank-in wait ends in the same field. vblank() then
    // runs only the vblank-in half of that field.
    void vblank_out();
    bool vblank_out_done = false;  // the vblank-out half of the current field has run (vblank_out())
    std::function<void(Machine&)> on_field;

    // The VDP2 state the current field's picture shows (decision 0002, "Presentation phase"): registers, VRAM and
    // colour RAM as they were at this field's vblank-out, the start of its active display, when the VDP1 frame
    // change also takes place. Game writes after it (the rest of the field's game work, the vblank-in handler) show
    // in the next field's picture. Latched in vblank_out() after its DMA and handler; not in snapshots, since
    // every field's vblank-out latches it again before the host hook draws.
    struct Vdp2Display {
        std::vector<std::uint8_t> regs, vram, cram;
    } display;

    // Host-only presentation during a round change. The live video chips continue running.
    struct RoundTransition {
        Vdp2Display picture;
        bool map = false;
        std::uint64_t prepare_at = 0;
    } round_transition;

    // Standard pads on the two control ports, as the SMPC reports them, active high: bits 15..8 = Right Left Down
    // Up Start A C B, bits 7..3 = R X Y Z L. The host (or an input script) sets them before each field. Both
    // ports have a pad, as on the oracle.
    std::array<std::uint16_t, 2> pad{};
    std::array<bool, 2> pad_connected{true, true};

    // The CD drive as the CD block reports it (src/game/lib_cdc.cpp). Seeks complete at once; while playing, the
    // frame address (FAD) advances 75 sectors a second, as the oracle's status record does, through the play
    // range, then repeats it or pauses. The host plays the CD-DA under the FAD (spe play).
    struct CdDrive {
        struct Track {
            std::uint32_t start = 0, end = 0;  // FAD of INDEX 01 and one past the track's last sector
        };
        std::array<Track, 100> toc{};  // by track number; filled from the disc at boot
        std::uint8_t state = 1;        // 1 pause, 3 play (CD block status codes)
        std::uint8_t track = 1, index = 1;
        std::uint8_t repeat = 0;       // play mode: repeats left (0x0F = forever)
        std::uint32_t fad = 150;
        std::uint32_t play_start = 150, play_end = 150;  // FAD range of the current play request
        std::uint32_t sector_phase = 0;  // 75 sectors per 60000/1001 fields: 75 * 1001 per 60000
        std::uint8_t track_at(std::uint32_t f) const {
            for (std::size_t n = toc.size(); n-- > 1;)
                if (toc[n].end != 0 && f >= toc[n].start && f < toc[n].end) return std::uint8_t(n);
            return track;
        }
        void advance_field() {
            if (state != 3) return;
            sector_phase += 75 * 1001;
            fad += sector_phase / 60000;
            sector_phase %= 60000;
            if (fad >= play_end) {
                if (repeat == 0) {
                    fad = play_end;
                    state = 1;
                } else {
                    if (repeat != 0x0f) --repeat;
                    fad = play_start;
                }
            }
            track = track_at(fad);
        }

        // The CD block's sector buffer as the game uses it for spare RAM (after a won Championship it parks its data
        // there: src/game/lib_cdc.cpp, CDC_PutSctData / CDC_GetSctData). Each partition holds sectors as the words put
        // through the data port 0x25818000 (a 2340-byte put: 3 header words, then data); a get returns a sector's
        // 2324 user bytes, as a get length of 2048 does for a Mode 2 Form 2 sector.
        static constexpr std::size_t kPutWords = 2340 / 4, kHeaderWords = 3, kUserWords = 2324 / 4;
        std::array<std::vector<std::vector<std::uint32_t>>, 24> partitions;
        enum class Transfer { none, put, get } transfer = Transfer::none;
        std::size_t transfer_partition = 0;
        std::vector<std::uint32_t> transfer_words;  // put: the words written so far; get: the words to read
        std::size_t transfer_pos = 0;               // get: the next word
        std::uint32_t data_read() {
            if (transfer != Transfer::get || transfer_pos >= transfer_words.size()) return 0;
            return transfer_words[transfer_pos++];
        }
        void data_write(std::uint32_t v) {
            if (transfer == Transfer::put) transfer_words.push_back(v);
        }
    } cd;

    // The sound driver on sound RAM (src/snd), switched by SMPC SNDON/SNDOFF. Each field it takes pending commands
    // and runs for the field's samples (44100 * 1001 / 60000 a field); the host plays what it renders.
    snd::Driver sound{mem.sound_ram.data()};
    std::uint64_t sound_phase = 0;

    // Top of the port's stack for addressed locals (src/game/port.h SatStack).
    std::uint32_t port_sp = kPortStackBase + kPortStackSize;

    // The game's logic rate (D0007; the helpers are in src/game/rate.h). Host side, never in game RAM. `tick` and
    // `full_step` are the host's choice; `one_field` and `sub` are the running state (in snapshots).
    struct Rate {
        std::uint8_t tick = 30;  // 30 or 60: taken when a one-player race scene starts, never mid-race
        bool full_step = false;  // debug (D0007 check 2): the one-field loop with every helper the identity
        bool one_field = false;  // the race scene's one-field loop runs (tick 60 or the full step)
        std::uint8_t sub = 0;    // the sub-step of the next step: 0 even (the full step), 1 odd
        bool contacts = false;   // this race tick's phase enabled the car contact solver
        bool whole = false;      // within game::rate::WholeTicks (a scope inside a step; not saved)
    } rate;

    // Run control: the runner stops at this field (0 = never) by throwing StopRun out of vblank().
    std::uint64_t stop_at_field = 0;
    struct StopRun {};
    // Thrown by the BIOS's SYS_EXIT (table slot 0x26C): the game leaves for the Saturn's system menu (A+B+C+Start on
    // the title, the clock check's NO, a disc error). The runner ends the game there and sets left_to_system; the
    // host starts the game again from power-on, as choosing Start Application on that menu would.
    struct SystemExit {};
    bool left_to_system = false;

    // The scene loop whose frame wait is running (its scene address, 0 = none). A snapshot taken there (at the end
    // of a field in which the wait ends) is resumed by re-entering that loop (sat/snapshot.h, game/game.cpp).
    std::uint32_t frame_point = 0;
    // While sat::fatal_throws is set: the snapshot to go on from after a fatal error (null: end the run).
    std::function<std::shared_ptr<const Snapshot>(const std::string& message)> on_fatal;
    // Called after a snapshot was loaded, before the game goes on: the host sets the pads for the next field.
    std::function<void(Machine&)> on_restore;

    // Set by the trace mode: one line per call through a code address.
    bool trace_calls = false;

    // The last calls through code addresses (for crash reports), oldest first.
    std::string recent_calls() const;

private:
    std::array<std::uint32_t, 32> recent_{};
    std::size_t recent_pos_ = 0;
};

Machine& machine();

}  // namespace spe::sat
