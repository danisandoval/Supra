// rhi/gpu.h -- Kamata's render hardware interface: the one seam between the renderer and the graphics API.
//
// Stratos: imported from Kamata (github.com/danisandoval/Kamata, src/rhi/gpu.h at b032b3ee, the owner's code, GPL-3.0; D0004 item 5) and
// adapted: the ray-tracing part is left out (acceleration structures, their commands and Caps::rayQuery), Format::R16Uint is
// added (the VDP1 framebuffer words), and DeviceOptions::adapter takes "warp". The namespace stays kamata::rhi so the code
// diffs cleanly against Kamata's.
//
// Nothing in this header names an API type. The Direct3D 12 backend (rhi/d3d12/) is the only one in the first version.
//
// Design rules (they are the contract; a change needs a reason in the pull request):
//  - Coarse virtual interface. One indirect call per command is negligible against the API call it forwards. No
//    std::function, no allocation and no map lookup per draw: callers keep pipelines in their own cache.
//  - One binding model. Every texture and structured buffer lives in a DescriptorSet, a run of
//    descriptors in the device's one shader-visible heap, and a shader reaches entry `i` of a set as
//    ResourceDescriptorHeap[set.baseIndex() + i] (Shader Model 6.6 with resource binding tier 3, which Device::create
//    requires). Stratos (Shader Model 6.5): as gHeapFloat4[set.baseIndex() + i] (rhi/shaders/rhi_heap.hlsli), through the
//    heap tables every layout has (rhi/layout.h), with resource binding tier 2; the indices and this interface are
//    unchanged. What a shader needs besides that is bound by register through its Layout (rhi/layout.h): root constants
//    (the base index, per-draw words) and root buffers. Samplers are the fixed set of rhi/layout.h, in every layout.
//  - Explicit passes. beginPass is OMSetRenderTargets on Direct3D 12; a compute dispatch or a copy between passes is legal.
//  - use() declares what the next command needs of a resource. The backend keeps the per-resource (per-subresource) state and
//    batches the barriers before the next command that reads or writes.
//  - A null texture entry of a DescriptorSet reads zero (a 2D texture the backend owns); a root buffer must not be null when read.
//  - Failure throws rhi::Error (error.h). The RHI prints nothing and has no global mode.
//
// Left out because K3a has no consumer: cube maps and texture arrays (Texture2D only: an environment lookup is a 2D map), line
// and strip topologies (triangle lists only: sprites and ribbons are instanced quads), MSAA, 16-bit indices (D04: Fukami never
// needed them and the memory cost is small), integer and sRGB formats. Each is an addition to this header when a consumer exists.
//
// What is in here is what the renderer asks for (K3_PLAN 3.5, PLAN 6.2): a forward renderer with a thin pre-pass, reversed-Z,
// up to four colour targets (colour, motion vectors, reactive mask, normals), instanced and indirect draws, the temporal
// upscalers' hand-over states, 32-bit indices, textures with mips (BC formats as a size option) and inline ray queries.
//
// Threads. A Device is used from one submit thread (begin / submit / mark / wait). computePipeline and graphicsPipeline,
// and retire(), may be called from other threads; createTexture and createBuffer are safe from other threads when the
// resources are not shared, and so are createDescriptorSet, DescriptorSet::setBuffer / set on a set no list uses yet, and copyLayoutChain / copyLayout. A CommandList belongs to one thread at a time. use() changes shared per-resource state while
// recording, so two lists that use the same resource must be recorded one after the other. The debug layer's messages
// (DeviceOptions::debug) are read on the submit thread: takeDebugMessages is called there, and an error that another thread's call
// caused (a pipeline or a resource made on it) is thrown by the next submit or wait on the submit thread, whatever it was about.
// Lifetime. Objects must not outlive the Device that made them.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "rhi/error.h"
#include "rhi/layout.h"

