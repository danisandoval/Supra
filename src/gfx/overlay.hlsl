// The settings menu's overlay (D0006), blended over the output after its last pass while the menu holds the game: mode 0
// darkens (black at `dim`), mode 1 draws the menu's picture (straight alpha, point-sampled) into the viewport. The
// vertex shader is blit.hlsl's (one triangle over the viewport). Never drawn while the menu is closed.
#include "rhi/shaders/rhi_heap.hlsli"
#include "rhi/shaders/rhi_samplers.hlsli"

cbuffer Overlay : register(b0) {
    uint src_index;
    float dim;
    uint mode;
};

struct V {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 ps_overlay(V i) : SV_Target {
    if (mode == 0) return float4(0.0, 0.0, 0.0, dim);
    Texture2D<float4> src = gHeapFloat4[src_index];
    return src.Sample(gPointClamp, i.uv);
}
