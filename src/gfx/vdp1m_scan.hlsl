// The modern renderer's sliver scan (a diagnostic, off unless SPE_SLIVER_SCAN is set): reads the 3D pass's depth
// buffer (vdp1m.hlsl) after the pass and counts the pixels that look through a crack in a surface. A pixel counts when
// its nearest nearer surface above and below it within one native dot (or left and right of it) lie at depths that
// agree within a quarter, and it shows either nothing (`holes`: the sky behind) or a surface more than 5% farther
// (`through`). Thin gaps between objects count too: sky through tree foliage dominates `holes`, and `through` also
// counts a far road row seen between near ones in the same colour (SPE_SLIVER_SCAN=v paints the counted pixels).
// The scan compares runs; it does not prove a picture clean.

RWByteAddressBuffer zbuf : register(u0);  // depth (float per pixel), then the counters at `counters`

cbuffer Scan : register(b0) {
    uint fb_width;   // the depth buffer's row, in pixels
    uint kx, ky;     // one native dot, in pixels (rounded up)
    uint counters;   // byte offset of the two counters (holes, through)
    uint width, height;  // the picture, in pixels
};

static const float kFar = 1.0e38;

// (The backing pass's depth is stored negated: a gap it fills counts as covered.)
float depth_at(int2 p) { return abs(asfloat(zbuf.Load((uint(p.y) * fb_width + uint(p.x)) * 4u))); }

// The nearest surface nearer than `d` by 5% along `step` within `k` pixels (kFar if none).
float nearer(int2 p, int2 step, uint k, float d, int2 size) {
    for (uint i = 1u; i <= k; ++i) {
        int2 q = p + step * int(i);
        if (any(q < 0) || any(q >= size)) return kFar;
        float e = depth_at(q);
        if (e < d * 0.95 - 0.5) return e;
    }
    return kFar;
}

bool crack(int2 p, int2 step, uint k, float d, int2 size) {
    float a = nearer(p, step, k, d, size), b = nearer(p, -step, k, d, size);
    if (a >= kFar || b >= kFar) return false;
    return abs(a - b) < 0.25 * max(a, b);
}

float4 vs_scan(uint vid : SV_VertexID) : SV_Position {
    float2 uv = float2((vid << 1) & 2u, vid & 2u);
    return float4(uv * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
}

// Run over the picture's viewport (width x height), colour not written.
uint ps_scan(float4 pos : SV_Position) : SV_Target {
    int2 p = int2(pos.xy);
    int2 size = int2(width, height);
    float d = depth_at(p);
    bool far = d >= kFar;
    if (crack(p, int2(0, 1), ky, d, size) || crack(p, int2(1, 0), kx, d, size)) {
        zbuf.InterlockedAdd(counters + (far ? 0u : 4u), 1u);
        return far ? 0xfc00u : 0x83e0u;  // (SPE_SLIVER_SCAN=v paints them: blue sky, green farther surface)
    }
    discard;
    return 0u;
}

// The counters' reset: one pixel (the viewport is 1 x 1).
uint ps_scan_reset(float4 pos : SV_Position) : SV_Target {
    zbuf.Store2(counters, uint2(0u, 0u));
    return 0u;
}
