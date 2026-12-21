// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_commands.cpp at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (3 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
// Stratos: from Kamata b032b3ee; the ray-tracing list interface is left out (D0004 item 5).
//
// rhi/d3d12/d3d12_commands.cpp -- recording. use() keeps the state of every resource (and mip) and batches the transition
// barriers before the next command that reads or writes; registers are bound by array index into the layout's root signature
// (d3d12_root_sig.h). Textures and buffers are not bound here: shaders index the shader-visible heap, which open() sets, through
// the heap tables that bindRootSig points at its start (Shader Model 6.5: no ResourceDescriptorHeap; rhi/layout.h).
#include "rhi/d3d12/d3d12_impl.h"
#include "rhi/d3d12/d3d12_states.h"

#include <algorithm>
#include <cstdio>

namespace kamata::rhi::d3d12 {

void CommandListImpl::open(ID3D12Device *device, ID3D12CommandAllocator *allocator, size_t slot)
{
    if (cl_)
    {
        GPU_CHECK(cl_->Reset(allocator, nullptr)); // the last submission of this list is on the queue: a list may be reset as soon as it has been executed
    }
    else
    {
        GPU_CHECK(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator, nullptr, IID_PPV_ARGS(&cl_)));
    }
    allocator_ = slot;
    barriers_.clear();
    transitions_.clear();
    stamps_ = nullptr;
    scopes_.count = 0;
    depth_ = 0;
    markers_.reset();
    graphicsSig_ = computeSig_ = active_ = nullptr;
    activeGraphics_ = false;
    topologySet_ = false;
    abandonHooks_.clear();
    ID3D12DescriptorHeap *heaps[] = {shaderHeap_.heap()}; // shaders index the shader-visible heap directly: set before anything
    cl_->SetDescriptorHeaps(1, heaps);
}

void CommandListImpl::abandon()
{
    for (const auto &hook : abandonHooks_)
        hook();
    abandonHooks_.clear();
    markers_.abandon(cl_.Get()); // the PIX events and Tracy zones of the scopes left open end with the list
    if (stamps_)
        timer_.release(stamps_);
    stamps_ = nullptr;
    scopes_.count = 0;
    depth_ = 0;
    barriers_.clear();
    cl_->Close(); // the result is not wanted: the list is going back unused
}

void CommandListImpl::close()
{
    flushBarriers();
    if (stamps_) // the stamps of the scopes go to the readback the device reads when the GPU has run this list
        cl_->ResolveQueryData(stamps_->heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2 * scopes_.count, stamps_->readback.Get(), 0);
    GPU_CHECK(cl_->Close());
}

// ---- barriers --------------------------------------------------------------------------------------------------------------------

void CommandListImpl::flushBarriers()
{
    if (barriers_.empty())
        return;
    cl_->ResourceBarrier(UINT(barriers_.pending().size()), barriers_.pending().data());
    barriers_.clear();
}

ID3D12GraphicsCommandList *CommandListImpl::beginForeign()
{
    flushBarriers();
    return cl_.Get();
}

void CommandListImpl::endForeign()
{
    graphicsSig_ = computeSig_ = active_ = nullptr;
    activeGraphics_ = false;
    topologySet_ = false;
    ID3D12DescriptorHeap *heaps[] = {shaderHeap_.heap()};
    cl_->SetDescriptorHeaps(1, heaps);
}

void CommandListImpl::addBarrier(const D3D12_RESOURCE_BARRIER &b)
{
    if (barriers_.conflicts(b)) // a second transition of a resource goes in the next batch
        flushBarriers();
    barriers_.push(b);
}

void CommandListImpl::addTransitions(ID3D12Resource *resource)
{
    for (const Transition &t : transitions_)
        addBarrier(transitionBarrier(resource, t));
    transitions_.clear();
}

void CommandListImpl::use(Buffer *buffer, uint32_t usage)
{
    BufferImpl *b = static_cast<BufferImpl *>(buffer);
    if (b->desc().mem != Memory::Gpu) // upload buffers stay GENERIC_READ, readback buffers COPY_DEST
        return;
    planBufferUse(b->state, stateOf(usage), transitions_);
    addTransitions(b->res.Get());
}

void CommandListImpl::use(Texture *texture, uint32_t usage, int mip)
{
    TextureImpl *t = static_cast<TextureImpl *>(texture);
    planTextureUse(t->state, stateOf(usage), mip, transitions_);
    addTransitions(t->res.Get());
}

void CommandListImpl::storageBarrier(Buffer *buffer)
{
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_UAV;
    b.UAV.pResource = buffer ? static_cast<BufferImpl *>(buffer)->res.Get() : nullptr;
    barriers_.push(b);
}

