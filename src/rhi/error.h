// The RHI's one way of reporting failure: it throws rhi::Error. The RHI prints nothing and keeps no global mode; the host
// decides what a failure means (a clean stop, a message, an exit).
#pragma once

#include <cstdint>
#include <exception>
#include <memory>
#include <string>

namespace kamata::rhi {

// The code of a failure that has no API result of its own: a limit exceeded, an argument the RHI does not support, a call
// made in the wrong order. (E_FAIL.)
constexpr long kLimitExceeded = static_cast<long>(0x80004005L);

// The code of a failure of Device::create that says this adapter cannot do what the renderer needs (Stratos: shader model 6.5 and
// resource binding tier 2): a test may skip an adapter for it, and for no other failure. (DXGI_ERROR_UNSUPPORTED.)
constexpr long kUnsupportedAdapter = static_cast<long>(0x887A0004L);

// The code of a failure that is the debug layer's own report (Device::create with DeviceOptions::debug): an invalid call it found, thrown by
// the next submit() or wait() with the layer's text. (E_ABORT, which no call of the RHI returns.)
constexpr long kDebugLayerError = static_cast<long>(0x80004004L);

// The code of a failed allocation (E_OUTOFMEMORY: video or system memory ran out). Any call of the API that returns it makes an Error with `outOfMemory` set: a resource, a heap, a pipeline, a list.
constexpr long kOutOfMemory = static_cast<long>(0x8007000EL);

// A failed API call or a misuse of the RHI. what() reads "<what> failed: 0x........ (<file>:<line>)"; the text is copied, so
// a message built on the stack is safe to pass.
struct Error final : std::exception
{
    Error(long code_, const char *what_, const char *file_, int line_, bool deviceLost_ = false, uint64_t bytes_ = 0, std::shared_ptr<const std::string> lossReport_ = {});
    const char *what() const noexcept override { return text; }
    bool outOfMemory() const noexcept { return code == kOutOfMemory; } // the host says so, and a load that hit it can be given up with the game still running

    long code; // the API result (an HRESULT on Direct3D 12), or kLimitExceeded
    bool deviceLost; // the API says the device is gone (removed, reset or hung): the stop path tells it from a failed call on a live device
    uint64_t bytes;  // for an allocation that was refused (failAllocation): its size; else 0
    // For a lost device: what the backend could say of the loss (the reason, the command lists' last breadcrumbs, the page fault when the GPU faulted), taken where the loss was first seen while the device
    // still existed, so that it outlives the device the host destroys while the stack unwinds. The lines are separated by newlines. Null for any other failure.
    std::shared_ptr<const std::string> lossReport;
    char text[512]; // long enough for a debug layer message
};

[[noreturn]] void fail(long code, const char *what, const char *file, int line, bool deviceLost = false, std::shared_ptr<const std::string> lossReport = {});

// A refused allocation of `bytes` for `what` (a texture, a buffer, a descriptor heap): what() says what and how much ("out of memory allocating <what> (<n> MiB) failed: ..." for kOutOfMemory).
[[noreturn]] void failAllocation(long code, const char *what, uint64_t bytes, const char *file, int line);

} // namespace kamata::rhi
