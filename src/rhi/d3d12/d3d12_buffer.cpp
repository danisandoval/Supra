// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_buffer.cpp -- buffers (see d3d12_impl.h).
#include "rhi/d3d12/d3d12_impl.h"
#include "rhi/d3d12/d3d12_states.h"
#include "rhi/d3d12/d3d12_resource_util.h"

#include <algorithm>
#include <cstring>

namespace kamata::rhi::d3d12 {

BufferImpl::BufferImpl(const BufferDesc &d, ComPtr<ID3D12Resource> r, D3D12_RESOURCE_STATES initial)
    : res(std::move(r)), state(initial)
{
    desc_ = d;
    va = res->GetGPUVirtualAddress();
}

std::shared_ptr<Buffer> DeviceImpl::createBuffer(const BufferDesc &d, const void *init, uint64_t initBytes)
{
    D3D12_HEAP_PROPERTIES hp{};
    D3D12_RESOURCE_STATES state = D3D12_RESOURCE_STATE_COMMON;
    switch (d.mem)
    {
    case Memory::Upload: hp.Type = D3D12_HEAP_TYPE_UPLOAD, state = D3D12_RESOURCE_STATE_GENERIC_READ; break;
    case Memory::Readback: hp.Type = D3D12_HEAP_TYPE_READBACK, state = D3D12_RESOURCE_STATE_COPY_DEST; break;
    default: hp.Type = D3D12_HEAP_TYPE_DEFAULT, state = d.initial ? stateOf(d.initial) : D3D12_RESOURCE_STATE_COMMON; break;
    }
    const D3D12_RESOURCE_DESC rd = bufferResourceDesc(d.bytes, d.mem == Memory::Gpu && (d.usage & UseShaderWrite));
    ComPtr<ID3D12Resource> r;
    GPU_ALLOC(dev()->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, nullptr, IID_PPV_ARGS(&r)), d.name ? d.name : "a buffer", d.bytes);
    setDebugName(r.Get(), d.name, options_.debug);
    auto b = std::make_shared<BufferImpl>(d, std::move(r), state);
    if (d.mem != Memory::Gpu)
    {
        void *p = nullptr;
        GPU_CHECK(b->res->Map(0, nullptr, &p));
        b->setMapped(static_cast<uint8_t *>(p));
        if (init && initBytes)
            std::memcpy(p, init, size_t(std::min(initBytes, d.bytes)));
    }
    return b;
}

} // namespace kamata::rhi::d3d12