// ---- binding -----------------------------------------------------------------------------------------------------------------------

void CommandListImpl::bindLayout(const Layout &l)
{
    RootSig *bound = l.graphics ? graphicsSig_ : computeSig_;
    // The layout of this kind already: no lookup (and no lock) on the recording path.
    bindRootSig(bound && sameBindings(bound->layout, l) ? bound : rootSigs_.get(l));
}

void CommandListImpl::bindRootSig(RootSig *rs)
{
    RootSig *&bound = rs->layout.graphics ? graphicsSig_ : computeSig_;
    if (bound != rs) // another layout of this kind starts with nothing bound; the same one again keeps its bindings
    {
        // The heap tables (rhi/layout.h) start at the heap's entry 0 in every root signature, set with it.
        const D3D12_GPU_DESCRIPTOR_HANDLE heapStart = shaderHeap_.gpuStart();
        if (rs->layout.graphics)
        {
            cl_->SetGraphicsRootSignature(rs->sig.Get());
            for (UINT t = 0; t < kHeapTableCount; ++t)
                cl_->SetGraphicsRootDescriptorTable(rs->heapTables + t, heapStart);
        }
        else
        {
            cl_->SetComputeRootSignature(rs->sig.Get());
            for (UINT t = 0; t < kHeapTableCount; ++t)
                cl_->SetComputeRootDescriptorTable(rs->heapTables + t, heapStart);
        }
        bound = rs;
    }
    active_ = bound;
    activeGraphics_ = rs->layout.graphics;
}

namespace {

// The clear of a depth-stencil texture: its depth, and its stencil when it has one (a D32F view has none).
D3D12_CLEAR_FLAGS clearFlags(Format f)
{
    return f == Format::D32S8 ? D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL : D3D12_CLEAR_FLAG_DEPTH;
}

// A binding call that names a register the bound layout does not have, or that comes before any layout is bound.
[[noreturn]] void bindError(const char *call, const Layout *layout, unsigned reg)
{
    char message[200];
    std::snprintf(message, sizeof message, "%s: register %u is not in layout '%s'", call, reg, layout ? layout->name : "(none bound)");
    fail(kLimitExceeded, message, __FILE__, __LINE__);
}

} // namespace

void CommandListImpl::setPipeline(Pipeline *pipeline)
{
    PipelineImpl *p = static_cast<PipelineImpl *>(pipeline);
    bindRootSig(p->rs); // the pipeline kept its root signature: no lookup per setPipeline
    cl_->SetPipelineState(p->pso.Get());
}

void CommandListImpl::setConstants(uint8_t reg, const void *data, uint32_t words, uint32_t firstWord)
{
    if (!active_ || reg >= 32 || active_->constants[reg] < 0)
        bindError("setConstants", active_ ? &active_->layout : nullptr, reg);
    const UINT param = UINT(active_->constants[reg]);
    if (activeGraphics_)
        cl_->SetGraphicsRoot32BitConstants(param, words, data, firstWord);
    else
        cl_->SetComputeRoot32BitConstants(param, words, data, firstWord);
}

void CommandListImpl::setBuffer(uint8_t reg, Buffer *buffer, uint64_t offset, bool writable)
{
    if (!active_ || reg >= 32 || (writable ? active_->uav[reg] : active_->srv[reg]) < 0)
        bindError("setBuffer", active_ ? &active_->layout : nullptr, reg);
    const UINT param = UINT(writable ? active_->uav[reg] : active_->srv[reg]);
    const D3D12_GPU_VIRTUAL_ADDRESS va = buffer ? static_cast<BufferImpl *>(buffer)->va + offset : 0;
    if (activeGraphics_)
    {
        if (writable)
            cl_->SetGraphicsRootUnorderedAccessView(param, va);
        else
            cl_->SetGraphicsRootShaderResourceView(param, va);
    }
    else if (writable)
        cl_->SetComputeRootUnorderedAccessView(param, va);
    else
        cl_->SetComputeRootShaderResourceView(param, va);
}

// ---- passes and state ---------------------------------------------------------------------------------------------------------------

void CommandListImpl::beginPass(const PassDesc &p)
{
    flushBarriers();
    D3D12_CPU_DESCRIPTOR_HANDLE rtvs[kMaxColorTargets]{}, dsv{};
    UINT colorCount = 0;
    while (colorCount < kMaxColorTargets && p.colors[colorCount].texture)
    {
        rtvs[colorCount] = static_cast<TextureImpl *>(p.colors[colorCount].texture)->rtv();
        ++colorCount;
    }
    TextureImpl *d = static_cast<TextureImpl *>(p.depth);
    if (d)
        dsv = d->dsv();
    cl_->OMSetRenderTargets(colorCount, colorCount ? rtvs : nullptr, FALSE, d ? &dsv : nullptr);
    for (UINT i = 0; i < colorCount; ++i)
        if (p.colors[i].load == PassDesc::Clear)
            cl_->ClearRenderTargetView(rtvs[i], p.colors[i].clear, 0, nullptr);
    if (d && p.depthLoad == PassDesc::Clear)
        cl_->ClearDepthStencilView(dsv, clearFlags(d->desc().fmt), p.clearDepth, p.clearStencil, 0, nullptr);
}

