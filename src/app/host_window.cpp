// The SDL3 window and pads (D0004, from Kamata's host/live/window.cpp). The only file that includes SDL.
#include "app/host_window.h"

#include <SDL3/SDL.h>

#include <utility>

namespace spe::app {

namespace {

// sat::Machine::pad bits.
enum : std::uint16_t {
    kRight = 1u << 15, kLeft = 1u << 14, kDown = 1u << 13, kUp = 1u << 12,
    kStart = 1u << 11, kA = 1u << 10, kC = 1u << 9, kB = 1u << 8,
    kR = 1u << 7, kX = 1u << 6, kY = 1u << 5, kZ = 1u << 4, kL = 1u << 3,
};

// The pad word of one gamepad, laid out for Touring Car's default controls (D0006; the game's preset 0, key map
// 0x06067144 / TITLEUSA.BIN 0x060634C8): B accelerates, A and C brake, R / L shift up / down, X Y Z change the view,
// Start pauses; in the menus Start, A or C confirm and B goes back. So: right trigger = B (accelerate), left trigger = A
// (brake), right / left shoulder = R / L (gear up / down), south = C (confirm), east = B (back), west / north = X / Y,
// right stick click = Z (views), d-pad or left stick = directions. Back stays free for the settings menu.
std::uint16_t gamepad_word(SDL_Gamepad* pad) {
    if (!pad) return 0;
    constexpr Sint16 kStick = 16000;    // as XInput's thumbstick threshold
    constexpr Sint16 kTrigger = 8224;   // 64 of 255 on XInput's trigger scale, on SDL's 0..32767
    const auto button = [&](SDL_GamepadButton b) { return SDL_GetGamepadButton(pad, b); };
    const Sint16 lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    const Sint16 ly = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);  // SDL: positive is down (XInput: up)
    std::uint16_t p = 0;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || lx > kStick) p |= kRight;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_LEFT) || lx < -kStick) p |= kLeft;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_DOWN) || ly > kStick) p |= kDown;
    if (button(SDL_GAMEPAD_BUTTON_DPAD_UP) || ly < -kStick) p |= kUp;
    if (button(SDL_GAMEPAD_BUTTON_START)) p |= kStart;
    if (button(SDL_GAMEPAD_BUTTON_SOUTH)) p |= kC;
    if (button(SDL_GAMEPAD_BUTTON_EAST)) p |= kB;
    if (button(SDL_GAMEPAD_BUTTON_WEST)) p |= kX;
    if (button(SDL_GAMEPAD_BUTTON_NORTH)) p |= kY;
    if (button(SDL_GAMEPAD_BUTTON_RIGHT_STICK)) p |= kZ;
    if (button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) p |= kR;
    if (button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) p |= kL;
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > kTrigger) p |= kB;
    if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > kTrigger) p |= kA;
    return p;
}

