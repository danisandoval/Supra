// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_texture.cpp -- textures and their views (see d3d12_impl.h).
#include "rhi/d3d12/d3d12_impl.h"
#include "rhi/d3d12/d3d12_states.h"
#include "rhi/d3d12/d3d12_resource_util.h"

#include <algorithm>
#include <cstdio>
#include <iterator>

namespace kamata::rhi::d3d12 {

TextureImpl::TextureImpl(ID3D12Device *device, DescriptorPools &pools, const TextureDesc &td, ComPtr<ID3D12Resource> r,
                         D3D12_RESOURCE_STATES initial)
    : res(std::move(r)), state(std::max<uint32_t>(td.mips, 1u), initial), device_(device), pools_(pools)
{
    desc_ = td;
}

TextureImpl::~TextureImpl()
{
    for (const Slot &s : views_)
        pools_.views.release(s.id);
    if (rtv_ != ~0u)
        pools_.renderTargets.release(rtv_);
    if (dsv_ != ~0u)
        pools_.depthStencils.release(dsv_);
}

uint64_t TextureImpl::allocatedBytes() const
{
    if (!bytes_)
    {
        const D3D12_RESOURCE_DESC d = res->GetDesc();
        bytes_ = device_->GetResourceAllocationInfo(0, 1, &d).SizeInBytes;
    }
    return bytes_;
}

D3D12_CPU_DESCRIPTOR_HANDLE TextureImpl::cpuView(const View &v, bool writable)
{
    const DXGI_FORMAT fmt = shaderFormat(desc_.fmt);
    const int8_t mip = int8_t(v.mip);
    for (const Slot &s : views_)
        if (s.mip == mip && s.writable == writable)
            return pools_.views.at(s.id);
    const uint32_t id = pools_.views.alloc();
    const D3D12_CPU_DESCRIPTOR_HANDLE h = pools_.views.at(id);
    if (writable)
    {
        D3D12_UNORDERED_ACCESS_VIEW_DESC ud{};
        ud.Format = fmt;
        ud.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        ud.Texture2D.MipSlice = mip < 0 ? 0u : UINT(mip);
        device_->CreateUnorderedAccessView(res.Get(), nullptr, &ud, h);
    }
    else
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = fmt;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MostDetailedMip = mip < 0 ? 0u : UINT(mip);
        sd.Texture2D.MipLevels = mip < 0 ? std::max<UINT>(desc_.mips, 1u) : 1u;
        device_->CreateShaderResourceView(res.Get(), &sd, h);
    }
    views_.push_back({mip, writable, id});
    return h;
}

D3D12_CPU_DESCRIPTOR_HANDLE TextureImpl::rtv()
{
    if (rtv_ == ~0u)
    {
        rtv_ = pools_.renderTargets.alloc();
        device_->CreateRenderTargetView(res.Get(), nullptr, pools_.renderTargets.at(rtv_));
    }
    return pools_.renderTargets.at(rtv_);
}

D3D12_CPU_DESCRIPTOR_HANDLE TextureImpl::dsv()
{
    if (dsv_ == ~0u)
    {
        dsv_ = pools_.depthStencils.alloc();
        D3D12_DEPTH_STENCIL_VIEW_DESC dvd{};
        dvd.Format = depthFormat(desc_.fmt);
        dvd.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        device_->CreateDepthStencilView(res.Get(), &dvd, pools_.depthStencils.at(dsv_));
    }
    return pools_.depthStencils.at(dsv_);
}

static D3D12_RESOURCE_DESC textureResource(const TextureDesc &d)
{
    D3D12_RESOURCE_DESC r{};
    r.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    r.Width = d.w;
    r.Height = d.h;
    r.DepthOrArraySize = 1;
    r.MipLevels = UINT16(std::max<uint32_t>(d.mips, 1u));
    r.Format = resourceFormat(d.fmt);
    r.SampleDesc.Count = 1;
    if (d.usage & UseRenderTarget)
        r.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (d.usage & UseDepthStencil)
        r.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
    if (d.usage & UseShaderWrite)
        r.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    return r;
}

// The optimized clear value of a render target or depth-stencil (TextureDesc::clear); null for other textures.
static const D3D12_CLEAR_VALUE *clearValue(const TextureDesc &d, D3D12_CLEAR_VALUE &cv)
{
    cv = D3D12_CLEAR_VALUE{};
    if (d.usage & UseDepthStencil)
    {
        cv.Format = depthFormat(d.fmt);
        cv.DepthStencil.Depth = d.clear.depth;
        cv.DepthStencil.Stencil = d.clear.stencil;
    }
    else if (d.usage & UseRenderTarget)
    {
        cv.Format = resourceFormat(d.fmt);
        std::copy(std::begin(d.clear.colour), std::end(d.clear.colour), cv.Color);
    }
    else
        return nullptr;
    return &cv;
}

std::shared_ptr<Texture> DeviceImpl::createTexture(const TextureDesc &d)
{
    if (d.fmt == Format::D32S8 && d.mips > 1) // the state tracker's per-mip transition would move the depth plane only (d3d12_state_tracker.h)
    {
        char message[160];
        std::snprintf(message, sizeof message, "createTexture '%s': a D32S8 texture has one mip, %u asked", d.name ? d.name : "?", d.mips);
        fail(kLimitExceeded, message, __FILE__, __LINE__);
    }
    const D3D12_RESOURCE_DESC rd = textureResource(d);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    const D3D12_RESOURCE_STATES state = d.initial ? stateOf(d.initial) : D3D12_RESOURCE_STATE_COMMON;
    D3D12_CLEAR_VALUE cv;
    ComPtr<ID3D12Resource> r;
    GPU_ALLOC(dev()->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, state, clearValue(d, cv), IID_PPV_ARGS(&r)), d.name ? d.name : "a texture", textureBytes(d));
    setDebugName(r.Get(), d.name, options_.debug);
    return std::make_shared<TextureImpl>(device_.Get(), pools_, d, std::move(r), state);
}

std::shared_ptr<TextureImpl> DeviceImpl::adoptTexture(const TextureDesc &d, ComPtr<ID3D12Resource> resource, D3D12_RESOURCE_STATES state)
{
    auto texture = std::make_shared<TextureImpl>(device_.Get(), pools_, d, std::move(resource), state);
    texture->setExternal();
    return texture;
}

uint64_t DeviceImpl::textureBytes(const TextureDesc &td) const
{
    const D3D12_RESOURCE_DESC d = textureResource(td); // Alignment 0: the default one, as a committed resource has
    return device_->GetResourceAllocationInfo(0, 1, &d).SizeInBytes;
}

} // namespace kamata::rhi::d3d12
