// The scaled picture to the window (D0005, the enhanced mode): one box-filter resample, as Kamata's 2D layer reaches
// its output (Kamata docs/behaviour/render-layer2d.md 2.1, render/post/shaders/box_resolve.hlsli): the picture is drawn
// at a whole multiple of the display, so each display dot is a whole block, and each window pixel takes the average of
// the picture pixels its footprint covers, weighted by the covered length. A block border costs one blend across the
// one window pixel that straddles it and no picture pixel is skipped, so a one-dot line keeps its width on every row
// (the bilinear blit it replaces skipped or doubled pixels at ratios between whole numbers). The vertex stage is
// blit.hlsl's vs_blit over the viewport.
#include "rhi/shaders/rhi_heap.hlsli"
cbuffer Box : register(b0) {
    uint src_index;
    float view_x, view_y, view_w, view_h;  // the viewport the picture fills (window pixels)
};

struct V {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

#define BOX_MAX_TAPS 10

struct Taps {
    int first;
    uint count;
    float weight[BOX_MAX_TAPS];
};

// The source pixels covered by [start, start + length) over a picture `size` pixels long (Kamata's boxTaps; a longer
// footprint is shortened about its centre).
Taps box_taps(float start, float length, float size) {
    Taps t;
    t.first = 0;
    t.count = 0;
    [unroll] for (uint z = 0; z < BOX_MAX_TAPS; ++z) t.weight[z] = 0.0;
    const float longest = BOX_MAX_TAPS - 1;
    if (length > longest) {
        start += (length - longest) * 0.5;
        length = longest;
    }
    const float from = max(start, 0.0), to = min(start + length, size);
    if (to <= from) return t;
    t.first = (int)floor(from);
    t.count = min((uint)((int)ceil(to) - t.first), (uint)BOX_MAX_TAPS);
    for (uint i = 0; i < t.count; ++i) {
        const float p = (float)(t.first + (int)i);
        t.weight[i] = (min(start + length, p + 1.0) - max(start, p)) / length;
    }
    return t;
}

float4 ps_box(V i) : SV_Target {
    Texture2D<float4> src = gHeapFloat4[src_index];
    float sw, sh;
    src.GetDimensions(sw, sh);
    const float2 step = float2(sw / view_w, sh / view_h);  // picture pixels in one window pixel
    const float2 corner = i.pos.xy - 0.5 - float2(view_x, view_y);
    const Taps across = box_taps(corner.x * step.x, step.x, sw);
    const Taps down = box_taps(corner.y * step.y, step.y, sh);
    float3 sum = 0.0;
    for (uint y = 0; y < down.count; ++y) {
        float3 row = 0.0;
        for (uint x = 0; x < across.count; ++x)
            row += across.weight[x] * src.Load(int3(across.first + (int)x, down.first + (int)y, 0)).rgb;
        sum += down.weight[y] * row;
    }
    return float4(sum, 1.0);
}