class SdlWindow final : public HostWindow {
public:
    bool init(const std::string& title, int width, int height, bool fullscreen, std::string& error) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD))
            return error = std::string("SDL could not start video and gamepads: ") + SDL_GetError(), false;
        started_ = true;
        // Full screen is SDL's borderless one at the desktop's mode (no display mode is set).
        if (fullscreen)
            if (const SDL_DisplayMode* d = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay()); d && d->w > 0 && d->h > 0)
                width = d->w, height = d->h;
        window_ = SDL_CreateWindow(title.c_str(), width, height,
                                   fullscreen ? SDL_WINDOW_FULLSCREEN : SDL_WINDOW_RESIZABLE);
        if (window_ && fullscreen) SDL_HideCursor();
        if (!window_) return error = std::string("SDL could not make the window: ") + SDL_GetError(), false;
        hwnd_ = SDL_GetPointerProperty(SDL_GetWindowProperties(window_), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
        if (!hwnd_) return error = "SDL gave no Win32 window handle", false;
        fill_pads(0);
        return true;
    }

    ~SdlWindow() override {
        for (SDL_Gamepad* pad : pads_)
            if (pad) SDL_CloseGamepad(pad);
        if (window_) SDL_DestroyWindow(window_);
        if (started_) SDL_Quit();
    }

    void* handle() const override { return hwnd_; }

    void size_in_pixels(int& width, int& height) const override {
        width = height = 0;
        SDL_GetWindowSizeInPixels(window_, &width, &height);
    }

    bool pump() override {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) open_ = false;
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE) {
                if (menu_mode_) menu_back_ = true;  // (the settings menu: back, not quit)
                else open_ = false;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_F1 && !e.key.repeat) menu_toggle_ = true;
            if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.button == SDL_GAMEPAD_BUTTON_BACK)
                menu_toggle_ = true;
            if (e.type == SDL_EVENT_GAMEPAD_ADDED) fill_pads(e.gdevice.which);
            if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
                for (SDL_Gamepad*& pad : pads_)
                    if (pad && SDL_GetGamepadID(pad) == e.gdevice.which) {
                        SDL_CloseGamepad(pad);
                        pad = nullptr;
                    }
                fill_pads(0);  // another one still plugged in takes the place
            }
        }
        return open_;
    }

    std::array<std::uint16_t, 2> pads() const override {
        // SDL's keyboard state is cleared while the window has no focus.
        const bool* k = SDL_GetKeyboardState(nullptr);
        std::uint16_t key = 0;
        if (k[SDL_SCANCODE_RIGHT]) key |= kRight;
        if (k[SDL_SCANCODE_LEFT]) key |= kLeft;
        if (k[SDL_SCANCODE_DOWN]) key |= kDown;
        if (k[SDL_SCANCODE_UP]) key |= kUp;
        if (k[SDL_SCANCODE_RETURN]) key |= kStart;
        if (k[SDL_SCANCODE_Z]) key |= kA;
        if (k[SDL_SCANCODE_X]) key |= kB;
        if (k[SDL_SCANCODE_C]) key |= kC;
        if (k[SDL_SCANCODE_A]) key |= kX;
        if (k[SDL_SCANCODE_S]) key |= kY;
        if (k[SDL_SCANCODE_D]) key |= kZ;
        if (k[SDL_SCANCODE_Q]) key |= kL;
        if (k[SDL_SCANCODE_W]) key |= kR;
        return {std::uint16_t(key | gamepad_word(pads_[0])), gamepad_word(pads_[1])};
    }

    double refresh_hz() const override {
        const SDL_DisplayMode* d = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
        if (!d) return 0.0;
        if (d->refresh_rate_numerator > 0 && d->refresh_rate_denominator > 0)
            return double(d->refresh_rate_numerator) / double(d->refresh_rate_denominator);
        return double(d->refresh_rate);
    }

    bool take_menu_toggle() override { return std::exchange(menu_toggle_, false); }
    void set_menu_mode(bool on) override {
        menu_mode_ = on;
        menu_back_ = false;
    }
    bool take_menu_back() override { return std::exchange(menu_back_, false); }

    void set_fullscreen(bool on) override {
        if (on) SDL_SetWindowFullscreenMode(window_, nullptr);  // borderless, at the desktop's mode
        SDL_SetWindowFullscreen(window_, on);
        SDL_SyncWindow(window_);
        if (on) SDL_HideCursor();
        else SDL_ShowCursor();
    }

    void set_window_size(int width, int height) override {
        if (SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN) return;
        SDL_SetWindowSize(window_, width, height);
        SDL_SyncWindow(window_);
    }

private:
    // Gamepads take the first and second port in the order they are plugged in: `added` first, then any other
    // one plugged in that no port holds.
    void fill_pads(SDL_JoystickID added) {
        const auto held = [&](SDL_JoystickID id) {
            for (SDL_Gamepad* pad : pads_)
                if (pad && SDL_GetGamepadID(pad) == id) return true;
            return false;
        };
        const auto open = [&](SDL_JoystickID id) {
            if (id == 0 || held(id)) return;
            for (SDL_Gamepad*& place : pads_)
                if (!place) {
                    place = SDL_OpenGamepad(id);
                    return;
                }
        };
        open(added);
        int count = 0;
        SDL_JoystickID* all = SDL_GetGamepads(&count);
        for (int i = 0; all && i < count; ++i) open(all[i]);
        SDL_free(all);
    }

    SDL_Window* window_ = nullptr;
    void* hwnd_ = nullptr;
    bool started_ = false;
    bool open_ = true;
    bool menu_mode_ = false, menu_toggle_ = false, menu_back_ = false;
    std::array<SDL_Gamepad*, 2> pads_{};
};

}  // namespace

void host_sleep_ns(std::int64_t ns) {
    if (ns > 0) SDL_DelayNS(Uint64(ns));
}

bool host_raise_thread_priority() { return SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH); }

bool host_start_again(const std::vector<std::string>& args) {
    if (args.empty()) return false;
    std::vector<const char*> argv;
    for (const std::string& a : args) argv.push_back(a.c_str());
    argv.push_back(nullptr);
    SDL_Process* p = SDL_CreateProcess(argv.data(), false);
    if (!p) return false;
    SDL_DestroyProcess(p);  // (the handle only; the new run goes on)
    return true;
}

std::unique_ptr<HostWindow> HostWindow::create(const std::string& title, int width, int height, bool fullscreen,
                                               std::string& error) {
    auto w = std::make_unique<SdlWindow>();
    if (!w->init(title, width, height, fullscreen, error)) return nullptr;
    return w;
}

}  // namespace spe::app
