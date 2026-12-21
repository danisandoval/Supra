#pragma once
// Around every Present of the device's swap chains (the submit thread): what a vendor upscaler that keeps per-frame bookkeeping there does (Streamline's present hooks). Private to rhi/d3d12: the
// public `rhi::TemporalUpscaler` knows nothing of swap chains. An upscaler that needs it derives from this as well (`DeviceImpl` finds it with a `dynamic_cast` on the DLSS upscaler it holds).
#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

class PresentHooks
{
public:
    virtual ~PresentHooks() = default;
    virtual void presentBegin(IDXGISwapChain *chain, UINT syncInterval, UINT flags) = 0;
    virtual void presentEnd(UINT flags) = 0;
};

} // namespace kamata::rhi::d3d12
