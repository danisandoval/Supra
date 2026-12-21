// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_impl.h at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (26 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/d3d12/d3d12_impl.h -- the Direct3D 12 backend of rhi/gpu.h: the classes behind the interface. Private to rhi/d3d12/;
// the rest of the program sees rhi::Device through Device::create.
//
// Committed resources in DEFAULT / UPLOAD / READBACK heaps, explicit resource states tracked per resource and mip so that
// use() can emit the barrier, CPU descriptors for views, and one shader-visible descriptor heap that holds the descriptor sets.
// The queue and its allocators are d3d12_queue.h, the heap d3d12_shader_heap.h, the root
// signatures (built from Layouts) d3d12_root_sig.h and the capability probe d3d12_caps.h. (Stratos, from Kamata b032b3ee:
// acceleration structures and the vendor upscalers are left out.) Buffers, textures, descriptor sets, timestamps and copy layouts are in d3d12_buffer.cpp, d3d12_texture.cpp,
// d3d12_descriptor_set.cpp, d3d12_timestamps.cpp and d3d12_copy_layout.cpp; formats and states in d3d12_formats.h and
// d3d12_states.h.
#pragma once

#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/d3d12/d3d12_debug_sink.h"
#include "rhi/d3d12/d3d12_descriptor_pools.h"
#include "rhi/d3d12/d3d12_profiling.h"
#include "rhi/d3d12/d3d12_scope_timer.h"
#include "rhi/d3d12/d3d12_formats.h"
#include "rhi/d3d12/present_hooks.h"
#include "rhi/d3d12/d3d12_queue.h"
#include "rhi/d3d12/d3d12_root_sig.h"
#include "rhi/d3d12/d3d12_state_tracker.h"
#include "rhi/gpu.h"
#include "rhi/retire_queue.h"

namespace kamata::rhi::d3d12 {

class DeviceImpl;

// ---- resources -----------------------------------------------------------------------------------------------------------------

class BufferImpl final : public Buffer
{
public:
    BufferImpl(const BufferDesc &d, ComPtr<ID3D12Resource> r, D3D12_RESOURCE_STATES initial);
    void setMapped(uint8_t *p) { mapped_ = p; }
    ComPtr<ID3D12Resource> res;
    D3D12_GPU_VIRTUAL_ADDRESS va = 0;
    D3D12_RESOURCE_STATES state; // as the commands recorded so far leave it
};

class TextureImpl final : public Texture
{
public:
    // A resource the device made (committed or placed), or an existing one (a swap chain's buffer).
    TextureImpl(ID3D12Device *device, DescriptorPools &pools, const TextureDesc &d, ComPtr<ID3D12Resource> r,
                D3D12_RESOURCE_STATES initial);
    ~TextureImpl() override;
    uint64_t allocatedBytes() const override;
    // True for a resource the API owns (a swap chain's buffer): the retire queue never parks it.
    bool shared() const override { return external_; }
    void setExternal() { external_ = true; }

    // The CPU descriptor of a view (made on first use). Not for concurrent callers of the same texture and view.
    D3D12_CPU_DESCRIPTOR_HANDLE cpuView(const View &v, bool writable);
    D3D12_CPU_DESCRIPTOR_HANDLE rtv();
    D3D12_CPU_DESCRIPTOR_HANDLE dsv();