namespace kamata::rhi {

enum class Backend : uint8_t
{
    D3D12, // the only one in the first version (plan section 8, Later ports)
};
const char *backendName(Backend b);

// Where a buffer lives: Gpu (D3D12 DEFAULT heap; Metal Private), Upload (CPU writes, GPU reads; Metal Shared) and Readback
// (GPU writes, CPU reads; Metal Shared). Upload and Readback buffers are mapped for their whole life (Buffer::mapped).
enum class Memory : uint8_t
{
    Gpu,
    Upload,
    Readback,
};

// What a resource is created for (BufferDesc / TextureDesc::usage) and what the next command needs of it (use()). For use()
// the read usages may be combined (Vertex | ShaderRead); a write usage stands alone.
enum Usage : uint32_t
{
    UseNone = 0,
    UseVertex = 1,        // vertex data (also a constant buffer's read: Direct3D 12 has one state for both)
    UseIndex = 2,
    UseConstant = 4,
    UseShaderRead = 8,    // sampled / SRV, in any stage
    UseShaderWrite = 16,  // UAV
    UseRenderTarget = 32,
    UseDepthStencil = 64, // depth-stencil attachment, written
    UseCopySrc = 128,
    UseCopyDst = 256,
    UsePresent = 512,     // a swap chain's buffer, handed to the display (the swap chain is rhi/present's)
    UseIndirect = 1024,   // the argument buffer of executeIndirect
    UseNonPixelRead = 2048, // a read in the non-pixel stages only (D3D12 NON_PIXEL_SHADER_RESOURCE; Metal and Vulkan: a shader read):
                          // the state a compute pass leaves a result in for a library that takes it over in exactly that state
                          // (FSR 2, DLSS: the motion vectors)
};

// The formats the renderer uses, each with its consumer:
//  R8Unorm: the reactive mask; R32F: linear depth for the upscalers; RG16F: motion vectors; RGBA8Unorm: textures, the HUD
//  target, the swap chain; RGBA16F: scene colour and the temporal history; D32F: depth (reversed-Z); D32S8: depth and the
//  stencil of the projected shadows (its depth is read as a texture through the depth view, the stencil never is);
//  BC1, BC4, BC7: textures at a smaller size (K3_PLAN 3.6).
//  R16Uint (Stratos): the VDP1 framebuffer of 16-bit words, drawn into and read by the VDP2 composition (D0002).
enum class Format : uint8_t
{
    Unknown,
    R8Unorm,
    R32F,
    RG16F,
    RGBA8Unorm,
    RGBA16F,
    D32F,
    D32S8,
    BC1,
    BC4,
    BC7,
    R16Uint,
    R32Uint, // Stratos: the bilinear colour layer of the VDP1 pass (D0005: RGB888 and a valid bit, vdp1m.hlsl)
};

struct FormatInfo
{
    uint8_t blockBytes; // bytes of a texel (a 4 x 4 block for BC)
    uint8_t blockW, blockH;
    bool depth, compressed;
};
constexpr FormatInfo formatInfo(Format f)
{
    switch (f)
    {
    case Format::R8Unorm: return {1, 1, 1, false, false};
    case Format::R16Uint: return {2, 1, 1, false, false};
    case Format::R32Uint: return {4, 1, 1, false, false};
    case Format::R32F:
    case Format::RG16F:
    case Format::RGBA8Unorm: return {4, 1, 1, false, false};
    case Format::RGBA16F: return {8, 1, 1, false, false};
    case Format::D32F: return {4, 1, 1, true, false};
    case Format::D32S8: return {8, 1, 1, true, false};
    case Format::BC1:
    case Format::BC4: return {8, 4, 4, false, true};
    case Format::BC7: return {16, 4, 4, false, true};
    default: return {0, 1, 1, false, false};
    }
}

// What a format must support (Device::supports).
enum FormatUse : uint32_t
{
    FormatSample = 1,       // 2D texture, sampled with mips
    FormatRenderTarget = 2,
    FormatTypedUavStore = 4,
    FormatBlend = 8,        // fixed-function blending on a render target of the format
};

struct BufferDesc
{
    uint64_t bytes = 0;
    Memory mem = Memory::Gpu;
    uint32_t usage = 0;  // Usage flags: UseShaderWrite makes a UAV buffer
    uint32_t stride = 0; // 0: raw (a byte-address buffer); else a structured buffer's element size
    uint32_t initial = 0; // the state a new Gpu buffer starts in (a Usage); 0: common (Upload and Readback buffers have theirs)
    const char *name = nullptr;
};

// The value a render target or depth-stencil is meant to be cleared with (TextureDesc::clear). Direct3D 12 wants it at creation and warns when a clear uses another
// (a clear to this value is also the fast one on some hardware): the owner of a target creates it with the value its pass clears it to.
struct ClearValue
{
    float colour[4] = {0, 0, 0, 0}; // a render target's
    float depth = 0.0f;             // a depth-stencil's clear depth
    uint8_t stencil = 0;
};

struct TextureDesc
{
    Format fmt = Format::RGBA8Unorm;
    uint32_t w = 1, h = 1, mips = 1; // a D32S8 texture has one mip (createTexture refuses more: its planes move together)
    uint32_t usage = 0;   // Usage flags: UseShaderWrite / UseRenderTarget / UseDepthStencil
    uint32_t initial = 0;  // the state a new resource starts in (a Usage); 0: common / undefined (the first use() transitions)
    ClearValue clear;      // what a render target or depth-stencil is cleared to (a pass that clears to another value works, with a debug-layer warning)
    const char *name = nullptr;
};

// A view of a texture: one mip (-1: all). A depth-stencil texture is viewed through its depth.
struct View
{
    int mip = -1;
};

struct Rect
{
    int32_t left, top, right, bottom;
};

struct Viewport
{
    float x, y, w, h, minZ = 0.0f, maxZ = 1.0f;
};

// Where a texture's subresource sits in a buffer for a copy: Direct3D 12's placed footprint (offset a multiple of 512, rows a
// multiple of 256 bytes); Metal and Vulkan need less. Made by Device::copyLayout.
struct SubresourceLayout
{
    uint64_t offset = 0;  // of the first row
    uint32_t rowPitch = 0; // bytes
    uint32_t rows = 0;     // texel rows (block rows for BC)
    uint64_t bytes = 0;    // offset .. the end of the last row
    uint32_t backendFormat = 0; // opaque: the format the backend's copy needs (Direct3D 12: the footprint's DXGI_FORMAT)
    uint32_t width = 0, height = 0; // the footprint's size in texels (Direct3D 12: rounded up to the block for BC formats); 0: the mip's
};

// What the device offers beyond what Device::create requires (Stratos: shader model 6.5, resource binding tier 2, ExecuteIndirect).
struct Caps
{
    // The highest shader model the device takes, as 0xMm (0x65 is 6.5), lowered by DeviceOptions::maxShaderModel.
    int shaderModel = 0;
    // Rasterizer-ordered views (Direct3D 12: ROVsSupported; under Proton, vkd3d-proton is assumed to report them with the Vulkan
    // fragment shader interlock, not checked: no vkd3d-proton source or docs were read, D0005): a pipeline whose shader declares one is refused without them. False whatever the adapter says with
    // DeviceOptions::noRasterizerOrderedViews (Stratos: the renderer's depth fallback, D0005).
    bool rasterizerOrderedViews = false;
    // A pixel shader may write the stencil reference of its own pixel (SV_StencilRef; Direct3D 12: PSSpecifiedStencilRefSupported): K10 draw steps. The NVIDIA adapter's driver refuses a pipeline whose shader writes it (D261).
    // What the adapter reports, unless DeviceOptions::shaderStencilRef says otherwise.
    bool shaderStencilRef = false;
    uint64_t timestampFrequency = 0; // ticks a second
};

struct MemoryInfo
{
    bool valid = false;
    uint64_t localUsage = 0, localBudget = 0, nonLocalUsage = 0, nonLocalBudget = 0;
};

// ---- objects ---------------------------------------------------------------------------------------------------------------

// Everything the device hands out is a shared object: the retire queue (Device::retire) keeps one alive until the GPU is
// past the fence value it was retired with, and the pool logic of Device::begin asks whether it is the last reference.
class Object : public std::enable_shared_from_this<Object> // code that holds a raw pointer can take a share (every object is made by make_shared)
{
public:
    enum class Kind : uint8_t
    {
        Buffer,
        Texture,
        Pipeline,
        DescriptorSet,
        Timestamps,
        Other,
    };
    virtual ~Object() = default;
    virtual Kind kind() const = 0;
    // True while an owner outside the retire queue still holds the underlying API object (a wrapper of a COM pointer the
    // renderer shares); the queue parks an object only when this is false and the queue holds the only shared_ptr.
    virtual bool shared() const { return false; }
};

class Buffer : public Object
{
public:
    Kind kind() const override { return Kind::Buffer; }
    const BufferDesc &desc() const { return desc_; }
    uint64_t bytes() const { return desc_.bytes; }
    // Upload / Readback: the persistent CPU pointer; null for Gpu memory. A Readback buffer is read after the GPU is done.
    uint8_t *mapped() const { return mapped_; }

protected:
    BufferDesc desc_;
    uint8_t *mapped_ = nullptr;
};

class Texture : public Object
{
public:
    Kind kind() const override { return Kind::Texture; }
    const TextureDesc &desc() const { return desc_; }
    uint32_t width() const { return desc_.w; }
    uint32_t height() const { return desc_.h; }
    virtual uint64_t allocatedBytes() const = 0;

protected:
    TextureDesc desc_;
};

// An array of descriptors in the device's shader-visible heap, written once and reached by shaders as
// ResourceDescriptorHeap[baseIndex() + entry]. The renderer keeps one set for its texture table and one per pass or
// resource group; no descriptor is copied at draw time.
class DescriptorSet : public Object
{
public:
    Kind kind() const override { return Kind::DescriptorSet; }
    uint32_t count() const { return count_; }
    // Entry `index` reads / writes `t`. Null: a 2D texture that reads zero (what a shader that samples a texture entry may
    // be given); a buffer entry is made by setBuffer, whose buffer may be null.
    virtual void set(uint32_t index, Texture *t, const View &v = {}, bool writable = false) = 0;
    // A buffer view (a structured buffer of `elements` of `stride` bytes, or stride 0: a raw byte-address buffer of
    // `elements` 32-bit words).
    virtual void setBuffer(uint32_t index, Buffer *b, uint32_t elements, uint32_t stride, bool writable = false) = 0;
    virtual uint32_t baseIndex() const = 0; // the heap index of entry 0

protected:
    uint32_t count_ = 0;
};

// Timestamps: a query heap and its readback.
class TimestampSet : public Object
{
public:
    Kind kind() const override { return Kind::Timestamps; }
    uint32_t count() const { return count_; }

protected:
    uint32_t count_ = 0;
};

// ---- shaders and pipelines --------------------------------------------------------------------------------------------------

enum class ShaderStage : uint8_t
{
    Vertex,
    Pixel,
    Compute,
};
// A shader to build: DXIL baked at build time by DXC (plan: no shader is compiled at run time). `name` labels it in
// messages; `bytecode` points at the compiled blob, which the caller keeps alive.
struct ShaderRef
{
    const char *name;
    ShaderStage stage;
    const void *bytecode;
    size_t bytes;
};

enum class VertexFormat : uint8_t
{
    Float1,
    Float2,
    Float3,
    Float4,
    Unorm8x4, // four bytes as a float4 in 0..1 (vertex colour)
};
struct VertexAttr
{
    const char *semantic; // the HLSL semantic
    uint8_t semanticIndex;
    VertexFormat format;
    uint8_t slot;    // the vertex buffer
    uint16_t offset; // in the vertex
    bool perInstance = false; // advances once per instance instead of once per vertex
};

enum class BlendFactor : uint8_t
{
    Zero,
    One,
    SrcColor,
    InvSrcColor,
    DestColor,
    InvDestColor,
    SrcAlpha,
    InvSrcAlpha,
    DestAlpha,
    InvDestAlpha,
    Constant,    // the command list's blend factor (`setBlendFactor`), on every channel
    InvConstant,
};
enum class BlendOp : uint8_t
{
    Add,
    Subtract,
    RevSubtract,
};
enum class Compare : uint8_t
{
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always,
};
enum class StencilOp : uint8_t
{
    Keep,
    Zero,
    Replace,
    IncrSat,
    DecrSat,
    Invert,
};
enum class CullMode : uint8_t
{
    None, // the course's strips alternate winding
    Back,
    Front,
};

constexpr uint32_t kMaxColorTargets = 4;

// One colour target. With enable false the factors are not read and the colour goes through under writeMask (bit 0 red .. bit 3 alpha).
struct BlendDesc
{
    bool enable = false;
    BlendFactor src = BlendFactor::One, dst = BlendFactor::Zero, srcAlpha = BlendFactor::One, dstAlpha = BlendFactor::Zero;
    BlendOp op = BlendOp::Add, opAlpha = BlendOp::Add;
    uint8_t writeMask = 0xF;
};
struct DepthStencilDesc
{
    bool depthTest = true, depthWrite = false;
    Compare depthFunc = Compare::Always; // reversed-Z: Greater or GreaterEqual
    bool stencil = false;
    uint8_t stencilReadMask = 0xFF, stencilWriteMask = 0;
    StencilOp stencilFail = StencilOp::Keep, stencilDepthFail = StencilOp::Keep, stencilPass = StencilOp::Keep; // front and back
    Compare stencilFunc = Compare::Always;
};
struct RasterDesc
{
    CullMode cull = CullMode::None;
    bool frontCounterClockwise = false; // the cars' meshes, culled, wind the other way from the course's strips
    bool depthClip = true;
    int32_t depthBias = 0;
    float slopeScaledDepthBias = 0.0f;
};

struct GraphicsDesc
{
    const Layout *layout = nullptr; // read while the pipeline is made
    ShaderRef vs, ps;
    const VertexAttr *attrs = nullptr;
    uint8_t attrCount = 0;
    // The colour targets: colorFormats[i] is target i, Unknown ends the list (none: a pass with a depth buffer alone; the
    // pixel shader's outputs are dropped).
    Format colorFormats[kMaxColorTargets] = {Format::RGBA8Unorm};
    BlendDesc blend[kMaxColorTargets];
    DepthStencilDesc depthStencil;
    RasterDesc raster;
    Format depthFormat = Format::D32F; // D32F, D32S8, or Unknown: no depth-stencil attachment
};

class Pipeline : public Object
{
public:
    Kind kind() const override { return Kind::Pipeline; }
    const Layout &layout() const { return layout_; }
    bool graphics() const { return layout_.graphics; }

protected:
    Layout layout_;
};

// ExecuteIndirect's command signature (Direct3D 12): per command, `words` root constants for the constants register, then a
// DrawIndexedInstanced.
class IndirectSignature : public Object
{
public:
    Kind kind() const override { return Kind::Other; }
};

// ---- recording ----------------------------------------------------------------------------------------------------------------

struct PassDesc
{
    enum Load : uint8_t
    {
        Keep,
        Clear,
    };
    struct Color
    {
        Texture *texture = nullptr; // null ends the list of colour targets
        Load load = Keep;
        float clear[4] = {0, 0, 0, 0};
    };
    Color colors[kMaxColorTargets];
    Texture *depth = nullptr;
    Load depthLoad = Keep;
    float clearDepth = 0.0f;
    uint8_t clearStencil = 0;
};

struct VertexBinding
{
    Buffer *buffer;
    uint64_t offset;
    uint32_t bytes;  // the size of the range the draws read
    uint32_t stride;
};

// One command list: begin() hands it out, submit() takes it back. It belongs to one thread at a time. No call allocates.
class CommandList
{
public:
    virtual ~CommandList() = default;

