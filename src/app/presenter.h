// The presenter of `supra play` (D0006): Stratos's src/app/presenter.h cut to what Supra has, as Hornet's D0004 did: the
// original picture and the scaled 4:3 picture, the steady present, the pads, the sound, the enhanced picture (the
// modern renderer, widescreen), the CRT beam simulation (D0005) and the settings menu's hold and live changes.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "app/host_audio.h"
#include "app/host_window.h"
#include "app/settings_menu.h"
#include "gfx/renderer.h"
#include "gfx/vdp1_list.h"
#include "host/beam_clock.h"
#include "host/field_pacer.h"
#include "host/frame_log.h"
#include "sat/machine.h"

namespace spe::app {

// The VDP1 framebuffer the VDP2 shows, drawn by the renderer from the snapshot the VDP1 device took when that frame's
// drawing started (sat::Vdp1Device::shown, from its erase word; redrawn only when the shown frame changes): the
// picture `run --dump-at` writes. Null when nothing has been drawn yet.
struct SpriteLayer {
    std::vector<std::uint16_t> fb;
    std::uint64_t drawn_for = ~0ull;
    bool ok = false;
    const std::uint16_t* get(sat::Machine& m, gfx::Renderer& renderer);
};

// The picture of the field that has just run (Stratos decision 0002, "Presentation phase"): the VDP2 state latched at
// the field's vblank-out (sat::Machine::display) over the VDP1 framebuffer the frame change at the same vblank-out made
// the shown one. Before the first vblank-out, the live state.
gfx::Vdp2View field_picture(sat::Machine& m, SpriteLayer& sprites, gfx::Renderer* renderer);

// The VDP1 snapshot the shown framebuffer was drawn from and its frame-change count; false when nothing has been
// drawn yet.
bool shown_vdp1(sat::Machine& m, gfx::Vdp1View& vdp1, std::uint64_t& key);

// The renderer's view of one of the beam clock's refreshes (`supra play`).
gfx::BeamRefresh beam_refresh(const host::BeamClock::Refresh& r);

// The settings the game's code and the capture read (D0010): the music, the bonus content, the event and the level of
// detail, at the start of a played run and at each change in the settings menu. Never called by `run`.
void apply_game_settings(const host::Settings& s);

// It runs inside sat::Machine::on_field, the game's frame wait, so there is no game thread. Each field: window events,
// the field's sound, the field's picture presented, the pads for the next field, then the wait for the next field's
// deadline (host::FieldPacer: 60000/1001 fields a second, as the Saturn).
// The steady present (Stratos D0005): the picture is drawn as soon as the field has run and handed to the display
// kPresentOffsetNs after the field's deadline, so pictures reach the display 1001/60 ms apart whatever the work took.
// The CRT beam simulation (Stratos D0005 "CRT beam, rework" and "CRT beam, integer lock"): with crt_beam the display is
// the clock. One vsynced present a display refresh, back to back (2 buffers, latency 1): each present waits on the swap
// chain's frame-latency wait (Renderer::wait_refresh), whose return, when it blocks, is the flip of the present before.
// host::BeamClock starts a field every Nf refreshes (fields stay 59.94 a second on average: sound and the CD unchanged).
// Refresh period: the median of single-refresh flip spacings (the miss test) and, for Nf, the slope over about 10 s of
// flips. A blocking wait more than 1.5 T after the last flip, beyond the presents queued since, is m missed refreshes:
// they join the next refresh's span and the clock stays true; a gap over 100 ms (a stall) restarts the field at the next
// refresh. Start check over the first 120 single-refresh spacings: within 0.5% of the display mode's period and Nf >= 1.9,
// else off (said once; also if no spacing is seen by field 600). Missed refreshes over the beam's fields 601-1200 (stalls
// of over a field aside) above 2% turn it off. A field with no blocking wait (a hidden window, vsync forced off) sleeps
// out its 1001/60 ms, so the game never runs fast. The exit line prints the measured rate, refreshes, misses, stalls,
// 5-refresh fields, and after field 600 the fields a second and the flip spacing.
// The integer lock (D0005 "CRT beam, integer lock"): at the start check, when Nf is within 0.3% of a whole N (4 at 240
// Hz, 2 at 120 Hz), each field is exactly N refreshes, the game runs at refresh / N and both sound voices are pitched to
// match; else the fractional clock above, said once (144 Hz: Nf 2.40; 165 Hz: 2.75).
class Presenter {
public:
    struct Options {
        bool paced = true;  // false (--unpaced, checks): no waits, every picture presented at once
        // host::play_resolution: original (the Saturn's own picture, bit-exact with `run`'s frames), 1..8 or window
        // (the scaled picture, D0005: the VDP1 list at scale on the GPU, the VDP2 per output dot).
        int resolution = gfx::kResolutionOriginal;
        gfx::Display display;  // sharp or crt (only with a resolution other than original)
        // The CRT beam simulation (crt_beam = on): asked only with display = crt and a resolution other than original.
        // Off, said once, where the display cannot take it (see the constructor).
        bool crt_beam = false;
        // The enhanced picture (a resolution other than original; D0005 after Stratos and Hornet): the modern renderer
        // (the 3D scene from the capture, game/wide.h, as float triangles with depth) or the saturn one (the VDP1's dots
        // at scale); the display aspect (Hor+ past 4:3; 0 fills the window); the HUD's anchoring; the texture filter
        // and the depth path of the modern renderer.
        bool modern = true;
        double aspect = 4.0 / 3.0;
        int hud = 0;
        int texture_filter = 0;
        int anisotropy = 8;
        int depth = gfx::kDepthAuto;
        int shadow = 1;  // the car shadows (host::Settings::shadow): 1 the HD shadow (the modern renderer only)
    };
    // `audio` and `log` may be null. A log asked with the beam's columns is opened with them (frame_log.h, version 3).
    Presenter(HostWindow& window, gfx::Renderer& renderer, HostAudio* audio, host::FrameLog* log, Options options);
    ~Presenter();
    Presenter(const Presenter&) = delete;
    Presenter& operator=(const Presenter&) = delete;

