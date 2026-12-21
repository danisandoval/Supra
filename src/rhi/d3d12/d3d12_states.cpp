// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_states.cpp -- a Usage mask as Direct3D 12 resource states.
#include "rhi/d3d12/d3d12_states.h"

namespace kamata::rhi::d3d12 {

D3D12_RESOURCE_STATES stateOf(uint32_t usage)
{
    D3D12_RESOURCE_STATES s = D3D12_RESOURCE_STATE_COMMON;
    if (usage & UseShaderWrite)
        return D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    if (usage & UseRenderTarget)
        return D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (usage & UseDepthStencil)
        return D3D12_RESOURCE_STATE_DEPTH_WRITE;
    if (usage & UseCopyDst)
        return D3D12_RESOURCE_STATE_COPY_DEST;
    if (usage & (UseVertex | UseConstant))
        s |= D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER;
    if (usage & UseIndex)
        s |= D3D12_RESOURCE_STATE_INDEX_BUFFER;
    if (usage & UseShaderRead)
        s |= D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE | D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    if (usage & UseNonPixelRead)
        s |= D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    if (usage & UseCopySrc)
        s |= D3D12_RESOURCE_STATE_COPY_SOURCE;
    if (usage & UseIndirect)
        s |= D3D12_RESOURCE_STATE_INDIRECT_ARGUMENT;
    return s; // UsePresent and UseNone: COMMON (= PRESENT)
}

} // namespace kamata::rhi::d3d12
