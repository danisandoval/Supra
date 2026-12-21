// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_copy_layout.cpp -- the layout of a texture's mips in a buffer for copies (Direct3D 12's placed footprints).
#include "rhi/d3d12/d3d12_impl.h"

#include <cstdio>
#include <vector>

namespace kamata::rhi::d3d12 {

namespace {

constexpr uint64_t kPlacementAlignment = D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;

D3D12_RESOURCE_DESC footprintDesc(Format f, uint32_t w, uint32_t h, uint32_t mips)
{
    D3D12_RESOURCE_DESC d{};
    d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    d.Width = w;
    d.Height = h;
    d.DepthOrArraySize = 1;
    d.MipLevels = UINT16(mips);
    d.Format = resourceFormat(f);
    d.SampleDesc.Count = 1;
    return d;
}

// Depth formats are not copied to or from buffers (the renderer reads depth through a shader view).
void refuseDepth(Format f, const char *call)
{
    if (formatInfo(f).depth)
    {
        char message[100];
        std::snprintf(message, sizeof message, "%s: a depth format has no copy layout", call);
        fail(kLimitExceeded, message, __FILE__, __LINE__);
    }
}

// `bytes` runs to the end of the last row, not to the end of the pitch-aligned footprint.
SubresourceLayout layoutOf(const D3D12_PLACED_SUBRESOURCE_FOOTPRINT &fp, UINT rows, UINT64 rowBytes)
{
    SubresourceLayout l;
    l.offset = fp.Offset;
    l.rowPitch = fp.Footprint.RowPitch;
    l.rows = rows;
    l.bytes = UINT64(rows ? rows - 1 : 0) * fp.Footprint.RowPitch + rowBytes;
    l.backendFormat = uint32_t(fp.Footprint.Format);
    l.width = fp.Footprint.Width, l.height = fp.Footprint.Height;
    return l;
}

} // namespace

SubresourceLayout DeviceImpl::copyLayout(Format f, uint32_t w, uint32_t h, uint64_t baseOffset) const
{
    refuseDepth(f, "copyLayout");
    const D3D12_RESOURCE_DESC d = footprintDesc(f, w, h, 1);
    baseOffset = (baseOffset + kPlacementAlignment - 1) & ~(kPlacementAlignment - 1);
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT rows = 0;
    UINT64 rowBytes = 0;
    device_->GetCopyableFootprints(&d, 0, 1, baseOffset, &fp, &rows, &rowBytes, nullptr);
    return layoutOf(fp, rows, rowBytes);
}

void DeviceImpl::copyLayoutChain(Format f, uint32_t w, uint32_t h, uint32_t levels, uint64_t baseOffset,
                                 SubresourceLayout *out) const
{
    refuseDepth(f, "copyLayoutChain");
    const D3D12_RESOURCE_DESC d = footprintDesc(f, w, h, levels);
    baseOffset = (baseOffset + kPlacementAlignment - 1) & ~(kPlacementAlignment - 1);
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fp(levels);
    std::vector<UINT> rows(levels);
    std::vector<UINT64> rowBytes(levels);
    device_->GetCopyableFootprints(&d, 0, levels, baseOffset, fp.data(), rows.data(), rowBytes.data(), nullptr);
    for (uint32_t l = 0; l < levels; ++l)
        out[l] = layoutOf(fp[l], rows[l], rowBytes[l]);
}

} // namespace kamata::rhi::d3d12
