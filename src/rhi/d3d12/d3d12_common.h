// Split out of src/gsx/gpu/d3d12/d3d12_impl.h of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (26 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_common.h -- what every file of the Direct3D 12 backend needs: the API headers, the COM pointer and the
// check that turns a failed call into an rhi::Error. Private to rhi/d3d12/.
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <d3d12.h>
#include <dxgi1_4.h>
#include <dxgi1_5.h>
#include <wrl/client.h>

#include "rhi/error.h"

namespace kamata::rhi::d3d12 {

using Microsoft::WRL::ComPtr;

// Whether a failure code says the device is gone: DXGI_ERROR_DEVICE_REMOVED, _HUNG or _RESET.
inline bool isDeviceLost(HRESULT hr)
{
    return hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_HUNG || hr == DXGI_ERROR_DEVICE_RESET;
}

// Called where a failing call said the device is gone: builds the report of the loss once (it travels on the thrown rhi::Error) while the device still exists, and returns it. `hr` is the code of the call. (d3d12_removal.cpp)
std::shared_ptr<const std::string> noteDeviceLost(HRESULT hr);

// The allocation test hook (rhi/test_hooks.h), called before every allocation of video memory: throws, as the API would, when the hook says this allocation fails; one atomic load when no hook is set. (d3d12_removal.cpp)
void checkAllocationHook(const char *what, uint64_t bytes, const char *file, int line);

// The failure of a call that returned `hr`: a lost device is noted for the report before the stack unwinds.
[[noreturn]] inline void failCall(HRESULT hr, const char *what, const char *file, int line)
{
    const bool lost = isDeviceLost(hr);
    ::kamata::rhi::fail(hr, what, file, line, lost, lost ? noteDeviceLost(hr) : nullptr);
}

// The failure of a GetDeviceRemovedReason that returned `reason`: whatever the reason (DRIVER_INTERNAL_ERROR, INVALID_CALL and E_OUTOFMEMORY included) the device is gone, so the error says so and is never taken for a refused allocation.
[[noreturn]] inline void failDeviceRemoved(HRESULT reason, const char *what, const char *file, int line)
{
    ::kamata::rhi::fail(reason, what, file, line, true, noteDeviceLost(reason));
}

// A failed API call throws rhi::Error (error.h); the RHI prints nothing.
#define GPU_CHECK(expr)                                                                                                \
    do                                                                                                                 \
    {                                                                                                                  \
        const HRESULT hr_ = (expr);                                                                                    \
        if (FAILED(hr_))                                                                                               \
            ::kamata::rhi::d3d12::failCall(hr_, #expr, __FILE__, __LINE__);                                            \
    } while (0)

// An allocation of `bytes` named `what` (a resource or a heap): the same, but a refusal says what and how much (rhi::failAllocation), and the test hook may refuse it first.
#define GPU_ALLOC(expr, what, bytes)                                                                                   \
    do                                                                                                                 \
    {                                                                                                                  \
        ::kamata::rhi::d3d12::checkAllocationHook((what), (bytes), __FILE__, __LINE__);                                \
        const HRESULT hr_ = (expr);                                                                                    \
        if (FAILED(hr_))                                                                                               \
        {                                                                                                              \
            if (hr_ == E_OUTOFMEMORY)                                                                                  \
                ::kamata::rhi::failAllocation(hr_, (what), (bytes), __FILE__, __LINE__);                               \
            ::kamata::rhi::d3d12::failCall(hr_, #expr, __FILE__, __LINE__);                                            \
        }                                                                                                              \
    } while (0)

} // namespace kamata::rhi::d3d12
