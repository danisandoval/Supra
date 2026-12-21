// Split out of src/gsx/gpu/d3d12/d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow (39 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_caps.cpp -- the capability probe (see d3d12_caps.h). The traps of the K0 spike are kept in the code
// (docs/research/rhi-spike-2026-11-01.md): an unknown shader model is an error, not a lower answer.
// Stratos: from Kamata b032b3ee; the ray-query probe is left out.
#include "rhi/d3d12/d3d12_caps.h"

#include <cstdio>

namespace kamata::rhi::d3d12 {
namespace {

// The highest shader model the device accepts, asked from the highest known value downward; 0 when none answers.
int highestShaderModel(ID3D12Device *device)
{
    for (int sm = 0x68; sm >= 0x60; --sm)
    {
        D3D12_FEATURE_DATA_SHADER_MODEL f{static_cast<D3D_SHADER_MODEL>(sm)};
        if (SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_SHADER_MODEL, &f, sizeof f)))
            return static_cast<int>(f.HighestShaderModel);
    }
    return 0;
}

// The shader model the device reports, lowered to `maxShaderModel` when that is set.
int shaderModelOf(ID3D12Device *device, int maxShaderModel)
{
    const int sm = highestShaderModel(device);
    return maxShaderModel > 0 && maxShaderModel < sm ? maxShaderModel : sm;
}

} // namespace

const char *bindingModelProblem(int shaderModel, int bindingTier)
{
    if (shaderModel < 0x65)
        return "shader model 6.5";
    if (bindingTier < int(D3D12_RESOURCE_BINDING_TIER_2))
        return "resource binding tier 2";
    return nullptr;
}

void requireBindingModel(ID3D12Device *device, int maxShaderModel)
{
    D3D12_FEATURE_DATA_D3D12_OPTIONS options{};
    const bool haveOptions = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof options));
    const int shaderModel = shaderModelOf(device, maxShaderModel);
    const int tier = haveOptions ? int(options.ResourceBindingTier) : 0;
    const char *problem = bindingModelProblem(shaderModel, tier);
    if (!problem)
        return;
    char message[200];
    std::snprintf(message, sizeof message,
                  "the adapter lacks %s (needs shader model 6.5, has 0x%X, and resource binding tier 2, has %d)", problem,
                  shaderModel, tier);
    fail(kUnsupportedAdapter, message, __FILE__, __LINE__);
}

Caps probeCaps(ID3D12Device *device, ID3D12CommandQueue *queue, const DeviceOptions &o)
{
    Caps caps;
    D3D12_FEATURE_DATA_D3D12_OPTIONS options{};
    const bool haveOptions = SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS, &options, sizeof options));
    const bool reported = haveOptions && options.PSSpecifiedStencilRefSupported;
    caps.shaderStencilRef = o.shaderStencilRef == ShaderStencilRef::Auto ? reported : o.shaderStencilRef == ShaderStencilRef::On;
    caps.shaderModel = shaderModelOf(device, o.maxShaderModel);
    caps.rasterizerOrderedViews = haveOptions && options.ROVsSupported && !o.noRasterizerOrderedViews;
    UINT64 frequency = 0;
    if (SUCCEEDED(queue->GetTimestampFrequency(&frequency)))
        caps.timestampFrequency = frequency;
    return caps;
}

} // namespace kamata::rhi::d3d12
