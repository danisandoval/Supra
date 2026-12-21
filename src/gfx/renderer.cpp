// What the renderer computes on the CPU, apart from any graphics API: the output fit, the display size from TVMD, PPM
// files. The renderer itself is src/gfx/renderer_d3d12.cpp.
#include "gfx/renderer.h"

#include <algorithm>
#include <cstdio>

namespace spe::gfx {

namespace {

std::uint16_t be16(const std::uint8_t* p) { return std::uint16_t(p[0] << 8 | p[1]); }

}  // namespace

Viewport fit_viewport(const Output& out) {
    const float ow = float(out.width), oh = float(out.height);
    if (out.aspect <= 0 || ow <= 0 || oh <= 0) return {0, 0, ow, oh};
    float vw = ow, vh = oh;
    const float a = float(out.aspect);
    if (ow > oh * a) vw = oh * a;  // wider than the picture: pillarbox
    else vh = ow / a;              // taller: letterbox
    return {(ow - vw) / 2, (oh - vh) / 2, vw, vh};
}

void display_size(const std::uint8_t* vdp2_regs, int& width, int& height) {
    const std::uint16_t tvmd = be16(vdp2_regs);
    static const int widths[4] = {320, 352, 640, 704};
    static const int heights[4] = {224, 240, 256, 256};
    width = widths[tvmd & 3];
    height = heights[(tvmd >> 4) & 3];
    // Double-density interlace (LSMD 3: Supra's title and menus, TVMD 0x80C3): the two fields' lines woven into one
    // picture of twice the lines, as the oracle shows it (704 x 448); the scroll screens are read at every line.
    if (((tvmd >> 6) & 3) == 3) height *= 2;
}

void scaled_size(int resolution, int w, int h, const Output& out, int& W, int& H) {
    W = w, H = h;
    if (resolution >= 1) {
        W = w * std::min(resolution, kResolutionMaxFactor);
        H = h * std::min(resolution, kResolutionMaxFactor);
    } else if (resolution == kResolutionWindow) {
        const Viewport fit = fit_viewport(out);
        W = int(fit.width + 0.5f), H = int(fit.height + 0.5f);
    }
    W = std::clamp(W, w, w * kResolutionMaxFactor);
    H = std::clamp(H, h, h * kResolutionMaxFactor);
}

Viewport overlay_rect(int out_width, int out_height, int width, int height) {
    if (width <= 0 || height <= 0 || out_width <= 0 || out_height <= 0) return {0, 0, 0, 0};
    const int k = std::min(out_width / width, out_height / height);
    if (k < 1) return fit_viewport({out_width, out_height, double(width) / double(height)});
    const int w = width * k, h = height * k;
    return {float((out_width - w) / 2), float((out_height - h) / 2), float(w), float(h)};
}

bool write_ppm(const std::string& path, const Image& image) {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    std::fprintf(f, "P6\n%d %d\n255\n", image.width, image.height);
    const bool ok = std::fwrite(image.rgb.data(), 1, image.rgb.size(), f) == image.rgb.size();
    return std::fclose(f) == 0 && ok;
}

}  // namespace spe::gfx
