#include "app/update_launch.h"

#include <SDL3/SDL.h>

#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

#include "app/host_window.h"
#include "app/version.h"
#include "host/atomic_file.h"
#include "host/port_identity.h"
#include "host/update_check.h"
#include "host/update_install.h"
#include "host/update_net.h"

namespace fs = std::filesystem;
namespace upd = spe::host::update;

namespace spe::app {

namespace {

constexpr auto kAnswerWait = std::chrono::milliseconds(3200);
const std::string kName = host::kPortName;
std::string release_page() { return "https://github.com/" + std::string(host::kReleaseRepo) + "/releases/latest"; }

const upd::Version kCurrent{SUPRA_VERSION_MAJOR, SUPRA_VERSION_MINOR, SUPRA_VERSION_PATCH};

// A question with two buttons (the first is Return's, the second Escape's); true for the first. No window yet: the
// box stands alone (SDL allows it before SDL_Init).
bool ask(const std::string& message, const char* yes, const char* no, bool warning = false) {
    const SDL_MessageBoxButtonData buttons[] = {
        {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, yes},
        {SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, no},
    };
    const SDL_MessageBoxData data = {
        SDL_MessageBoxFlags((warning ? SDL_MESSAGEBOX_WARNING : SDL_MESSAGEBOX_INFORMATION) |
                            SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT),
        nullptr, host::kPortName, message.c_str(), 2, buttons, nullptr};
    int pressed = 0;
    if (!SDL_ShowMessageBox(&data, &pressed)) {
        std::printf("update: no message box (%s)\n", SDL_GetError());
        return false;
    }
    return pressed == 1;
}

void open_release_page() {
    if (!SDL_OpenURL(release_page().c_str())) std::printf("update: the page did not open (%s)\n", SDL_GetError());
}

// Writes `update_notified` alone into the settings file (its other lines and comments kept).
void record_notified(const fs::path& settings_path, host::Settings& settings, const upd::Version& v) {
    settings.update_notified = upd::version_text(v);
    std::string text, error;
    if (!host::read_file(settings_path, text, error) ||
        !host::write_file_atomic(settings_path, host::settings_text_keys(settings, text, {"update_notified"}), error))
        std::printf("update: %s not written: %s\n", settings_path.string().c_str(), error.c_str());
}

// The release `v`, downloaded, checked against `sha256` and put in place beside `exe`. False and `error` otherwise (the
// program then stays as it was).
bool update_to(const upd::Endpoints& e, const upd::Version& v, const std::string& sha256, const fs::path& exe,
               std::string& error) {
    std::printf("update: downloading %s\n", upd::asset_name(v).c_str());
    std::fflush(stdout);
    const upd::Answer zip = upd::fetch_package(e, v, SUPRA_VERSION_TEXT);
    if (!zip.ok) return error = "the download failed: " + zip.why, false;
    if (upd::sha256_hex(zip.body) != sha256) return error = "the download is not the release's file (SHA-256)", false;
    std::vector<upd::ZipEntry> entries;
    if (!upd::read_zip(zip.body, upd::package_entries(), entries, error)) return error = "the package: " + error, false;
    std::vector<std::string> notes;
    if (!upd::install(exe, entries, notes, error)) return false;
    for (const std::string& n : notes) std::printf("update: %s\n", n.c_str());
    return true;
}

}  // namespace

bool played_by_hand(const std::vector<std::string>& args) {
    for (const std::string& a : args)
        if (a == "--input" || a == "--fields" || a == "--frame-log" || a == "--window" || a == "--settings-shot")
            return false;
    return true;
}

struct UpdateCheck::State {
    std::mutex mutex;
    std::condition_variable cv;
    bool done = false;
    upd::Answer answer;
    upd::Endpoints endpoints;
};

UpdateCheck::UpdateCheck() = default;
UpdateCheck::~UpdateCheck() = default;

void UpdateCheck::start(const host::Settings& settings, bool by_hand) {
    const char* off = std::getenv("SPE_NO_UPDATE_CHECK");
    if (!by_hand || !settings.check_updates || (off && *off) || !*host::kReleaseRepo) return;
    state_ = std::make_shared<State>();
    state_->endpoints = upd::endpoints();
    // Detached: a request still running when the program ends (or the answer came too late) holds only the state.
    std::thread([s = state_] {
        upd::Answer a = upd::fetch_latest(s->endpoints, SUPRA_VERSION_TEXT);
        std::lock_guard lock(s->mutex);
        s->answer = std::move(a);
        s->done = true;
        s->cv.notify_all();
    }).detach();
}

bool UpdateCheck::finish(const fs::path& settings_path, host::Settings& settings,
                         const std::vector<std::string>& start_again_args) {
    if (!state_) return false;
    upd::Answer answer;
    {
        std::unique_lock lock(state_->mutex);
        if (!state_->cv.wait_for(lock, kAnswerWait, [this] { return state_->done; })) {
            std::printf("update check: no answer in time\n");
            return false;
        }
        answer = state_->answer;
    }
    if (!answer.ok) {
        std::printf("update check: %s\n", answer.why.c_str());
        return false;
    }
    upd::Question q;
    q.current = kCurrent;
    q.latest_tag = upd::extract_tag_name(answer.body);
    q.notified = settings.update_notified;
    const std::optional<upd::Version> offer = upd::update_to_offer(q);
    if (!offer) {
        std::printf("update check: nothing to offer (this %s, the latest %s, offered before: %s)\n",
                    SUPRA_VERSION_TEXT, q.latest_tag ? q.latest_tag->c_str() : "unreadable",
                    q.notified.empty() ? "none" : q.notified.c_str());
        return false;
    }
    const std::string latest = upd::version_text(*offer);
    const std::optional<std::string> sha256 = upd::extract_asset_sha256(answer.body, upd::asset_name(*offer));
    std::printf("update check: %s is out\n", latest.c_str());
    std::fflush(stdout);  // (the question may wait long; the log has it meanwhile)
    if (!sha256 || start_again_args.empty()) {  // nothing to check a download by: the page only
        const bool open = ask(kName + " " + latest + " is out (this is " SUPRA_VERSION_TEXT ").\n\n"
                              "Open its download page?",
                              "Open the page", "Not now");
        record_notified(settings_path, settings, *offer);
        if (open) open_release_page();
        return false;
    }
    const bool yes = ask(kName + " " + latest + " is out (this is " SUPRA_VERSION_TEXT ").\n\n"
                         "Update now? " + kName + " downloads it from GitHub, puts it in place of this one and starts again "
                         "(a few seconds). Your settings and saves are kept.",
                         "Update", "Not now");
    record_notified(settings_path, settings, *offer);
    if (!yes) return false;
    const fs::path exe = fs::path(std::u8string(start_again_args[0].begin(), start_again_args[0].end()));
    std::string error;
    if (!update_to(state_->endpoints, *offer, *sha256, exe, error)) {
        std::printf("update: %s\n", error.c_str());
        std::fflush(stdout);
        if (ask("The update did not complete: " + error + ".\n\nThis version (" SUPRA_VERSION_TEXT
                ") starts now. " + kName + " " + latest + " can be downloaded from its page.",
                "Open the page", "Play", true))
            open_release_page();
        return false;
    }
    std::printf("update: %s is in place; starting it\n", latest.c_str());
    std::fflush(stdout);
    if (!host_start_again(start_again_args))
        ask(kName + " " + latest + " is in place. Start " + kName + " again to play it.", "OK", "Close");
    return true;
}

}  // namespace spe::app
