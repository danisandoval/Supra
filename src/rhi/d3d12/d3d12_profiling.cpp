// rhi/d3d12/d3d12_profiling.cpp -- PIX events and Tracy GPU zones for named scopes (see d3d12_profiling.h).
#include "rhi/d3d12/d3d12_profiling.h"

#include <cstring>
#include <new>

#if defined(KAMATA_TRACY)
#include <tracy/TracyD3D12.hpp>
#endif
#if defined(KAMATA_PIX)
#define USE_PIX
#include <pix3.h>
#endif

namespace kamata::rhi::d3d12 {

#if defined(KAMATA_TRACY)
namespace {
using Zone = tracy::D3D12ZoneScope;
static_assert(sizeof(Zone) <= kZoneBytes && alignof(Zone) <= 16, "kZoneBytes holds a Tracy GPU zone");
} // namespace

GpuProfiler::GpuProfiler(ID3D12Device *device, ID3D12CommandQueue *queue) : context_(tracy::CreateD3D12Context(device, queue))
{
    TracyD3D12ContextName(static_cast<tracy::D3D12QueueCtx *>(context_), "Direct queue", 12);
}

GpuProfiler::~GpuProfiler() { TracyD3D12Destroy(static_cast<tracy::D3D12QueueCtx *>(context_)); }

void GpuProfiler::collect()
{
    TracyD3D12NewFrame(static_cast<tracy::D3D12QueueCtx *>(context_));
    TracyD3D12Collect(static_cast<tracy::D3D12QueueCtx *>(context_));
}
#else
GpuProfiler::GpuProfiler(ID3D12Device *, ID3D12CommandQueue *) {}
GpuProfiler::~GpuProfiler() = default;
void GpuProfiler::collect() {}
#endif

ScopeMarkers::~ScopeMarkers() = default; // a list's open scopes are ended by endScope or by abandon before it goes back: none is open here

void ScopeMarkers::reset() { depth_ = 0; }

void ScopeMarkers::abandon(ID3D12GraphicsCommandList *list)
{
    while (depth_ != 0)
        end(list);
}

void ScopeMarkers::begin(GpuProfiler &profiler, ID3D12GraphicsCommandList *list, const char *name)
{
    (void)profiler;
    (void)list;
    (void)name;
#if defined(KAMATA_PIX)
    PIXBeginEvent(list, PIX_COLOR_DEFAULT, "%s", name);
#endif
#if defined(KAMATA_TRACY)
    // The transient form of Tracy's zone macro, written out: the name is a run-time string, copied by Tracy.
    new (zones_[depth_]) Zone(static_cast<tracy::D3D12QueueCtx *>(profiler.context_), __LINE__, __FILE__, std::strlen(__FILE__), __FUNCTION__,
                              std::strlen(__FUNCTION__), name, std::strlen(name), list, true);
#endif
    ++depth_;
}

void ScopeMarkers::end(ID3D12GraphicsCommandList *list)
{
    (void)list;
    --depth_;
#if defined(KAMATA_TRACY)
    reinterpret_cast<Zone *>(zones_[depth_])->~Zone();
#endif
#if defined(KAMATA_PIX)
    PIXEndEvent(list);
#endif
}

} // namespace kamata::rhi::d3d12
