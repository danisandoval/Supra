// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_layout.cpp at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (2 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/d3d12/d3d12_layout.cpp -- a Layout serialized as a Direct3D 12 root signature (the cache that builds each one once is
// d3d12_root_sig.cpp).
#include "rhi/d3d12/d3d12_layout.h"

#include <vector>

namespace kamata::rhi::d3d12 {
namespace {

D3D12_SHADER_VISIBILITY visibilityOf(uint8_t stages)
{
    return stages == StageVertex ? D3D12_SHADER_VISIBILITY_VERTEX
           : stages == StagePixel ? D3D12_SHADER_VISIBILITY_PIXEL
                                  : D3D12_SHADER_VISIBILITY_ALL;
}

// The static samplers every layout has, in the order of the StaticSampler enumerators (rhi/layout.h).
void fillStaticSamplers(D3D12_STATIC_SAMPLER_DESC (&out)[kStaticSamplerCount], uint32_t anisotropy)
{
    struct Kind
    {
        D3D12_FILTER filter;
        D3D12_TEXTURE_ADDRESS_MODE address;
    };
    const Kind kinds[kStaticSamplerCount] = {
        {D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_CLAMP},
        {D3D12_FILTER_MIN_MAG_MIP_POINT, D3D12_TEXTURE_ADDRESS_MODE_WRAP},
        {D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_CLAMP},
        {D3D12_FILTER_MIN_MAG_MIP_LINEAR, D3D12_TEXTURE_ADDRESS_MODE_WRAP},
        {D3D12_FILTER_ANISOTROPIC, D3D12_TEXTURE_ADDRESS_MODE_CLAMP},
        {D3D12_FILTER_ANISOTROPIC, D3D12_TEXTURE_ADDRESS_MODE_WRAP},
    };
    for (uint32_t k = 0; k < kStaticSamplerCount; ++k)
    {
        D3D12_STATIC_SAMPLER_DESC &sd = out[k];
        sd = D3D12_STATIC_SAMPLER_DESC{};
        sd.Filter = kinds[k].filter;
        sd.AddressU = sd.AddressV = sd.AddressW = kinds[k].address;
        sd.MaxAnisotropy = anisotropy; // 1 to 16 is required of every device; used by the anisotropic filters only
        sd.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        sd.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
        sd.MinLOD = 0.0f;
        sd.MaxLOD = D3D12_FLOAT32_MAX;
        sd.ShaderRegister = k;
        sd.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
}

} // namespace

ComPtr<ID3DBlob> serializeLayout(const Layout &l, uint32_t anisotropy)
{
    std::vector<D3D12_ROOT_PARAMETER> params(l.paramCount + kHeapTableCount);
    for (uint8_t p = 0; p < l.paramCount; ++p)
    {
        const Param &q = l.params[p];
        D3D12_ROOT_PARAMETER &rp = params[p];
        rp = D3D12_ROOT_PARAMETER{};
        rp.ShaderVisibility = visibilityOf(q.stages);
        switch (q.kind)
        {
        case ParamKind::Constants:
            rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
            rp.Constants.ShaderRegister = q.reg;
            rp.Constants.Num32BitValues = q.words;
            break;
        case ParamKind::Buffer:
            rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
            rp.Descriptor.ShaderRegister = q.reg;
            break;
        case ParamKind::RwBuffer:
            rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
            rp.Descriptor.ShaderRegister = q.reg;
            break;
        }
    }
    // Every shader reaches its textures and buffers by index into the shader-visible heap (rhi/layout.h): Stratos keeps
    // to Shader Model 6.5, so through the heap tables, one unbounded SRV range per space from heap index 0 (set to the
    // heap's start by the command list whenever the root signature is bound). Unbounded SRV ranges need resource
    // binding tier 2 (d3d12_caps.cpp). Root signature 1.0: the descriptors are volatile, as heap indexing treats them.
    D3D12_DESCRIPTOR_RANGE ranges[kHeapTableCount];
    for (uint8_t t = 0; t < kHeapTableCount; ++t)
    {
        ranges[t] = D3D12_DESCRIPTOR_RANGE{};
        ranges[t].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        ranges[t].NumDescriptors = UINT(-1); // unbounded
        ranges[t].BaseShaderRegister = 0;
        ranges[t].RegisterSpace = kHeapSpaces[t];
        ranges[t].OffsetInDescriptorsFromTableStart = 0;
        D3D12_ROOT_PARAMETER &rp = params[l.paramCount + t];
        rp = D3D12_ROOT_PARAMETER{};
        rp.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        rp.DescriptorTable.NumDescriptorRanges = 1;
        rp.DescriptorTable.pDescriptorRanges = &ranges[t];
        rp.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }
    D3D12_STATIC_SAMPLER_DESC samplers[kStaticSamplerCount];
    fillStaticSamplers(samplers, anisotropy);
    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = UINT(params.size());
    rsd.pParameters = params.data();
    rsd.NumStaticSamplers = kStaticSamplerCount;
    rsd.pStaticSamplers = samplers;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;
    if (l.graphics)
        rsd.Flags |= D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
    ComPtr<ID3DBlob> blob, errors;
    GPU_CHECK(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &blob, &errors));
    return blob;
}

} // namespace kamata::rhi::d3d12