    ComPtr<ID3D12Resource> res;
    std::vector<D3D12_RESOURCE_STATES> state; // per mip; the planes of a depth-stencil texture always move together

private:
    struct Slot
    {
        int8_t mip;
        bool writable;
        uint32_t id;
    };
    ID3D12Device *device_; // not owned: the device outlives its textures
    DescriptorPools &pools_;
    std::vector<Slot> views_;
    uint32_t rtv_ = ~0u, dsv_ = ~0u;
    mutable uint64_t bytes_ = 0;
    bool external_ = false;
};

class DescriptorSetImpl final : public DescriptorSet
{
public:
    DescriptorSetImpl(ID3D12Device *device, DescriptorPools &pools, uint32_t base, uint32_t count);
    ~DescriptorSetImpl() override;
    void set(uint32_t index, Texture *t, const View &v = {}, bool writable = false) override;
    void setBuffer(uint32_t index, Buffer *b, uint32_t elements, uint32_t stride, bool writable = false) override;
    uint32_t baseIndex() const override { return base; }
    void checkIndex(uint32_t index, const char *call) const;

private:
    ID3D12Device *device_; // not owned: the device outlives its descriptor sets
    DescriptorPools &pools_;
    uint32_t base;
};

class TimestampImpl final : public TimestampSet
{
public:
    TimestampImpl(ID3D12Device *device, uint32_t n);
    ComPtr<ID3D12QueryHeap> heap;
    ComPtr<ID3D12Resource> readback;
};

class PipelineImpl final : public Pipeline
{
public:
    PipelineImpl(const Layout &l, RootSig *r, ComPtr<ID3D12PipelineState> p) : rs(r), pso(std::move(p)) { layout_ = l; }
    RootSig *rs;
    ComPtr<ID3D12PipelineState> pso;
};

class IndirectImpl final : public IndirectSignature
{
public:
    ComPtr<ID3D12CommandSignature> sig;
    RootSig *rs = nullptr;
    uint32_t words = 0;
    uint8_t reg = 0;
};

// ---- the command list ------------------------------------------------------------------------------------------------------------

class CommandListImpl final : public CommandList
{
public:
    CommandListImpl(RootSigCache &rootSigs, ShaderHeap &shaderHeap, ScopeTimer &timer, GpuProfiler &profiler)
        : rootSigs_(rootSigs), shaderHeap_(shaderHeap), timer_(timer), profiler_(profiler)
    {
    }
    // Starts recording on `allocator` (which the GPU is past): the first time makes the native list, every later one resets it (no list is created per begin()).
    void open(ID3D12Device *device, ID3D12CommandAllocator *allocator, size_t slot);
    ID3D12GraphicsCommandList *list() const { return cl_.Get(); }
    size_t allocator() const { return allocator_; }
    // The stamps and the names of this recording's scopes, for the device to time once the list has run (null when it had none).
    StampSet *stamps() const { return stamps_; }
    const ScopeNames &scopeNames() const { return scopes_; }
    void close(); // flushes barriers, resolves the scope stamps, then Close()
    // A list that cannot be submitted (a scope left open): its markers and stamps are released and the native list closed, so that it can go back.
    void abandon();
    uint32_t openScopeCount() const { return depth_; }
    // A vendor library records into the native list (the temporal upscaler, K9): `beginForeign` submits the batched barriers first and returns the list; the library sets its own
    // descriptor heaps, root signatures and pipelines, so `endForeign` forgets what this list had bound and sets the shader heap again (the next bind of a layout sets its root signature).
    ID3D12GraphicsCommandList *beginForeign();
    void endForeign();
    // `hook` runs if this list is abandoned unsubmitted (`abandon`): a vendor library that kept CPU-side state about what the list would do (resource states, history) learns that it will not happen.
    void onAbandon(std::function<void()> hook) { abandonHooks_.push_back(std::move(hook)); }

