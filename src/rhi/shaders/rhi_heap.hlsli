// rhi/shaders/rhi_heap.hlsli -- the shader-visible descriptor heap as Shader Model 6.5 reaches it (Stratos, owner
// 2026-12-03: no ResourceDescriptorHeap). Every root signature has one heap table per space of rhi/layout.h kHeapSpaces,
// covering the whole heap from entry 0, so element i of each array below is heap entry i: a DescriptorSet's entry e is
// at set.baseIndex() + e, as before. One array per element type (spaces 1, 2 in the order of kHeapSpaces); a shader
// indexes the one whose type the entry holds. The index is a root constant (uniform): no NonUniformResourceIndex.
#ifndef RHI_HEAP_HLSLI
#define RHI_HEAP_HLSLI

Texture2D<float4> gHeapFloat4[] : register(t0, space1);
Texture2D<uint> gHeapUint[] : register(t0, space2);

#endif