    // The on_field hook: throws sat::Machine::StopRun once the window is closed (or Escape pressed).
    void field(sat::Machine& m);

    // Pads from a script instead of the window (--input, measured runs): set before each field's return.
    void set_scripted(bool on) { scripted_ = on; }

    // The settings menu (D0006): F1 or a pad's Back opens it in a field's hold (no field runs while it is open); `start`
    // is the settings in force at the start (the restart check); `start_again` restarts Supra with the same arguments
    // (RESTART). `shot_field` (non-zero): a developer's shot, the menu opens there at row `shot_row` and its picture goes
    // to `shot_path` (PPM) and the run ends.
    void set_settings_menu(SettingsMenu* menu, const host::Settings& start, std::function<bool()> start_again,
                           std::uint64_t shot_field, std::string shot_path, int shot_row);

    // The enhanced picture of the field that has just run, read back at `resolution` (scaled_size against an output
    // of out_width x out_height): what present_scaled shows (play --shot-at with a resolution).
    bool shot(sat::Machine& m, int out_width, int out_height, gfx::Image& out, std::string& error);
    // Fields drawn with the capture's 3D scene (the modern renderer), and all enhanced fields (printed at exit).
    std::uint64_t wide_fields() const { return wide_fields_; }

private:
    // The enhanced picture's inputs for this field: the shown VDP1 list, the VDP2 view, the wide list (wide_on_) and
    // the output's aspect.
    struct Enhanced {
        gfx::Vdp1View vdp1;
        std::uint64_t key = 0;
        bool has_vdp1 = false;
        gfx::Vdp2View view;
        int w = 0, h = 0;
        double aspect = 4.0 / 3.0;
    };
    Enhanced enhanced(sat::Machine& m);
    Enhanced standings_{};
    std::vector<std::uint8_t> standings_vram_;

public:

private:
    using Clock = std::chrono::steady_clock;
    std::int64_t now_ns() const;
    std::int64_t wait_until(std::int64_t target_ns);  // returns the time spun