    void use(Buffer *b, uint32_t usage) override;
    void use(Texture *t, uint32_t usage, int mip = -1) override;
    void storageBarrier(Buffer *b) override;
    void bindLayout(const Layout &l) override;
    void setPipeline(Pipeline *p) override;
    void setConstants(uint8_t reg, const void *data, uint32_t words, uint32_t firstWord = 0) override;
    void setBuffer(uint8_t reg, Buffer *b, uint64_t offset = 0, bool writable = false) override;
    void beginPass(const PassDesc &p) override;
    void endPass() override;
    void clearColor(Texture *t, const float rgba[4]) override;
    void clearDepthStencil(Texture *t, float depth, uint8_t stencil) override;
    void setViewport(const Viewport &v) override;
    void setScissor(const Rect &r) override;
    void setStencilRef(uint8_t ref) override;
    void setBlendFactor(float value) override;
    void setVertexBuffers(uint32_t firstSlot, const VertexBinding *b, uint32_t n) override;
    void setIndexBuffer(Buffer *b, uint64_t offset, uint32_t bytes) override;
    void drawIndexed(uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex, uint32_t instanceCount = 1,
                     uint32_t firstInstance = 0) override;
    void draw(uint32_t vertexCount, uint32_t firstVertex, uint32_t instanceCount = 1, uint32_t firstInstance = 0) override;
    void dispatch(uint32_t x, uint32_t y, uint32_t z) override;
    void executeIndirect(IndirectSignature *sig, uint32_t maxCount, Buffer *args, uint64_t offset) override;
    void copyBuffer(Buffer *dst, uint64_t dstOffset, Buffer *src, uint64_t srcOffset, uint64_t bytes) override;
    void copyBufferToTexture(Texture *dst, uint32_t mip, Buffer *src, const SubresourceLayout &at, uint32_t dstX = 0,
                             uint32_t dstY = 0) override;
    void copyTexture(Texture *dst, uint32_t dstX, uint32_t dstY, Texture *src, const Rect *srcBox = nullptr) override;
    void copyTextureToBuffer(Buffer *dst, const SubresourceLayout &at, Texture *src, uint32_t mip = 0) override;
    void timestamp(TimestampSet *s, uint32_t index) override;
    void resolveTimestamps(TimestampSet *s, uint32_t first, uint32_t count) override;
    void beginScope(const char *name) override;
    void endScope() override;

private:
    void flushBarriers();
    void addBarrier(const D3D12_RESOURCE_BARRIER &b);
    void addTransitions(ID3D12Resource *resource);
    void ensureTopology();
    void bindRootSig(RootSig *rs);

    RootSigCache &rootSigs_;
    ShaderHeap &shaderHeap_;
    ComPtr<ID3D12GraphicsCommandList> cl_;
    size_t allocator_ = 0;
    BarrierBatch barriers_;             // the barriers waiting for the next command that reads or writes
    std::vector<Transition> transitions_; // scratch of one use(): its plan, kept to reuse the allocation (empty between calls)
    RootSig *graphicsSig_ = nullptr, *computeSig_ = nullptr; // the layout bound to each kind
    RootSig *active_ = nullptr;
    bool activeGraphics_ = false;
    bool topologySet_ = false;
    ScopeTimer &timer_;
    GpuProfiler &profiler_;
    ScopeMarkers markers_;                       // the PIX events and Tracy zones of the open scopes
    StampSet *stamps_ = nullptr;                 // taken at the first scope of a recording
    ScopeNames scopes_;                          // the names of this recording's scopes, in the order they began
    uint32_t openScopes_[kMaxScopeDepth] = {};   // the scopes begun and not yet ended, innermost last
    uint32_t depth_ = 0;
    std::vector<std::function<void()>> abandonHooks_;   // of this recording (see onAbandon)
};

// ---- the device ---------------------------------------------------------------------------------------------------------------------------

class DeviceImpl final : public Device
{
public:
    explicit DeviceImpl(const DeviceOptions &o);
    ~DeviceImpl() override;

    Backend backend() const override { return Backend::D3D12; }
    const Caps &caps() const override { return caps_; }
    std::string adapterName() const override;
    MemoryInfo memoryInfo() override;
    bool supports(Format f, uint32_t formatUse) const override;

