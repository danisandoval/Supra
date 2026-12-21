// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_resource_util.cpp -- what the buffer, texture and timestamp files share: a buffer's resource description and the debug name.
#include "rhi/d3d12/d3d12_resource_util.h"

namespace kamata::rhi::d3d12 {

D3D12_RESOURCE_DESC bufferResourceDesc(uint64_t size, bool uav)
{
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    d.Width = size;
    d.Height = 1;
    d.DepthOrArraySize = 1;
    d.MipLevels = 1;
    d.SampleDesc.Count = 1;
    d.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    d.Flags = uav ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS : D3D12_RESOURCE_FLAG_NONE;
    return d;
}

void setDebugName(ID3D12Object *o, const char *name, bool debug)
{
    if (!debug || !name)
        return;
    wchar_t w[128];
    size_t n = 0;
    for (; name[n] && n + 1 < 128; ++n)
        w[n] = wchar_t(static_cast<unsigned char>(name[n]));
    w[n] = 0;
    o->SetName(w);
}

} // namespace kamata::rhi::d3d12