    // ---- resource use ----
    virtual void use(Buffer *b, uint32_t usage) = 0;
    virtual void use(Texture *t, uint32_t usage, int mip = -1) = 0;
    // The writes to `b` (null: every resource) of the commands before are visible to those after (a UAV barrier).
    virtual void storageBarrier(Buffer *b) = 0;

    // ---- binding ----
    // Makes `l` the layout of the commands that follow (the root signature; graphics or compute by Layout::graphics) and
    // sets the shader-visible heap. Binding state is tracked per kind, graphics and compute each with its own current layout
    // (as Direct3D 12 keeps them): binding a different layout of a kind starts that kind with nothing bound, the same layout
    // again keeps its bindings. setPipeline binds its pipeline's layout when it is not the current one; call bindLayout
    // first to bind registers before the first pipeline.
    virtual void bindLayout(const Layout &l) = 0;
    virtual void setPipeline(Pipeline *p) = 0;
    // Root constants of register `reg` (b#): `words` 32-bit values into the constants starting at word `firstWord`. This is
    // where a shader gets the base index of the descriptor sets it reads.
    virtual void setConstants(uint8_t reg, const void *data, uint32_t words, uint32_t firstWord = 0) = 0;
    // A root buffer: t# (or u#, `writable`) at buffer + offset. Not null when a shader reads it: a root buffer has no null descriptor.
    virtual void setBuffer(uint8_t reg, Buffer *b, uint64_t offset = 0, bool writable = false) = 0;