void CommandListImpl::endPass() {}

void CommandListImpl::clearColor(Texture *t, const float rgba[4])
{
    flushBarriers();
    cl_->ClearRenderTargetView(static_cast<TextureImpl *>(t)->rtv(), rgba, 0, nullptr);
}

void CommandListImpl::clearDepthStencil(Texture *t, float depth, uint8_t stencil)
{
    flushBarriers();
    TextureImpl *d = static_cast<TextureImpl *>(t);
    cl_->ClearDepthStencilView(d->dsv(), clearFlags(d->desc().fmt), depth, stencil, 0, nullptr);
}

void CommandListImpl::setViewport(const Viewport &v)
{
    const D3D12_VIEWPORT vp{v.x, v.y, v.w, v.h, v.minZ, v.maxZ};
    cl_->RSSetViewports(1, &vp);
}

void CommandListImpl::setScissor(const Rect &r)
{
    const D3D12_RECT sc{r.left, r.top, r.right, r.bottom};
    cl_->RSSetScissorRects(1, &sc);
}

void CommandListImpl::setStencilRef(uint8_t ref) { cl_->OMSetStencilRef(ref); }
void CommandListImpl::setBlendFactor(float value)
{
    const float factor[4] = {value, value, value, value};
    cl_->OMSetBlendFactor(factor);
}

void CommandListImpl::setVertexBuffers(uint32_t firstSlot, const VertexBinding *b, uint32_t n)
{
    D3D12_VERTEX_BUFFER_VIEW v[8];
    if (n > 8)
        fail(kLimitExceeded, "setVertexBuffers: at most 8 vertex buffers", __FILE__, __LINE__);
    for (uint32_t i = 0; i < n; ++i)
        v[i] = {static_cast<BufferImpl *>(b[i].buffer)->va + b[i].offset, b[i].bytes, b[i].stride};
    cl_->IASetVertexBuffers(firstSlot, n, v);
}

void CommandListImpl::setIndexBuffer(Buffer *b, uint64_t offset, uint32_t bytes)
{
    const D3D12_INDEX_BUFFER_VIEW v{static_cast<BufferImpl *>(b)->va + offset, bytes, DXGI_FORMAT_R32_UINT};
    cl_->IASetIndexBuffer(&v);
}

// ---- work ----------------------------------------------------------------------------------------------------------------------------

void CommandListImpl::ensureTopology()
{
    if (topologySet_)
        return;
    cl_->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    topologySet_ = true;
}

void CommandListImpl::drawIndexed(uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex, uint32_t instanceCount,
                                  uint32_t firstInstance)
{
    flushBarriers();
    ensureTopology();
    cl_->DrawIndexedInstanced(indexCount, instanceCount, firstIndex, baseVertex, firstInstance);
}

void CommandListImpl::draw(uint32_t vertexCount, uint32_t firstVertex, uint32_t instanceCount, uint32_t firstInstance)
{
    flushBarriers();
    ensureTopology();
    cl_->DrawInstanced(vertexCount, instanceCount, firstVertex, firstInstance);
}

void CommandListImpl::dispatch(uint32_t x, uint32_t y, uint32_t z)
{
    flushBarriers();
    cl_->Dispatch(x, y, z);
}

void CommandListImpl::executeIndirect(IndirectSignature *sig, uint32_t maxCount, Buffer *args, uint64_t offset)
{
    flushBarriers();
    ensureTopology();
    cl_->ExecuteIndirect(static_cast<IndirectImpl *>(sig)->sig.Get(), maxCount, static_cast<BufferImpl *>(args)->res.Get(),
                         offset, nullptr, 0);
}

void CommandListImpl::copyBuffer(Buffer *dst, uint64_t dstOffset, Buffer *src, uint64_t srcOffset, uint64_t bytes)
{
    flushBarriers();
    cl_->CopyBufferRegion(static_cast<BufferImpl *>(dst)->res.Get(), dstOffset, static_cast<BufferImpl *>(src)->res.Get(),
                          srcOffset, bytes);
}

