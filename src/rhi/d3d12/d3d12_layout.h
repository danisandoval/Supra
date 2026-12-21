// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_layout.h at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (1 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/d3d12/d3d12_layout.h -- a Layout as a serialized Direct3D 12 root signature (private to rhi/d3d12/). Fukami's
// comparison with its hand-written signatures was cut in the import.
#pragma once

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/layout.h"

#include <d3dcommon.h>

namespace kamata::rhi::d3d12 {

// The serialized (version 1.0) root signature of a layout; `anisotropy` is what the anisotropic static samplers use.
ComPtr<ID3DBlob> serializeLayout(const Layout &l, uint32_t anisotropy);

} // namespace kamata::rhi::d3d12
