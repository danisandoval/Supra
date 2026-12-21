// Kamata (not from Fukami). The static samplers of every layout (rhi/layout.h, enum StaticSampler: the registers are the enumerators' values).
// Border transparent black, LOD range [0, +inf), no bias, never a comparison.
#ifndef RHI_SAMPLERS_HLSLI
#define RHI_SAMPLERS_HLSLI

SamplerState gPointClamp : register(s0);
SamplerState gPointWrap : register(s1);
SamplerState gLinearClamp : register(s2);
SamplerState gLinearWrap : register(s3);
SamplerState gAnisoClamp : register(s4);
SamplerState gAnisoWrap : register(s5);

#endif