    // ---- passes and state ----
    // beginPass makes the colour textures and `p.depth` the render targets. The state set before an endPass() (pipeline,
    // constants, vertex and index buffers, viewport, scissor, stencil reference) stays in effect for the next beginPass().
    // Barriers declared by use() are flushed at beginPass.
    virtual void beginPass(const PassDesc &p) = 0;
    virtual void endPass() = 0;
    // Clear a target outside a pass. Prefer PassDesc Clear loads on hot paths.
    virtual void clearColor(Texture *t, const float rgba[4]) = 0;
    virtual void clearDepthStencil(Texture *t, float depth, uint8_t stencil) = 0;
    virtual void setViewport(const Viewport &v) = 0;
    virtual void setScissor(const Rect &r) = 0;
    virtual void setStencilRef(uint8_t ref) = 0;
    // The constant the blend factors `Constant` and `InvConstant` read, 0 to 1 on every channel. Undefined until set.
    virtual void setBlendFactor(float value) = 0;
    virtual void setVertexBuffers(uint32_t firstSlot, const VertexBinding *b, uint32_t n) = 0;
    virtual void setIndexBuffer(Buffer *b, uint64_t offset, uint32_t bytes) = 0; // 32-bit indices, triangle lists

    // ---- work ----
    // SV_InstanceID does not include firstInstance: a shader that needs it gets it as a root constant.
    virtual void drawIndexed(uint32_t indexCount, uint32_t firstIndex, int32_t baseVertex, uint32_t instanceCount = 1,
                             uint32_t firstInstance = 0) = 0;
    virtual void draw(uint32_t vertexCount, uint32_t firstVertex, uint32_t instanceCount = 1, uint32_t firstInstance = 0) = 0;
    virtual void dispatch(uint32_t x, uint32_t y, uint32_t z) = 0;
    // `maxCount` commands from `args` + offset; the constants register is undefined afterwards (the next setConstants sets it).
    virtual void executeIndirect(IndirectSignature *sig, uint32_t maxCount, Buffer *args, uint64_t offset) = 0;
    virtual void copyBuffer(Buffer *dst, uint64_t dstOffset, Buffer *src, uint64_t srcOffset, uint64_t bytes) = 0;
    // The `at` footprint of `src` (its width x height texels) to mip `mip` of `dst` at texel (dstX, dstY).
    virtual void copyBufferToTexture(Texture *dst, uint32_t mip, Buffer *src, const SubresourceLayout &at, uint32_t dstX = 0,
                                     uint32_t dstY = 0) = 0;
    // The `src` region (null: all of mip 0) to `dst` mip 0 at (dstX, dstY). Same size and format, or a full-size copy.
    virtual void copyTexture(Texture *dst, uint32_t dstX, uint32_t dstY, Texture *src, const Rect *srcBox = nullptr) = 0;
    // Mip `mip` of `src` into `dst` at `at`.
    virtual void copyTextureToBuffer(Buffer *dst, const SubresourceLayout &at, Texture *src, uint32_t mip = 0) = 0;

