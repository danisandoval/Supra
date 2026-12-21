// The latest-version check and the updater at a start of `play` (D0008, after Kamata's host/live/update_launch.h):
// the request runs on its own thread while the disc is opened; before the window opens its answer is awaited a short
// while, a newer release is offered once, and on Yes it is downloaded, checked, put in place, and the program starts
// again. The decisions are host/update_check.h, the requests host/update_net.h, the swap host/update_install.h.
// (Stratos D0008, the owner's 2026-12-13 request. A port wires it into its `play` as Stratos's main.cpp does: start()
// before the disc is opened, finish() before the window; it does nothing while host/port_identity.h's kReleaseRepo is
// empty.)
#pragma once

#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "host/settings.h"

namespace spe::app {

// Whether `play` with these arguments is played by hand: none of the flags of a measured or scripted run (--input,
// --fields, --frame-log, --window, --settings-shot). Only then may the settings menu open by itself (D0006) and the
// update check run (D0008).
bool played_by_hand(const std::vector<std::string>& args);

class UpdateCheck {
public:
    UpdateCheck();
    ~UpdateCheck();
    UpdateCheck(const UpdateCheck&) = delete;
    UpdateCheck& operator=(const UpdateCheck&) = delete;

    // Starts the request when it is wanted: played by hand, `check_updates` on, no SPE_NO_UPDATE_CHECK.
    void start(const host::Settings& settings, bool by_hand);

    // Waits for the answer at most about 3 s and offers a newer release (once: `update_notified` is written to
    // `settings_path` either way). True when the update was put in place and the new program started: this one ends.
    bool finish(const std::filesystem::path& settings_path, host::Settings& settings,
                const std::vector<std::string>& start_again_args);

private:
    struct State;
    std::shared_ptr<State> state_;
};

}  // namespace spe::app
