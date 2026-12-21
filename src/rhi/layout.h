// Imported from Fukami (rrv-recomp) src/gsx/gpu/layout.h at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (2 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/layout.h -- how a shader family sees its resources: the root of a shader, not its textures.
//
// Every texture, structured buffer and acceleration structure is reached by an index into the one shader-visible descriptor
// heap, so a layout names only what is bound by register: root constants (b#: the indices and per-draw words), and root buffers
// (a t# or u# by GPU address). Samplers are the fixed set below, the same in every layout.
// Stratos (Shader Model 6.5, owner 2026-12-03): the heap is not reached by `ResourceDescriptorHeap[i]` (6.6) but through the
// heap tables every layout has, like the samplers: one unbounded SRV table per entry of kHeapSpaces, each covering the whole
// heap from index 0, so `name[i]` of an array in that space (rhi/shaders/rhi_heap.hlsli) is heap entry i, the same index as
// before. They come after the layout's own parameters and cost one root DWORD each.
//
// A Layout is plain constexpr data with no API in it, so every backend reads the same thing. Portable C++17.
#pragma once

#include <cstdint>
#include <initializer_list>

namespace kamata::rhi {

// The shader stages a binding is visible to. Direct3D 12 has no vertex-and-pixel visibility: anything but exactly
// Vertex or exactly Pixel is D3D12_SHADER_VISIBILITY_ALL (a compute layout is All).
enum Stage : uint8_t
{
    StageVertex = 1,
    StagePixel = 2,
    StageCompute = 4,
    StageAll = 7,
};

// A root parameter: the unit of binding. Constants are b#, Buffer is a root SRV (t#: a (RW)ByteAddressBuffer or
// StructuredBuffer by GPU address), RwBuffer a root UAV (u#).
enum class ParamKind : uint8_t
{
    Constants,
    Buffer,
    RwBuffer,
};

struct Param
{
    ParamKind kind;
    uint8_t reg;   // Constants: the b# register; Buffer / RwBuffer: the t# / u# register
    uint8_t words; // Constants: 32-bit values
    uint8_t stages;
    constexpr bool operator==(const Param &) const = default;
};

// The static samplers every layout has, at the registers of the enumerators (rhi/shaders/rhi_samplers.hlsli names them for
// HLSL). Border transparent black, LOD range [0, +inf), no bias, never a comparison. Aniso* use DeviceOptions::anisotropy.
enum StaticSampler : uint8_t
{
    SamplerPointClamp,
    SamplerPointWrap,
    SamplerLinearClamp,
    SamplerLinearWrap,
    SamplerAnisoClamp,
    SamplerAnisoWrap,
    kStaticSamplerCount,
};

// The register spaces of the heap tables (rhi/shaders/rhi_heap.hlsli declares one array per space, of one resource type;
// register t0 of each). A table per type: an SRV array has one element type.
constexpr uint8_t kHeapSpaces[] = {1, 2};
constexpr uint8_t kHeapTableCount = uint8_t(sizeof kHeapSpaces);

constexpr uint8_t kMaxParams = 16; // root parameters

// A value: the device and the pipelines copy what they need and the same bindings are one root signature, wherever the Layout was
// made. Build one with makeLayout.
struct Layout
{
    const char *name = ""; // the family ("course", "post", ...), a label for messages, not part of the bindings; copies keep the pointer, so it
                           // must be a string literal or another string that outlives the device
    Param params[kMaxParams] = {};
    uint8_t paramCount = 0;
    bool graphics = false; // a graphics layout (input assembler enabled); else compute
};

// More than kMaxParams parameters is cut off by valid(), which refuses a Layout whose paramCount is above it.
constexpr Layout makeLayout(const char *name, bool graphics, std::initializer_list<Param> params)
{
    Layout l;
    l.name = name;
    l.graphics = graphics;
    for (const Param &p : params)
        if (l.paramCount < kMaxParams)
            l.params[l.paramCount++] = p;
        else
            l.paramCount = uint8_t(kMaxParams + 1); // too many: valid() says so
    return l;
}

// Whether two layouts bind the same registers the same way (the name is a label and does not count).
constexpr bool sameBindings(const Layout &a, const Layout &b)
{
    if (a.graphics != b.graphics || a.paramCount != b.paramCount)
        return false;
    for (uint8_t i = 0; i < a.paramCount && i < kMaxParams; ++i)
        if (!(a.params[i] == b.params[i]))
            return false;
    return true;
}

// ---- constexpr builders -------------------------------------------------------------------------------

constexpr Param constantsParam(uint8_t reg, uint8_t words, uint8_t stages = StageAll)
{
    return Param{ParamKind::Constants, reg, words, stages};
}
constexpr Param bufferParam(uint8_t reg, uint8_t stages = StageAll) // root SRV
{
    return Param{ParamKind::Buffer, reg, 0, stages};
}
constexpr Param rwBufferParam(uint8_t reg, uint8_t stages = StageAll) // root UAV
{
    return Param{ParamKind::RwBuffer, reg, 0, stages};
}

// ---- validity ------------------------------------------------------------------------------------------------------------------

constexpr uint8_t kMaxRegister = 32;     // registers below this in each class
constexpr uint32_t kMaxRootDwords = 64;  // a root signature costs 64 DWORDs; root descriptors 2, constants their size

// A well-formed layout: within the limits above and no register of one class (b, t, u) used twice. The device checks it
// when it first builds the layout's root signature.
constexpr bool valid(const Layout &l)
{
    if (l.paramCount > kMaxParams)
        return false;
    uint32_t seen[3] = {0, 0, 0};
    uint32_t dwords = kHeapTableCount; // the heap tables: one DWORD each
    bool ok = true;
    for (uint8_t p = 0; p < l.paramCount; ++p)
    {
        const Param &q = l.params[p];
        const int cls = q.kind == ParamKind::Constants ? 0 : q.kind == ParamKind::Buffer ? 1 : 2;
        dwords += q.kind == ParamKind::Constants ? q.words : 2;
        if (q.reg >= kMaxRegister)
            ok = false;
        else if (seen[cls] & (1u << q.reg))
            ok = false;
        else
            seen[cls] |= 1u << q.reg;
    }
    return ok && dwords <= kMaxRootDwords;
}

} // namespace kamata::rhi
