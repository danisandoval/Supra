// The native video output (CLAUDE.md: VDP1/VDP2 drawn on the GPU, not emulated chips). The renderer is a pure
// function of a video snapshot: the same code draws the port's live devices and snapshots built from oracle
// dumps. Direct3D 12 through src/rhi (hardware, or WARP for deterministic tests); the host owns the window and passes
// its handle and output size.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace spe::gfx {

struct Vdp1Wide;  // vdp1_list.h
struct Vdp1Poly3D;  // vdp1_list.h

// What the VDP2 shows, as the Saturn holds it (big-endian bytes).
struct Vdp2View {
    const std::uint8_t* regs = nullptr;  // 0x120 bytes of registers (0x25F80000)
    const std::uint8_t* vram = nullptr;  // 512 KiB (0x25E00000)
    const std::uint8_t* cram = nullptr;  // 4 KiB (0x25F00000)
    // The VDP1 framebuffer the VDP2 shows: 512 x 256 16-bit words in display order (host order), or null for no
    // sprite layer.
    const std::uint16_t* sprite = nullptr;
};

// What the VDP1 draws from.
struct Vdp1View {
    const std::uint8_t* vram = nullptr;  // 512 KiB command tables, textures and lookup tables (0x25C00000)
    std::uint16_t erase_word = 0;        // EWDR: the framebuffer is erased to this before drawing
};

// The VDP1 framebuffer: 512 x 256 16-bit words, row-major.
constexpr int kVdp1FbWidth = 512, kVdp1FbHeight = 256;

// An RGB image, 8 bits per channel, rows top to bottom.
struct Image {
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgb;
};

// Where a picture is shown (D0004): the output's size in pixels (the window's back buffer) and the display aspect
// the picture is fitted at, width / height (4:3 = the Saturn's TV; 0 or less = fill the whole output). The rest of
// the output is black (letterbox or pillarbox). The host passes these; the renderer asks the window nothing.
struct Output {
    int width = 0;
    int height = 0;
    double aspect = 4.0 / 3.0;
};

// The rectangle a picture takes in an output: the largest one of `out.aspect` that fits, centred (the whole output
// for fill). Floating point, as the viewport takes it.
struct Viewport {
    float x = 0, y = 0, width = 0, height = 0;
};
Viewport fit_viewport(const Output& out);

// Output size from TVMD (HRESO, VRESO); double-density interlace (LSMD 3) doubles the lines, both fields woven into
// one picture (the sprite layer line-doubled while the VDP1 draws whole frames, vdp2.hlsl sprite_dot). Single-density
// interlace is not modelled.
void display_size(const std::uint8_t* vdp2_regs, int& width, int& height);

// The internal resolution of the scaled picture (D0005): 0 = original (the 1.0 path, the default), N in 1..8 = the
// display size times N (1x: the enhanced picture at the display's own size, for the CRT display), kResolutionWindow = about the picture's rectangle in the output (fit_viewport): present_scaled
// draws it at the nearest whole multiple of the display and box-resamples it into that rectangle.
// (Read from spe.ini by host::parse_resolution.)
constexpr int kResolutionOriginal = 0, kResolutionWindow = -1, kResolutionMaxFactor = 8;
// The scaled picture's size for a display of w x h dots shown in `out`: at least the display size, at most 8 times it.
void scaled_size(int resolution, int w, int h, const Output& out, int& W, int& H);

// How the scaled picture reaches the output (D0005, `[video] display`; worker AQ 2026-12-04): sharp (the box resample,
// box.hlsl) or crt (crt.hlsl: scanlines, a phosphor mask, glow; and with `subframes` the beam simulation). Only the
// enhanced picture (a resolution other than original).
constexpr int kDisplaySharp = 0, kDisplayCrt = 1;
constexpr int kCrtMaskNone = 0, kCrtMaskAperture = 1, kCrtMaskSlot = 2, kCrtMaskShadow = 3;
struct Display {
    int mode = kDisplaySharp;
    int mask = kCrtMaskAperture;
    float strength = 0.7f;  // 0..1: the depth of the scanlines and the mask
    // The beam simulation: display refreshes a field, Nf = T_field / T_refresh (4.004 at 240 Hz, 2.002 at 120 Hz; a
    // fraction, host::BeamClock); 0 off.
    float subframes = 0.0f;
    float decay = 0.3f;     // the simulated phosphor's light left after one refresh
    float brightness = 1.0f;  // the beam's gain on the linear picture (crt_beam_brightness / 100; only with the beam)
};

// One refresh of the beam simulation (host::BeamClock::Refresh): its start in the field and the refreshes of light it
// shows; `repeat` when the display showed the refresh before it twice (one missed refresh with the integer lock: the
// shader takes that light off this one's); `index`, the refresh's number, seeds the dither (D0005 "CRT beam, integer
// lock", worker AT): never time, so shots repeat.
struct BeamRefresh {
    float phase = 0.0f, span = 1.0f;
    bool repeat = false;
    std::uint32_t index = 0;
};

