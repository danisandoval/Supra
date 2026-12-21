// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp and d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of those files: Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the files it comes from).
//
// rhi/d3d12/d3d12_shader_heap.cpp -- the shader-visible descriptor heap (see d3d12_shader_heap.h).
#include "rhi/d3d12/d3d12_shader_heap.h"

#include <cstdio>

namespace kamata::rhi::d3d12 {

ShaderHeap::ShaderHeap(ID3D12Device *device)
{
    D3D12_DESCRIPTOR_HEAP_DESC hd{};
    hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    hd.NumDescriptors = kDescriptors;
    hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    GPU_CHECK(device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&heap_)));
    step_ = device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
}

uint32_t ShaderHeap::alloc(uint32_t count)
{
    std::lock_guard<std::mutex> lock(lock_);
    uint32_t at = 0;
    if (!free_.alloc(count, at))
    {
        char message[120];
        std::snprintf(message, sizeof message, "descriptor set of %u entries: the shader-visible descriptor heap has no room", count);
        fail(kLimitExceeded, message, __FILE__, __LINE__);
    }
    return at;
}

void ShaderHeap::release(uint32_t base, uint32_t count)
{
    std::lock_guard<std::mutex> lock(lock_);
    free_.release(base, count);
}

D3D12_CPU_DESCRIPTOR_HANDLE ShaderHeap::cpu(uint32_t index) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE h = heap_->GetCPUDescriptorHandleForHeapStart();
    h.ptr += SIZE_T(index) * step_;
    return h;
}

} // namespace kamata::rhi::d3d12
