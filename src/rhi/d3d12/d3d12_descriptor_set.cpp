// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
// Stratos: from Kamata b032b3ee; setAccel (ray tracing) left out.
//
// rhi/d3d12/d3d12_descriptor_set.cpp -- descriptor sets: runs of descriptors in the shader-visible heap (see d3d12_impl.h).
#include "rhi/d3d12/d3d12_impl.h"

#include <cstdio>

namespace kamata::rhi::d3d12 {

DescriptorSetImpl::DescriptorSetImpl(ID3D12Device *device, DescriptorPools &pools, uint32_t b, uint32_t n)
    : device_(device), pools_(pools), base(b)
{
    count_ = n;
}

DescriptorSetImpl::~DescriptorSetImpl() { pools_.shader.release(base, count_); }

void DescriptorSetImpl::checkIndex(uint32_t index, const char *call) const
{
    if (index >= count_)
    {
        char message[120];
        std::snprintf(message, sizeof message, "DescriptorSet::%s: index %u is past the %u entries of the set", call, index, count_);
        fail(kLimitExceeded, message, __FILE__, __LINE__);
    }
}

void DescriptorSetImpl::set(uint32_t index, Texture *t, const View &v, bool writable)
{
    checkIndex(index, "set");
    const D3D12_CPU_DESCRIPTOR_HANDLE from = t ? static_cast<TextureImpl *>(t)->cpuView(v, writable) : pools_.nulls.at(writable);
    device_->CopyDescriptorsSimple(1, pools_.shader.cpu(base + index), from, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
}

void DescriptorSetImpl::setBuffer(uint32_t index, Buffer *b, uint32_t elements, uint32_t stride, bool writable)
{
    checkIndex(index, "setBuffer");
    ID3D12Resource *res = b ? static_cast<BufferImpl *>(b)->res.Get() : nullptr;
    const D3D12_CPU_DESCRIPTOR_HANDLE at = pools_.shader.cpu(base + index);
    if (writable)
    {
        D3D12_UNORDERED_ACCESS_VIEW_DESC u{};
        u.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
        u.Buffer.NumElements = elements;
        if (stride)
            u.Format = DXGI_FORMAT_UNKNOWN, u.Buffer.StructureByteStride = stride;
        else
            u.Format = DXGI_FORMAT_R32_TYPELESS, u.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
        device_->CreateUnorderedAccessView(res, nullptr, &u, at);
    }
    else
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC s{};
        s.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
        s.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        s.Buffer.NumElements = elements;
        if (stride)
            s.Format = DXGI_FORMAT_UNKNOWN, s.Buffer.StructureByteStride = stride;
        else
            s.Format = DXGI_FORMAT_R32_TYPELESS, s.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
        device_->CreateShaderResourceView(res, &s, at);
    }
}

std::shared_ptr<DescriptorSet> DeviceImpl::createDescriptorSet(uint32_t count, const char *)
{
    return std::make_shared<DescriptorSetImpl>(device_.Get(), pools_, pools_.shader.alloc(count), count);
}

} // namespace kamata::rhi::d3d12
