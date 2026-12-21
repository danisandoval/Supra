// Split out of src/gsx/gpu/d3d12/d3d12_impl.h of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (26 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_formats.h -- the RHI's formats as Direct3D 12 knows them, and what the device supports of them.
// Private to rhi/d3d12/.
#pragma once

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/gpu.h"

namespace kamata::rhi::d3d12 {

DXGI_FORMAT resourceFormat(Format f); // the format of the resource (typeless for the depth formats, whose views differ)
DXGI_FORMAT shaderFormat(Format f);   // the format a shader view of a texture of `f` has (a depth texture: its depth)
DXGI_FORMAT depthFormat(Format f);    // the format of a depth-stencil view of `f`; unknown for a colour format

// Whether `device` supports every use in `formatUse` (FormatUse flags) of `f`; false when the query itself fails.
bool formatSupports(ID3D12Device *device, Format f, uint32_t formatUse);

} // namespace kamata::rhi::d3d12
