// Split out of src/gsx/gpu/d3d12/d3d12_resources.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of that file (10 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_formats.cpp -- the RHI's formats as Direct3D 12 knows them, and what the device supports of them.
#include "rhi/d3d12/d3d12_formats.h"

namespace kamata::rhi::d3d12 {

DXGI_FORMAT resourceFormat(Format f)
{
    switch (f)
    {
    case Format::R8Unorm: return DXGI_FORMAT_R8_UNORM;
    case Format::R32F: return DXGI_FORMAT_R32_FLOAT;
    case Format::RG16F: return DXGI_FORMAT_R16G16_FLOAT;
    case Format::RGBA8Unorm: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case Format::RGBA16F: return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case Format::D32F: return DXGI_FORMAT_R32_TYPELESS; // typeless: the depth view and the shader view differ
    case Format::D32S8: return DXGI_FORMAT_R32G8X24_TYPELESS;
    case Format::BC1: return DXGI_FORMAT_BC1_UNORM;
    case Format::BC4: return DXGI_FORMAT_BC4_UNORM;
    case Format::BC7: return DXGI_FORMAT_BC7_UNORM;
    case Format::R16Uint: return DXGI_FORMAT_R16_UINT; // Stratos: the VDP1 framebuffer words
    case Format::R32Uint: return DXGI_FORMAT_R32_UINT; // Stratos: the bilinear colour layer
    default: return DXGI_FORMAT_UNKNOWN;
    }
}

DXGI_FORMAT shaderFormat(Format f)
{
    switch (f)
    {
    case Format::D32F: return DXGI_FORMAT_R32_FLOAT;
    case Format::D32S8: return DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS; // the depth plane
    default: return resourceFormat(f);
    }
}

DXGI_FORMAT depthFormat(Format f)
{
    switch (f)
    {
    case Format::D32F: return DXGI_FORMAT_D32_FLOAT;
    case Format::D32S8: return DXGI_FORMAT_D32_FLOAT_S8X24_UINT;
    default: return DXGI_FORMAT_UNKNOWN;
    }
}

bool formatSupports(ID3D12Device *device, Format f, uint32_t use)
{
    D3D12_FEATURE_DATA_FORMAT_SUPPORT fs{resourceFormat(f), D3D12_FORMAT_SUPPORT1_NONE, D3D12_FORMAT_SUPPORT2_NONE};
    if (FAILED(device->CheckFeatureSupport(D3D12_FEATURE_FORMAT_SUPPORT, &fs, sizeof fs)))
        return false;
    if ((use & FormatSample) &&
        (fs.Support1 & (D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_MIP | D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE)) !=
            (D3D12_FORMAT_SUPPORT1_TEXTURE2D | D3D12_FORMAT_SUPPORT1_MIP | D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE))
        return false;
    if ((use & FormatRenderTarget) && !(fs.Support1 & D3D12_FORMAT_SUPPORT1_RENDER_TARGET))
        return false;
    if ((use & FormatTypedUavStore) && !(fs.Support2 & D3D12_FORMAT_SUPPORT2_UAV_TYPED_STORE))
        return false;
    if ((use & FormatBlend) && !(fs.Support1 & D3D12_FORMAT_SUPPORT1_BLENDABLE))
        return false;
    return true;
}

} // namespace kamata::rhi::d3d12
