// Split out of src/gsx/gpu/d3d12/d3d12_impl.h of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (26 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_cpu_descriptors.h -- descriptors in non-shader-visible heaps, handed out from free lists. Private to
// rhi/d3d12/.
#pragma once

#include <atomic>
#include <mutex>
#include <vector>

#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

// Descriptors in non-shader-visible heaps, handed out from free lists (grown by whole heaps): the views of textures, which
// are copied into the shader-visible heap (or used directly as render targets). Thread-safe.
class CpuDescriptors
{
public:
    CpuDescriptors(ID3D12Device *device, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t perHeap);
    uint32_t alloc();
    void release(uint32_t id);
    D3D12_CPU_DESCRIPTOR_HANDLE at(uint32_t id) const;

private:
    ID3D12Device *device_; // not owned: the device outlives its descriptors
    D3D12_DESCRIPTOR_HEAP_TYPE type_;
    uint32_t perHeap_, step_;
    // at() takes no lock. A heap's base is written once, before heapCount_ publishes it, and never moves (a fixed
    // array: a growing vector would be read while another thread's alloc() grows it); an id names a heap the caller already saw made.
    static constexpr uint32_t kMaxHeaps = 512;
    std::mutex lock_;
    std::vector<ComPtr<ID3D12DescriptorHeap>> heaps_;
    D3D12_CPU_DESCRIPTOR_HANDLE bases_[kMaxHeaps] = {};
    std::atomic<uint32_t> heapCount_{0};
    std::vector<uint32_t> free_;
};

// What a null texture entry reads (zero): one CPU descriptor of a 2D SRV and one of a 2D UAV, taken from `pool`, which must outlive
// this object (a sibling member declared before it).
class NullDescriptors
{
public:
    NullDescriptors(ID3D12Device *device, CpuDescriptors &pool);
    D3D12_CPU_DESCRIPTOR_HANDLE at(bool uav) const;

private:
    CpuDescriptors &pool_;
    uint32_t srv_, uav_;
};

} // namespace kamata::rhi::d3d12
