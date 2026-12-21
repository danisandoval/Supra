// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_resource_util.h -- what the buffer, texture and timestamp files share. Private to rhi/d3d12/.
#pragma once

#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

// The resource description of a buffer of `size` bytes (`uav`: it may be written by shaders).
D3D12_RESOURCE_DESC bufferResourceDesc(uint64_t size, bool uav);

// Names `o` for the debug layer and the capture tools; does nothing unless `debug` and `name` are set.
void setDebugName(ID3D12Object *o, const char *name, bool debug);

} // namespace kamata::rhi::d3d12