    std::shared_ptr<Buffer> createBuffer(const BufferDesc &d, const void *init, uint64_t initBytes) override;
    std::shared_ptr<Texture> createTexture(const TextureDesc &d) override;
    uint64_t textureBytes(const TextureDesc &d) const override;
    std::shared_ptr<DescriptorSet> createDescriptorSet(uint32_t count, const char *name) override;
    std::shared_ptr<TimestampSet> createTimestamps(uint32_t count) override;
    TemporalUpscaler *upscaler(UpscalerKind kind, std::string &why) override;
    void installUpscaler(UpscalerKind kind, std::unique_ptr<TemporalUpscaler> u); // rhi/test_hooks.h
    // The swap chains' Present is bracketed by these (the upscalers' per-frame bookkeeping).
    void presentBegin(IDXGISwapChain *chain, UINT syncInterval, UINT flags);
    void presentEnd(UINT flags);
    void readTimestamps(TimestampSet &s, uint32_t first, uint32_t count, uint64_t *out) override;
    void takeScopeTimes(std::vector<ScopeTime> &out) override;
    SubresourceLayout copyLayout(Format f, uint32_t w, uint32_t h, uint64_t baseOffset) const override;
    void copyLayoutChain(Format f, uint32_t w, uint32_t h, uint32_t levels, uint64_t baseOffset,
                         SubresourceLayout *out) const override;

    std::shared_ptr<Pipeline> computePipeline(const Layout &l, const ShaderRef &cs) override;
    std::shared_ptr<Pipeline> graphicsPipeline(const GraphicsDesc &d) override;
    std::shared_ptr<IndirectSignature> indirectSignature(const Layout &l, uint8_t constantsReg, uint32_t words) override;

    CommandList *begin() override;
    uint64_t submit(CommandList *cl) override;
    uint64_t mark() override;
    uint64_t completed() override { return queue_.completed(); }
    double wait(uint64_t value) override;
    void retire(std::shared_ptr<Object> o, uint64_t afterFence) override { retire_.retire(std::move(o), afterFence); }
    using Device::retire;
    RetireStats retireStats() override { return retire_.stats(); }

    bool debugLayerActive() const override { return debug_.active(); }
    std::vector<DebugMessage> takeDebugMessages() override { return debug_.takeMessages(); }

    long removedReason() override { return long(device_->GetDeviceRemovedReason()); }
    bool removeDevice() override;

    // ---- internals shared by the classes above ----
    ID3D12Device *dev() const { return device_.Get(); }
    ID3D12CommandQueue *queue() const { return queue_.queue(); } // the swap chain is made on it (d3d12_swapchain.cpp)
    // A Texture around a resource the API made (a swap chain's buffer), in `state`; it releases its views with the device's pools.
    std::shared_ptr<TextureImpl> adoptTexture(const TextureDesc &d, ComPtr<ID3D12Resource> resource, D3D12_RESOURCE_STATES state);
    // Throws what the debug layer reported since the last check (a call the swap chain made is not a submit or a wait).
    void checkDebugLayer() { debug_.check(); }

private:
    DeviceOptions options_;
    ComPtr<ID3D12Device> device_;
    DebugSink debug_;               // the debug layer's messages; inactive without the layer
    QueueAndAllocators queue_;
    GpuProfiler profiler_;          // the Tracy GPU context of the queue (nothing without Tracy)
    DescriptorPools pools_;
    RootSigCache rootSigs_;
    Caps caps_;
    ScopeTimer scopeTimer_;         // the GPU time of named scopes
    RetireQueue retire_;
    // The upscalers (after the retire queue: they retire their contexts into it when they go).
    std::unique_ptr<TemporalUpscaler> fsr_, dlss_;
    PresentHooks *dlssHooks_ = nullptr; // dlss_'s present hooks, found when it is stored (null when it has none)
    std::string fsrWhy_, dlssWhy_;
    bool fsrTried_ = false, dlssTried_ = false;

    // the wrappers of command lists that are open or free (the allocators are the queue's)
    std::mutex listLock_;
    std::vector<std::unique_ptr<CommandListImpl>> lists_;
    std::vector<CommandListImpl *> freeLists_;

    ComPtr<IDXGIAdapter3> adapter3_;
    std::once_flag adapter3Once_;
};

} // namespace kamata::rhi::d3d12
