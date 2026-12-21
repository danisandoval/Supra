// The renderer on Direct3D 12 through src/rhi (Kamata's RHI; D0004 item 5), shaders baked by DXC (cmake/Dxc.cmake): VDP1
// primitives into a framebuffer of 16-bit words, the VDP2 composition of a snapshot, and the window output fitted to the
// output's size and aspect. It replaced a Direct3D 11 renderer with fxc after drawing the same bytes on WARP (test_gfx and
// `spe run` frames against main at 32fc06d, 2026-12-02); the rasterizer state is still Direct3D 11's default (back faces
// culled, clockwise front): the VDP1 shader's one-dot triangles are clockwise on screen.
//
// Binding: the Saturn memory images are root buffers (byte-address and structured buffers at the shader's t# registers), the
// per-frame words root constants (b0), and the two textures a shader samples (the sprite layer, the composed display) are
// reached through the descriptor heap. Uploads go through mapped upload buffers into GPU buffers; before the CPU writes an
// upload buffer again it waits for the GPU to finish the last list that read it (one picture in flight).
#include "gfx/renderer.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "gfx/rotation.h"
#include "gfx/vdp1_list.h"
#include "rhi/gpu.h"
#include "rhi/present/swapchain.h"

#include "g_blit_linear_ps.h"
#include "g_box_ps.h"
#include "g_crt_ps.h"
#include "g_blit_ps.h"  // baked by DXC (src/gfx/CMakeLists.txt)
#include "g_blit_vs.h"
#include "g_overlay_ps.h"
#include "g_vdp1_ps.h"
#include "g_vdp1_vs.h"
#include "g_vdp1m_clear_ps.h"
#include "g_vdp1m_clear_vs.h"
#include "g_vdp1m_flat_ps.h"
#include "g_vdp1m_lists_clear_ps.h"
#include "g_vdp1m_lists_ps.h"
#include "g_vdp1m_ps.h"
#include "g_vdp1m_resolve_ps.h"
#include "g_vdp1m_scan_ps.h"
#include "g_vdp1m_scan_reset_ps.h"
#include "g_vdp1m_scan_vs.h"
#include "g_vdp1m_vs.h"
#include "g_vdp1mc_flat_ps.h"
#include "g_vdp1mc_lists_ps.h"
#include "g_vdp1mc_gap_ps.h"
#include "g_vdp1mc_ps.h"
#include "g_vdp1mc_resolve_ps.h"
#include "g_vdp1xc_ps.h"
#include "g_vdp2wc_ps.h"
#include "g_vdp2xc_ps.h"
#include "g_vdp1x_ps.h"
#include "g_vdp1x_vs.h"
#include "g_vdp2_ps.h"
#include "g_vdp2_vs.h"
#include "g_vdp2x_ps.h"
#include "g_vdp2w_ps.h"

namespace spe::gfx {

namespace rhi = kamata::rhi;

namespace {

constexpr std::uint32_t kVramBytes = 0x80000, kCramBytes = 0x1000, kRegBytes = 0x120, kRegBuffer = 0x200;
// RBG0 lines of rotation parameter A, then of parameter B.
constexpr std::uint32_t kRotBytes = std::uint32_t(sizeof(RotationLine)) * kRotationLines * 2u;
constexpr std::uint32_t kSpriteW = 512, kSpriteH = 256;

// What each shader family binds by register (the shaders' own t# and b# declarations).
constexpr rhi::Layout kVdp2Layout = rhi::makeLayout(
    "vdp2", true,
    {rhi::constantsParam(0, 4, rhi::StagePixel), rhi::bufferParam(0, rhi::StagePixel), rhi::bufferParam(1, rhi::StagePixel),
     rhi::bufferParam(2, rhi::StagePixel), rhi::bufferParam(4, rhi::StagePixel)});
constexpr rhi::Layout kVdp1Layout = rhi::makeLayout(
    "vdp1", true, {rhi::bufferParam(0), rhi::bufferParam(1), rhi::bufferParam(2), rhi::bufferParam(3)});
constexpr rhi::Layout kBlitLayout = rhi::makeLayout("blit", true, {rhi::constantsParam(0, 1, rhi::StagePixel)});
// The box resample (box.hlsl): the picture's index and the viewport.
constexpr rhi::Layout kBoxLayout = rhi::makeLayout("box", true, {rhi::constantsParam(0, 5, rhi::StagePixel)});
// The CRT display (crt.hlsl cbuffer Crt, D0005): the pictures' indices, the viewport, the display's size, the mask, the
// strength and the beam simulation's refresh (with its dither seed and repeat flag).
constexpr std::uint32_t kCrtWords = 17;
constexpr rhi::Layout kCrtLayout = rhi::makeLayout("crt", true, {rhi::constantsParam(0, kCrtWords, rhi::StagePixel)});
// The settings menu's overlay (overlay.hlsl, D0006): the picture's index, the darkening, the mode.
constexpr rhi::Layout kOverlayLayout = rhi::makeLayout("overlay", true, {rhi::constantsParam(0, 3, rhi::StagePixel)});
// The scaled drawing (D0005): the same buffers plus the sizes.
constexpr rhi::Layout kVdp2xLayout = rhi::makeLayout(
    "vdp2x", true,
    {rhi::constantsParam(0, 8, rhi::StagePixel), rhi::bufferParam(0, rhi::StagePixel), rhi::bufferParam(1, rhi::StagePixel),
     rhi::bufferParam(2, rhi::StagePixel), rhi::bufferParam(4, rhi::StagePixel)});
// The widescreen composition (D0005): the scaled one's constants plus the margin, the 4:3 width and the HUD layers.
constexpr rhi::Layout kVdp2wLayout = rhi::makeLayout(
    "vdp2w", true,
    {rhi::constantsParam(0, 12, rhi::StagePixel), rhi::bufferParam(0, rhi::StagePixel), rhi::bufferParam(1, rhi::StagePixel),
     rhi::bufferParam(2, rhi::StagePixel), rhi::bufferParam(4, rhi::StagePixel), rhi::bufferParam(5, rhi::StagePixel)});
// The bilinear compositions (D0005): two more root constants, the colour layer's heap index (vdp2.hlsl color_index)
// and whether the sky plane is filtered (plane_filter).
constexpr rhi::Layout kVdp2xcLayout = rhi::makeLayout(
    "vdp2xc", true,
    {rhi::constantsParam(0, 10, rhi::StagePixel), rhi::bufferParam(0, rhi::StagePixel), rhi::bufferParam(1, rhi::StagePixel),
     rhi::bufferParam(2, rhi::StagePixel), rhi::bufferParam(4, rhi::StagePixel)});
constexpr rhi::Layout kVdp2wcLayout = rhi::makeLayout(
    "vdp2wc", true,
    {rhi::constantsParam(0, 14, rhi::StagePixel), rhi::bufferParam(0, rhi::StagePixel), rhi::bufferParam(1, rhi::StagePixel),
     rhi::bufferParam(2, rhi::StagePixel), rhi::bufferParam(4, rhi::StagePixel), rhi::bufferParam(5, rhi::StagePixel)});
constexpr std::uint32_t kHudGridBytes = std::uint32_t(Vdp1Wide::kHudGridW * Vdp1Wide::kHudGridH * 4);
constexpr rhi::Layout kVdp1xLayout = rhi::makeLayout(
    "vdp1x", true,
    {rhi::constantsParam(0, 4, rhi::StageVertex), rhi::bufferParam(0), rhi::bufferParam(1), rhi::bufferParam(2),
     rhi::bufferParam(3)});
// The modern renderer's 3D pass (vdp1m.hlsl, D0005 decision 8): the picture's native size, VDP1 VRAM, the polygons,
// the depth buffer (the fallback: the lists' heads and counters, then the fragments).
constexpr rhi::Layout kVdp1mLayout = rhi::makeLayout(
    "vdp1m", true,
    {rhi::constantsParam(0, 8), rhi::bufferParam(0), rhi::bufferParam(1), rhi::rwBufferParam(0, rhi::StagePixel),
     rhi::rwBufferParam(1, rhi::StagePixel)});
// The bilinear pass (D0005, `[video] texture_filter = bilinear`): the same 3D pass with the VDP2's colour RAM and registers
// (t2, t3) for the texel colours and a second target, the colour layer (R32_UINT, vdp1m.hlsl VDP1M_BILINEAR).
constexpr rhi::Layout kVdp1mBiLayout = rhi::makeLayout(
    "vdp1m bilinear", true,
    {rhi::constantsParam(0, 8), rhi::bufferParam(0), rhi::bufferParam(1), rhi::rwBufferParam(0, rhi::StagePixel),
     rhi::rwBufferParam(1, rhi::StagePixel), rhi::bufferParam(2), rhi::bufferParam(3),
     rhi::constantsParam(1, 2, rhi::StagePixel)});  // (b1: vdp1m.hlsl cbuffer Filter, FilterConstants)
// The depth fallback's fragments (vdp1m.hlsl VDP1M_LISTS): 16 bytes each; the buffer starts at this many a pixel of
// the framebuffer and grows to what a picture needed (a quarter more). Measured (2026-12-04, attract, Practice, 2P):
// up to 2.9 a pixel (1280 x 800: 3.8 M fragments, 61 MB; 4K: 30 M, 483 MB). Bilinear: 4 more bytes each, after the
// fragments (the colours; vdp1m.hlsl frag_col).
constexpr std::uint64_t kFragmentBytes = 16, kFragmentColourBytes = 4, kFragmentsPerPixel = 3;
// vdp1m.hlsl's cbuffer Frame.
struct ModernConstants {
    float native_w, native_h;
    std::uint32_t fb_width;
    float tolerance;
    std::uint32_t grow, frag_capacity, counters;
    std::uint32_t caster_base;  // the HD shadow's casters: Poly records from here on (prepare_polygons)
};
constexpr std::uint32_t kModernConstants = sizeof(ModernConstants) / 4;
static_assert(kModernConstants == 8, "the vdp1m layouts' root constants");
// The sliver scan (vdp1m_scan.hlsl, a diagnostic): its sizes, the depth buffer read and written.
constexpr rhi::Layout kVdp1mScanLayout = rhi::makeLayout(
    "vdp1m scan", true, {rhi::constantsParam(0, 6, rhi::StagePixel), rhi::rwBufferParam(0, rhi::StagePixel)});
// Vertices a 3D polygon is drawn with (vdp1m.hlsl kPolyVertices: the grown 12-gon as a fan of 10 triangles).
constexpr std::uint32_t kVdp1mPolyVertices = 30;
// Tolerance of the modern depth test (camera depth units, about a metre): within it the game's order decides.
// (D0005 step 1, a debug switch for the comparison run) SPE_DEPTH_TOL sets the tolerance; 0 is a plain depth test
// in the game's draw order. Unset: kModernDepthTolerance.
float modern_depth_tolerance() {
    static const float t = [] {
        const char* s = std::getenv("SPE_DEPTH_TOL");
        return s ? float(std::atof(s)) : kModernDepthTolerance;
    }();
    return t;
}

// Descriptor set entries.
constexpr std::uint32_t kSpriteEntry = 0, kDisplayEntry = 1, kScaledSpriteEntry = 2, kScaledDisplayEntry = 3,
                        kBoxSourceEntry = 4,  // box_resample's picture (tests)
                        kScaledColorEntry = 5,  // the bilinear colour layer (D0005), at the scaled size
                        kScaledPrevEntry = 6,   // the previous field's scaled picture (the CRT beam simulation)
                        kCrtSourceEntry = 7, kCrtPrevEntry = 8,  // crt_resample's pictures (shots)
                        kOverlayEntry = 9;                       // the settings menu's picture (D0006)
constexpr std::uint32_t kDescriptorEntries = 10;

rhi::ShaderRef shader(const char* name, rhi::ShaderStage stage, const unsigned char* code, std::size_t bytes) {
    return {name, stage, code, bytes};
}

class D3D12Renderer final : public Renderer {
public:
    ~D3D12Renderer() override {
        if (profile_) std::fclose(profile_);
        if (!device_) return;
        swap_.reset();  // (waits for the GPU)
        device_->flushForTeardown();
    }

