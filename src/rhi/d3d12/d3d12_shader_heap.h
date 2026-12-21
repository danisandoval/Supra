// Split out of src/gsx/gpu/d3d12/d3d12_impl.h and d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of those files: Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the files it comes from).
//
// rhi/d3d12/d3d12_shader_heap.h -- the one shader-visible CBV/SRV/UAV descriptor heap and the allocator of runs of its
// descriptors. Private to rhi/d3d12/.
#pragma once

#include <mutex>

#include "rhi/freelist.h" // (Stratos: Kamata's src/core/freelist.h, kept with the RHI)
#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

class ShaderHeap
{
public:
    explicit ShaderHeap(ID3D12Device *device);

    // The first index of `count` consecutive free descriptors; throws rhi::Error when the heap has no room. Thread-safe.
    uint32_t alloc(uint32_t count);
    void release(uint32_t base, uint32_t count);

    ID3D12DescriptorHeap *heap() const { return heap_.Get(); }
    D3D12_CPU_DESCRIPTOR_HANDLE cpu(uint32_t index) const;
    // Entry 0 for the shader: where every heap table of a root signature starts (rhi/layout.h kHeapSpaces).
    D3D12_GPU_DESCRIPTOR_HANDLE gpuStart() const { return heap_->GetGPUDescriptorHandleForHeapStart(); }

private:
    static constexpr uint32_t kDescriptors = 1u << 18;
    ComPtr<ID3D12DescriptorHeap> heap_;
    UINT step_ = 0;
    std::mutex lock_;
    core::FreeList free_{kDescriptors};
};

} // namespace kamata::rhi::d3d12