struct SliverScan {
    std::uint64_t fields = 0, holes = 0, through = 0, fields_with = 0, max = 0;
};

// The modern renderer's depth path (D0005, `[video] depth`): auto (rov when the device has rasterizer-ordered views,
// else fallback), rov, fallback (per-pixel fragment lists replayed in draw order: the same picture without ROVs).
constexpr int kDepthAuto = 0, kDepthRov = 1, kDepthFallback = 2;

// What the fallback did over the pictures it drew: its fragments (per picture: the most; all), the most in one pixel,
// pixels sorted the slow way (over the local array), pictures whose fragments overflowed the buffer (drawn short and
// drawn again, or for present a field late, with the grown buffer), the buffer's size in fragments.
struct DepthStats {
    int path = kDepthRov;  // the one in use: kDepthRov or kDepthFallback
    std::uint64_t pictures = 0, fragments = 0, max_fragments = 0, max_per_pixel = 0, slow_pixels = 0, overflows = 0;
    std::uint64_t capacity = 0;
};

class Renderer {
public:
    virtual ~Renderer() = default;
    // warp: Microsoft's software rasterizer (same output on every machine), else the hardware adapter.
    static std::unique_ptr<Renderer> create(bool warp, std::string& error);
    // Composes the VDP2 display (with the sprite layer) into `out`.
    virtual bool compose(const Vdp2View& view, Image& out, std::string& error) = 0;
    // Erases the framebuffer and draws the command list into it; `fb` receives the words (kVdp1FbWidth x
    // kVdp1FbHeight). `primitives` (optional) receives how many primitives were drawn.
    virtual bool draw_vdp1(const Vdp1View& view, std::vector<std::uint16_t>& fb, std::string& error,
                           int* primitives = nullptr) = 0;
    // Composes the VDP2 display and shows it in the window `hwnd` (an HWND) whose back buffer is `out.width` x
    // `out.height`, in fit_viewport(out), point-sampled, black around it. Presents without waiting for vertical
    // blank: the caller paces fields.
    virtual bool present(void* hwnd, const Vdp2View& view, const Output& out, std::string& error) = 0;

