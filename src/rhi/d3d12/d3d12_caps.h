// Split out of src/gsx/gpu/d3d12/d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow (39 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_caps.h -- what a Direct3D 12 device can do, asked once. Private to rhi/d3d12/.
#pragma once

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/gpu.h"

namespace kamata::rhi::d3d12 {

// What the binding model of every layout needs (rhi/layout.h, Stratos: Shader Model 6.5, the heap tables): null when a device
// with `shaderModel` (0xMm) and resource binding tier `bindingTier` has it, else why not. Unbounded SRV ranges in a table
// need tier 2 (tier 1 caps a table's SRVs at 128); no UAV or CBV is in a table, so tier 3 is not needed.
const char *bindingModelProblem(int shaderModel, int bindingTier);

// Throws rhi::Error (kUnsupportedAdapter) when `device` lacks what bindingModelProblem asks for; `maxShaderModel`
// (DeviceOptions::maxShaderModel, 0: none) lowers the shader model the device reports.
void requireBindingModel(ID3D12Device *device, int maxShaderModel);

// The capabilities of `device` (`queue`: the direct queue, for the timestamp frequency); `o`: what the adapter's reports are
// made into (the shader-written stencil reference, the shader model and the ROVs a developer lowers). Needs no other state of
// the device. (Stratos: no ray-tracing probe.)
Caps probeCaps(ID3D12Device *device, ID3D12CommandQueue *queue, const DeviceOptions &o);

} // namespace kamata::rhi::d3d12
