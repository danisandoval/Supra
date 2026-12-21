// Split out of src/gsx/gpu/d3d12/d3d12_impl.h of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (26 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_descriptor_pools.h -- every descriptor store of a device in one object, which the resources that make
// views (textures, descriptor sets) are given when they are made. Private to rhi/d3d12/.
#pragma once

#include "rhi/d3d12/d3d12_cpu_descriptors.h"
#include "rhi/d3d12/d3d12_shader_heap.h"

namespace kamata::rhi::d3d12 {

struct DescriptorPools
{
    explicit DescriptorPools(ID3D12Device *device)
        : shader(device), views(device, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 4096),
          renderTargets(device, D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 64), depthStencils(device, D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 16),
          nulls(device, views)
    {
    }

    ShaderHeap shader;            // the one shader-visible heap, which the descriptor sets are runs of
    CpuDescriptors views;         // the views of textures, copied into the shader-visible heap
    CpuDescriptors renderTargets; // used directly by passes
    CpuDescriptors depthStencils;
    NullDescriptors nulls;        // declared after `views`, which it takes its descriptors from
};

} // namespace kamata::rhi::d3d12
