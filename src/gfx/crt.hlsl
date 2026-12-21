// The CRT display (D0005, `[video] display = crt`; worker AQ, 2026-12-04): the presenter's last pass when the display is
// crt, in place of box.hlsl. It reads the internal picture (1x or 2x, RGBA8 as composed) and draws, at the output's size,
// the picture as a CRT shows it. Written for Stratos from the general description of the technique (an energy-preserving
// Gaussian beam per scanline whose width grows with the beam current, a phosphor mask at the output's pixel grid, a
// little glow); no third-party shader's code. Shader Model 6.5. No curvature (owner, 2026-12-04).
//
// Light is added in linear light: the picture is decoded with gamma 2.2 and encoded back at the end.
//
// Scanlines. `lines` is the display's own line count (224 or 240), whatever the picture's height: each line is one beam
// pass; at 2x a line is the average of its two rows (the linear sampler at the line's centre). The beam's vertical
// profile is a Gaussian of unit area (sigma in line pitches), so the light of a line does not depend on its width; the
// output pixel takes the profile's integral over its own height (erf), so lines are even at any pitch (no point
// sampling). Its width grows with the line's brightness, per gun: dark lines are thin with black gaps, bright ones fill
// them. Horizontally the beam is a Gaussian over the display's dots (`dots` across the picture).
//
// Mask. Phosphors at the output's pixel grid (whole periods, so no moire against the pixels): aperture grille (RGB stripes),
// slot mask (stripes cut every few rows, columns offset by half), shadow mask (dots in rows offset by half a triad).
// A triad is 3 pixels, 6 at about 4K (about 1.5 triads per Saturn dot, as a consumer set or a PVM had). Below 4.5
// output pixels a line the mask is left out (scanlines only). The mask's dark level is lifted for bright pixels and the
// result is scaled by the mask's mean (brightness kept below white; white loses what the SDR output cannot show).
//
// Glow. A wide blur of the picture (3 x 3 taps 1.5 dots apart) mixed in at a few per cent: bright edges bleed into the
// dark around them while the mean brightness stays.
//
// Beam simulation (`crt_beam = on`, D0005; reworked by worker AR, 2026-12-04): a field lasts `subframes` N refreshes, a
// fraction (N = T_field / T_refresh, 4.004 at 240 Hz; host::BeamClock). The beam passes the row at time tau = N * y (in
// refreshes from the field's start, y from the top); the phosphor then decays by `decay` a refresh. A refresh starts at
// `phase` (in the same units: a fraction, negative for the refresh that straddles the field's start) and shows the light
// each row emits during [phase, phase + span): `span` is 1, or 1 + m after m missed refreshes (the light of the whole
// gap). A row's share of the field's light sums to N over [tau, tau + N), so the time average equals the steady picture;
// light over 1.0 is carried to the next refresh (the walk over the refresh grid phase + j from the one holding tau).
// The rows the beam has not reached yet show the previous field's picture (`prev_index`) in its tail. `gain` (the
// setting crt_beam_brightness) scales the linear picture first: below about 0.35 a white row's first refresh fits in
// SDR and the band strobes fully; 1.0 keeps the steady brightness where it fits.
//
// Static residue (D0005 "CRT beam, integer lock", worker AT 2026-12-06): with the integer lock the band's edges stand
// still, so what stayed of them must go. (1) The previous and the current picture's light are walked together over the
// refresh grid (beam_light): the light over 1.0 of both at once carries to the next refresh (before, min(now + before,
// 1) dropped it). (2) A triangular dither of +-1 code before the 8-bit encode, from a hash of the pixel and the refresh's
// index (`seed`; never time, so shots repeat): the rows' light sums no longer step by whole codes. Pure black and full
// white are left as they are. Only with the beam: the steady CRT picture is unchanged.
#include "rhi/shaders/rhi_heap.hlsli"
#include "rhi/shaders/rhi_samplers.hlsli"

cbuffer Crt : register(b0) {
    uint src_index;
    uint prev_index;
    float view_x, view_y, view_w, view_h;  // the viewport the picture fills (window pixels)
    float lines;      // the display's lines (scanlines)
    float dots;       // the display's dots across the picture (with the widescreen margins)
    uint mask;        // 0 none, 1 aperture, 2 slot, 3 shadow
    float strength;   // 0..1: the depth of the scanlines and the mask
    float subframes;  // 0: steady; N: beam simulation over N refreshes a field (a fraction)
    float phase;      // the refresh's start in the field (-1 .. N)
    float decay;      // the phosphor's decay a refresh (0..1)
    float span;       // refreshes of light this refresh shows (1, more after missed ones)
    float gain;       // the beam's brightness (0..1) on the linear picture
    uint seed;        // the refresh's index: the dither's seed
    uint repeated;    // 1: the display showed the refresh before this one twice (one missed refresh, integer lock)
};