    // The beam simulation: the wait before a refresh's present (flip, misses, stalls, the period); the end of a field
    // (start check, the 2% rule, statistics); turning it off (said once).
    void beam_wait(host::FrameLogRecord& row);
    void beam_field_end(host::FrameLogRecord& row);
    void beam_off(const char* why);
    double beam_period_ns() const;  // the period for the miss test: the median spacing, else the mode's
    void set_audio_ratio(double ratio);  // the voices' rate, clamped to the lock's bound
    void add_episode(std::uint64_t field, int missed, bool stall);
    // The clock's next refresh, noted in the field's frame log row (its first phase, its largest span).
    host::BeamClock::Refresh take_refresh(host::FrameLogRecord& row);

    // The settings menu (D0006, after Stratos's presenter): the hold (the menu open, the last picture darkened under it,
    // the sound stopped, the field clock re-based on close, the pads latched until released), the live changes (the
    // display, the texture filter, the aspect, the HUD, the window; the enhanced sizes between each other; the rest waits
    // for a restart, host::needs_restart).
    void hold(sat::Machine& m, bool first_start);
    void apply_live(const host::Settings& s);
    void apply_shadow();  // options_.shadow to the capture and the renderer (the HD car shadow, D0008 point 12)
    SettingsMenu* menu_ = nullptr;
    host::Settings menu_now_;               // the values applied last (live changes compare against these)
    std::function<bool()> start_again_;
    std::uint64_t shot_field_ = 0;
    std::string shot_path_;
    int shot_row_ = 0;
    bool first_open_checked_ = false;
    std::array<std::uint16_t, 2> pad_latch_{};  // the pads' bits held when the menu closed: the game's again on release

    // After the deadline (Stratos D0005, measured at 4K 240 Hz: the picture is ready 1.4 ms after the deadline at the
    // median, 4.1 ms p99); the sleep stops kSpinNs short and spins the rest. SUPRA_PRESENT_OFFSET_US overrides it,
    // SUPRA_PRESENT=asap turns the steady present off (each picture shown as soon as drawn).
    static constexpr std::int64_t kPresentOffsetNs = 6'000'000;
    static constexpr std::int64_t kSpinNs = 500'000;
    static constexpr double kFieldNs = 50'050'000.0 / 3.0;  // 1001/60 ms

    HostWindow& window_;
    gfx::Renderer& renderer_;
    HostAudio* audio_;
    host::FrameLog* log_;
    Options options_;
    bool steady_ = true;
    bool scripted_ = false;
    std::int64_t present_offset_ns_ = kPresentOffsetNs;
    std::int64_t spin_ns_ = kSpinNs;
    SpriteLayer sprites_;
    Clock::time_point epoch_;
    host::FieldPacer pacer_{0};
    std::int64_t field_deadline_ns_ = -1;  // the deadline the current field started at
    std::int64_t last_return_ns_ = -1, last_wake_ns_ = -1;
    bool reported_ = false;
    // The GPU time of the scaled pictures from field 100 (printed at exit with a frame log).
    std::vector<double> gpu_ms_;
    int last_width_ = 0, last_height_ = 0;
    // The enhanced picture's wide list (app/widescreen.h), rebuilt each field from the capture.
    gfx::Vdp1Wide wide_;
    bool wide_on_ = false;
    std::array<std::uint8_t, 0x120> regs_mix_{};  // the enhanced 3D picture's VDP2 registers (enhanced())
    std::uint64_t wide_fields_ = 0, fields_enhanced_ = 0;

