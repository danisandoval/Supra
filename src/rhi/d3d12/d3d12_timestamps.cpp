// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_timestamps.cpp -- timestamp sets: a query heap and its readback (see d3d12_impl.h).
#include "rhi/d3d12/d3d12_impl.h"
#include "rhi/d3d12/d3d12_resource_util.h"

#include <cstring>

namespace kamata::rhi::d3d12 {

TimestampImpl::TimestampImpl(ID3D12Device *device, uint32_t n)
{
    count_ = n;
    D3D12_QUERY_HEAP_DESC qh{};
    qh.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh.Count = n;
    GPU_CHECK(device->CreateQueryHeap(&qh, IID_PPV_ARGS(&heap)));
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    const D3D12_RESOURCE_DESC rd = bufferResourceDesc(uint64_t(n) * 8, false);
    GPU_CHECK(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                              IID_PPV_ARGS(&readback)));
}

std::shared_ptr<TimestampSet> DeviceImpl::createTimestamps(uint32_t count)
{
    return std::make_shared<TimestampImpl>(dev(), count);
}

void DeviceImpl::readTimestamps(TimestampSet &s, uint32_t first, uint32_t count, uint64_t *out)
{
    TimestampImpl &t = static_cast<TimestampImpl &>(s);
    void *mapped = nullptr;
    const D3D12_RANGE range{SIZE_T(first) * 8, SIZE_T(first + count) * 8};
    GPU_CHECK(t.readback->Map(0, &range, &mapped));
    std::memcpy(out, static_cast<const uint8_t *>(mapped) + range.Begin, size_t(count) * 8);
    const D3D12_RANGE none{0, 0};
    t.readback->Unmap(0, &none);
}

} // namespace kamata::rhi::d3d12