struct V {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

static const float kGamma = 2.2;

float3 linear_of(float3 c) { return pow(max(c, 0.0), kGamma); }

// erf, after Winitzki's approximation (absolute error under 2e-4).
float erf_approx(float x) {
    const float a = 0.147;
    const float x2 = x * x;
    const float e = 1.0 - exp(-x2 * (1.2732395 + a * x2) / (1.0 + a * x2));
    return sign(x) * sqrt(max(e, 0.0));
}
float3 erf3(float3 x) { return float3(erf_approx(x.x), erf_approx(x.y), erf_approx(x.z)); }

// One display dot's colour (linear): the mean, in linear light, of the picture's texels that make it (1 x 1 at 1x, 2 x 2
// at 2x; `scale` texels a dot each way).
float3 dot_colour(Texture2D<float4> src, int2 dot_at, int2 scale, int2 size) {
    float3 sum = 0.0;
    [loop] for (int j = 0; j < scale.y; ++j)
        [loop] for (int i = 0; i < scale.x; ++i)
            sum += linear_of(src.Load(int3(clamp(dot_at * scale + int2(i, j), int2(0, 0), size - 1), 0)).rgb);
    return sum / float(scale.x * scale.y);
}

// The picture's colour (linear) along line `row` at dot position `xd` (in dots, 0 at the left edge): a Gaussian over the
// three nearest dots.
float3 line_colour(Texture2D<float4> src, float row, float xd, int2 scale, int2 size) {
    const float centre = xd - 0.5;
    const float first = round(centre) - 1.0;
    const float sigma = 0.36;
    float3 sum = 0.0;
    float total = 0.0;
    [unroll] for (int i = 0; i < 3; ++i) {
        const float d = first + float(i) - centre;
        const float w = exp(-0.5 * d * d / (sigma * sigma));
        const int x = clamp(int(first) + i, 0, int(dots) - 1);
        sum += w * dot_colour(src, int2(x, int(row)), scale, size);
        total += w;
    }
    return sum / total;
}

// The steady CRT picture (linear) at output pixel `p` (window pixels) with picture position `uv`.
float3 crt_colour(Texture2D<float4> src, float2 uv, float2 p) {
    const float px_per_line = view_h / lines;
    const float yl = uv.y * lines;                    // in lines, 0 at the top edge
    const float half_px = 0.5 / px_per_line;          // half an output pixel, in lines
    const float xd = uv.x * dots;
    const float s = saturate(strength);
    const float sigma_dark = lerp(0.50, 0.17, s);
    const float sigma_bright = lerp(0.55, 0.42, s);
    float sw, sh;
    src.GetDimensions(sw, sh);
    const int2 size = int2(sw, sh);
    const int2 scale = max(int2(round(float2(sw / dots, sh / lines))), int2(1, 1));
    float3 light = 0.0;
    const float base = floor(yl);
    [unroll] for (int k = -1; k <= 1; ++k) {
        const float row = base + float(k);
        if (row < 0.0 || row >= lines) continue;
        const float3 c = line_colour(src, row, xd, scale, size);
        const float3 sigma = lerp(sigma_dark.xxx, sigma_bright.xxx, saturate(c));
        const float centre = row + 0.5;
        const float3 r = 0.70710678 / sigma;          // 1 / (sigma sqrt 2)
        const float3 a = erf3((yl - half_px - centre) * r), b = erf3((yl + half_px - centre) * r);
        light += c * 0.5 * (b - a) / (2.0 * half_px);  // the profile's mean over the pixel's height
    }
    // Glow: a wide blur, mixed in so that the mean stays.
    float3 glow = 0.0;
    float gw = 0.0;
    [unroll] for (int gy = -1; gy <= 1; ++gy)
        [unroll] for (int gx = -1; gx <= 1; ++gx) {
            const float w = (gx == 0 ? 2.0 : 1.0) * (gy == 0 ? 2.0 : 1.0);
            const float2 at = float2((xd + 1.5 * gx) / dots, (yl + 1.5 * gy) / lines);
            glow += w * linear_of(src.SampleLevel(gLinearClamp, at, 0).rgb);
            gw += w;
        }
    light = lerp(light, glow / gw, 0.07);
    if (mask == 0 || px_per_line < 4.5) return light;
    // The mask at the output's pixel grid.
    const int triad = px_per_line >= 8.0 ? 6 : 3;
    const int2 q = int2(p);
    const int sub = triad / 3;                        // pixels a phosphor stripe
    int col = q.x % triad;
    float lit = 1.0;                                  // 0 in the gaps between slots or dot rows
    if (mask == 2) {                                  // slot: rows cut every `period`, odd triads offset by half
        const int period = triad == 3 ? 4 : 8, gap = triad == 3 ? 1 : 2;
        const int row = (q.y + ((q.x / triad) & 1) * (period / 2)) % period;
        lit = row < gap ? 0.0 : 1.0;
    } else if (mask == 3) {                           // shadow: dot rows offset by half a triad
        const int rh = triad == 3 ? 2 : 3;
        const int row = q.y / rh;
        col = (q.x + (row & 1) * (triad / 2 + (triad == 3 ? 1 : 0))) % triad;
        if (triad == 6 && q.y % rh == 2) lit = 0.5;
    }
    const int gun = col / sub;
    float3 m = float3(gun == 0, gun == 1, gun == 2) * lit;
    const float luma = dot(light, float3(0.2126, 0.7152, 0.0722));
    const float depth = 0.65 * s * (1.0 - 0.4 * saturate(luma));
    const float dark = 1.0 - depth;
    m = lerp(dark.xxx, 1.0.xxx, m);
    // The mask's mean over a triad (and its gaps), so that a mid-grey keeps its brightness.
    const float row_mean = (1.0 + 2.0 * dark) / 3.0;
    float mean = row_mean;
    if (mask == 2) mean = 0.75 * row_mean + 0.25 * dark;  // a quarter of the rows are gaps (both triad sizes)
    if (mask == 3 && triad == 6) mean = (2.0 * row_mean + (0.5 * (1.0 + dark) + 2.0 * dark) / 3.0) / 3.0;
    return light * m / mean;
}

// The light a picture of steady value `s` lit at `origin` (its light window [origin, origin + N)) emits over [t0, t1),
// in refreshes of light: the decay's integral, scaled so that the whole window sums to s * N (k = N / (1 - e^-lambda N)).
float3 light_in(float3 s, float origin, float t0, float t1, float N, float lambda, float k) {
    t0 = max(t0, origin);
    t1 = min(t1, origin + N);
    return t1 > t0 ? s * ((exp(-lambda * (t0 - origin)) - exp(-lambda * (t1 - origin))) * k) : 0.0;
}

// The beam simulation's light at the refresh [phase, phase + span) of a row lit at `tau`: the previous field's picture
// `s0` (lit at tau - N) and this field's `s1` (lit at tau) together, walked over the refresh grid phase + j (one refresh
// each before this one) from the refresh holding tau - N. A refresh shows at most 1.0; the light over it carries to the
// next. With `repeated` (the miss rule, D0005 "CRT beam, integer lock": one missed refresh, this one's span 2) the display
// already showed the refresh before again during the first refresh of this span: its light is taken off this one's.
float3 beam_light(float3 s0, float3 s1, float tau) {
    const float N = subframes;
    const float lambda = -log(max(decay, 1e-4));      // decay a refresh -> rate
    const float k = N / (1.0 - exp(-lambda * N));
    const float sp = max(span, 1.0);
    float3 carry = 0.0, out_light = 0.0;
    const float first = max(min(floor(tau - N - phase), 0.0), -64.0);  // the grid refresh holding tau - N (0: this one)
    [loop] for (float j = first; j <= 0.5; j += 1.0) {
        const bool last = j > -0.5;
        const float t0 = phase + j, t1 = t0 + (last ? sp : 1.0);
        float3 want = light_in(s0, tau - N, t0, t1, N, lambda, k) + light_in(s1, tau, t0, t1, N, lambda, k) + carry;
        if (last && repeated != 0) want -= out_light;   // (out_light: the refresh before, shown twice)
        out_light = clamp(want, 0.0, 1.0);
        carry = want - out_light;
    }
    return out_light;
}

// An integer hash (own constants) for the dither.
uint mix32(uint x) {
    x ^= x >> 16;
    x *= 0x6C8E9CF5u;
    x ^= x >> 13;
    x *= 0x9E3779B1u;
    x ^= x >> 16;
    return x;
}

// The encoded colour `e` (of linear `lin`) with a triangular dither of +-1 code (8 bits) from the pixel and `seed`; pure
// black and full white unchanged.
float3 dither(float3 e, float3 lin, float2 p) {
    const uint2 q = uint2(p);
    uint h = mix32(q.x ^ mix32(q.y ^ mix32(seed * 0x9E3779B1u + 0x632BE5ABu)));
    const float3 u1 = float3(h & 0x3FFu, (h >> 10) & 0x3FFu, (h >> 20) & 0x3FFu) * (1.0 / 1024.0);
    h = mix32(h + 0x7F4A7C15u);
    const float3 u2 = float3(h & 0x3FFu, (h >> 10) & 0x3FFu, (h >> 20) & 0x3FFu) * (1.0 / 1024.0);
    const float3 on = float3(lin > 0.0) * float3(lin < 1.0);
    return e + (u1 + u2 - 1.0) * (1.0 / 255.0) * on;
}

float4 ps_crt(V i) : SV_Target {
    Texture2D<float4> src = gHeapFloat4[src_index];
    const float2 p = i.pos.xy;
    const float2 uv = (p - float2(view_x, view_y)) / float2(view_w, view_h);
    float3 c = crt_colour(src, uv, p);
    if (subframes > 0.0) {
        const float g = saturate(gain);
        Texture2D<float4> prev = gHeapFloat4[prev_index];
        const float3 s0 = saturate(crt_colour(prev, uv, p)) * g;
        const float3 b = beam_light(s0, saturate(c) * g, uv.y * subframes);
        return float4(dither(pow(b, 1.0 / kGamma), b, p), 1.0);
    }
    return float4(pow(saturate(c), 1.0 / kGamma), 1.0);
}