static D3D12_TEXTURE_COPY_LOCATION subresourceLocation(ID3D12Resource *r, UINT index)
{
    D3D12_TEXTURE_COPY_LOCATION l{};
    l.pResource = r;
    l.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    l.SubresourceIndex = index;
    return l;
}

static D3D12_TEXTURE_COPY_LOCATION footprintLocation(ID3D12Resource *buffer, const SubresourceLayout &at, uint32_t w, uint32_t h)
{
    if (at.width) // the layout's own footprint size (a BC mip is rounded up to a block)
        w = at.width, h = at.height;
    D3D12_TEXTURE_COPY_LOCATION l{};
    l.pResource = buffer;
    l.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    l.PlacedFootprint.Offset = at.offset;
    l.PlacedFootprint.Footprint = {DXGI_FORMAT(at.backendFormat), w, h, 1, at.rowPitch};
    return l;
}

void CommandListImpl::copyBufferToTexture(Texture *dst, uint32_t mip, Buffer *src, const SubresourceLayout &at, uint32_t dstX,
                                           uint32_t dstY)
{
    flushBarriers();
    TextureImpl *t = static_cast<TextureImpl *>(dst);
    const D3D12_TEXTURE_COPY_LOCATION d = subresourceLocation(t->res.Get(), mip),
                                      s = footprintLocation(static_cast<BufferImpl *>(src)->res.Get(), at,
                                                            std::max(1u, t->width() >> mip), std::max(1u, t->height() >> mip));
    cl_->CopyTextureRegion(&d, dstX, dstY, 0, &s, nullptr);
}

void CommandListImpl::copyTexture(Texture *dst, uint32_t dstX, uint32_t dstY, Texture *src, const Rect *srcBox)
{
    flushBarriers();
    const D3D12_TEXTURE_COPY_LOCATION d = subresourceLocation(static_cast<TextureImpl *>(dst)->res.Get(), 0),
                                      s = subresourceLocation(static_cast<TextureImpl *>(src)->res.Get(), 0);
    D3D12_BOX box{};
    if (srcBox)
        box = D3D12_BOX{UINT(srcBox->left), UINT(srcBox->top), 0, UINT(srcBox->right), UINT(srcBox->bottom), 1};
    cl_->CopyTextureRegion(&d, dstX, dstY, 0, &s, srcBox ? &box : nullptr);
}

void CommandListImpl::copyTextureToBuffer(Buffer *dst, const SubresourceLayout &at, Texture *src, uint32_t mip)
{
    flushBarriers();
    TextureImpl *t = static_cast<TextureImpl *>(src);
    const D3D12_TEXTURE_COPY_LOCATION s = subresourceLocation(t->res.Get(), mip),
                                      d = footprintLocation(static_cast<BufferImpl *>(dst)->res.Get(), at,
                                                            std::max(1u, t->width() >> mip), std::max(1u, t->height() >> mip));
    cl_->CopyTextureRegion(&d, 0, 0, 0, &s, nullptr);
}

void CommandListImpl::timestamp(TimestampSet *s, uint32_t index)
{
    flushBarriers(); // the barriers declared so far come before the stamp, as the calls were ordered
    cl_->EndQuery(static_cast<TimestampImpl *>(s)->heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, index);
}

void CommandListImpl::resolveTimestamps(TimestampSet *s, uint32_t first, uint32_t count)
{
    TimestampImpl *t = static_cast<TimestampImpl *>(s);
    cl_->ResolveQueryData(t->heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, first, count, t->readback.Get(), UINT64(first) * 8);
}

void CommandListImpl::beginScope(const char *name)
{
    if (depth_ == kMaxScopeDepth || scopes_.count == kMaxScopesPerList)
        fail(kLimitExceeded, depth_ == kMaxScopeDepth ? "beginScope: scopes nest at most kMaxScopeDepth deep" : "beginScope: at most kMaxScopesPerList scopes in one list",
             __FILE__, __LINE__);
    if (!stamps_)
        stamps_ = timer_.acquire();
    flushBarriers(); // what was declared before the scope is before its first stamp
    const uint32_t index = scopes_.count;
    cl_->EndQuery(stamps_->heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * index);
    markers_.begin(profiler_, cl_.Get(), name);
    scopes_.names[index] = name; // counted only once every call above has run
    ++scopes_.count;
    openScopes_[depth_++] = index;
}

void CommandListImpl::endScope()
{
    if (depth_ == 0)
        fail(kLimitExceeded, "endScope: no scope is open", __FILE__, __LINE__);
    flushBarriers();
    const uint32_t index = openScopes_[--depth_];
    markers_.end(cl_.Get());
    cl_->EndQuery(stamps_->heap.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 2 * index + 1);
}

} // namespace kamata::rhi::d3d12
