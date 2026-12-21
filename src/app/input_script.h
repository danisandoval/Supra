// Scripted pad input in the oracle's .inp syntax (tools/oracle/trace.lua), so one script drives both:
//   <frame> <buttons>                     held that frame
//   <first>-<last> <buttons>              held every frame from first to last
//   <first>-<last>/<period>x<hold> <buttons>  from first to last, every period frames, held for hold frames
// Buttons are comma-separated BizHawk names with '_' for ' ' (P1_Start, P2_B); '#' starts a comment.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace spe::app {

struct InputScript {
    // Pad bits per port (sat::Machine::pad layout) by frame.
    std::map<std::uint64_t, std::array<std::uint16_t, 2>> frames;
    // A recording the port wrote (first line "# Recorded by spe ...", autodrive.cpp) is in port fields; any other
    // script is in oracle frames. A pad set in the oracle at frame f reaches the game's pad record (0x060AA990) two
    // frames on, a port pad one field on (sat::Machine::pad is for the field about to run; the port's INTBACK samples
    // it when it completes, at the next vblank-out). In a race (work started by the vblank-out) that puts the port one
    // field early, so spe run plays an oracle script's pads one field later there (race_lag(); 2P Battle,
    // m_battle: 284 of 297 race frames' car objects differed, 1 after, the counter-0 record). Menus (work started by
    // the vblank-in) need no lag: on the Saturn the vblank-out's pad read lands inside the menu's work, which then
    // reacts in the same frame; the port runs the work before the vblank-out (CPU time, debt B0002), and the two
    // offsets cancel (oracle n_battle_watch vs port n_bw: pad record and handler change in one oracle frame, 4962 and
    // 5202; with the lag in menus the port's handler came a field after its pad record, 3566/3567, 3789/3790, and
    // menus that matched moved). trace.lua does the converse for port recordings (one frame early, in races only).
    bool port_fields = false;
    int race_lag() const { return port_fields ? 0 : 1; }

    std::array<std::uint16_t, 2> at(std::uint64_t frame) const {
        const auto it = frames.find(frame);
        return it == frames.end() ? std::array<std::uint16_t, 2>{} : it->second;
    }
};

// Reads a script; returns false and sets error on a bad line or an unknown button.
bool load_input_script(const std::string& path, InputScript& out, std::string& error);

// Maps port fields to oracle frames by game events, so an oracle input script stays in step although the port
// loads faster: the n-th time the port enters a scene/mode state at field p, oracle frame f of the n-th time the
// oracle entered it (its scenes.tsv) lines up with p, and later fields keep that offset until the next state.
// Before the first shared state, the oracle frame is the field.
// Menu handlers are events too: a menu scene writes its pointer before it loads from the CD, so in the oracle the
// menu starts running up to ~90 frames after the scene event, and only its first handler (0x060A8800) marks that.
// The oracle's handlers.tsv beside scenes.tsv (same columns) is read when present; the port reports a handler as
// the state "h:<pointer>" (kHandlerPrefix).
// The race frame counter (0x060AA168) is a third kind of event: a race is one state for minutes while the oracle
// spends a varying number of frames per race frame, so each change of it, keyed "<state>#<times entered>@<value
// hex>", re-anchors too (counters.tsv beside scenes.tsv, when the oracle run has one).
class EventClock {
public:
    static constexpr const char* kHandlerPrefix = "h:";
    // A game pass, keyed by its pass counter's value ("pass@<hex>", run --counter, trace.lua SPE_TRACE_COUNTER, in
    // counters.tsv). Pass anchors fine-tune the offset (the oracle's pass may outlast two fields, B0008), so one is
    // taken only within kPassSlack frames of the current offset. While passes come (a pass anchor within kPassGap
    // fields), a state event within that slack is ignored (the oracle's dump can see a state one pass late); a larger
    // one (a load) still re-anchors.
    static constexpr const char* kPassPrefix = "pass@";
    static constexpr std::int64_t kPassSlack = 4;
    static constexpr std::int64_t kPassGap = 8;
    // With a pass anchor the port plays oracle frame field + (f - p) - kPassLatch for the oracle's pass logged at f and
    // the port's at p. Measured on the driven heat (oracle run heatslip against the port with drive3's state anchors,
    // whose pads equal the oracle's pass by pass, paired by the counter's value: they play field + f - p; with 1 the
    // steering came one pass late).
    static constexpr std::int64_t kPassLatch = 0;
    // run --input-delay, which pass anchors cancel.
    void set_delay(std::int64_t delay) { delay_ = delay; }
    // When the oracle run logged each pass's latched buttons (counters.tsv's pad columns): true and the buttons the
    // oracle's pass after the port's last matched one read, for the port's next pass, while passes come. The port's
    // passes then read exactly the oracle's, whatever frame each oracle pass latched them on (B0008).
    bool pass_pads(std::uint64_t field, std::array<std::uint16_t, 2>& pads) const;
    // Reads the oracle's scenes.tsv (frame, old state, new state) and handlers.tsv beside it if there is one; false
    // and `error` set if scenes.tsv is unreadable.
    bool load(const std::string& scenes_tsv, std::string& error);
    bool loaded() const { return loaded_; }
    // The port entered `state` at `field`.
    void port_state(const std::string& state, std::uint64_t field);
    // The oracle frame that corresponds to port field `field`.
    std::int64_t oracle_frame(std::uint64_t field) const { return std::int64_t(field) + offset_; }

private:
    bool loaded_ = false;
    std::map<std::string, std::vector<std::uint64_t>> oracle_;  // state -> frames it was entered, in order
    std::map<std::string, std::size_t> seen_;                   // state -> times the port entered it
    std::int64_t offset_ = 0;
    std::int64_t last_pass_ = -1000000;  // the field of the last pass anchor taken
    std::int64_t delay_ = 0;
    struct Pass {
        std::uint64_t frame;
        bool has_pads;
        std::array<std::uint16_t, 2> pads;
    };
    std::map<std::string, std::vector<Pass>> passes_;                  // pass key -> its occurrences
    std::vector<std::pair<std::string, std::size_t>> pass_order_;    // every pass in the oracle's order
    std::array<std::uint16_t, 2> next_pads_{};
    bool have_next_ = false;
};

}  // namespace spe::app
