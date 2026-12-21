// Window output on Direct3D 12: one triangle over the viewport, the composed display point-sampled (the static sampler s0
// of every src/rhi layout is point, clamp). The display texture is reached through the descriptor heap at `src_index`.
#include "rhi/shaders/rhi_heap.hlsli"
#include "rhi/shaders/rhi_samplers.hlsli"

cbuffer Blit : register(b0) {
    uint src_index;
};

struct V {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

V vs_blit(uint id : SV_VertexID) {
    V o;
    float2 uv = float2((id << 1) & 2u, id & 2u);
    o.pos = float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.uv = uv;
    return o;
}

float4 ps_blit(V i) : SV_Target {
    Texture2D<float4> src = gHeapFloat4[src_index];
#ifdef BLIT_LINEAR
    return float4(src.Sample(gLinearClamp, i.uv).rgb, 1.0);  // the scaled picture (D0005), filtered to the viewport
#else
    return float4(src.Sample(gPointClamp, i.uv).rgb, 1.0);
#endif
}
