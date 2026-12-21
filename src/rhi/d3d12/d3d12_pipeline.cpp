// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_pipeline.cpp at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (7 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/d3d12/d3d12_pipeline.cpp -- compute and graphics pipeline states from baked DXIL, and the ExecuteIndirect command
// signature.
#include "rhi/d3d12/d3d12_impl.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace kamata::rhi::d3d12 {
namespace {

DXGI_FORMAT vertexFormat(VertexFormat f)
{
    switch (f)
    {
    case VertexFormat::Float1: return DXGI_FORMAT_R32_FLOAT;
    case VertexFormat::Float2: return DXGI_FORMAT_R32G32_FLOAT;
    case VertexFormat::Float3: return DXGI_FORMAT_R32G32B32_FLOAT;
    case VertexFormat::Float4: return DXGI_FORMAT_R32G32B32A32_FLOAT;
    case VertexFormat::Unorm8x4: return DXGI_FORMAT_R8G8B8A8_UNORM;
    default: return DXGI_FORMAT_UNKNOWN;
    }
}

D3D12_BLEND blendOf(BlendFactor f)
{
    switch (f)
    {
    case BlendFactor::One: return D3D12_BLEND_ONE;
    case BlendFactor::SrcColor: return D3D12_BLEND_SRC_COLOR;
    case BlendFactor::InvSrcColor: return D3D12_BLEND_INV_SRC_COLOR;
    case BlendFactor::DestColor: return D3D12_BLEND_DEST_COLOR;
    case BlendFactor::InvDestColor: return D3D12_BLEND_INV_DEST_COLOR;
    case BlendFactor::SrcAlpha: return D3D12_BLEND_SRC_ALPHA;
    case BlendFactor::InvSrcAlpha: return D3D12_BLEND_INV_SRC_ALPHA;
    case BlendFactor::DestAlpha: return D3D12_BLEND_DEST_ALPHA;
    case BlendFactor::InvDestAlpha: return D3D12_BLEND_INV_DEST_ALPHA;
    case BlendFactor::Constant: return D3D12_BLEND_BLEND_FACTOR;
    case BlendFactor::InvConstant: return D3D12_BLEND_INV_BLEND_FACTOR;
    default: return D3D12_BLEND_ZERO;
    }
}

D3D12_CULL_MODE cullOf(CullMode c)
{
    return c == CullMode::Back ? D3D12_CULL_MODE_BACK : c == CullMode::Front ? D3D12_CULL_MODE_FRONT : D3D12_CULL_MODE_NONE;
}

D3D12_BLEND_OP blendOpOf(BlendOp o)
{
    return o == BlendOp::Subtract ? D3D12_BLEND_OP_SUBTRACT : o == BlendOp::RevSubtract ? D3D12_BLEND_OP_REV_SUBTRACT : D3D12_BLEND_OP_ADD;
}

D3D12_COMPARISON_FUNC compareOf(Compare c)
{
    switch (c)
    {
    case Compare::Never: return D3D12_COMPARISON_FUNC_NEVER;
    case Compare::Less: return D3D12_COMPARISON_FUNC_LESS;
    case Compare::Equal: return D3D12_COMPARISON_FUNC_EQUAL;
    case Compare::LessEqual: return D3D12_COMPARISON_FUNC_LESS_EQUAL;
    case Compare::Greater: return D3D12_COMPARISON_FUNC_GREATER;
    case Compare::NotEqual: return D3D12_COMPARISON_FUNC_NOT_EQUAL;
    case Compare::GreaterEqual: return D3D12_COMPARISON_FUNC_GREATER_EQUAL;
    default: return D3D12_COMPARISON_FUNC_ALWAYS;
    }
}

D3D12_STENCIL_OP stencilOpOf(StencilOp o)
{
    switch (o)
    {
    case StencilOp::Zero: return D3D12_STENCIL_OP_ZERO;
    case StencilOp::Replace: return D3D12_STENCIL_OP_REPLACE;
    case StencilOp::IncrSat: return D3D12_STENCIL_OP_INCR_SAT;
    case StencilOp::DecrSat: return D3D12_STENCIL_OP_DECR_SAT;
    case StencilOp::Invert: return D3D12_STENCIL_OP_INVERT;
    default: return D3D12_STENCIL_OP_KEEP;
    }
}

// A shader without bytecode is a caller error, named in the message.
void requireShader(const ShaderRef &s, const char *call)
{
    if (s.bytecode && s.bytes)
        return;
    char message[160];
    std::snprintf(message, sizeof message, "%s: shader '%s' has no bytecode", call, s.name ? s.name : "?");
    fail(kLimitExceeded, message, __FILE__, __LINE__);
}

} // namespace

std::shared_ptr<Pipeline> DeviceImpl::computePipeline(const Layout &l, const ShaderRef &cs)
{
    requireShader(cs, "computePipeline");
    RootSig *rs = rootSigs_.get(l);
    D3D12_COMPUTE_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = rs->sig.Get();
    pd.CS = {cs.bytecode, cs.bytes};
    ComPtr<ID3D12PipelineState> pso;
    GPU_CHECK(dev()->CreateComputePipelineState(&pd, IID_PPV_ARGS(&pso)));
    return std::make_shared<PipelineImpl>(l, rs, std::move(pso));
}