    // The scaled picture (D0005): the VDP1 list `vdp1` (null: no sprite layer; `view.sprite` is ignored) drawn at
    // scale on the GPU and kept there (redrawn when `vdp1_key` or the size changes), and the VDP2 composed at W x H.
    // compose_scaled reads the picture back; present_scaled shows it in the window like present, box-resampled into
    // fit_viewport(out) (whole pixels; src/gfx/box.hlsl), at `resolution` (scaled_size; `window`: the nearest whole
    // multiple of the display).
    // With `wide` (D0005, enhanced mode only): the widescreen picture, the display `wide->margin` dots wider on each
    // side (W is then the scaled size of that wider display; present_scaled fits it at out.aspect).
    virtual bool compose_scaled(const Vdp2View& view, const Vdp1View* vdp1, std::uint64_t vdp1_key, int W, int H,
                                Image& out, std::string& error, const Vdp1Wide* wide = nullptr) = 0;
    virtual bool present_scaled(void* hwnd, const Vdp2View& view, const Vdp1View* vdp1, std::uint64_t vdp1_key,
                                int resolution, const Output& out, std::string& error,
                                const Vdp1Wide* wide = nullptr) = 0;
    // The box resample alone (tests, D0005): `picture` box-resampled into `vp` (whole pixels) of an out_width x
    // out_height target, black around it, read back into `out`. The same pass present_scaled ends with (box.hlsl).
    // The GPU time of the last present_scaled picture before this one, in ms (-1 when unknown): for the frame log.
    virtual double last_gpu_ms() const { return -1.0; }
    // The modern renderer's sliver scan (vdp1m_scan.hlsl; only with SPE_SLIVER_SCAN set): the 3D pictures scanned,
    // their crack pixels (sky through a surface, a farther surface through it), the pictures with any, the most in one.
    virtual SliverScan sliver_scan() const { return {}; }
    virtual void reset_sliver_scan() {}
    // The modern renderer (D0005 decision 8): scaled pictures without a wide list (2D screens, menus) draw the VDP1's
    // commands as quads at the picture's own size (present_scaled: the viewport's size with `window`), not as dots.
    virtual void set_modern_2d(bool) {}
    // With set_modern_2d: the 3D models of the next 2D screen (app::menu_models; sorted by anchor), drawn with depth in
    // place of their commands.
    virtual void set_quad_models(const std::vector<Vdp1Poly3D>&) {}
    // The depth path of the modern renderer (kDepth*). rov on a device without rasterizer-ordered views takes the
    // fallback (said once on stderr).
    virtual void set_depth_mode(int) {}
    // The modern renderer's texture filter (D0005, `[video] texture_filter`): 0 nearest (the default picture), 1
    // bilinear (the 3D pass resolves and filters the texels' colours; vdp1m.hlsl), 2 anisotropic (bilinear taps along
    // the pixel footprint's long axis, at most `anisotropy` of them, 2..16). Bilinear and anisotropic also filter the
    // sky plane (RBG0) of the 3D pictures (vdp2.hlsl VDP2_PLANE_FILTER). No effect with the saturn renderer.
    virtual void set_texture_filter(int, int anisotropy = 8) { (void)anisotropy; }
    // The HD shadow (D0008 point 12, `[video] shadow = hd`): the 3D pass darkens the course under each car by the
    // wide build's casters (Vdp1Wide::casters, vdp1m.hlsl shadow_level). Off: the receivers' masks are ignored.
    virtual void set_shadows(bool) {}
    virtual DepthStats depth_stats() const { return {}; }
    // The display (kDisplay*, D0005): what present_scaled ends with. Sharp by default.
    virtual void set_display(const Display&) {}
    // The steady present (D0005): with deferral on, present_scaled records and submits its picture but leaves the swap
    // chain's present to present_pending(), which the presenter calls at a fixed time after the field's deadline.
    virtual void set_deferred_present(bool) {}
    virtual bool present_pending(std::string& error) { (void)error; return true; }
    // The beam simulation (display crt with subframes > 0; D0005 "CRT beam, rework"): the display is the clock, one vsynced
    // present a refresh. wait_refresh is the frame-latency wait before a refresh's present, done by the presenter so that
    // it knows the flip: `blocked` when it waited (then `return_ns`, steady_clock nanoseconds since its epoch, is the flip
    // of the present before), false when the swap chain took the frame at once; the next present does not wait again.
    // False when there is no swap chain yet (the next present waits itself). set_beam_refresh: the refresh
    // present_scaled draws (BeamRefresh, from host::BeamClock). present_subframe: the last present_scaled picture again
    // at that refresh; only the CRT pass is drawn.
    virtual bool wait_refresh(std::int64_t& return_ns, bool& blocked) {
        (void)return_ns, blocked = false;
        return false;
    }
    virtual void set_beam_refresh(const BeamRefresh&) {}
    virtual bool present_subframe(const BeamRefresh& refresh, std::string& error) {
        (void)refresh, (void)error;
        return false;
    }
    // Whether the display the window is on outputs HDR (Windows HDR on: the compositor maps SDR into it and Auto HDR may
    // remap it, so the beam's light no longer adds up row by row): 1 HDR, 0 SDR, -1 unknown (no swap chain yet, or the
    // system cannot say). Through the RHI (rhi::Swapchain::outputColour; D0005 "CRT beam, integer lock").
    virtual int output_hdr() { return -1; }
    // The CRT pass alone (shots, D0005): `picture` (a display of `dots` x `lines` at any whole scale) through crt.hlsl
    // into `vp` of an out_width x out_height output, as present_scaled draws it with `display`; `prev` (may be null:
    // `picture`) is the previous field's picture for the beam simulation at `refresh`.
    virtual bool crt_resample(const Image& picture, const Image* prev, int dots, int lines, int out_width,
                              int out_height, const Viewport& vp, const Display& display, const BeamRefresh& refresh,
                              Image& out, std::string& error) {
        (void)picture, (void)prev, (void)dots, (void)lines, (void)out_width, (void)out_height, (void)vp, (void)display;
        (void)refresh, (void)out;
        error = "no CRT pass";
        return false;
    }
    virtual bool box_resample(const Image& picture, int out_width, int out_height, const Viewport& vp, Image& out,
                              std::string& error) = 0;

    // The settings menu's hold (D0006): the last picture present() or present_scaled() drew, shown again without a new
    // composition (the CRT pass without the beam), in the window as it is now (`out`'s size; its aspect is ignored, the
    // picture keeps its own), the whole output darkened by `overlay.dim`, then `overlay` over it. Presents with vsync.
    // With `shot`: the same output also read back into it. False when nothing was drawn yet. No effect on the pictures
    // that follow (present() and present_scaled() draw no overlay).
    struct Overlay {
        int width = 0, height = 0;
        const std::uint8_t* rgba = nullptr;  // width x height, straight alpha, rows top to bottom
        float dim = 0.5f;                    // 0..1: the darkening of the picture under it
    };
    virtual bool present_held(void* hwnd, const Output& out, const Overlay& overlay, std::string& error,
                              Image* shot = nullptr) {
        (void)hwnd, (void)out, (void)overlay, (void)shot;
        error = "no held picture";
        return false;
    }
};

// The rectangle the settings menu's overlay takes in an output: the largest whole multiple of width x height that fits,
// centred (scaled down, keeping its shape, when even 1x does not fit).
Viewport overlay_rect(int out_width, int out_height, int width, int height);

// Writes a binary PPM (P6): readable by PIL and image viewers, no image library needed.
bool write_ppm(const std::string& path, const Image& image);

}  // namespace spe::gfx