    // ---- timing ----
    virtual void timestamp(TimestampSet *s, uint32_t index) = 0;
    // The stamps [first, first + count) copied to the set's readback (read them with Device::readTimestamps once done).
    virtual void resolveTimestamps(TimestampSet *s, uint32_t first, uint32_t count) = 0;

    // ---- named scopes ----
    // A scope names the commands between beginScope and endScope on the GPU timeline, for all three tools at once: its GPU time is stamped and comes
    // back from Device::takeScopeTimes (the frame log's per-pass GPU columns), it is a marker PIX shows (when the build has WinPixEventRuntime), and
    // it is a GPU zone in Tracy (the profile build). Scopes nest, at most kMaxScopeDepth deep and kMaxScopesPerList in one list; more throws
    // rhi::Error. `name` must outlive the list's completion: pass a string literal. A scope is begun and ended in one list, inside a pass or outside.
    // Allocation: the first scope of a list takes a stamp set from the device's pool (made when the pool is empty) and submit queues the list's scope names,
    // so a frame's first uses allocate; in the steady state the pool and the queue are reused. The profile build's zone also allocates in Tracy's queue.
    virtual void beginScope(const char *name) = 0;
    virtual void endScope() = 0;
};

constexpr uint32_t kMaxScopeDepth = 8;
constexpr uint32_t kMaxScopesPerList = 36;   // 32 until K10 cinematic parts: the post passes' scope is one more of a view's scopes (render/frame/frame_recorder.cpp counts them)

// ---- the temporal upscaler (K9 AA0 seam; AA1 fills FSR, AA2 DLSS) -------------------------------------------------------------------------

// Stratos: the seam is kept for the enhanced renderer (D0004); neither vendor is built in yet, so Device::upscaler answers null with the reason.
enum class UpscalerKind : uint8_t
{
    Fsr,  // AMD FidelityFX Super Resolution 2.2.1, from source
    Dlss, // NVIDIA DLSS (DLAA at the output's size) through Streamline, loaded at run time
};

// What one frame's resolve reads and writes. The textures are the caller's, in the states the caller left them (`record` transitions what it needs and gives each its use
// back: inputs shader-readable, the output a render target); sizes are the render size for the inputs and the output's size for `output` (equal in native mode).
// Conventions: depth is reversed-Z (1 at near); motion is RG16F in texture units (a fraction of the render size, +x right, +y down) from the surface now to where it was last
// frame, and `motionScale` (pixels per unit, with the sign a vendor wants) turns it into what the vendor reads; the jitter is in pixels (+x right, +y down).
struct UpscaleInputs
{
    Texture *colour = nullptr;
    Texture *depth = nullptr;
    Texture *motion = nullptr;
    Texture *reactive = nullptr; // the reactive mask (R8, 1 where the surface blends); null: none
    Texture *output = nullptr;
    float jitterX = 0.0f, jitterY = 0.0f;
    bool reset = false; // no usable history: the first frame, a cut of the scene or the camera, a size change
    bool warmUp = false; // not a picture: a resolve of the view's own targets that only makes its context (and takes no picture's slot in the vendor's frame count)
    float motionScaleX = 1.0f, motionScaleY = 1.0f;
    float nearPlane = 0.0f, farPlane = 0.0f, verticalFov = 0.0f; // radians
    float deltaSeconds = 0.0f;
    float exposure = 1.0f; // 1 when the scene has none
};

// Lifetime: the passes and recorders that name views in an upscaler must be gone before the device is (the device's destructor checks, in a debug build, that no view is left); `release` is
// callable from any thread (a recorder may be destroyed on a worker): it only queues the key, and the submit thread acts on the queue in `prepare`, `record` and `settleReleases` (the device calls that last one when it goes, before the check).
// A vendor's temporal resolve: one per device and kind (`Device::upscaler`), shared by every recorder and picture; each picture is a view the caller names with a key of its own (unique over
// the device's life: a recorder's part never reuses the key of another). The upscaler keeps a vendor context only for the views that drew lately (a view idle for a while is released and
// made again at its next record, as a reset), so the cost is that of the pictures drawn now, not of every recorder that exists.
// The vendor library draws with its own state: **an implementation must transition its inputs and output to the uses the library needs and back, and after a vendor call
// invalidate the command list's cached descriptor heap, root signature and pipeline** (the next bind on `cl` sets them again), as the list does not know what the library set.
class TemporalUpscaler
{
public:
    virtual ~TemporalUpscaler() = default;
    // Registers view `viewKey` for a `w` x `h` output (native mode: the render size too) and checks that the upscaler can serve it; makes no context (that is the first record's, so
    // a recorder that never draws holds none). False with `why`: the caller uses its own resolve. Preparing a view again for another size retires its context (no wait for the GPU).
    virtual bool prepare(uint32_t w, uint32_t h, uint32_t viewKey, std::string &why) = 0;
    // View `viewKey` is gone: what it held is retired (through the device's retire queue). Does nothing for a view that was never prepared.
    virtual void release(uint32_t viewKey) = 0;
    // Appends the resolve of `in` for view `viewKey`, at the size it was prepared for, to `cl` (open, the caller's), making the vendor context first when the view has none (a new
    // context has no history: that frame is a reset). Throws rhi::Error when the context cannot be made or the dispatch fails (the caller says so and falls back) or the device is lost.
    virtual void record(CommandList &cl, uint32_t viewKey, const UpscaleInputs &in) = 0;
    // Whether view `viewKey` holds a vendor context now (a record would not have to make one). False for a view never prepared.
    virtual bool hasContext(uint32_t) const { return false; }
    // How long a view may go without recording before its context is given back (seconds; the default is one: a parked recorder frees its context within a second, a picture drawn at 30 Hz
    // is never churned). A policy knob; the tests shorten it.
    virtual void setIdleSeconds(double seconds) = 0;
    // The views registered, and those holding a vendor context now (tests and the device's debug check).
    virtual std::size_t viewCount() const = 0;
    virtual std::size_t viewsWithContext() const = 0;
    // Acts on the releases that were only queued (`release` queues the key and the view is erased by the next call on the submit thread; the last release of a destroyed recorder has no later call to act on it).
    // The device calls it when it goes, before it checks that no view is left; a call on the submit thread only.
    virtual void settleReleases() {}
};

// ---- the device --------------------------------------------------------------------------------------------------------------------

// What `Caps::shaderStencilRef` says: the adapter's report (Auto), no whatever it reports (Off: a developer's A/B of the stencil-from-shader steps), or yes whatever it reports (On: a developer's test of
// the renderer's fallback when the driver refuses the pipeline).
enum class ShaderStencilRef : uint8_t
{
    Auto,
    Off,
    On,
};

struct DeviceOptions
{
    ShaderStencilRef shaderStencilRef = ShaderStencilRef::Auto;
    bool debug = false;       // the API's debug layer, whose errors the device throws (kDebugLayerError) at the next submit or wait; the layer is
                              // an optional system feature: Device::debugLayerActive says whether it came on
    bool debugCollect = false;  // with `debug`: the layer's errors are kept for takeDebugMessages like its warnings and not thrown (a tool that lists everything the layer says in one run; no test or shipped run sets it)
    bool gpuCrashReport = false; // the auto breadcrumbs (the last operation of each command list) are recorded for the report of a lost device: costs 8 to 10% of the GPU frame time (measured, docs/status/k10/real-machine.md), so it is for the hunt of a crash. The page-fault data is always on
    bool gpuValidation = false; // with `debug`: the debug layer's validation on the GPU timeline too (ID3D12Debug1::SetEnableGPUBasedValidation): slow, for the hunt of an invalid call the CPU-side layer cannot see
    std::string adapter;      // a position in Device::adapters() or a part of an adapter's name (case-insensitive); empty: the default one;
                              // "warp" (Stratos): Microsoft's software rasterizer, the same output on every machine (D0002's tests)
    uint32_t anisotropy = 1;  // what the anisotropic samplers use (1 to 16)
    double parkedMs = 0.5;    // the retire queue's release budget per 1/60 s (parkedMs); 0: parked objects are kept
    std::string vendorFilesDirectory; // the folder (UTF-8) with a vendor's run-time files (NVIDIA's Streamline and DLSS DLLs), where the host settled them for DLAA; empty: DLSS is not available and no DLL of it is ever loaded
    // Stratos: a device that reports less than it has, for the check of what a weaker adapter gets (the forced caps check).
    int maxShaderModel = 0;              // 0xMm: the device check and Caps::shaderModel take the lower of this and the report; 0: the report
    bool noRasterizerOrderedViews = false; // Caps::rasterizerOrderedViews false whatever the adapter reports
};

// One message of the API's debug layer (Device::takeDebugMessages). An error is also thrown (error.h, kDebugLayerError) by the submit or wait that found it.
struct DebugMessage
{
    bool error = false; // else a warning
    int id = 0;         // the layer's message id (D3D12_MESSAGE_ID); 0: none
    std::string text;
    // A clear whose value differs from the target's `TextureDesc::clear` (820 colour, 821 depth-stencil): a pass and its target disagree.
    bool clearValueMismatch() const { return id == 820 || id == 821; }
};

// The GPU time of one scope of a list the GPU has finished (Device::takeScopeTimes). `list` is the fence value submit() returned for the list, so the
// caller that knows which frame a submit belonged to knows which frame a time belongs to.
//
// `beginNs` and `endNs` place the scope on the GPU's own clock (nanoseconds from an origin of the device's choosing, the same for every list of the device: a scope of a later list is later), so that a picture
// recorded in several lists has one span, the first list's first stamp to the last list's last (`ns` is `endNs - beginNs`). `endHostNs` is `endNs` on the host's steady clock (`std::chrono::steady_clock`, which is the
// performance counter the clock calibration reads on Windows, nanoseconds from its epoch), from one calibration of the queue's clock made when the time was taken (`ID3D12CommandQueue::GetClockCalibration`):
// 0 when the device cannot calibrate (then no figure is made of it: an unknown is never filled in), and approximate to the drift of the two clocks between the stamp and the calibration, a few microseconds at most.
struct ScopeTime
{
    const char *name = nullptr; // as given to beginScope
    uint64_t list = 0;
    uint64_t ns = 0;
    uint64_t beginNs = 0, endNs = 0;
    uint64_t endHostNs = 0;
};

// What the retire queue did (Device::retireStats): objects waiting, parked, released, and where.
struct RetireStats
{
    uint64_t waiting = 0, parked = 0;
    uint64_t parkedReleased = 0, parkedInWaits = 0, parkedFallbacks = 0;
};

class Device
{
public:
    virtual ~Device() = default;
    // Throws rhi::Error when the adapter cannot do what the renderer needs (shader model 6.5, resource binding tier 2).
    static std::unique_ptr<Device> create(Backend b, const DeviceOptions &o);
    // The names of the hardware adapters of the first backend, in enumeration order; a position in the list or a part of a name is a
    // DeviceOptions::adapter.
    static std::vector<std::string> adapters();

