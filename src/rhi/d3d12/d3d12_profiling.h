// rhi/d3d12/d3d12_profiling.h -- what a named scope shows the outside tools: a PIX event (when the build has WinPixEventRuntime, KAMATA_PIX) and a Tracy
// GPU zone (the profile build, KAMATA_TRACY). In any other build every call here does nothing (and ScopeMarkers keeps no zone storage). Private to
// rhi/d3d12/; the Tracy and PIX headers are included by d3d12_profiling.cpp only.
#pragma once

#include <cstddef>

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/gpu.h"

namespace kamata::rhi::d3d12 {

constexpr size_t kZoneBytes = 192; // room for one Tracy GPU zone object (checked against it in the .cpp)

// The device's Tracy GPU context on its direct queue. One per device; the queue and the device outlive it.
class GpuProfiler
{
public:
    GpuProfiler(ID3D12Device *device, ID3D12CommandQueue *queue);
    ~GpuProfiler();
    GpuProfiler(const GpuProfiler &) = delete;
    GpuProfiler &operator=(const GpuProfiler &) = delete;

    // Reads the zones the GPU has finished into Tracy's timeline (cheap when there are none); the device calls it at every begin(), on the submit thread.
    void collect();

private:
    friend class ScopeMarkers;
    void *context_ = nullptr; // a tracy::D3D12QueueCtx, null when Tracy is not in the build
};

// The markers of one command list's open scopes, innermost last.
class ScopeMarkers
{
public:
    ScopeMarkers() = default;
    ~ScopeMarkers();
    ScopeMarkers(const ScopeMarkers &) = delete;
    ScopeMarkers &operator=(const ScopeMarkers &) = delete;

    void begin(GpuProfiler &profiler, ID3D12GraphicsCommandList *list, const char *name);
    void end(ID3D12GraphicsCommandList *list);
    void reset();                                  // the list was reopened: nothing of an earlier recording is open
    void abandon(ID3D12GraphicsCommandList *list); // ends every open scope's event and zone: the list goes back unsubmitted

private:
    size_t depth_ = 0;
#if defined(KAMATA_TRACY)
    alignas(16) unsigned char zones_[kMaxScopeDepth][kZoneBytes]; // the open scopes' Tracy zones, innermost last
#endif
};

} // namespace kamata::rhi::d3d12
