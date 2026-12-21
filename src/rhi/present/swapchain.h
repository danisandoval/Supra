// rhi/present/swapchain.h -- the swap chain: the images the display shows, and the display's own timing. Public RHI surface (names no API type).
//
// A Swapchain is made on a Device from a window the host made, passed as an opaque pointer (Windows: the HWND; the RHI never makes or shows a window,
// never goes full screen and turns Alt+Enter off). It is flip-model: a few back buffers rotate, one is drawn into at a time.
//
// A frame is: waitForFrame (the frame-latency wait: returns when the swap chain can take another frame, so that the CPU runs at most `maxLatency`
// frames ahead), then record into backBuffer() with `use(buffer, UseRenderTarget)` ... `use(buffer, UsePresent)` as its last use (a readback through
// render::readTexture leaves a buffer in the copy-source state, so use(UsePresent) comes after it), submit, then present(). present() fails
// (rhi::Error) if the commands recorded so far leave the buffer in any other state than the present state.
//
// Lifetime. A Swapchain is destroyed before the Device that made it (it is not an Object: gpu.h's rule for Objects does not cover it). Its back buffers are
// its own: do not keep a share of one past a resize, and do not retire one (resize refuses when a share is left, naming the cause).
// Threads: the submit thread, as Device (gpu.h).
#pragma once

#include <cstdint>
#include <memory>

#include "rhi/gpu.h"

namespace kamata::rhi {

struct SwapchainDesc
{
    void *nativeWindow = nullptr; // required: the host's window
    uint32_t width = 0, height = 0; // pixels; 0: the window's client size
    uint32_t bufferCount = 3;       // 2 to 4
    uint32_t maxLatency = 1;        // frames the CPU may be ahead of the display (1 to bufferCount)
    bool allowTearing = false;      // asks for the tearing flag where the system has it (VRR, unlocked rate): see tearingAvailable()
};

// What present() found: Shown, or Occluded (the window is minimised, hidden or covered: the system took the frame and showed nothing, and the call
// returned at once, so a pacer that only waits on presents must sleep instead of spinning).
enum class PresentStatus : uint8_t
{
    Shown,
    Occluded,
};

enum class PresentMode : uint8_t
{
    Sync,    // wait for the vertical blank (interval 1)
    NoSync,  // interval 0, no tearing allowed: the frame replaces the pending one
    Tearing, // interval 0 with tearing allowed (needs tearingAvailable())
};

// What the compositor says about the display's refresh, on the timeline of std::chrono::steady_clock (nanoseconds since its epoch), so that the pacer
// reads one clock. The refreshes are the grid refreshNs + k * refreshPeriodNs: refreshNs is one the compositor is working on, within a period or so of now
// (observed on both sides of now), not "the last one". Valid when DWM could say; it is the system's composition rate (a variable-refresh panel has no
// grid: the pacer treats the period as the panel's top rate), and the numbers say nothing about a window that is not shown.
struct DisplayTiming
{
    bool valid = false;
    int64_t refreshNs = 0;        // one refresh of the grid
    int64_t refreshPeriodNs = 0; // the refresh period

    // The first refresh of the grid after `nowNs` (the grid extended in both directions); `nowNs` itself for a timing that is not valid.
    int64_t nextRefreshAfter(int64_t nowNs) const
    {
        if (!valid || refreshPeriodNs <= 0)
            return nowNs;
        const int64_t d = nowNs - refreshNs;
        int64_t k = d / refreshPeriodNs; // rounded toward zero: floor it for a refresh in the future
        if (d % refreshPeriodNs < 0)
            --k;
        return refreshNs + (k + 1) * refreshPeriodNs;
    }
};

// What a frame-latency wait did (Stratos, D0005 CRT beam simulation, worker AR 2026-12-04): `blocked` when the swap chain
// could not take a frame at the call and the wait returned on its signal; then `returnNs` (std::chrono::steady_clock,
// nanoseconds since its epoch) is when the frame queued before it was taken by the display, i.e. its flip (with
// maxLatency 1). Not blocked: the frame was taken earlier, at an unknown time, and `returnNs` is only the call's time.
struct FrameWait
{
    bool blocked = false;
    int64_t returnNs = 0;
};

// The colour space of the display output the window is on (Stratos, D0005 CRT beam, worker AT 2026-12-06): Sdr, Hdr (the
// system outputs HDR to that display, e.g. Windows HDR on: SDR content is mapped into it by the compositor), or Unknown
// (the system cannot say, e.g. the window is on no output).
enum class OutputColour : uint8_t
{
    Unknown,
    Sdr,
    Hdr,
};

class Swapchain
{
public:
    virtual ~Swapchain() = default;
    // Throws rhi::Error (kLimitExceeded for a bad description). The device must be a Direct3D 12 device made by Device::create.
    static std::unique_ptr<Swapchain> create(Device &device, const SwapchainDesc &desc);

    virtual uint32_t width() const = 0;
    virtual uint32_t height() const = 0;
    virtual bool tearingAvailable() const = 0; // allowTearing was asked for and the system supports it
    // Waits until the swap chain takes another frame; false if `timeoutMs` passed first. `wait` (optional) receives whether
    // the call blocked and when it returned (FrameWait).
    virtual bool waitForFrame(uint32_t timeoutMs, FrameWait *wait = nullptr) = 0;
    // The buffer to draw this frame into: a Texture of the RHI (RGBA8Unorm, render target and copy source). The pointer names the current buffer of the
    // chain and changes at every present(); each pointer stays valid until resize() or the swap chain's destruction.
    virtual Texture *backBuffer() = 0;
    virtual PresentStatus present(PresentMode mode) = 0;
    // Waits for the GPU, then makes the buffers `w` x `h`. The Texture pointers of before are gone.
    virtual void resize(uint32_t w, uint32_t h) = 0;
    virtual DisplayTiming displayTiming() = 0;
    // The colour space of the output that holds most of the window now (OutputColour). Never throws.
    virtual OutputColour outputColour() = 0;
};

} // namespace kamata::rhi