    virtual Backend backend() const = 0;
    virtual const Caps &caps() const = 0;
    virtual std::string adapterName() const = 0;
    virtual MemoryInfo memoryInfo() = 0; // QueryVideoMemoryInfo / recommendedMaxWorkingSetSize
    virtual bool supports(Format f, uint32_t formatUse) const = 0;

    // ---- resources ----
    // `init`: `initBytes` copied in (Upload memory; the buffer stays mapped).
    virtual std::shared_ptr<Buffer> createBuffer(const BufferDesc &d, const void *init = nullptr, uint64_t initBytes = 0) = 0;
    virtual std::shared_ptr<Texture> createTexture(const TextureDesc &d) = 0;
    // The memory a committed texture of this description takes (Direct3D 12: GetResourceAllocationInfo at the default, 64 KiB,
    // alignment): the same number Texture::allocatedBytes gives once it is made, for budgets that decide before creating.
    virtual uint64_t textureBytes(const TextureDesc &d) const = 0;
    virtual std::shared_ptr<DescriptorSet> createDescriptorSet(uint32_t count, const char *name = nullptr) = 0;
    virtual std::shared_ptr<TimestampSet> createTimestamps(uint32_t count) = 0;
    // The device's temporal upscaler of `kind`, made at the first call and kept for the device's life (every recorder shares it). Null, with the reason in `why`, where it is not built, not
    // supported on the adapter, or its files are missing: the caller keeps its own resolve; the failure is kept too (the same answer each call, nothing is tried twice). May be slow (the
    // vendor loads its plugins). Submit thread.
    virtual TemporalUpscaler *upscaler(UpscalerKind kind, std::string &why) = 0;
    // The stamps [first, first + count) of a set the GPU is done with (resolveTimestamps); ticks of Caps::timestampFrequency.
    virtual void readTimestamps(TimestampSet &s, uint32_t first, uint32_t count, uint64_t *out) = 0;
    // The layout of mip data of a `w` x `h` texture of `f` in a buffer: offset = `baseOffset` rounded up to the placement
    // alignment.
    virtual SubresourceLayout copyLayout(Format f, uint32_t w, uint32_t h, uint64_t baseOffset) const = 0;
    // The layouts of the `levels` mips of a `w` x `h` chain placed one after the other from `baseOffset` (each at the placement
    // alignment), as one GetCopyableFootprints call lays them out; the end of the last is out[levels - 1].offset + .bytes.
    virtual void copyLayoutChain(Format f, uint32_t w, uint32_t h, uint32_t levels, uint64_t baseOffset,
                                 SubresourceLayout *out) const = 0;