std::shared_ptr<Pipeline> DeviceImpl::graphicsPipeline(const GraphicsDesc &d)
{
    if (!d.layout)
        fail(kLimitExceeded, "graphicsPipeline: the description has no layout", __FILE__, __LINE__);
    requireShader(d.vs, "graphicsPipeline vs");
    requireShader(d.ps, "graphicsPipeline ps");
    if (d.depthFormat != Format::Unknown && !formatInfo(d.depthFormat).depth)
        fail(kLimitExceeded, "graphicsPipeline: the depth format is not a depth format", __FILE__, __LINE__);
    RootSig *rs = rootSigs_.get(*d.layout);
    std::vector<D3D12_INPUT_ELEMENT_DESC> layout(d.attrCount);
    for (uint8_t i = 0; i < d.attrCount; ++i)
        layout[i] = {d.attrs[i].semantic, d.attrs[i].semanticIndex, vertexFormat(d.attrs[i].format), d.attrs[i].slot,
                     d.attrs[i].offset,
                     d.attrs[i].perInstance ? D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA : D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA,
                     d.attrs[i].perInstance ? 1u : 0u};
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
    pd.pRootSignature = rs->sig.Get();
    pd.VS = {d.vs.bytecode, d.vs.bytes};
    pd.PS = {d.ps.bytecode, d.ps.bytes};
    pd.BlendState.IndependentBlendEnable = TRUE; // a blend state per colour target
    UINT colorCount = 0;
    while (colorCount < kMaxColorTargets && d.colorFormats[colorCount] != Format::Unknown)
    {
        const BlendDesc &blend = d.blend[colorCount];
        D3D12_RENDER_TARGET_BLEND_DESC &b = pd.BlendState.RenderTarget[colorCount];
        b.RenderTargetWriteMask = blend.writeMask; // D3D12_COLOR_WRITE_ENABLE_RED = 1 ... ALPHA = 8
        if (blend.enable)
        {
            b.BlendEnable = TRUE;
            b.BlendOp = blendOpOf(blend.op);
            b.SrcBlend = blendOf(blend.src);
            b.DestBlend = blendOf(blend.dst);
            b.SrcBlendAlpha = blendOf(blend.srcAlpha);
            b.DestBlendAlpha = blendOf(blend.dstAlpha);
            b.BlendOpAlpha = blendOpOf(blend.opAlpha);
        }
        pd.RTVFormats[colorCount] = resourceFormat(d.colorFormats[colorCount]);
        ++colorCount;
    }
    pd.NumRenderTargets = colorCount; // none: a pass with a depth buffer alone
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = cullOf(d.raster.cull);
    pd.RasterizerState.FrontCounterClockwise = d.raster.frontCounterClockwise;
    pd.RasterizerState.DepthClipEnable = d.raster.depthClip;
    pd.RasterizerState.DepthBias = d.raster.depthBias;
    pd.RasterizerState.SlopeScaledDepthBias = d.raster.slopeScaledDepthBias;
    const DepthStencilDesc &ds = d.depthStencil;
    pd.DepthStencilState.DepthEnable = ds.depthTest && d.depthFormat != Format::Unknown; // no depth buffer: nothing to test
    pd.DepthStencilState.DepthWriteMask = ds.depthWrite ? D3D12_DEPTH_WRITE_MASK_ALL : D3D12_DEPTH_WRITE_MASK_ZERO;
    pd.DepthStencilState.DepthFunc = compareOf(ds.depthFunc);
    pd.DepthStencilState.StencilEnable = ds.stencil;
    pd.DepthStencilState.StencilReadMask = ds.stencilReadMask;
    pd.DepthStencilState.StencilWriteMask = ds.stencilWriteMask;
    const D3D12_DEPTH_STENCILOP_DESC sop{stencilOpOf(ds.stencilFail), stencilOpOf(ds.stencilDepthFail),
                                         stencilOpOf(ds.stencilPass), compareOf(ds.stencilFunc)};
    pd.DepthStencilState.FrontFace = sop;
    pd.DepthStencilState.BackFace = sop;
    pd.InputLayout = {layout.data(), UINT(layout.size())};
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.DSVFormat = depthFormat(d.depthFormat);
    pd.SampleDesc.Count = 1;
    ComPtr<ID3D12PipelineState> pso;
    GPU_CHECK(dev()->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&pso)));
    return std::make_shared<PipelineImpl>(*d.layout, rs, std::move(pso));
}

std::shared_ptr<IndirectSignature> DeviceImpl::indirectSignature(const Layout &l, uint8_t constantsReg, uint32_t words)
{
    RootSig *rs = rootSigs_.get(l);
    if (constantsReg >= 32 || rs->constants[constantsReg] < 0)
        fail(kLimitExceeded, "indirectSignature: the layout has no root constants at that register", __FILE__, __LINE__);
    D3D12_INDIRECT_ARGUMENT_DESC args[2]{};
    args[0].Type = D3D12_INDIRECT_ARGUMENT_TYPE_CONSTANT;
    args[0].Constant.RootParameterIndex = UINT(rs->constants[constantsReg]);
    args[0].Constant.DestOffsetIn32BitValues = 0;
    args[0].Constant.Num32BitValuesToSet = words;
    args[1].Type = D3D12_INDIRECT_ARGUMENT_TYPE_DRAW_INDEXED;
    D3D12_COMMAND_SIGNATURE_DESC d{};
    d.ByteStride = words * 4 + sizeof(D3D12_DRAW_INDEXED_ARGUMENTS);
    d.NumArgumentDescs = 2;
    d.pArgumentDescs = args;
    auto sig = std::make_shared<IndirectImpl>();
    GPU_CHECK(dev()->CreateCommandSignature(&d, rs->sig.Get(), IID_PPV_ARGS(&sig->sig)));
    sig->rs = rs, sig->words = words, sig->reg = constantsReg;
    return sig;
}

} // namespace kamata::rhi::d3d12
