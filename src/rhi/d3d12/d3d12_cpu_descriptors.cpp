// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp and d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of those files: Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the files it comes from).
//
// rhi/d3d12/d3d12_cpu_descriptors.cpp -- CPU descriptor pools and the null descriptors (see d3d12_cpu_descriptors.h).
#include "rhi/d3d12/d3d12_cpu_descriptors.h"

namespace kamata::rhi::d3d12 {

CpuDescriptors::CpuDescriptors(ID3D12Device *device, D3D12_DESCRIPTOR_HEAP_TYPE type, uint32_t perHeap)
    : device_(device), type_(type), perHeap_(perHeap), step_(device->GetDescriptorHandleIncrementSize(type))
{
}

uint32_t CpuDescriptors::alloc()
{
    std::lock_guard<std::mutex> lock(lock_);
    if (free_.empty())
    {
        D3D12_DESCRIPTOR_HEAP_DESC hd{};
        hd.Type = type_;
        hd.NumDescriptors = perHeap_;
        ComPtr<ID3D12DescriptorHeap> h;
        GPU_CHECK(device_->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&h)));
        const uint32_t first = uint32_t(heaps_.size()) * perHeap_;
        if (heaps_.size() >= kMaxHeaps)
            fail(kLimitExceeded, "more CPU descriptor heaps than the table holds", __FILE__, __LINE__);
        bases_[heaps_.size()] = h->GetCPUDescriptorHandleForHeapStart();
        heaps_.push_back(std::move(h));
        heapCount_.store(uint32_t(heaps_.size()), std::memory_order_release);
        for (uint32_t i = perHeap_; i-- > 0;)
            free_.push_back(first + i); // lowest first
    }
    const uint32_t id = free_.back();
    free_.pop_back();
    return id;
}

void CpuDescriptors::release(uint32_t id)
{
    std::lock_guard<std::mutex> lock(lock_);
    free_.push_back(id);
}

D3D12_CPU_DESCRIPTOR_HANDLE CpuDescriptors::at(uint32_t id) const
{
    D3D12_CPU_DESCRIPTOR_HANDLE h = bases_[id / perHeap_];
    h.ptr += SIZE_T(id % perHeap_) * step_;
    return h;
}

NullDescriptors::NullDescriptors(ID3D12Device *device, CpuDescriptors &pool) : pool_(pool), srv_(pool.alloc()), uav_(pool.alloc())
{
    D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
    sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    device->CreateShaderResourceView(nullptr, &sd, pool.at(srv_));
    D3D12_UNORDERED_ACCESS_VIEW_DESC ud{};
    ud.Format = DXGI_FORMAT_R32_FLOAT;
    ud.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
    device->CreateUnorderedAccessView(nullptr, nullptr, &ud, pool.at(uav_));
}

D3D12_CPU_DESCRIPTOR_HANDLE NullDescriptors::at(bool uav) const { return pool_.at(uav ? uav_ : srv_); }

} // namespace kamata::rhi::d3d12