    bool init(bool warp, std::string& error) {
        try {
            // SUPRA_GPU_LOG (a developer's measurement, opt-in): one CSV row per scaled picture with the GPU time of
            // each pass and the CPU wait times, no extra fences. Give a new path; an existing file is not overwritten.
            if (const char* path = std::getenv("SUPRA_GPU_LOG"); path && *path) {
                profile_ = std::fopen(path, "wx");
                if (profile_)
                    std::fputs("picture,upload_sprites_ms,vdp2_ms,output_ms,next_settle_ms,next_swap_wait_ms\n", profile_);
                else
                    std::fprintf(stderr, "Cannot create GPU log %s (use a new path)\n", path);
            }
            rhi::DeviceOptions o;
            if (warp) o.adapter = "warp";
            // SPE_GPU_CAPS (a developer's check, never set by the game): a comma list of sm65 (the device reports
            // Shader Model 6.5 at most), norov (no rasterizer-ordered views), debug (the API's debug layer), gbv (debug
            // with the validation on the GPU).
            if (const char* caps = std::getenv("SPE_GPU_CAPS")) {
                const std::string c = caps;
                if (c.find("sm65") != std::string::npos) o.maxShaderModel = 0x65;
                if (c.find("norov") != std::string::npos) o.noRasterizerOrderedViews = true;
                if (c.find("debug") != std::string::npos || c.find("gbv") != std::string::npos) o.debug = true;
                if (c.find("gbv") != std::string::npos) o.gpuValidation = true;
            }
            device_ = rhi::Device::create(rhi::Backend::D3D12, o);
            if (std::getenv("SPE_GPU_CAPS"))
                std::fprintf(stderr, "gpu caps: shader model 0x%X, rasterizer-ordered views %d, debug layer %d\n",
                             device_->caps().shaderModel, int(device_->caps().rasterizerOrderedViews),
                             int(device_->debugLayerActive()));

            rhi::GraphicsDesc g;
            g.depthFormat = rhi::Format::Unknown;
            g.depthStencil.depthTest = false;
            g.raster.cull = rhi::CullMode::Back;  // (see the top of this file)
            g.layout = &kVdp2Layout;
            g.vs = shader("vdp2 vs", rhi::ShaderStage::Vertex, g_vdp2_vs, sizeof g_vdp2_vs);
            g.ps = shader("vdp2 ps", rhi::ShaderStage::Pixel, g_vdp2_ps, sizeof g_vdp2_ps);
            g.colorFormats[0] = rhi::Format::RGBA8Unorm;
            vdp2_ = device_->graphicsPipeline(g);
            g.layout = &kVdp1Layout;
            g.vs = shader("vdp1 vs", rhi::ShaderStage::Vertex, g_vdp1_vs, sizeof g_vdp1_vs);
            g.ps = shader("vdp1 ps", rhi::ShaderStage::Pixel, g_vdp1_ps, sizeof g_vdp1_ps);
            g.colorFormats[0] = rhi::Format::R16Uint;
            vdp1_ = device_->graphicsPipeline(g);
            g.layout = &kBlitLayout;
            g.vs = shader("blit vs", rhi::ShaderStage::Vertex, g_blit_vs, sizeof g_blit_vs);
            g.ps = shader("blit ps", rhi::ShaderStage::Pixel, g_blit_ps, sizeof g_blit_ps);
            g.colorFormats[0] = rhi::Format::RGBA8Unorm;
            blit_ = device_->graphicsPipeline(g);
            g.ps = shader("blit linear ps", rhi::ShaderStage::Pixel, g_blit_linear_ps, sizeof g_blit_linear_ps);
            blit_linear_ = device_->graphicsPipeline(g);
            g.layout = &kBoxLayout;
            g.ps = shader("box ps", rhi::ShaderStage::Pixel, g_box_ps, sizeof g_box_ps);
            box_ = device_->graphicsPipeline(g);
            g.layout = &kCrtLayout;
            g.ps = shader("crt ps", rhi::ShaderStage::Pixel, g_crt_ps, sizeof g_crt_ps);
            crt_ = device_->graphicsPipeline(g);
            {  // The settings menu's overlay (D0006): blended over the output, straight alpha.
                rhi::GraphicsDesc ov = g;
                ov.layout = &kOverlayLayout;
                ov.ps = shader("overlay ps", rhi::ShaderStage::Pixel, g_overlay_ps, sizeof g_overlay_ps);
                ov.blend[0].enable = true;
                ov.blend[0].src = rhi::BlendFactor::SrcAlpha;
                ov.blend[0].dst = rhi::BlendFactor::InvSrcAlpha;
                ov.blend[0].srcAlpha = rhi::BlendFactor::One;
                ov.blend[0].dstAlpha = rhi::BlendFactor::InvSrcAlpha;
                overlay_ = device_->graphicsPipeline(ov);
            }
            g.layout = &kVdp2xLayout;
            g.vs = shader("vdp2 vs", rhi::ShaderStage::Vertex, g_vdp2_vs, sizeof g_vdp2_vs);
            g.ps = shader("vdp2x ps", rhi::ShaderStage::Pixel, g_vdp2x_ps, sizeof g_vdp2x_ps);
            vdp2x_ = device_->graphicsPipeline(g);
            g.layout = &kVdp2wLayout;
            g.ps = shader("vdp2w ps", rhi::ShaderStage::Pixel, g_vdp2w_ps, sizeof g_vdp2w_ps);
            vdp2w_ = device_->graphicsPipeline(g);
            // The bilinear compositions (D0005): the same with the colour layer read where the sprite is.
            g.layout = &kVdp2xcLayout;
            g.ps = shader("vdp2xc ps", rhi::ShaderStage::Pixel, g_vdp2xc_ps, sizeof g_vdp2xc_ps);
            vdp2xc_ = device_->graphicsPipeline(g);
            g.layout = &kVdp2wcLayout;
            g.ps = shader("vdp2wc ps", rhi::ShaderStage::Pixel, g_vdp2wc_ps, sizeof g_vdp2wc_ps);
            vdp2wc_ = device_->graphicsPipeline(g);
            g.layout = &kVdp1xLayout;
            g.vs = shader("vdp1x vs", rhi::ShaderStage::Vertex, g_vdp1x_vs, sizeof g_vdp1x_vs);
            g.ps = shader("vdp1x ps", rhi::ShaderStage::Pixel, g_vdp1x_ps, sizeof g_vdp1x_ps);
            g.colorFormats[0] = rhi::Format::R16Uint;
            vdp1x_ = device_->graphicsPipeline(g);
            // The modern renderer's 3D pass (D0005 decision 8): both windings (the game culled its back faces); its
            // depth is a rasterizer-ordered buffer (vdp1m.hlsl), cleared by a pass that writes no colour.
            g.layout = &kVdp1mLayout;
            g.vs = shader("vdp1m vs", rhi::ShaderStage::Vertex, g_vdp1m_vs, sizeof g_vdp1m_vs);
            g.raster.cull = rhi::CullMode::None;
            // The 2D commands (no depth): no rasterizer-ordered view, on every device and in either depth path.
            g.ps = shader("vdp1m flat ps", rhi::ShaderStage::Pixel, g_vdp1m_flat_ps, sizeof g_vdp1m_flat_ps);
            vdp1m_flat_ = device_->graphicsPipeline(g);
            // The depth path (D0005): the ROV pipelines only where the device has them (a pipeline that declares one
            // is refused without); the fallback's always (the lists, their clear and resolve).
            has_rov_ = device_->caps().rasterizerOrderedViews;
            if (has_rov_) {
                g.ps = shader("vdp1m ps", rhi::ShaderStage::Pixel, g_vdp1m_ps, sizeof g_vdp1m_ps);
                vdp1m_ = device_->graphicsPipeline(g);
            }
            g.blend[0].writeMask = 0;
            g.ps = shader("vdp1m lists ps", rhi::ShaderStage::Pixel, g_vdp1m_lists_ps, sizeof g_vdp1m_lists_ps);
            vdp1m_lists_ = device_->graphicsPipeline(g);
            g.vs = shader("vdp1m clear vs", rhi::ShaderStage::Vertex, g_vdp1m_clear_vs, sizeof g_vdp1m_clear_vs);
            g.ps = shader("vdp1m lists clear ps", rhi::ShaderStage::Pixel, g_vdp1m_lists_clear_ps,
                          sizeof g_vdp1m_lists_clear_ps);
            vdp1m_lists_clear_ = device_->graphicsPipeline(g);
            if (has_rov_) {
                g.ps = shader("vdp1m clear ps", rhi::ShaderStage::Pixel, g_vdp1m_clear_ps, sizeof g_vdp1m_clear_ps);
                vdp1m_clear_ = device_->graphicsPipeline(g);
            }
            g.blend[0].writeMask = 0xf;
            g.ps = shader("vdp1m resolve ps", rhi::ShaderStage::Pixel, g_vdp1m_resolve_ps, sizeof g_vdp1m_resolve_ps);
            vdp1m_resolve_ = device_->graphicsPipeline(g);
            g.blend[0].writeMask = 0;
            // The bilinear pass (D0005): the same pipelines with the colour target as well. `word` and `colour` say which
            // targets a pipeline writes; the others have writeMask 0 (the lists and the clears write neither).
            const auto bi_pipe = [&](const rhi::Layout* layout, rhi::ShaderRef vs, rhi::ShaderRef ps, rhi::CullMode cull,
                                     bool word, bool colour, bool coverage = false, bool gaps = false) {
                rhi::GraphicsDesc b;
                b.layout = layout;
                b.vs = vs;
                b.ps = ps;
                b.depthFormat = rhi::Format::Unknown;
                b.depthStencil.depthTest = false;
                if (coverage || gaps) {
                    b.depthFormat = rhi::Format::D32F;
                    b.depthStencil.depthTest = true;
                    b.depthStencil.depthWrite = coverage;
                    b.depthStencil.depthFunc = gaps ? rhi::Compare::Equal : rhi::Compare::Always;
                }
                b.raster.cull = cull;
                b.colorFormats[0] = rhi::Format::R16Uint;
                b.colorFormats[1] = rhi::Format::R32Uint;
                b.blend[0].writeMask = word ? 0xf : 0;
                b.blend[1].writeMask = colour ? 0xf : 0;
                return device_->graphicsPipeline(b);
            };
            const rhi::ShaderRef vdp1m_vs_ref = shader("vdp1m vs", rhi::ShaderStage::Vertex, g_vdp1m_vs, sizeof g_vdp1m_vs);
            const rhi::ShaderRef clear_vs_ref =
                shader("vdp1m clear vs", rhi::ShaderStage::Vertex, g_vdp1m_clear_vs, sizeof g_vdp1m_clear_vs);
            bi_flat_ = bi_pipe(&kVdp1mBiLayout, vdp1m_vs_ref,
                               shader("vdp1m bilinear flat ps", rhi::ShaderStage::Pixel, g_vdp1mc_flat_ps,
                                      sizeof g_vdp1mc_flat_ps),
                               rhi::CullMode::None, true, true);
            if (has_rov_) {
                bi_rov_ = bi_pipe(&kVdp1mBiLayout, vdp1m_vs_ref,
                                  shader("vdp1m bilinear ps", rhi::ShaderStage::Pixel, g_vdp1mc_ps, sizeof g_vdp1mc_ps),
                                  rhi::CullMode::None, true, true);
                // The coverage pass (exact fragments write depth 1) and the gap pass (the backing pass where depth is 0).
                bi_cover_ = bi_pipe(&kVdp1mBiLayout, vdp1m_vs_ref,
                                    shader("exact coverage", rhi::ShaderStage::Pixel, g_vdp1mc_ps, sizeof g_vdp1mc_ps),
                                    rhi::CullMode::None, true, true, true);
                bi_gap_ = bi_pipe(&kVdp1mBiLayout, vdp1m_vs_ref,
                                  shader("fill gaps", rhi::ShaderStage::Pixel, g_vdp1mc_gap_ps, sizeof g_vdp1mc_gap_ps),
                                  rhi::CullMode::None, true, true, false, true);
                bi_clear_ = bi_pipe(&kVdp1mBiLayout, clear_vs_ref,
                                    shader("vdp1m clear ps", rhi::ShaderStage::Pixel, g_vdp1m_clear_ps,
                                           sizeof g_vdp1m_clear_ps),
                                    rhi::CullMode::None, false, false);
            }
            bi_lists_clear_ = bi_pipe(&kVdp1mBiLayout, clear_vs_ref,
                                      shader("vdp1m lists clear ps", rhi::ShaderStage::Pixel, g_vdp1m_lists_clear_ps,
                                             sizeof g_vdp1m_lists_clear_ps),
                                      rhi::CullMode::None, false, false);
            bi_lists_ = bi_pipe(&kVdp1mBiLayout, vdp1m_vs_ref,
                                shader("vdp1m bilinear lists ps", rhi::ShaderStage::Pixel, g_vdp1mc_lists_ps,
                                       sizeof g_vdp1mc_lists_ps),
                                rhi::CullMode::None, false, false);
            bi_resolve_ = bi_pipe(&kVdp1mBiLayout,
                                  shader("vdp1m resolve vs", rhi::ShaderStage::Vertex, g_vdp1m_clear_vs,
                                         sizeof g_vdp1m_clear_vs),
                                  shader("vdp1m bilinear resolve ps", rhi::ShaderStage::Pixel, g_vdp1mc_resolve_ps,
                                         sizeof g_vdp1mc_resolve_ps),
                                  rhi::CullMode::None, true, true);
            bi_2d_ = bi_pipe(&kVdp1xLayout, shader("vdp1x vs", rhi::ShaderStage::Vertex, g_vdp1x_vs, sizeof g_vdp1x_vs),
                             shader("vdp1xc ps", rhi::ShaderStage::Pixel, g_vdp1xc_ps, sizeof g_vdp1xc_ps),
                             rhi::CullMode::Back, true, true);
            lists_read_ = readback_buffer(16, "depth fallback counters readback");
            set_depth_mode(kDepthAuto);
            if (const char* scan = std::getenv("SPE_SLIVER_SCAN"); scan && *scan && *scan != '0') {
                g.layout = &kVdp1mScanLayout;
                g.vs = shader("vdp1m scan vs", rhi::ShaderStage::Vertex, g_vdp1m_scan_vs, sizeof g_vdp1m_scan_vs);
                g.ps = shader("vdp1m scan ps", rhi::ShaderStage::Pixel, g_vdp1m_scan_ps, sizeof g_vdp1m_scan_ps);
                if (*scan == 'v') g.blend[0].writeMask = 0xf;  // =v: the counted pixels painted (looked at in shots)
                vdp1m_scan_ = device_->graphicsPipeline(g);
                g.blend[0].writeMask = 0;
                g.ps = shader("vdp1m scan reset ps", rhi::ShaderStage::Pixel, g_vdp1m_scan_reset_ps,
                              sizeof g_vdp1m_scan_reset_ps);
                vdp1m_scan_reset_ = device_->graphicsPipeline(g);
                scan_read_ = readback_buffer(16, "sliver scan readback");
            }

            vram_ = gpu_buffer(kVramBytes, "VDP2 VRAM");
            cram_ = gpu_buffer(kCramBytes, "VDP2 colour RAM");
            regs_ = gpu_buffer(kRegBuffer, "VDP2 registers");
            rot_ = gpu_buffer(kRotBytes, "RBG0 lines");
            hud_grid_ = gpu_buffer(kHudGridBytes, "widescreen HUD grid");
            hud_grid_up_ = upload_buffer(kHudGridBytes, "widescreen HUD grid upload");
            vram_up_ = upload_buffer(kVramBytes, "VDP2 VRAM upload");
            cram_up_ = upload_buffer(kCramBytes, "VDP2 colour RAM upload");
            regs_up_ = upload_buffer(kRegBuffer, "VDP2 registers upload");
            rot_up_ = upload_buffer(kRotBytes, "RBG0 lines upload");

            rhi::TextureDesc td;
            td.fmt = rhi::Format::R16Uint;
            td.w = kSpriteW;
            td.h = kSpriteH;
            td.usage = rhi::UseShaderRead | rhi::UseCopyDst;
            td.name = "sprite layer";
            sprite_ = device_->createTexture(td);
            sprite_layout_ = device_->copyLayout(rhi::Format::R16Uint, kSpriteW, kSpriteH, 0);
            sprite_up_ = upload_buffer(sprite_layout_.offset + sprite_layout_.bytes, "sprite layer upload");
            set_ = device_->createDescriptorSet(kDescriptorEntries, "renderer");
            set_->set(kSpriteEntry, sprite_.get());
            set_->set(kDisplayEntry, nullptr);
            set_->set(kOverlayEntry, nullptr);
            set_->set(kScaledSpriteEntry, nullptr);
            set_->set(kScaledDisplayEntry, nullptr);
            set_->set(kBoxSourceEntry, nullptr);
            set_->set(kScaledColorEntry, nullptr);
            set_->set(kScaledPrevEntry, nullptr);
            set_->set(kCrtSourceEntry, nullptr);
            set_->set(kCrtPrevEntry, nullptr);

            vdp1_vram_ = gpu_buffer(kVramBytes, "VDP1 VRAM");
            vdp1_vram_up_ = upload_buffer(kVramBytes, "VDP1 VRAM upload");
            td.w = kVdp1FbWidth;
            td.h = kVdp1FbHeight;
            td.usage = rhi::UseRenderTarget | rhi::UseCopySrc;
            td.name = "VDP1 framebuffer";
            fb_ = device_->createTexture(td);
            fb_layout_ = device_->copyLayout(rhi::Format::R16Uint, kVdp1FbWidth, kVdp1FbHeight, 0);
            fb_read_ = readback_buffer(fb_layout_.offset + fb_layout_.bytes, "VDP1 framebuffer readback");
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool compose(const Vdp2View& view, Image& out, std::string& error) override {
        try {
            int w = 0, h = 0;
            settle();
            rhi::CommandList* cl = device_->begin();
            render(*cl, view, w, h);
            cl->use(target_.get(), rhi::UseCopySrc);
            cl->copyTextureToBuffer(target_read_.get(), target_layout_, target_.get());
            last_ = device_->submit(cl);
            device_->wait(last_);
            out.width = w;
            out.height = h;
            out.rgb.resize(std::size_t(w) * h * 3);
            const std::uint8_t* base = target_read_->mapped() + target_layout_.offset;
            for (int y = 0; y < h; ++y) {
                const std::uint8_t* row = base + std::size_t(y) * target_layout_.rowPitch;
                for (int x = 0; x < w; ++x)
                    for (int c = 0; c < 3; ++c) out.rgb[(std::size_t(y) * w + x) * 3 + c] = row[x * 4 + c];
            }
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool draw_vdp1(const Vdp1View& view, std::vector<std::uint16_t>& fb, std::string& error, int* primitives) override {
        try {
            const Vdp1List list = walk_vdp1_list(view.vram);
            if (primitives) *primitives = int(list.prims.size());
            settle();
            const std::uint32_t n = std::uint32_t(list.chunks.size());
            if (n) {
                vdp1_buffer(prims_, list.prims.size() * sizeof(Vdp1Prim), "VDP1 primitives");
                vdp1_buffer(lines_, list.lines.size() * sizeof(Vdp1Line), "VDP1 lines");
                vdp1_buffer(chunks_, list.chunks.size() * sizeof(Vdp1Chunk), "VDP1 chunks");
                std::memcpy(prims_.up->mapped(), list.prims.data(), list.prims.size() * sizeof(Vdp1Prim));
                std::memcpy(lines_.up->mapped(), list.lines.data(), list.lines.size() * sizeof(Vdp1Line));
                std::memcpy(chunks_.up->mapped(), list.chunks.data(), list.chunks.size() * sizeof(Vdp1Chunk));
            }
            std::memcpy(vdp1_vram_up_->mapped(), view.vram, kVramBytes);

            rhi::CommandList* cl = device_->begin();
            upload(*cl, vdp1_vram_.get(), vdp1_vram_up_.get(), kVramBytes);
            if (n) {
                upload(*cl, prims_.gpu.get(), prims_.up.get(), list.prims.size() * sizeof(Vdp1Prim));
                upload(*cl, lines_.gpu.get(), lines_.up.get(), list.lines.size() * sizeof(Vdp1Line));
                upload(*cl, chunks_.gpu.get(), chunks_.up.get(), list.chunks.size() * sizeof(Vdp1Chunk));
            }
            cl->use(fb_.get(), rhi::UseRenderTarget);
            const float erase = float(view.erase_word);
            const float clear[4] = {erase, erase, erase, erase};
            cl->clearColor(fb_.get(), clear);
            if (n) {
                rhi::PassDesc pass;
                pass.colors[0].texture = fb_.get();
                cl->beginPass(pass);
                cl->setViewport({0, 0, float(kVdp1FbWidth), float(kVdp1FbHeight)});
                cl->setScissor({0, 0, kVdp1FbWidth, kVdp1FbHeight});
                cl->setPipeline(vdp1_.get());
                cl->setBuffer(0, vdp1_vram_.get());
                cl->setBuffer(1, prims_.gpu.get());
                cl->setBuffer(2, lines_.gpu.get());
                cl->setBuffer(3, chunks_.gpu.get());
                cl->draw(kVdp1ChunkSteps * 2 * 3, 0, n, 0);  // per chunk: 2 dots a step, one triangle a dot
                cl->endPass();
            }
            cl->use(fb_.get(), rhi::UseCopySrc);
            cl->copyTextureToBuffer(fb_read_.get(), fb_layout_, fb_.get());
            last_ = device_->submit(cl);
            device_->wait(last_);
            fb.resize(std::size_t(kVdp1FbWidth) * kVdp1FbHeight);
            const std::uint8_t* base = fb_read_->mapped() + fb_layout_.offset;
            for (int y = 0; y < kVdp1FbHeight; ++y)
                std::memcpy(fb.data() + std::size_t(y) * kVdp1FbWidth, base + std::size_t(y) * fb_layout_.rowPitch,
                            kVdp1FbWidth * 2);
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool present(void* hwnd, const Vdp2View& view, const Output& out, std::string& error) override {
        try {
            settle();
            swapchain(hwnd, std::uint32_t(std::max(out.width, 1)), std::uint32_t(std::max(out.height, 1)));
            swap_->waitForFrame(100);  // (the presenter paces fields; this only keeps the CPU at most one picture ahead)
            int w = 0, h = 0;
            rhi::CommandList* cl = device_->begin();
            render(*cl, view, w, h);
            rhi::Texture* back = swap_->backBuffer();
            cl->use(target_.get(), rhi::UseShaderRead);
            cl->use(back, rhi::UseRenderTarget);
            rhi::PassDesc pass;
            pass.colors[0].texture = back;
            pass.colors[0].load = rhi::PassDesc::Clear;
            pass.colors[0].clear[3] = 1.0f;  // black
            cl->beginPass(pass);
            const Viewport fit = fit_viewport({int(swap_->width()), int(swap_->height()), out.aspect});
            cl->setViewport({fit.x, fit.y, fit.width, fit.height});
            cl->setScissor({0, 0, std::int32_t(swap_->width()), std::int32_t(swap_->height())});
            cl->setPipeline(blit_.get());
            const std::uint32_t index = set_->baseIndex() + kDisplayEntry;
            cl->setConstants(0, &index, 1);
            cl->draw(3, 0);
            cl->endPass();
            cl->use(back, rhi::UsePresent);
            last_ = device_->submit(cl);
            if (deferred_) pending_ = true;  // (the steady present: present_pending)
            else swap_->present(rhi::PresentMode::NoSync);  // the caller paces fields
            held_ok_ = true, held_scaled_ = false, held_aspect_ = out.aspect;
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool compose_scaled(const Vdp2View& view, const Vdp1View* vdp1, std::uint64_t vdp1_key, int W, int H, Image& out,
                        std::string& error, const Vdp1Wide* wide) override {
        try {
            PreparedScene scene;  // (its list is taken by the first attempt; a grown retry walks again)
            prepare_scene(scene, view, vdp1, W, H, wide);
            settle();
            for (int attempt = 0;; ++attempt) {
                rhi::CommandList* cl = device_->begin();
                render_scaled(*cl, view, vdp1, vdp1_key, W, H, wide, false, attempt == 0 ? &scene : nullptr);
                if (!starget_read_)
                    starget_read_ = readback_buffer(starget_layout_.offset + starget_layout_.bytes, "scaled display readback");
                cl->use(starget_.get(), rhi::UseCopySrc);
                cl->copyTextureToBuffer(starget_read_.get(), starget_layout_, starget_.get());
                last_ = device_->submit(cl);
                device_->wait(last_);
                // The depth fallback's fragments did not fit: drawn again with the grown buffer (once).
                if (!collect_lists() || attempt > 0) break;
                sfb_key_ = ~std::uint64_t(0);
            }
            out.width = W;
            out.height = H;
            out.rgb.resize(std::size_t(W) * H * 3);
            const std::uint8_t* base = starget_read_->mapped() + starget_layout_.offset;
            for (int y = 0; y < H; ++y) {
                const std::uint8_t* row = base + std::size_t(y) * starget_layout_.rowPitch;
                for (int x = 0; x < W; ++x)
                    for (int c = 0; c < 3; ++c) out.rgb[(std::size_t(y) * W + x) * 3 + c] = row[x * 4 + c];
            }
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool present_scaled(void* hwnd, const Vdp2View& view, const Vdp1View* vdp1, std::uint64_t vdp1_key, int resolution,
                        const Output& out, std::string& error, const Vdp1Wide* wide) override {
        try {
            using Clock = std::chrono::steady_clock;
            const auto width = std::uint32_t(std::max(out.width, 1));
            const auto height = std::uint32_t(std::max(out.height, 1));
            // A new swap chain or size waits for the previous picture first (its back buffer goes). Otherwise the wide
            // scene is walked in host memory before that wait (below): the previous picture is still on the GPU.
            const bool resize = !swap_ || hwnd != hwnd_ || swap_->width() != width || swap_->height() != height;
            auto start = profile_ ? Clock::now() : Clock::time_point{};
            if (resize) settle();
            auto settled = profile_ ? Clock::now() : Clock::time_point{};
            if (resize) swapchain(hwnd, width, height);
            const Output shown{int(swap_->width()), int(swap_->height()), out.aspect};
            int w = 0, h = 0, W = 0, H = 0;
            display_size(view.regs, w, h);
            if (wide) w += 2 * wide->margin * std::max(wide->dot_x, 1);
            scaled_size(resolution, w, h, shown, W, H);
            // The picture's rectangle in whole output pixels.
            const Viewport fit = fit_viewport(shown);
            const Viewport vp{std::floor(fit.x + 0.5f), std::floor(fit.y + 0.5f), std::floor(fit.width + 0.5f),
                              std::floor(fit.height + 0.5f)};
            // As Kamata's 2D layer (render-layer2d.md 2.1): the picture at a whole multiple of the display, then one
            // box resample into the viewport (below). Kamata takes the multiple at or above the viewport (it only
            // reduces); here the nearest one (it may enlarge, by under half a multiple), so the picture costs about
            // what the viewport's own size would: at 1440 lines 7x would draw 1568 (measured: present p90 8.6 ->
            // 16.8 ms in 4:3), 6x draws 1344.
            // The modern renderer (D0005 decision 8) draws its 3D scene at the picture's own size: no multiple.
            // Its 2D screens too (draw_quads).
            if (((wide && wide->modern) || (!wide && modern_2d_)) && resolution == kResolutionWindow) {
                W = int(vp.width), H = int(vp.height);
            } else if (resolution == kResolutionWindow && H % h != 0) {
                const int k = std::clamp(int(std::lround(vp.height / float(h))), 1, kResolutionMaxFactor);
                W = w * k, H = h * k;
            }
            // The new scene, walked and prepared in host memory only (prepare_scene); the previous picture's GPU list
            // still owns every mapped upload buffer, which only the draw below writes.
            PreparedScene scene;
            prepare_scene(scene, view, vdp1, W, H, wide);
            if (!resize) {
                if (profile_) start = Clock::now();
                settle();
                if (profile_) settled = Clock::now();
            }
            const auto before_wait = profile_ ? Clock::now() : Clock::time_point{};
            if (!waited_) swap_->waitForFrame(100);  // (the beam simulation's presenter waited: wait_refresh)
            const auto ready = profile_ ? Clock::now() : Clock::time_point{};
            waited_ = false;
            // GPU time of the last picture (settle() waited for it): its two stamps. The previous scaled picture has
            // completed. Profiling adds two stamps and no fence.
            const unsigned count = profile_ ? 4u : 2u;
            if (!stamps_) stamps_ = device_->createTimestamps(count);
            if (stamped_) {
                std::uint64_t t[4] = {};
                device_->readTimestamps(*stamps_, 0, count, t);
                const double hz = double(device_->caps().timestampFrequency);
                const auto ms = [&](unsigned i, unsigned j) {
                    return hz > 0 && t[j] >= t[i] ? double(t[j] - t[i]) * 1000.0 / hz : -1.0;
                };
                last_gpu_ms_ = ms(0, count - 1);
                if (profile_) {
                    using Ms = std::chrono::duration<double, std::milli>;
                    std::fprintf(profile_, "%llu,%.6f,%.6f,%.6f,%.6f,%.6f\n", ++profile_picture_, ms(0, 1), ms(1, 2),
                                 ms(2, 3), Ms(settled - start).count(), Ms(ready - before_wait).count());
                }
            }
            rhi::CommandList* cl = device_->begin();
            cl->timestamp(stamps_.get(), 0);
            // The beam simulation keeps the previous field's picture: the rows the beam has not reached show its light.
            const bool crt = display_.mode == kDisplayCrt;
            const bool beam = crt && display_.subframes > 0;
            bool have_prev = false;
            if (beam && starget_ && starget_w_ == W && starget_h_ == H) {
                if (!sprev_ || sprev_w_ != W || sprev_h_ != H) {
                    rhi::TextureDesc td;
                    td.fmt = rhi::Format::RGBA8Unorm;
                    td.w = std::uint32_t(W);
                    td.h = std::uint32_t(H);
                    td.usage = rhi::UseShaderRead | rhi::UseCopyDst;
                    td.name = "previous scaled display";
                    sprev_ = device_->createTexture(td);
                    set_->set(kScaledPrevEntry, sprev_.get());
                    sprev_w_ = W, sprev_h_ = H;
                }
                cl->use(starget_.get(), rhi::UseCopySrc);
                cl->use(sprev_.get(), rhi::UseCopyDst);
                cl->copyTexture(sprev_.get(), 0, 0, starget_.get());
                cl->use(sprev_.get(), rhi::UseShaderRead);
                have_prev = true;
            }
            render_scaled(*cl, view, vdp1, vdp1_key, W, H, wide, profile_ != nullptr, &scene);
            if (profile_) cl->timestamp(stamps_.get(), 2);
            crt_vp_ = vp, crt_lines_ = h, crt_dots_ = w, crt_prev_ = have_prev;
            rhi::Texture* back = swap_->backBuffer();
            cl->use(starget_.get(), rhi::UseShaderRead);
            cl->use(back, rhi::UseRenderTarget);
            rhi::PassDesc pass;
            pass.colors[0].texture = back;
            pass.colors[0].load = rhi::PassDesc::Clear;
            pass.colors[0].clear[3] = 1.0f;  // black
            cl->beginPass(pass);
            if (crt)
                draw_crt(*cl, kScaledDisplayEntry, have_prev ? kScaledPrevEntry : kScaledDisplayEntry, vp,
                         int(swap_->width()), int(swap_->height()), w, h, display_,
                         beam ? beam_refresh_ : BeamRefresh{});
            else
                draw_box(*cl, kScaledDisplayEntry, vp, int(swap_->width()), int(swap_->height()));
            cl->endPass();
            cl->use(back, rhi::UsePresent);
            cl->timestamp(stamps_.get(), count - 1);
            cl->resolveTimestamps(stamps_.get(), 0, count);
            stamped_ = true;
            last_ = device_->submit(cl);
            if (deferred_) pending_ = true;
            else swap_->present(beam ? rhi::PresentMode::Sync : rhi::PresentMode::NoSync);
            held_ok_ = true, held_scaled_ = true, held_aspect_ = out.aspect;
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool box_resample(const Image& picture, int out_width, int out_height, const Viewport& vp, Image& out,
                      std::string& error) override {
        try {
            settle();
            const std::uint32_t pw = std::uint32_t(picture.width), ph = std::uint32_t(picture.height);
            const std::uint32_t ow = std::uint32_t(out_width), oh = std::uint32_t(out_height);
            rhi::TextureDesc td;
            td.fmt = rhi::Format::RGBA8Unorm;
            td.w = pw;
            td.h = ph;
            td.usage = rhi::UseShaderRead | rhi::UseCopyDst;
            td.name = "box test picture";
            box_src_ = device_->createTexture(td);
            set_->set(kBoxSourceEntry, box_src_.get());
            const rhi::SubresourceLayout in = device_->copyLayout(rhi::Format::RGBA8Unorm, pw, ph, 0);
            const auto up = upload_buffer(in.offset + in.bytes, "box test picture upload");
            for (std::uint32_t y = 0; y < ph; ++y) {
                std::uint8_t* row = up->mapped() + in.offset + std::size_t(y) * in.rowPitch;
                for (std::uint32_t x = 0; x < pw; ++x) {
                    std::memcpy(row + x * 4, &picture.rgb[(std::size_t(y) * pw + x) * 3], 3);
                    row[x * 4 + 3] = 255;
                }
            }
            td.w = ow;
            td.h = oh;
            td.usage = rhi::UseRenderTarget | rhi::UseCopySrc;
            td.name = "box test target";
            const auto dst = device_->createTexture(td);
            const rhi::SubresourceLayout at = device_->copyLayout(rhi::Format::RGBA8Unorm, ow, oh, 0);
            const auto read = readback_buffer(at.offset + at.bytes, "box test readback");

            rhi::CommandList* cl = device_->begin();
            cl->use(box_src_.get(), rhi::UseCopyDst);
            cl->copyBufferToTexture(box_src_.get(), 0, up.get(), in);
            cl->use(box_src_.get(), rhi::UseShaderRead);
            cl->use(dst.get(), rhi::UseRenderTarget);
            rhi::PassDesc pass;
            pass.colors[0].texture = dst.get();
            pass.colors[0].load = rhi::PassDesc::Clear;
            pass.colors[0].clear[3] = 1.0f;  // black
            cl->beginPass(pass);
            draw_box(*cl, kBoxSourceEntry, vp, out_width, out_height);
            cl->endPass();
            cl->use(dst.get(), rhi::UseCopySrc);
            cl->copyTextureToBuffer(read.get(), at, dst.get());
            last_ = device_->submit(cl);
            device_->wait(last_);
            out.width = out_width;
            out.height = out_height;
            out.rgb.resize(std::size_t(ow) * oh * 3);
            const std::uint8_t* base = read->mapped() + at.offset;
            for (std::uint32_t y = 0; y < oh; ++y) {
                const std::uint8_t* row = base + std::size_t(y) * at.rowPitch;
                for (std::uint32_t x = 0; x < ow; ++x) std::memcpy(&out.rgb[(std::size_t(y) * ow + x) * 3], row + x * 4, 3);
            }
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool present_pending(std::string& error) override {
        if (!pending_ || !swap_) return true;
        pending_ = false;
        try {
            const bool beam = display_.mode == kDisplayCrt && display_.subframes > 0;
            swap_->present(beam ? rhi::PresentMode::Sync : rhi::PresentMode::NoSync);
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool wait_refresh(std::int64_t& return_ns, bool& blocked) override {
        blocked = false;
        if (!swap_) return false;
        try {
            rhi::FrameWait w;
            swap_->waitForFrame(100, &w);
            return_ns = w.returnNs, blocked = w.blocked;
            waited_ = true;
            return true;
        } catch (const rhi::Error&) {
            return false;
        }
    }
    void set_beam_refresh(const BeamRefresh& refresh) override { beam_refresh_ = refresh; }

    int output_hdr() override {
        if (!swap_) return -1;
        switch (swap_->outputColour()) {
            case rhi::OutputColour::Hdr: return 1;
            case rhi::OutputColour::Sdr: return 0;
            default: return -1;
        }
    }

    bool present_subframe(const BeamRefresh& refresh, std::string& error) override {
        if (!swap_ || !starget_ || display_.mode != kDisplayCrt) return false;
        try {
            settle();
            if (!waited_) swap_->waitForFrame(100);
            waited_ = false;
            rhi::CommandList* cl = device_->begin();
            rhi::Texture* back = swap_->backBuffer();
            cl->use(starget_.get(), rhi::UseShaderRead);
            cl->use(back, rhi::UseRenderTarget);
            rhi::PassDesc pass;
            pass.colors[0].texture = back;
            pass.colors[0].load = rhi::PassDesc::Clear;
            pass.colors[0].clear[3] = 1.0f;  // black
            cl->beginPass(pass);
            draw_crt(*cl, kScaledDisplayEntry, crt_prev_ ? kScaledPrevEntry : kScaledDisplayEntry, crt_vp_,
                     int(swap_->width()), int(swap_->height()), crt_dots_, crt_lines_, display_, refresh);
            cl->endPass();
            cl->use(back, rhi::UsePresent);
            last_ = device_->submit(cl);
            swap_->present(rhi::PresentMode::Sync);
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool crt_resample(const Image& picture, const Image* prev, int dots, int lines, int out_width, int out_height,
                      const Viewport& vp, const Display& display, const BeamRefresh& refresh, Image& out,
                      std::string& error) override {
        try {
            settle();
            const std::uint32_t pw = std::uint32_t(picture.width), ph = std::uint32_t(picture.height);
            const std::uint32_t ow = std::uint32_t(out_width), oh = std::uint32_t(out_height);
            if (prev && (prev->width != picture.width || prev->height != picture.height)) prev = nullptr;
            rhi::TextureDesc td;
            td.fmt = rhi::Format::RGBA8Unorm;
            td.w = pw;
            td.h = ph;
            td.usage = rhi::UseShaderRead | rhi::UseCopyDst;
            td.name = "crt picture";
            const auto src = device_->createTexture(td);
            td.name = "crt previous picture";
            const auto src_prev = device_->createTexture(td);
            set_->set(kCrtSourceEntry, src.get());
            set_->set(kCrtPrevEntry, src_prev.get());
            const rhi::SubresourceLayout in = device_->copyLayout(rhi::Format::RGBA8Unorm, pw, ph, 0);
            const std::uint64_t second = (in.offset + in.bytes + 65535) & ~std::uint64_t(65535);
            const rhi::SubresourceLayout in_prev = device_->copyLayout(rhi::Format::RGBA8Unorm, pw, ph, second);
            const auto up = upload_buffer(in_prev.offset + in_prev.bytes, "crt pictures upload");
            for (int k = 0; k < 2; ++k) {
                const Image& im = k == 1 && prev ? *prev : picture;
                const rhi::SubresourceLayout& at_k = k == 1 ? in_prev : in;
                for (std::uint32_t y = 0; y < ph; ++y) {
                    std::uint8_t* row = up->mapped() + at_k.offset + std::size_t(y) * at_k.rowPitch;
                    for (std::uint32_t x = 0; x < pw; ++x) {
                        std::memcpy(row + x * 4, &im.rgb[(std::size_t(y) * pw + x) * 3], 3);
                        row[x * 4 + 3] = 255;
                    }
                }
            }
            td.w = ow;
            td.h = oh;
            td.usage = rhi::UseRenderTarget | rhi::UseCopySrc;
            td.name = "crt target";
            const auto dst = device_->createTexture(td);
            const rhi::SubresourceLayout at = device_->copyLayout(rhi::Format::RGBA8Unorm, ow, oh, 0);
            const auto read = readback_buffer(at.offset + at.bytes, "crt readback");
            rhi::CommandList* cl = device_->begin();
            cl->use(src.get(), rhi::UseCopyDst);
            cl->copyBufferToTexture(src.get(), 0, up.get(), in);
            cl->use(src.get(), rhi::UseShaderRead);
            cl->use(src_prev.get(), rhi::UseCopyDst);
            cl->copyBufferToTexture(src_prev.get(), 0, up.get(), in_prev);
            cl->use(src_prev.get(), rhi::UseShaderRead);
            cl->use(dst.get(), rhi::UseRenderTarget);
            rhi::PassDesc pass;
            pass.colors[0].texture = dst.get();
            pass.colors[0].load = rhi::PassDesc::Clear;
            pass.colors[0].clear[3] = 1.0f;  // black
            cl->beginPass(pass);
            draw_crt(*cl, kCrtSourceEntry, kCrtPrevEntry, vp, out_width, out_height, dots, lines, display, refresh);
            cl->endPass();
            cl->use(dst.get(), rhi::UseCopySrc);
            cl->copyTextureToBuffer(read.get(), at, dst.get());
            last_ = device_->submit(cl);
            device_->wait(last_);
            out.width = out_width;
            out.height = out_height;
            out.rgb.resize(std::size_t(ow) * oh * 3);
            const std::uint8_t* base = read->mapped() + at.offset;
            for (std::uint32_t y = 0; y < oh; ++y) {
                const std::uint8_t* row = base + std::size_t(y) * at.rowPitch;
                for (std::uint32_t x = 0; x < ow; ++x) std::memcpy(&out.rgb[(std::size_t(y) * ow + x) * 3], row + x * 4, 3);
            }
            set_->set(kCrtSourceEntry, nullptr);
            set_->set(kCrtPrevEntry, nullptr);
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

    bool present_held(void* hwnd, const Output& out, const Overlay& overlay, std::string& error, Image* shot) override {
        if (!held_ok_ || (held_scaled_ && !starget_) || (!held_scaled_ && !target_)) {
            error = "no picture drawn yet";
            return false;
        }
        try {
            settle();
            swapchain(hwnd, std::uint32_t(std::max(out.width, 1)), std::uint32_t(std::max(out.height, 1)));
            if (!waited_) swap_->waitForFrame(100);
            waited_ = false;
            pending_ = false;  // (a deferred picture was presented before the hold; nothing waits)
            const int W = int(swap_->width()), H = int(swap_->height());
            rhi::CommandList* cl = device_->begin();
            const bool has_overlay = overlay.rgba && overlay.width > 0 && overlay.height > 0;
            if (has_overlay) {
                if (!overlay_tex_ || overlay_w_ != overlay.width || overlay_h_ != overlay.height) {
                    rhi::TextureDesc td;
                    td.fmt = rhi::Format::RGBA8Unorm;
                    td.w = std::uint32_t(overlay.width);
                    td.h = std::uint32_t(overlay.height);
                    td.usage = rhi::UseShaderRead | rhi::UseCopyDst;
                    td.name = "settings menu";
                    overlay_tex_ = device_->createTexture(td);
                    overlay_layout_ = device_->copyLayout(rhi::Format::RGBA8Unorm, td.w, td.h, 0);
                    overlay_up_ = upload_buffer(overlay_layout_.offset + overlay_layout_.bytes, "settings menu upload");
                    set_->set(kOverlayEntry, overlay_tex_.get());
                    overlay_w_ = overlay.width, overlay_h_ = overlay.height;
                }
                for (int y = 0; y < overlay.height; ++y)
                    std::memcpy(overlay_up_->mapped() + overlay_layout_.offset + std::size_t(y) * overlay_layout_.rowPitch,
                                overlay.rgba + std::size_t(y) * std::size_t(overlay.width) * 4,
                                std::size_t(overlay.width) * 4);
                cl->use(overlay_tex_.get(), rhi::UseCopyDst);
                cl->copyBufferToTexture(overlay_tex_.get(), 0, overlay_up_.get(), overlay_layout_);
                cl->use(overlay_tex_.get(), rhi::UseShaderRead);
            }
            rhi::Texture* back = swap_->backBuffer();
            record_held(*cl, back, W, H, overlay, has_overlay);
            std::shared_ptr<rhi::Texture> shot_tex;
            std::shared_ptr<rhi::Buffer> shot_read;
            rhi::SubresourceLayout at{};
            if (shot) {
                rhi::TextureDesc td;
                td.fmt = rhi::Format::RGBA8Unorm;
                td.w = std::uint32_t(W);
                td.h = std::uint32_t(H);
                td.usage = rhi::UseRenderTarget | rhi::UseCopySrc;
                td.name = "settings menu shot";
                shot_tex = device_->createTexture(td);
                at = device_->copyLayout(rhi::Format::RGBA8Unorm, td.w, td.h, 0);
                shot_read = readback_buffer(at.offset + at.bytes, "settings menu shot readback");
                record_held(*cl, shot_tex.get(), W, H, overlay, has_overlay);
                cl->use(shot_tex.get(), rhi::UseCopySrc);
                cl->copyTextureToBuffer(shot_read.get(), at, shot_tex.get());
            }
            cl->use(back, rhi::UsePresent);
            last_ = device_->submit(cl);
            swap_->present(rhi::PresentMode::Sync);
            if (shot) {
                device_->wait(last_);
                shot->width = W, shot->height = H;
                shot->rgb.resize(std::size_t(W) * std::size_t(H) * 3);
                const std::uint8_t* base = shot_read->mapped() + at.offset;
                for (int y = 0; y < H; ++y)
                    for (int x = 0; x < W; ++x)
                        std::memcpy(&shot->rgb[(std::size_t(y) * std::size_t(W) + std::size_t(x)) * 3],
                                    base + std::size_t(y) * at.rowPitch + std::size_t(x) * 4, 3);
            }
            return true;
        } catch (const rhi::Error& e) {
            error = e.what();
            return false;
        }
    }

private:
    // The held picture (present_held, D0006) into `dst` (w x h): the last picture as present() or present_scaled() fitted
    // it (the CRT pass without the beam), then the overlay: the darkening over the whole output, the menu in its rect.
    void record_held(rhi::CommandList& cl, rhi::Texture* dst, int w, int h, const Overlay& overlay, bool has_overlay) {
        rhi::Texture* src = held_scaled_ ? starget_.get() : target_.get();
        cl.use(src, rhi::UseShaderRead);
        cl.use(dst, rhi::UseRenderTarget);
        rhi::PassDesc pass;
        pass.colors[0].texture = dst;
        pass.colors[0].load = rhi::PassDesc::Clear;
        pass.colors[0].clear[3] = 1.0f;  // black
        cl.beginPass(pass);
        const Viewport fit = fit_viewport({w, h, held_aspect_});
        if (held_scaled_) {
            const Viewport vp{std::floor(fit.x + 0.5f), std::floor(fit.y + 0.5f), std::floor(fit.width + 0.5f),
                              std::floor(fit.height + 0.5f)};
            if (display_.mode == kDisplayCrt) {
                Display still = display_;
                still.subframes = 0;
                draw_crt(cl, kScaledDisplayEntry, kScaledDisplayEntry, vp, w, h, crt_dots_, crt_lines_, still, {});
            } else {
                draw_box(cl, kScaledDisplayEntry, vp, w, h);
            }
        } else {
            cl.setViewport({fit.x, fit.y, fit.width, fit.height});
            cl.setScissor({0, 0, std::int32_t(w), std::int32_t(h)});
            cl.setPipeline(blit_.get());
            const std::uint32_t index = set_->baseIndex() + kDisplayEntry;
            cl.setConstants(0, &index, 1);
            cl.draw(3, 0);
        }
        if (has_overlay) {
            cl.setPipeline(overlay_.get());
            cl.setScissor({0, 0, std::int32_t(w), std::int32_t(h)});
            std::uint32_t c[3] = {set_->baseIndex() + kOverlayEntry, 0, 0};
            const float dim = std::clamp(overlay.dim, 0.0f, 1.0f);
            std::memcpy(&c[1], &dim, 4);
            cl.setViewport({0, 0, float(w), float(h)});
            cl.setConstants(0, c, 3);
            cl.draw(3, 0);
            const Viewport r = overlay_rect(w, h, overlay.width, overlay.height);
            c[2] = 1;
            cl.setViewport({r.x, r.y, r.width, r.height});
            cl.setConstants(0, c, 3);
            cl.draw(3, 0);
        }
        cl.endPass();
    }

    // The CRT pass (crt.hlsl) of entry `entry` (and `prev_entry`, the previous field's picture) into `vp` (whole pixels)
    // of the bound w x h target, for a display of `dots` x `lines`.
    void draw_crt(rhi::CommandList& cl, std::uint32_t entry, std::uint32_t prev_entry, const Viewport& vp, int w, int h,
                  int dots, int lines, const Display& d, const BeamRefresh& r) {
        cl.setViewport({vp.x, vp.y, vp.width, vp.height});
        cl.setScissor({0, 0, std::int32_t(w), std::int32_t(h)});
        cl.setPipeline(crt_.get());
        std::uint32_t c[kCrtWords] = {};
        const auto f = [&c](int i, float v) { std::memcpy(&c[i], &v, 4); };
        c[0] = set_->baseIndex() + entry;
        c[1] = set_->baseIndex() + prev_entry;
        f(2, vp.x), f(3, vp.y), f(4, vp.width), f(5, vp.height);
        f(6, float(lines)), f(7, float(dots));
        c[8] = std::uint32_t(std::clamp(d.mask, 0, 3));
        f(9, std::clamp(d.strength, 0.0f, 1.0f));
        f(10, d.subframes), f(11, r.phase), f(12, std::clamp(d.decay, 0.0001f, 0.99f));
        f(13, std::max(r.span, 1.0f)), f(14, std::clamp(d.brightness, 0.0f, 1.0f));
        c[15] = r.index;  // the dither's seed (the beam only)
        c[16] = r.repeat ? 1u : 0u;
        cl.setConstants(0, c, kCrtWords);
        cl.draw(3, 0);
    }

    // The box resample (box.hlsl) of descriptor entry `entry` into `vp` (whole pixels) of the bound w x h target.
    void draw_box(rhi::CommandList& cl, std::uint32_t entry, const Viewport& vp, int w, int h) {
        cl.setViewport({vp.x, vp.y, vp.width, vp.height});
        cl.setScissor({0, 0, std::int32_t(w), std::int32_t(h)});
        cl.setPipeline(box_.get());
        const float rect[4] = {vp.x, vp.y, vp.width, vp.height};
        std::uint32_t constants[5] = {set_->baseIndex() + entry};
        std::memcpy(constants + 1, rect, sizeof rect);
        cl.setConstants(0, constants, 5);
        cl.draw(3, 0);
    }

    // Uploads the VDP2 images and the RBG0 lines of `view` (the upload buffers are free: settle()).
    void upload_vdp2(rhi::CommandList& cl, const Vdp2View& view) {
        std::memcpy(vram_up_->mapped(), view.vram, kVramBytes);
        std::memcpy(cram_up_->mapped(), view.cram, kCramBytes);
        std::memset(regs_up_->mapped(), 0, kRegBuffer);
        std::memcpy(regs_up_->mapped(), view.regs, kRegBytes);
        std::array<RotationLine, kRotationLines> lines{};
        for (int param = 0; param < 2; ++param) {
            rotation_lines(view.regs, view.vram, lines, param);
            std::memcpy(rot_up_->mapped() + std::size_t(param) * sizeof(lines), lines.data(), sizeof(lines));
        }
        upload(cl, vram_.get(), vram_up_.get(), kVramBytes);
        upload(cl, cram_.get(), cram_up_.get(), kCramBytes);
        upload(cl, regs_.get(), regs_up_.get(), kRegBuffer);
        upload(cl, rot_.get(), rot_up_.get(), kRotBytes);
    }

    // The state the bilinear colour layer depends on, beside the VDP1 list (D0005): colour RAM (4 KiB) and the registers
    // the 3D pass resolves a colour with (RAMCTL 0x0e, SPCTL 0xe0, CRAOFB 0xe6 and the priorities 0xf0). FNV-1a over
    // those bytes; the other registers (scrolls, windows) change every field and are not in it.
    static std::uint64_t colour_state(const Vdp2View& view) {
        std::uint64_t h = 0xcbf29ce484222325ull;
        const auto mix = [&h](const std::uint8_t* p, std::uint32_t n) {
            for (std::uint32_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x100000001b3ull;
        };
        if (view.cram) mix(view.cram, kCramBytes);
        if (view.regs) {
            mix(view.regs + 0x0e, 2);
            mix(view.regs + 0xe0, 8);
            mix(view.regs + 0xf0, 8);
        }
        return h;
    }

    // The walk ahead's scene (present_scaled, compose_scaled): the list and its polygons' expansion, walked and prepared
    // in host memory only, so it may run while the GPU still draws the previous picture. `ready`: the wide scene is new.
    struct PreparedScene {
        Vdp1List list;
        bool expand = false;
        bool ready = false;
    };
    // The scale and wide list a picture is drawn with: the framebuffer's own dots behind the display (as vdp2.hlsl's
    // sprite_dot reads them): in the high resolutions (TVMD.HRESO bit 1: 640 / 704 dots) a framebuffer word spans two
    // dots, and in double-density interlace (LSMD 3) with whole frames each framebuffer line shows on two display lines.
    // So the list is drawn at W x H from a (w/2) x (h/2) source in Supra's 704 x 448 title and menus, filling the scaled
    // display. The wide list's copy in VDP1 dots (Vdp1Wide::dot_x) takes the shown display's width (the caller's may be
    // a field late). render_scaled and prepare_scene both come here, so the walk ahead walks what the draw draws.
    struct DrawScale {
        int w = 0, h = 0, margin = 0;
        Vdp1Scale s;
        std::unique_ptr<Vdp1Wide> copy;
        const Vdp1Wide* wide = nullptr;
    };
    DrawScale draw_scale(const Vdp2View& view, int W, int H, const Vdp1Wide* wide) {
        DrawScale d;
        display_size(view.regs, d.w, d.h);
        const std::uint16_t tvmd = std::uint16_t(view.regs[0] << 8 | view.regs[1]);
        const int fx = (tvmd & 2) ? 2 : 1, fy = ((tvmd >> 6) & 3) == 3 ? 2 : 1;
        d.margin = wide ? wide->margin * fx : 0;  // (display dots; Vdp1Wide's are the VDP1's)
        d.s = Vdp1Scale{(d.w + 2 * d.margin) / fx, d.h / fy, W, H};
        d.s.fb_w = std::max(512, (d.w + 2 * d.margin) / fx);
        d.wide = wide;
        if (wide && (wide->width != d.w / fx || wide->dot_x != fx)) {
            d.copy = std::make_unique<Vdp1Wide>(*wide);
            d.copy->width = d.w / fx;
            d.copy->dot_x = fx;
            d.wide = d.copy.get();
        }
        return d;
    }
    // The wide scene of this picture, walked into `scene` when its serial is new (sfb_serial_ is the one drawn): host
    // side only, no GPU state touched.
    void prepare_scene(PreparedScene& scene, const Vdp2View& view, const Vdp1View* vdp1, int W, int H,
                       const Vdp1Wide* wide) {
        scene = PreparedScene{};
        if (!wide || !wide->modern || !vdp1 || !vdp1->vram || wide->serial == sfb_serial_) return;
        const DrawScale d = draw_scale(view, W, H, wide);
        scene.list = walk_vdp1_list_wide(vdp1->vram, d.s, *d.wide);
        scene.expand = prepare_polygons(*d.wide, d.s);
        scene.ready = true;
    }

    // The scaled sprite layer (D0005): `vdp1` drawn at `s` into sfb_, kept on the GPU; redrawn only when the key or
    // the scale changes. False when there is no sprite layer.
    bool scaled_sprites(rhi::CommandList& cl, const Vdp1View* vdp1, std::uint64_t key, const Vdp1Scale& s,
                        const Vdp1Wide* wide = nullptr, PreparedScene* scene = nullptr) {
        if (!vdp1 || !vdp1->vram) return false;
        const int fw = s.fb_width(), fh = s.fb_height();
        const bool same_scale = sfb_ && s.w == sfb_scale_.w && s.h == sfb_scale_.h && s.W == sfb_scale_.W &&
                                s.H == sfb_scale_.H;
        // A wide list is the same when its build (serial), HUD rule and width are (its anchors and HUD grid with it).
        const bool same_wide = wide ? sfb_wide_ && wide->serial != 0 && wide->serial == sfb_serial_ &&
                                          wide->hud == sfb_hud_ && wide->width == sfb_width_
                                    : !sfb_wide_;
        if (same_scale && key == sfb_key_ && same_wide) return true;
        sfb_wide_ = wide != nullptr;
        sfb_serial_ = wide ? wide->serial : 0;
        sfb_hud_ = wide ? wide->hud : 0;
        sfb_width_ = wide ? wide->width : 0;
        if (!sfb_ || fw != sfb_w_ || fh != sfb_h_) {
            rhi::TextureDesc td;
            td.fmt = rhi::Format::R16Uint;
            td.w = std::uint32_t(fw);
            td.h = std::uint32_t(fh);
            td.usage = rhi::UseRenderTarget | rhi::UseShaderRead;
            td.name = "scaled VDP1 framebuffer";
            sfb_ = device_->createTexture(td);
            set_->set(kScaledSpriteEntry, sfb_.get());
            sfb_w_ = fw, sfb_h_ = fh;
        }
        // The modern renderer's 2D screens (no wide list): each command one quad at the output's size (draw_quads).
        const bool quads = !wide && modern_2d_;
        // The bilinear colour layer (D0005): drawn only by the modern passes (draw_quads, draw_modern).
        // With nearest textures it is drawn for the HD shadow alone (D0008 point 12; vdp1m.hlsl kFilterNearest: no
        // colour, the shadow's share in bits 25-30).
        sfb_bi_ = (texture_filter_ != 0 && (quads || (wide && wide->modern))) ||
                  (shadows_ && wide && wide->modern && !wide->casters.empty());
        // (menus and 2D screens: their planes stay as they are)
        sfb_plane_ = sfb_bi_ && texture_filter_ != 0 && plane_filter_ && !quads;
        if (sfb_bi_ && (!col_ || col_w_ != fw || col_h_ != fh)) {
            rhi::TextureDesc td;
            td.fmt = rhi::Format::R32Uint;
            td.w = std::uint32_t(fw);
            td.h = std::uint32_t(fh);
            td.usage = rhi::UseRenderTarget | rhi::UseShaderRead;
            td.name = "VDP1 colour layer";
            col_ = device_->createTexture(td);
            set_->set(kScaledColorEntry, col_.get());
            col_w_ = fw, col_h_ = fh;
        }
        const bool prepared = scene && scene->ready;
        const Vdp1List list = quads    ? Vdp1List{}
                              : prepared ? std::move(scene->list)
                              : wide     ? walk_vdp1_list_wide(vdp1->vram, s, *wide)
                                         : walk_vdp1_list_scaled(vdp1->vram, s);
        const std::uint32_t n = std::uint32_t(list.chunks.size());
        if (n) {
            vdp1_buffer(prims_, list.prims.size() * sizeof(Vdp1Prim), "VDP1 primitives");
            vdp1_buffer(lines_, list.lines.size() * sizeof(Vdp1Line), "VDP1 lines");
            vdp1_buffer(chunks_, list.chunks.size() * sizeof(Vdp1Chunk), "VDP1 chunks");
            std::memcpy(prims_.up->mapped(), list.prims.data(), list.prims.size() * sizeof(Vdp1Prim));
            std::memcpy(lines_.up->mapped(), list.lines.data(), list.lines.size() * sizeof(Vdp1Line));
            std::memcpy(chunks_.up->mapped(), list.chunks.data(), list.chunks.size() * sizeof(Vdp1Chunk));
        }
        std::memcpy(vdp1_vram_up_->mapped(), vdp1->vram, kVramBytes);
        upload(cl, vdp1_vram_.get(), vdp1_vram_up_.get(), kVramBytes);
        if (n) {
            upload(cl, prims_.gpu.get(), prims_.up.get(), list.prims.size() * sizeof(Vdp1Prim));
            upload(cl, lines_.gpu.get(), lines_.up.get(), list.lines.size() * sizeof(Vdp1Line));
            upload(cl, chunks_.gpu.get(), chunks_.up.get(), list.chunks.size() * sizeof(Vdp1Chunk));
        }
        cl.use(sfb_.get(), rhi::UseRenderTarget);
        const float erase = float(vdp1->erase_word);
        const float clear[4] = {erase, erase, erase, erase};
        cl.clearColor(sfb_.get(), clear);
        if (sfb_bi_) {  // (no colour: the VDP2 takes the word's colour where a 2D command or no 3D pass drew it)
            const float none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            cl.use(col_.get(), rhi::UseRenderTarget);
            cl.clearColor(col_.get(), none);
        }
        if (quads) {
            draw_quads(cl, vdp1->vram, s);
        } else if (wide && wide->modern) {
            draw_modern(cl, list, s, prepared ? scene->expand : prepare_polygons(*wide, s));
        } else if (n) {
            rhi::PassDesc pass;
            pass.colors[0].texture = sfb_.get();
            cl.beginPass(pass);
            cl.setViewport({0, 0, float(fw), float(fh)});
            cl.setScissor({0, 0, fw, fh});
            cl.setPipeline(vdp1x_.get());
            const std::int32_t constants[4] = {fw, fh, 0, 0};
            cl.setConstants(0, constants, 4);
            cl.setBuffer(0, vdp1_vram_.get());
            cl.setBuffer(1, prims_.gpu.get());
            cl.setBuffer(2, lines_.gpu.get());
            cl.setBuffer(3, chunks_.gpu.get());
            cl.draw(kVdp1ChunkSteps * 2 * 3, 0, n, 0);
            cl.endPass();
        }
        cl.use(sfb_.get(), rhi::UseShaderRead);
        if (sfb_bi_) cl.use(col_.get(), rhi::UseShaderRead);
        sfb_key_ = key;
        sfb_scale_ = s;
        return true;
    }

    // vs_main maps 30 vertex IDs to a fan of 12 points. Reuse the first ID of each
    // point so the GPU can reuse transformed vertices across triangles. The exact pass
    // collapses each triple to a corner unless kPolyGrow requests expansion there too.
    // The list fallback uses primitive IDs and retains its original draws.
    std::shared_ptr<rhi::Buffer> fan_indices_;
    std::uint32_t fan_capacity_ = 0;
    void ensure_fan_indices(std::uint32_t count) {
        if (count <= fan_capacity_) return;
        static_assert(kVdp1mPolyVertices == 30);
        const auto capacity = std::max(count, std::max(1024u, fan_capacity_ * 2u));
        rhi::BufferDesc d;
        d.bytes = std::uint64_t(capacity) * 36 * sizeof(std::uint32_t);
        d.mem = rhi::Memory::Upload;
        d.usage = rhi::UseIndex;
        d.name = "modern polygon fans";
        auto buffer = device_->createBuffer(d);
        auto* fan = reinterpret_cast<std::uint32_t*>(buffer->mapped());
        auto* quad = fan + capacity * 30u;
        for (std::uint32_t i = 0; i < capacity; ++i) {
            const auto base = i * 30u;
            for (std::uint32_t t = 0; t < 10; ++t) {
                *fan++ = base;
                *fan++ = base + (t == 0 ? 1u : 3u * t - 1u);
                *fan++ = base + 3u * t + 2u;
            }
            // Original non-degenerate triangles use fan points 0,3,6 and 0,6,9
            // up to coincident corners. IDs 5, 14 and 23 select those points.
            for (auto v : {0u, 5u, 14u, 0u, 14u, 23u}) *quad++ = base + v;
        }
        fan_indices_ = std::move(buffer);
        fan_capacity_ = capacity;
    }

    // The polygons drawn, in the order the walk met their anchors (the game's draw order), their clip in framebuffer
    // pixels, into drawn_ (kept storage). Host side only: the walk ahead may run it while the GPU draws the last picture.
    // True when a polygon asks for the exact pass's expansion (kPolyGrow).
    bool prepare_polygons(const Vdp1Wide& wide, const Vdp1Scale& s) {
        std::vector<Vdp1Poly3D>& drawn = drawn_;
        drawn.clear();
        drawn.reserve(wide.polys.size());
        bool expand_exact = false;
        for (const Vdp1Poly3D& p : wide.polys) {
            if (!p.seen) continue;
            expand_exact |= (p.seen & kPolyGrow) != 0;
            Vdp1Poly3D q = p;
            q.clip[0] = scaled_edge(p.native_clip[0], s.W, s.w);
            q.clip[1] = scaled_edge(p.native_clip[1], s.H, s.h);
            q.clip[2] = scaled_edge(p.native_clip[2] + 1, s.W, s.w) - 1;
            q.clip[3] = scaled_edge(p.native_clip[3] + 1, s.H, s.h) - 1;
            drawn.push_back(q);
        }
        const auto by_order = [](const Vdp1Poly3D& a, const Vdp1Poly3D& b) { return a.order < b.order; };
        if (!std::is_sorted(drawn.begin(), drawn.end(), by_order)) std::stable_sort(drawn.begin(), drawn.end(), by_order);
        // The HD shadow's casters (D0008 point 12) as Poly records after the drawn polygons, never drawn themselves
        // (vdp1m.hlsl shadow_level reads them by Frame::caster_base), kCasterRecords each: to_local's rows in
        // corner[0..2], the footprint (x0, x1, z0, z1) in corner[3], the plane's height in `focal`, the strength in
        // `cx`, the quads' count in `shadow`; then the quads two a record, corner[2j..2j+1] = (x, z) of A, B and C, D.
        casters_ = 0;
        if (shadows_)
            for (const Vdp1Caster& c : wide.casters) {
                Vdp1Poly3D q{};
                for (int r = 0; r < 3; ++r)
                    for (int k = 0; k < 4; ++k) q.corner[r][k] = c.to_local[r][k];
                q.corner[3][0] = c.x0, q.corner[3][1] = c.x1, q.corner[3][2] = c.z0, q.corner[3][3] = c.z1;
                q.focal = c.y, q.cx = c.strength;
                q.shadow = std::uint32_t(std::clamp(c.quads, 0, kShadowQuads));
                drawn.push_back(q);
                for (int r = 1; r < kCasterRecords; ++r) {
                    Vdp1Poly3D o{};
                    for (int h = 0; h < 2; ++h) {
                        const int j = (r - 1) * 2 + h;
                        if (j >= kShadowQuads) break;
                        for (int k = 0; k < 4; ++k) {
                            o.corner[h * 2 + k / 2][(k & 1) * 2] = c.quad[j][k][0];
                            o.corner[h * 2 + k / 2][(k & 1) * 2 + 1] = c.quad[j][k][1];
                        }
                    }
                    drawn.push_back(o);
                }
                casters_ += kCasterRecords;
            }
        else
            for (Vdp1Poly3D& p : drawn) p.shadow = 0;
        return expand_exact;
    }

    // The modern renderer's sprite layer (D0005 decision 8), into sfb_ (erased): the 2D commands before the first 3D
    // one, the 3D polygons with depth (vdp1m.hlsl), then the other 2D commands over them. `list` holds the 2D
    // commands only (the modern wide walk), its primitives and lines already uploaded; prepare_polygons filled drawn_.
    void draw_modern(rhi::CommandList& cl, const Vdp1List& list, const Vdp1Scale& s, bool expand_exact) {
        const int fw = s.fb_width(), fh = s.fb_height();
        const std::uint64_t zbytes = std::uint64_t(fw) * std::uint64_t(fh) * 4;
        ensure_zbuf(zbytes);
        const auto& drawn = drawn_;
        // (the casters after the drawn polygons are uploaded with them, not drawn: prepare_polygons)
        const std::uint32_t np = std::uint32_t(drawn.size() - std::min<std::size_t>(casters_, drawn.size()));
        if (np) {
            vdp1_buffer(polys_, drawn.size() * sizeof(Vdp1Poly3D), "modern polygons");
            std::memcpy(polys_.up->mapped(), drawn.data(), drawn.size() * sizeof(Vdp1Poly3D));
            upload(cl, polys_.gpu.get(), polys_.up.get(), drawn.size() * sizeof(Vdp1Poly3D));
        }
        if (np && !lists_) ensure_fan_indices(np);
        last_polys_ = np;
        const std::uint32_t n = std::uint32_t(list.chunks.size());
        const std::uint32_t split = std::uint32_t(std::min<std::size_t>(list.split_chunk, n));
        if (lists_ && np) ensure_frags(std::uint64_t(fw) * std::uint64_t(fh));
        cl.use(zbuf_.get(), rhi::UseShaderWrite);
        if (lists_ && np) cl.use(frags_.get(), rhi::UseShaderWrite);
        // The bilinear pass (D0005): its colour target and pipelines, the VDP2's colour RAM and registers bound.
        const bool bi = sfb_bi_;
        rhi::PassDesc pass;
        pass.colors[0].texture = sfb_.get();
        if (bi) pass.colors[1].texture = col_.get();
        cl.beginPass(pass);
        cl.setScissor({0, 0, fw, fh});
        ModernConstants constants{float(s.w), float(s.h), std::uint32_t(fw), modern_depth_tolerance(),1,
                                  std::uint32_t(frag_capacity_), std::uint32_t(zbytes), np};
        const auto three_d = [&](rhi::Pipeline* pipe) {
            cl.setPipeline(pipe);
            cl.setConstants(0, &constants, kModernConstants);
            cl.setBuffer(0, vdp1_vram_.get());
            cl.setBuffer(1, np ? polys_.gpu.get() : vdp1_vram_.get());
            cl.setBuffer(0, zbuf_.get(), 0, true);
            cl.setBuffer(1, frags_ ? frags_.get() : zbuf_.get(), 0, true);
            if (bi) {
                cl.setBuffer(2, cram_.get());
                cl.setBuffer(3, regs_.get());
                const FilterConstants f = filter_constants();
                cl.setConstants(1, &f, 2);
            }
        };
        if (np && !lists_) {  // the depth buffer cleared (far)
            cl.setViewport({0, 0, float(fw), float(fh)});
            three_d(pick(bi, vdp1m_clear_, bi_clear_));
            cl.draw(3, 0);
        }
        const auto two_d = [&](std::uint32_t first, std::uint32_t count) {
            if (!count) return;
            cl.setViewport({0, 0, float(fw), float(fh)});
            cl.setPipeline(pick(bi, vdp1x_, bi_2d_));
            const std::int32_t constants[4] = {fw, fh, 0, 0};
            cl.setConstants(0, constants, 4);
            cl.setBuffer(0, vdp1_vram_.get());
            cl.setBuffer(1, prims_.gpu.get());
            cl.setBuffer(2, lines_.gpu.get());
            cl.setBuffer(3, chunks_.gpu.get(), std::uint64_t(first) * sizeof(Vdp1Chunk));
            cl.draw(kVdp1ChunkSteps * 2 * 3, 0, count, 0);
        };
        two_d(0, split);
        if (np && lists_) {  // the fallback: the same two passes into the lists, then resolved (vdp1m.hlsl)
            draw_lists(cl, constants, three_d, 0, np * kVdp1mPolyVertices, fw, fh, s, bi);
        } else if (np && bi) {
            // The exact fragments replace the backing ones wherever they survive, whatever the depth. So they are drawn
            // first and mark their pixels in a depth buffer (1); the backing pass then shades only the pixels no exact
            // fragment reached (depth 0: the gap pipeline tests Equal, before its shading). Each pass keeps the painter
            // order and the ROV depth rules, so the pixels and words are those of backing-then-exact.
            cl.endPass();
            if (!coverage_ || coverage_w_ != fw || coverage_h_ != fh) {
                rhi::TextureDesc td;
                td.w = std::uint32_t(fw);
                td.h = std::uint32_t(fh);
                td.fmt = rhi::Format::D32F;
                td.usage = rhi::UseDepthStencil;
                td.name = "exact sprite coverage";
                coverage_ = device_->createTexture(td);
                coverage_w_ = fw;
                coverage_h_ = fh;
            }
            cl.use(coverage_.get(), rhi::UseDepthStencil);
            auto covered = pass;
            covered.depth = coverage_.get();
            covered.depthLoad = rhi::PassDesc::Clear;  // (cleared to 0: the gap pass's depth)
            cl.beginPass(covered);
            cl.setScissor({0, 0, fw, fh});
            cl.setIndexBuffer(fan_indices_.get(), 0, fan_capacity_ * 36u * 4u);
            cl.setViewport({0, 0, float(s.W), float(s.H), 1, 1});  // (exact fragments write depth 1)
            constants.grow = 0;
            three_d(bi_cover_.get());
            if (expand_exact) cl.drawIndexed(np * kVdp1mPolyVertices, 0, 0);
            else cl.drawIndexed(np * 6u, fan_capacity_ * kVdp1mPolyVertices, 0);
            cl.setViewport({0, 0, float(s.W), float(s.H), 0, 0});  // (the gap pass's fragments at depth 0)
            constants.grow = 1;
            three_d(bi_gap_.get());
            cl.drawIndexed(np * kVdp1mPolyVertices, 0, 0);
            cl.endPass();
            cl.beginPass(pass);
            cl.setScissor({0, 0, fw, fh});
        } else if (np) {  // the backing pass (grown), then the exact pass over it (vdp1m.hlsl)
            cl.setViewport({0, 0, float(s.W), float(s.H)});
            cl.setIndexBuffer(fan_indices_.get(), 0, fan_capacity_ * 36u * 4u);
            three_d(pick(bi, vdp1m_, bi_rov_));
            cl.drawIndexed(np * kVdp1mPolyVertices, 0, 0);
            constants.grow = 0;
            three_d(pick(bi, vdp1m_, bi_rov_));
            // Ungrown, only the quad's two triangles can cover pixels unless a polygon asks for expansion.
            if (expand_exact) cl.drawIndexed(np * kVdp1mPolyVertices, 0, 0);
            else cl.drawIndexed(np * 6u, fan_capacity_ * kVdp1mPolyVertices, 0);
        }
        two_d(split, n - split);
        cl.endPass();
        if (np && lists_) read_lists(cl, zbytes);
        // (The sliver scan is a diagnostic over the word's depth; it has no bilinear pass.)
        if (np && vdp1m_scan_ && !lists_ && !bi) {  // the sliver scan (SPE_SLIVER_SCAN): counted on the GPU, read at the next picture
            cl.storageBarrier(zbuf_.get());
            cl.beginPass(pass);
            struct {
                std::uint32_t fb_width, kx, ky, counters, width, height;
            } sc{std::uint32_t(fw), std::uint32_t((s.W + s.w - 1) / s.w), std::uint32_t((s.H + s.h - 1) / s.h),
                 std::uint32_t(zbytes), std::uint32_t(s.W), std::uint32_t(s.H)};
            cl.setScissor({0, 0, fw, fh});
            cl.setViewport({0, 0, 1, 1});
            cl.setPipeline(vdp1m_scan_reset_.get());
            cl.setConstants(0, &sc, 6);
            cl.setBuffer(0, zbuf_.get(), 0, true);
            cl.draw(3, 0);
            cl.endPass();
            cl.storageBarrier(zbuf_.get());
            cl.beginPass(pass);
            cl.setViewport({0, 0, float(s.W), float(s.H)});
            cl.setPipeline(vdp1m_scan_.get());
            cl.setConstants(0, &sc, 6);
            cl.setBuffer(0, zbuf_.get(), 0, true);
            cl.draw(3, 0);
            cl.endPass();
            cl.use(zbuf_.get(), rhi::UseCopySrc);
            cl.copyBuffer(scan_read_.get(), 0, zbuf_.get(), zbytes, 8);
            scan_pending_ = true;
        }
    }

    // The modern renderer's 2D screen (D0005 decision 8), into sfb_ (erased): the list's commands as quads in list
    // order (walk_vdp1_list_quads, vdp1m.hlsl without depth), at the picture's own size.
    void draw_quads(rhi::CommandList& cl, const std::uint8_t* vram, const Vdp1Scale& s) {
        const int fw = s.fb_width(), fh = s.fb_height();
        const std::uint64_t zbytes = std::uint64_t(fw) * std::uint64_t(fh) * 4;
        ensure_zbuf(zbytes);  // (bound, not used by 2D commands)
        std::vector<Vdp1Poly3D>& q = quads_;
        walk_vdp1_list_quads(vram, q, quad_models_.empty() ? nullptr : &quad_models_);
        std::uint32_t first_3d = std::uint32_t(q.size());
        for (std::uint32_t i = 0; i < q.size(); ++i)
            if ((q[i].seen & kPoly2D) == 0) {
                first_3d = i;
                break;
            }
        const bool has_3d = first_3d < q.size();
        for (Vdp1Poly3D& p : q) {
            p.clip[0] = scaled_edge(p.native_clip[0], s.W, s.w);
            p.clip[1] = scaled_edge(p.native_clip[1], s.H, s.h);
            p.clip[2] = scaled_edge(p.native_clip[2] + 1, s.W, s.w) - 1;
            p.clip[3] = scaled_edge(p.native_clip[3] + 1, s.H, s.h) - 1;
        }
        const std::uint32_t np = std::uint32_t(q.size());
        last_polys_ = np;
        if (!np) return;
        vdp1_buffer(polys_, q.size() * sizeof(Vdp1Poly3D), "modern polygons");
        std::memcpy(polys_.up->mapped(), q.data(), q.size() * sizeof(Vdp1Poly3D));
        upload(cl, polys_.gpu.get(), polys_.up.get(), q.size() * sizeof(Vdp1Poly3D));
        const bool lists = lists_ && has_3d;
        if (lists) ensure_frags(std::uint64_t(fw) * std::uint64_t(fh));
        cl.use(zbuf_.get(), rhi::UseShaderWrite);
        if (lists) cl.use(frags_.get(), rhi::UseShaderWrite);
        const bool bi = sfb_bi_;
        rhi::PassDesc pass;
        pass.colors[0].texture = sfb_.get();
        if (bi) pass.colors[1].texture = col_.get();
        cl.beginPass(pass);
        cl.setScissor({0, 0, fw, fh});
        cl.setViewport({0, 0, float(s.W), float(s.H)});
        ModernConstants constants{float(s.w), float(s.h), std::uint32_t(fw), modern_depth_tolerance(),0,
                                  std::uint32_t(frag_capacity_), std::uint32_t(zbytes), 0};
        // The polygons are bound from `first_poly` on: SV_VertexID counts from 0 in every draw (it does not include the
        // draw's first vertex in D3D12), so a draw of the commands from the first model on reads them through the
        // buffer's offset, never by a first vertex (D0005, worker AO: the name entry's letters and car after the
        // first model were drawn as the list's first commands again, and the rest never).
        std::uint64_t first_poly = 0;
        const auto bind = [&](rhi::Pipeline* pipe) {
            cl.setPipeline(pipe);
            cl.setConstants(0, &constants, kModernConstants);
            cl.setBuffer(0, vdp1_vram_.get());
            cl.setBuffer(1, polys_.gpu.get(), first_poly * sizeof(Vdp1Poly3D));
            cl.setBuffer(0, zbuf_.get(), 0, true);
            cl.setBuffer(1, frags_ ? frags_.get() : zbuf_.get(), 0, true);
            if (bi) {
                cl.setBuffer(2, cram_.get());
                cl.setBuffer(3, regs_.get());
                const FilterConstants f = filter_constants();
                cl.setConstants(1, &f, 2);
            }
        };
        // 2D commands need no depth: the pipeline without a rasterizer-ordered view draws them in either path.
        const std::uint32_t v0 = first_3d * kVdp1mPolyVertices;
        bind(pick(bi, vdp1m_flat_, bi_flat_));
        if (v0) cl.draw(v0, 0);
        first_poly = first_3d;  // (the binds below: the commands from the first model on)
        const std::uint32_t rest = (np - first_3d) * kVdp1mPolyVertices;
        if (has_3d && lists) {
            // The 3D models (menu_models) in the fallback: the backing and exact passes (the 2D commands after the
            // first model among them, in list order) into the lists, resolved.
            draw_lists(cl, constants, bind, 0, rest, fw, fh, s, bi);
        } else if (has_3d) {
            // The 3D models (menu_models) as the 3D pass draws: the 2D commands before the first, the depth cleared,
            // the backing pass (grown; 2D commands skip it), then the rest exact in list order.
            cl.setViewport({0, 0, float(fw), float(fh)});
            bind(pick(bi, vdp1m_clear_, bi_clear_));
            cl.draw(3, 0);
            cl.setViewport({0, 0, float(s.W), float(s.H)});
            constants.grow = 1;
            bind(pick(bi, vdp1m_, bi_rov_));
            cl.draw(rest, 0);
            constants.grow = 0;
            bind(pick(bi, vdp1m_, bi_rov_));
            cl.draw(rest, 0);
        }
        cl.endPass();
        if (lists) read_lists(cl, zbytes);
    }

    // The fallback's depth (vdp1m.hlsl VDP1M_LISTS), inside the caller's pass: the lists emptied, the backing and the
    // exact pass of vertices [first, first + count) appended, then each pixel's fragments replayed in draw order into
    // the framebuffer. `bind` sets a pipeline with the vdp1m layout's buffers and `constants`.
    template <class Bind>
    void draw_lists(rhi::CommandList& cl, ModernConstants& constants, const Bind& bind, std::uint32_t first,
                    std::uint32_t count, int fw, int fh, const Vdp1Scale& s, bool bi) {
        cl.setViewport({0, 0, float(fw), float(fh)});
        bind(pick(bi, vdp1m_lists_clear_, bi_lists_clear_));
        cl.draw(3, 0);
        cl.storageBarrier(zbuf_.get());  // the heads and counters cleared before any fragment joins
        cl.setViewport({0, 0, float(s.W), float(s.H)});
        constants.grow = 1;
        bind(pick(bi, vdp1m_lists_, bi_lists_));
        cl.draw(count, first);
        constants.grow = 0;
        bind(pick(bi, vdp1m_lists_, bi_lists_));
        cl.draw(count, first);
        cl.storageBarrier(zbuf_.get());
        cl.storageBarrier(frags_.get());
        cl.setViewport({0, 0, float(fw), float(fh)});
        bind(pick(bi, vdp1m_resolve_, bi_resolve_));
        cl.draw(3, 0);
    }

    // The fallback's counters to the readback (collect_lists reads them once the GPU is done).
    void read_lists(rhi::CommandList& cl, std::uint64_t zbytes) {
        cl.use(zbuf_.get(), rhi::UseCopySrc);
        cl.copyBuffer(lists_read_.get(), 0, zbuf_.get(), zbytes, 16);
        lists_pending_ = true;
    }

    // The fallback's fragments: room for at least `pixels` x kFragmentsPerPixel, or what the last picture needed.
    void ensure_frags(std::uint64_t pixels) {
        const std::uint64_t want = std::max(pixels * kFragmentsPerPixel, frag_need_);
        if (frags_ && frag_capacity_ >= want) return;
        rhi::BufferDesc d;
        // (the colours' 4 bytes always: the colour pass runs for the HD shadow with nearest textures too)
        d.bytes = want * (kFragmentBytes + kFragmentColourBytes);
        d.mem = rhi::Memory::Gpu;
        d.usage = rhi::UseShaderWrite | rhi::UseShaderRead;
        d.name = "depth fallback fragments";
        frags_ = device_->createBuffer(d);
        frag_capacity_ = want;
    }

    // The fallback's counters of the last picture (the GPU is done with it): its fragments, and the size the buffer
    // must grow to when they did not fit. True when they did not (the picture is short of them).
    bool collect_lists() {
        if (!lists_pending_) return false;
        lists_pending_ = false;
        std::uint32_t c[3] = {};
        std::memcpy(c, lists_read_->mapped(), sizeof c);
        ++depth_.pictures;
        depth_.fragments += c[0];
        depth_.max_fragments = std::max<std::uint64_t>(depth_.max_fragments, c[0]);
        depth_.max_per_pixel = std::max<std::uint64_t>(depth_.max_per_pixel, c[1]);
        depth_.slow_pixels += c[2];
        if (c[0] <= frag_capacity_) return false;
        ++depth_.overflows;
        frag_need_ = std::uint64_t(c[0]) + std::uint64_t(c[0]) / 4;
        return true;
    }

    void ensure_zbuf(std::uint64_t zbytes) {
        if (zbuf_ && zbuf_bytes_ >= zbytes + 16) return;
        rhi::BufferDesc d;
        d.bytes = zbytes + 16;  // (the sliver scan's counters after the depth)
        d.mem = rhi::Memory::Gpu;
        d.usage = rhi::UseShaderWrite | rhi::UseShaderRead | rhi::UseCopySrc;
        d.name = "modern depth";
        zbuf_ = device_->createBuffer(d);
        zbuf_bytes_ = zbytes + 16;
    }

    // The sliver scan's counts of the last picture (settle() waited for it).
    void collect_scan() {
        if (!scan_pending_) return;
        scan_pending_ = false;
        std::uint32_t c[2] = {};
        std::memcpy(c, scan_read_->mapped(), sizeof c);
        ++scan_.fields;
        scan_.holes += c[0];
        scan_.through += c[1];
        scan_.fields_with += (c[0] + c[1]) != 0;
        scan_.max = std::max<std::uint64_t>(scan_.max, std::uint64_t(c[0]) + c[1]);
    }

    // Records the scaled picture of `view` over `vdp1` into starget_ (W x H).
    void render_scaled(rhi::CommandList& cl, const Vdp2View& view, const Vdp1View* vdp1, std::uint64_t key, int W, int H,
                       const Vdp1Wide* wide = nullptr, bool profile = false, PreparedScene* scene = nullptr) {
        const DrawScale d = draw_scale(view, W, H, wide);
        const int w = d.w, h = d.h, margin = d.margin;
        const Vdp1Scale s = d.s;
        wide = d.wide;
        // The VDP2 first: the bilinear 3D pass reads its colour RAM and registers, and its colours are part of the key
        // (colour_state; the nearest picture depends on the word alone, so its key is the list's).
        upload_vdp2(cl, view);
        const std::uint64_t skey = texture_filter_ != 0 ? key ^ colour_state(view) : key;
        const bool sprites = scaled_sprites(cl, vdp1, skey, s, wide, scene);
        if (profile) cl.timestamp(stamps_.get(), 1);
        if (!starget_ || W != starget_w_ || H != starget_h_) {
            rhi::TextureDesc td;
            td.fmt = rhi::Format::RGBA8Unorm;
            td.w = std::uint32_t(W);
            td.h = std::uint32_t(H);
            td.usage = rhi::UseRenderTarget | rhi::UseShaderRead | rhi::UseCopySrc;
            td.name = "scaled VDP2 display";
            starget_ = device_->createTexture(td);
            set_->set(kScaledDisplayEntry, starget_.get());
            starget_layout_ = device_->copyLayout(rhi::Format::RGBA8Unorm, td.w, td.h, 0);
            starget_read_.reset();  // (made by compose_scaled when a picture is read back; play never needs it)
            starget_w_ = W, starget_h_ = H;
        }
        if (wide) {
            std::memset(hud_grid_up_->mapped(), 0xff, kHudGridBytes);
            if (wide->hud_grid.size() * 4 == kHudGridBytes)
                std::memcpy(hud_grid_up_->mapped(), wide->hud_grid.data(), kHudGridBytes);
            upload(cl, hud_grid_.get(), hud_grid_up_.get(), kHudGridBytes);
        }
        cl.use(starget_.get(), rhi::UseRenderTarget);
        rhi::PassDesc pass;
        pass.colors[0].texture = starget_.get();
        cl.beginPass(pass);
        cl.setViewport({0, 0, float(W), float(H)});
        cl.setScissor({0, 0, W, H});
        // (The bilinear compositions take the colour layer's heap index and the sky plane's filter as their last
        // constants.)
        const std::uint32_t colour_index = set_->baseIndex() + kScaledColorEntry;
        const std::uint32_t plane = sfb_plane_ ? 1u : 0u;
        if (wide) {
            cl.setPipeline(pick(sfb_bi_, vdp2w_, vdp2wc_));
            const std::uint32_t constants[14] = {sprites ? 1u : 0u, set_->baseIndex() + kScaledSpriteEntry,
                                                 std::uint32_t(W), std::uint32_t(H), std::uint32_t(w + 2 * margin),
                                                 std::uint32_t(h), std::uint32_t(sfb_w_), std::uint32_t(sfb_h_),
                                                 std::uint32_t(margin), std::uint32_t(w), wide->vdp2_hud_layers,
                                                 std::uint32_t(wide->hud), colour_index, plane};
            cl.setConstants(0, constants, sfb_bi_ ? 14 : 12);
            cl.setBuffer(5, hud_grid_.get());
        } else {
            cl.setPipeline(pick(sfb_bi_, vdp2x_, vdp2xc_));
            const std::uint32_t constants[10] = {sprites ? 1u : 0u, set_->baseIndex() + kScaledSpriteEntry,
                                                 std::uint32_t(W), std::uint32_t(H), std::uint32_t(w), std::uint32_t(h),
                                                 std::uint32_t(sfb_w_), std::uint32_t(sfb_h_), colour_index, plane};
            cl.setConstants(0, constants, sfb_bi_ ? 10 : 8);
        }
        cl.setBuffer(0, vram_.get());
        cl.setBuffer(1, cram_.get());
        cl.setBuffer(2, regs_.get());
        cl.setBuffer(4, rot_.get());
        cl.draw(3, 0);
        cl.endPass();
    }

    std::shared_ptr<rhi::Buffer> gpu_buffer(std::uint64_t bytes, const char* name) {
        rhi::BufferDesc d;
        d.bytes = bytes;
        d.mem = rhi::Memory::Gpu;
        d.usage = rhi::UseShaderRead | rhi::UseCopyDst;
        d.name = name;
        return device_->createBuffer(d);
    }
    std::shared_ptr<rhi::Buffer> upload_buffer(std::uint64_t bytes, const char* name) {
        rhi::BufferDesc d;
        d.bytes = bytes;
        d.mem = rhi::Memory::Upload;
        d.name = name;
        return device_->createBuffer(d);
    }
    std::shared_ptr<rhi::Buffer> readback_buffer(std::uint64_t bytes, const char* name) {
        rhi::BufferDesc d;
        d.bytes = bytes;
        d.mem = rhi::Memory::Readback;
        d.name = name;
        return device_->createBuffer(d);
    }

    // The GPU is done with the last list: the upload buffers may be written and the descriptors changed.
    void settle() {
        if (last_) device_->wait(last_);
        collect_scan();
        // An overflow grows the buffer for the next picture (this one was shown short) and draws the sprite layer
        // again, also when the next field's list is the same.
        if (collect_lists()) sfb_key_ = ~std::uint64_t(0);
    }

    static void upload(rhi::CommandList& cl, rhi::Buffer* dst, rhi::Buffer* src, std::uint64_t bytes) {
        cl.use(dst, rhi::UseCopyDst);
        cl.copyBuffer(dst, 0, src, 0, bytes);
        cl.use(dst, rhi::UseShaderRead);
    }

    // A GPU buffer and its upload buffer, grown in powers of two.
    struct Growing {
        std::shared_ptr<rhi::Buffer> gpu, up;
        std::uint64_t capacity = 0;
    };
    void vdp1_buffer(Growing& b, std::uint64_t bytes, const char* name) {
        if (b.gpu && bytes <= b.capacity) return;
        std::uint64_t capacity = 64 * 1024;
        while (capacity < bytes) capacity *= 2;
        b.gpu = gpu_buffer(capacity, name);
        b.up = upload_buffer(capacity, name);
        b.capacity = capacity;
    }

    // The composed display (w x h from TVMD), its shader view and its readback.
    void target(int w, int h) {
        if (target_ && w == target_w_ && h == target_h_) return;
        rhi::TextureDesc td;
        td.fmt = rhi::Format::RGBA8Unorm;
        td.w = std::uint32_t(w);
        td.h = std::uint32_t(h);
        td.usage = rhi::UseRenderTarget | rhi::UseShaderRead | rhi::UseCopySrc;
        td.name = "VDP2 display";
        target_ = device_->createTexture(td);
        set_->set(kDisplayEntry, target_.get());
        target_layout_ = device_->copyLayout(rhi::Format::RGBA8Unorm, td.w, td.h, 0);
        target_read_ = readback_buffer(target_layout_.offset + target_layout_.bytes, "VDP2 display readback");
        target_w_ = w;
        target_h_ = h;
    }

    // Records the VDP2 display of `view` into target_ (w x h from TVMD). The upload buffers are free (settle()).
    void render(rhi::CommandList& cl, const Vdp2View& view, int& w, int& h) {
        display_size(view.regs, w, h);
        target(w, h);
        std::memcpy(vram_up_->mapped(), view.vram, kVramBytes);
        std::memcpy(cram_up_->mapped(), view.cram, kCramBytes);
        std::memset(regs_up_->mapped(), 0, kRegBuffer);
        std::memcpy(regs_up_->mapped(), view.regs, kRegBytes);
        std::array<RotationLine, kRotationLines> lines{};
        for (int param = 0; param < 2; ++param) {
            rotation_lines(view.regs, view.vram, lines, param);
            std::memcpy(rot_up_->mapped() + std::size_t(param) * sizeof(lines), lines.data(), sizeof(lines));
        }
        upload(cl, vram_.get(), vram_up_.get(), kVramBytes);
        upload(cl, cram_.get(), cram_up_.get(), kCramBytes);
        upload(cl, regs_.get(), regs_up_.get(), kRegBuffer);
        upload(cl, rot_.get(), rot_up_.get(), kRotBytes);
        if (view.sprite) {
            std::uint8_t* base = sprite_up_->mapped() + sprite_layout_.offset;
            for (std::uint32_t y = 0; y < kSpriteH; ++y)
                std::memcpy(base + std::size_t(y) * sprite_layout_.rowPitch, view.sprite + std::size_t(y) * kSpriteW,
                            kSpriteW * 2);
            cl.use(sprite_.get(), rhi::UseCopyDst);
            cl.copyBufferToTexture(sprite_.get(), 0, sprite_up_.get(), sprite_layout_);
        }
        cl.use(sprite_.get(), rhi::UseShaderRead);
        cl.use(target_.get(), rhi::UseRenderTarget);
        rhi::PassDesc pass;
        pass.colors[0].texture = target_.get();  // (every dot is written: no clear)
        cl.beginPass(pass);
        cl.setViewport({0, 0, float(w), float(h)});
        cl.setScissor({0, 0, w, h});
        cl.setPipeline(vdp2_.get());
        const std::uint32_t constants[4] = {view.sprite ? 1u : 0u, set_->baseIndex() + kSpriteEntry, 0, 0};
        cl.setConstants(0, constants, 4);
        cl.setBuffer(0, vram_.get());
        cl.setBuffer(1, cram_.get());
        cl.setBuffer(2, regs_.get());
        cl.setBuffer(4, rot_.get());
        cl.draw(3, 0);
        cl.endPass();
    }

    // The window's swap chain at w x h: made on first use or for another window, resized when the output size changes.
    void swapchain(void* hwnd, std::uint32_t w, std::uint32_t h) {
        if (swap_ && hwnd == hwnd_) {
            if (swap_->width() != w || swap_->height() != h) swap_->resize(w, h);
            return;
        }
        swap_.reset();
        waited_ = false;  // (a new chain's own wait)
        rhi::SwapchainDesc d;
        d.nativeWindow = hwnd;
        d.width = w;
        d.height = h;
        d.bufferCount = 2;
        d.maxLatency = 1;
        swap_ = rhi::Swapchain::create(*device_, d);
        hwnd_ = hwnd;
    }

    std::unique_ptr<rhi::Device> device_;
    std::shared_ptr<rhi::Pipeline> vdp2_, vdp1_, blit_;
    // Scaled drawing (D0005)
    std::shared_ptr<rhi::Pipeline> vdp2x_, vdp1x_, blit_linear_, vdp2w_, box_;
    std::shared_ptr<rhi::Texture> sfb_, starget_, box_src_;
    // The display (D0005): crt_ (crt.hlsl), the settings, the last picture's viewport and display size (for the beam
    // simulation's refreshes), the previous field's picture; deferral of the swap chain's present (the steady present).
    std::shared_ptr<rhi::Pipeline> crt_;
    // The settings menu's hold (D0006): the last picture's kind and aspect, the overlay's pipeline and picture.
    bool held_ok_ = false, held_scaled_ = false;
    double held_aspect_ = 4.0 / 3.0;
    std::shared_ptr<rhi::Pipeline> overlay_;
    std::shared_ptr<rhi::Texture> overlay_tex_;
    std::shared_ptr<rhi::Buffer> overlay_up_;
    rhi::SubresourceLayout overlay_layout_{};
    int overlay_w_ = 0, overlay_h_ = 0;
    Display display_;
    Viewport crt_vp_;
    int crt_lines_ = 224, crt_dots_ = 320;
    bool crt_prev_ = false, deferred_ = false, pending_ = false;
    // The beam simulation: the presenter's wait_refresh took the next present's frame-latency wait; the refresh
    // present_scaled draws (set_beam_refresh).
    bool waited_ = false;
    BeamRefresh beam_refresh_;
    std::shared_ptr<rhi::Texture> sprev_;
    int sprev_w_ = 0, sprev_h_ = 0;
    int sfb_w_ = 0, sfb_h_ = 0, starget_w_ = 0, starget_h_ = 0;
    std::uint64_t sfb_key_ = ~0ull;
    Vdp1Scale sfb_scale_;
    bool sfb_wide_ = false;
    std::uint64_t sfb_serial_ = 0;
    int sfb_hud_ = 0, sfb_width_ = 0;
    // The modern renderer (D0005 decision 8)
    std::shared_ptr<rhi::Pipeline> vdp1m_, vdp1m_clear_;  // (null without rasterizer-ordered views)
    std::shared_ptr<rhi::Pipeline> vdp1m_flat_, vdp1m_lists_, vdp1m_lists_clear_, vdp1m_resolve_;
    // The bilinear pass's pipelines (D0005; the same roles as above, with the colour target; null without ROVs for the
    // two that need them), and the bilinear compositions.
    std::shared_ptr<rhi::Pipeline> bi_flat_, bi_rov_, bi_clear_, bi_lists_, bi_lists_clear_, bi_resolve_, bi_2d_;
    std::shared_ptr<rhi::Pipeline> bi_cover_, bi_gap_;  // the filtered ROV draw's exact coverage and gap passes (draw_modern)
    std::shared_ptr<rhi::Texture> coverage_;            // D32F: 1 where an exact fragment survived
    int coverage_w_ = 0, coverage_h_ = 0;
    std::shared_ptr<rhi::Pipeline> vdp2xc_, vdp2wc_;
    // The texture filter (D0005 `[video] texture_filter`): 0 nearest, 1 bilinear, 2 anisotropic (at most anisotropy_
    // taps). sfb_bi_: the sprite layer of the current picture was drawn filtered (its colour layer col_ is valid);
    // sfb_plane_: it is a 3D picture (draw_modern), whose sky plane the composition filters too.
    int texture_filter_ = 0, anisotropy_ = 8;
    bool sfb_bi_ = false, sfb_plane_ = false;
    // Developer switches for comparisons (D0005, worker AK). The particles (dust, puffs) stay nearest in a
    // filtered picture (owner, 2026-12-04: "keep dust nearest, filter the rest"); SPE_DUST_FILTER=1 filters them
    // too. SPE_PLANE_FILTER=0 leaves the sky plane unfiltered.
    const bool dust_filter_ = [] {
        const char* v = std::getenv("SPE_DUST_FILTER");
        return v && v[0] == '1';
    }();
    const bool plane_filter_ = env_switch("SPE_PLANE_FILTER");
    // The filtered cut-out edges dithered over a pixel (D0005 "props that wiggle"): off by default (the plain
    // half-coverage outline), SPE_EDGE_DITHER=1 for the owner to judge.
    const bool edge_dither_ = [] {
        const char* v = std::getenv("SPE_EDGE_DITHER");
        return v && v[0] == '1';
    }();
    static bool env_switch(const char* name) {
        const char* v = std::getenv(name);
        return !(v && v[0] == '0');
    }
    // vdp1m.hlsl cbuffer Filter (b1, the filtered pass only): the most taps a pixel takes (1: bilinear), flags.
    struct FilterConstants {
        std::uint32_t max_taps, flags;  // flags bit 0: the particles (dust, puffs) filtered; bit 1: the edge dither
    };
    FilterConstants filter_constants() const {
        return {texture_filter_ == 2 ? std::uint32_t(anisotropy_) : 1u,
                (dust_filter_ ? 1u : 0u) | (edge_dither_ ? 2u : 0u) | (texture_filter_ == 0 ? 4u : 0u)};
    }
    // The HD shadow (set_shadows; D0008 point 12): casters_ Poly records follow the drawn ones in drawn_.
    bool shadows_ = false;
    std::size_t casters_ = 0;
    std::shared_ptr<rhi::Texture> col_;
    int col_w_ = 0, col_h_ = 0;
    // The pipeline the pass uses: the bilinear one when the pass draws the colour target too.
    static rhi::Pipeline* pick(bool bi, const std::shared_ptr<rhi::Pipeline>& nearest,
                               const std::shared_ptr<rhi::Pipeline>& bilinear) {
        return bi ? bilinear.get() : nearest.get();
    }
    std::shared_ptr<rhi::Buffer> zbuf_;
    // The depth path (D0005 `[video] depth`): the fallback's lists in use, its fragments, their counters' readback.
    bool has_rov_ = false, lists_ = false, rov_refused_said_ = false;
    std::shared_ptr<rhi::Buffer> frags_, lists_read_;
    std::uint64_t frag_capacity_ = 0, frag_need_ = 0;
    bool lists_pending_ = false;
    DepthStats depth_;
    bool modern_2d_ = false;           // set_modern_2d: 2D screens as quads (draw_quads)
    std::vector<Vdp1Poly3D> quads_;    // draw_quads' commands (kept for its capacity)
    std::vector<Vdp1Poly3D> quad_models_;  // set_quad_models
    std::shared_ptr<rhi::Pipeline> vdp1m_scan_, vdp1m_scan_reset_;  // (SPE_SLIVER_SCAN only)
    std::shared_ptr<rhi::Buffer> scan_read_;
    bool scan_pending_ = false;
    SliverScan scan_;
    std::uint64_t zbuf_bytes_ = 0;
    Growing polys_;
    std::uint32_t last_polys_ = 0;
    std::vector<Vdp1Poly3D> drawn_;  // prepare_polygons' polygons (kept storage, draw_modern draws them)
    std::shared_ptr<rhi::TimestampSet> stamps_;  // present_scaled's GPU time
    std::FILE* profile_ = nullptr;               // SUPRA_GPU_LOG
    unsigned long long profile_picture_ = 0;
    bool stamped_ = false;
    double last_gpu_ms_ = -1.0;

public:
    double last_gpu_ms() const override { return last_gpu_ms_; }
    void set_display(const Display& d) override { display_ = d; }
    void set_deferred_present(bool on) override { deferred_ = on; }
    SliverScan sliver_scan() const override { return scan_; }
    void reset_sliver_scan() override { scan_ = {}; }
    void set_modern_2d(bool on) override {
        if (on != modern_2d_) sfb_key_ = ~std::uint64_t(0);  // (the sprite layer drawn again)
        modern_2d_ = on;
    }
    void set_texture_filter(int filter, int anisotropy) override {
        anisotropy = std::clamp(anisotropy, 2, 16);
        if (filter == texture_filter_ && anisotropy == anisotropy_) return;
        texture_filter_ = filter;
        anisotropy_ = anisotropy;
        sfb_key_ = ~std::uint64_t(0);  // (the sprite layer drawn again, filtered or not)
    }
    void set_shadows(bool on) override {
        if (on == shadows_) return;
        shadows_ = on;
        sfb_key_ = ~std::uint64_t(0);  // (the sprite layer drawn again)
    }
    void set_depth_mode(int mode) override {
        bool lists = mode == kDepthFallback || !has_rov_;
        if (mode == kDepthRov && !has_rov_ && !rov_refused_said_) {
            std::fprintf(stderr, "video: depth = rov, but the adapter has no rasterizer-ordered views: the fallback draws\n");
            rov_refused_said_ = true;
        }
        if (lists != lists_) sfb_key_ = ~std::uint64_t(0);  // (the sprite layer drawn again)
        lists_ = lists;
        depth_.path = lists ? kDepthFallback : kDepthRov;
    }
    DepthStats depth_stats() const override {
        DepthStats d = depth_;
        d.capacity = frag_capacity_;
        return d;
    }
    void set_quad_models(const std::vector<Vdp1Poly3D>& models) override {
        if (models.size() != quad_models_.size() ||
            (!models.empty() && std::memcmp(models.data(), quad_models_.data(), models.size() * sizeof(Vdp1Poly3D))))
            sfb_key_ = ~std::uint64_t(0);  // (the sprite layer drawn again)
        quad_models_ = models;
    }

private:
    rhi::SubresourceLayout starget_layout_;
    std::shared_ptr<rhi::Buffer> starget_read_;
    std::shared_ptr<rhi::Buffer> vram_, cram_, regs_, rot_, vram_up_, cram_up_, regs_up_, rot_up_;
    std::shared_ptr<rhi::Buffer> hud_grid_, hud_grid_up_;
    std::shared_ptr<rhi::Texture> sprite_;
    rhi::SubresourceLayout sprite_layout_;
    std::shared_ptr<rhi::Buffer> sprite_up_;
    std::shared_ptr<rhi::DescriptorSet> set_;
    std::shared_ptr<rhi::Texture> target_;
    rhi::SubresourceLayout target_layout_;
    std::shared_ptr<rhi::Buffer> target_read_;
    int target_w_ = 0, target_h_ = 0;
    // VDP1
    std::shared_ptr<rhi::Buffer> vdp1_vram_, vdp1_vram_up_;
    Growing prims_, lines_, chunks_;
    std::shared_ptr<rhi::Texture> fb_;
    rhi::SubresourceLayout fb_layout_;
    std::shared_ptr<rhi::Buffer> fb_read_;
    // Window output
    std::unique_ptr<rhi::Swapchain> swap_;
    void* hwnd_ = nullptr;
    std::uint64_t last_ = 0;  // the fence of the last list submitted
};

}  // namespace

std::unique_ptr<Renderer> Renderer::create(bool warp, std::string& error) {
    auto r = std::make_unique<D3D12Renderer>();
    if (!r->init(warp, error)) return nullptr;
    return r;
}

}  // namespace spe::gfx