    // ---- pipelines (thread-safe) ----
    // A shader without bytecode, a state the driver refuses, or an unsupported description throws rhi::Error naming what
    // failed; a pipeline is never null.
    virtual std::shared_ptr<Pipeline> computePipeline(const Layout &l, const ShaderRef &cs) = 0;
    virtual std::shared_ptr<Pipeline> graphicsPipeline(const GraphicsDesc &d) = 0;
    virtual std::shared_ptr<IndirectSignature> indirectSignature(const Layout &l, uint8_t constantsReg, uint32_t words) = 0;

    // ---- work ----
    // A command list on a pooled allocator (one whose last submission the GPU is past, else a new one). Also releases what
    // the retire queue holds and the GPU is past (large batches only as parked last references, parked
    // objects a few at a time under the parkedMs budget).
    virtual CommandList *begin() = 0;
    // Closes `cl` and executes it; returns the fence value the GPU reaches after it. `cl` is invalid afterwards. With the debug layer on this
    // throws kDebugLayerError when the layer reported an error: the list was submitted all the same and its fence value is not returned, so
    // flush() before reusing what it used.
    virtual uint64_t submit(CommandList *cl) = 0;
    // A fence value the GPU reaches after everything submitted so far (a signal on the queue).
    virtual uint64_t mark() = 0;
    virtual uint64_t completed() = 0;
    // Waits (blocking) until the GPU reaches `value`; releases parked objects while it would only wait. Returns the ms spent.
    virtual double wait(uint64_t value) = 0;
    // Appends the times of the scopes of every list the GPU has finished since the last call, oldest list first, in the order the scopes began; never waits.
    // After a device loss the times are not reliable (the call may throw rhi::Error); a list the debug layer rejected may give 0. Submit thread only.
    virtual void takeScopeTimes(std::vector<ScopeTime> &out) = 0;
    void flush() { wait(mark()); } // everything submitted so far done
    // The two a destructor uses (a destructor must not throw, and a lost device makes every wait throw): the GPU is waited for, and a failure of the wait or of the layer, which leaves nothing to wait for, is dropped.
    void flushForTeardown() noexcept
    {
        try
        {
            flush();
        }
        catch (const Error &)
        {
        }
    }
    // `mark()` for a destructor (never throws): on a lost device nothing the GPU does can still read what is retired, so fence 0; any other failure of the signal proves nothing, so the object is kept to the end (the
    // maximum fence: the retire queue frees it when the device goes, after its flush).
    uint64_t markForTeardown() noexcept
    {
        try
        {
            return mark();
        }
        catch (const Error &e)
        {
            return e.deviceLost || removedReason() != 0 ? 0 : UINT64_MAX;
        }
    }
    // `retire(o)` for a destructor, at `markForTeardown()`. `retire(o, fence)` itself does not throw.
    void retireForTeardown(std::shared_ptr<Object> o) noexcept { retire(std::move(o), markForTeardown()); }
    // Keeps `o` alive until the GPU reaches `afterFence` (default: everything submitted so far). Thread-safe.
    virtual void retire(std::shared_ptr<Object> o, uint64_t afterFence) = 0;
    void retire(std::shared_ptr<Object> o) { retire(std::move(o), mark()); }
    virtual RetireStats retireStats() = 0;

    // ---- the debug layer ----
    // Whether the layer is on: DeviceOptions::debug asked for it and the system has it (Direct3D 12: Graphics Tools). A test that needs the layer
    // skips when this is false; without it a validation error shows only as a wrong picture or a lost device.
    virtual bool debugLayerActive() const = 0;
    // The layer's messages kept since the last call, warnings and errors, oldest first (the errors an earlier submit or wait threw are not here
    // again; one stored since the last submit or wait is, and is not thrown: count DebugMessage::error). Empty when the layer is off. A test or a
    // tool prints the warnings; they do not fail anything. Submit thread only.
    virtual std::vector<DebugMessage> takeDebugMessages() = 0;

    // ---- device loss ----
    // The device-removed reason (0: none; Direct3D 12: the HRESULT of GetDeviceRemovedReason). rhi::Error::deviceLost tells a
    // failure on a lost device from any other.
    virtual long removedReason() = 0;
    // Developer test: removes the device for real. Returns whether the API can.
    virtual bool removeDevice() = 0;
};

} // namespace kamata::rhi