    // The beam simulation (see the class comment).
    gfx::Display display_;                 // what the renderer shows (the beam's subframes set while the beam is on)
    bool beam_asked_ = false, beam_ = false, beam_checked_ = false;
    host::BeamClock clock_;
    double mode_period_ns_ = 0;            // from the display mode (SDL), 0 when unknown
    std::vector<std::int64_t> steps_;      // the last 240 single-refresh flip spacings (ns)
    std::size_t step_at_ = 0;
    std::uint64_t step_count_ = 0;
    double median_ns_ = 0;                 // their median, refreshed every 60
    std::int64_t epoch_ns_ = 0;            // epoch_ on steady_clock's own timeline (the waits' returns)
    std::uint64_t queued_ = 0;             // presents queued
    std::int64_t last_flip_ns_ = -1;       // the last flip seen (a blocking wait's return), presenter clock
    std::uint64_t last_flip_q_ = 0;        // presents queued at that flip (the flip was the last of them)
    double refresh_index_ = 0;             // display refreshes at the last flip (presents and misses)
    std::int64_t anchor_ns_ = -1;          // the slope's start: a flip and its refresh index
    double anchor_index_ = 0, slope_ns_ = 0;
    std::uint64_t beam_fields_ = 0, stalls_ = 0;
    std::uint64_t rule_refreshes_ = 0, rule_missed_ = 0;  // the 2% rule's window (beam fields 601-1200)
    bool field_blocked_ = false;           // a blocking wait in the current field
    std::int64_t field_wait_ns_ = 0;       // time blocked in the current field's waits
    std::int64_t refresh0_ns_ = -1;        // the current field's refresh-0 wait return
    // After field 600 (the exit line): single-refresh spacings, flips and misses, fields and their time, 5-refresh fields.
    std::vector<std::int64_t> late_steps_;
    std::uint64_t late_flips_ = 0, late_missed_ = 0, late_fields_ = 0, late_long_from_ = 0;
    std::int64_t late_first_ns_ = -1, late_last_ns_ = -1;
    bool late_started_ = false;
    // The integer lock (D0005 "CRT beam, integer lock"): with Nf within kLockBound of a whole N >= 2 at the start check,
    // each field is exactly N refreshes (the game runs at refresh / N) and both sound voices play at the fields' rate /
    // 59.94 (clamped to the same bound): first from the start check's median, then once from the fields a second
    // measured over kRateFields fields from the beam's field 600 on (a stretch with no stall or late start). Else the
    // fractional clock, with the reason said once.
    static constexpr double kLockBound = 0.003;
    static constexpr std::uint64_t kRateFields = 1200;
    int lock_n_ = 0;                       // locked: refreshes a field; 0: the fractional clock
    int output_hdr_ = -1;                  // at the start check: Renderer::output_hdr (1 HDR, said once)
    std::string lock_why_;                 // why not locked (the start line's reason)
    double audio_ratio_ = 1.0;
    std::int64_t rate_anchor_ns_ = -1;     // the sound rate's window: its first flip, beam field and late starts
    std::uint64_t rate_anchor_fields_ = 0, rate_late_starts_ = 0, rate_restarts_ = 0;
    std::uint64_t rate_field_ = 0;         // the field the measured rate was set at (0: not yet)
    double rate_fields_hz_ = 0;            // that measurement
    double rate_refresh_hz_ = 0;           // the refreshes a second (misses counted) over the same window
    double rate_anchor_index_ = 0;         // refresh_index_ at the window's start
    std::uint64_t field_now_ = 0;          // the field being presented
    std::uint64_t off_field_ = 0;          // the field the beam turned off at (0: it did not)
    HostAudio::Stats rate_audio_;          // the sound's queues at that field (the exit line compares)
    // The miss rule's episodes: each gap found (its field, the refreshes missed, a stall), the first kEpisodesShown kept
    // for the exit line.
    struct Episode {
        std::uint64_t field = 0;
        int missed = 0;
        bool stall = false;
    };
    static constexpr std::size_t kEpisodesShown = 32;
    std::vector<Episode> episodes_;
    std::uint64_t episodes_total_ = 0;
};

}  // namespace spe::app
