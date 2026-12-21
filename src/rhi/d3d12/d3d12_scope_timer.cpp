// rhi/d3d12/d3d12_scope_timer.cpp -- the GPU time of named scopes (see d3d12_scope_timer.h).
#include "rhi/d3d12/d3d12_scope_timer.h"

#include <cstring>
#include <memory>

#include "rhi/d3d12/d3d12_resource_util.h"

namespace kamata::rhi::d3d12 {

ScopeTimer::ScopeTimer(ID3D12Device *device, ID3D12CommandQueue *queue, uint64_t timestampFrequency)
    : device_(device), queue_(queue), frequency_(timestampFrequency)
{
}

namespace {

// The queue's clock against the host's at one instant: the GPU stamp and the performance counter, as nanoseconds each. `valid` is false when the queue cannot give them (a driver with no calibrated timestamps).
struct Calibration
{
    bool valid = false;
    int64_t gpuNs = 0, hostNs = 0;
};

Calibration calibrate(ID3D12CommandQueue *queue, uint64_t gpuFrequency)
{
    Calibration c;
    LARGE_INTEGER counterFrequency{};
    uint64_t gpuTicks = 0, counterTicks = 0;
    if (!queue || !QueryPerformanceFrequency(&counterFrequency) || counterFrequency.QuadPart <= 0 || FAILED(queue->GetClockCalibration(&gpuTicks, &counterTicks)))
        return c;
    c.gpuNs = int64_t(ticksToNanoseconds(gpuTicks, gpuFrequency));
    c.hostNs = int64_t(ticksToNanoseconds(counterTicks, uint64_t(counterFrequency.QuadPart)));
    c.valid = true;
    return c;
}

// `stampNs` (the GPU's clock, nanoseconds) on the host's clock; 0 when it is unknown.
uint64_t hostNanoseconds(const Calibration &c, uint64_t stampNs)
{
    if (!c.valid)
        return 0;
    const int64_t host = c.hostNs + (int64_t(stampNs) - c.gpuNs);
    return host > 0 ? uint64_t(host) : 0;
}

} // namespace

StampSet *ScopeTimer::acquire()
{
    std::lock_guard<std::mutex> guard(lock_);
    if (!free_.empty())
    {
        StampSet *s = free_.back();
        free_.pop_back();
        return s;
    }
    auto set = std::make_unique<StampSet>();
    D3D12_QUERY_HEAP_DESC qh{};
    qh.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh.Count = kStampsPerList;
    GPU_CHECK(device_->CreateQueryHeap(&qh, IID_PPV_ARGS(&set->heap)));
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    const D3D12_RESOURCE_DESC rd = bufferResourceDesc(uint64_t(kStampsPerList) * 8, false);
    GPU_CHECK(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                               IID_PPV_ARGS(&set->readback)));
    all_.push_back(std::move(set));
    return all_.back().get();
}

void ScopeTimer::release(StampSet *set)
{
    std::lock_guard<std::mutex> guard(lock_);
    free_.push_back(set);
}

void ScopeTimer::submitted(StampSet *set, const ScopeNames &scopes, uint64_t fence)
{
    std::lock_guard<std::mutex> guard(lock_);
    inFlight_.push_back({set, scopes, fence});
}

void ScopeTimer::collect(uint64_t completed, std::vector<ScopeTime> &out)
{
    std::lock_guard<std::mutex> guard(lock_);
    Calibration calibration; // made once for the call, when it has a list to time
    bool calibrated = false;
    while (!inFlight_.empty() && inFlight_.front().fence <= completed)
    {
        if (!calibrated)
        {
            calibration = calibrate(queue_, frequency_);
            calibrated = true;
        }
        const InFlight &list = inFlight_.front();
        uint64_t stamps[kStampsPerList];
        void *mapped = nullptr;
        const D3D12_RANGE range{0, SIZE_T(list.scopes.count) * 2 * 8};
        GPU_CHECK(list.set->readback->Map(0, &range, &mapped));
        std::memcpy(stamps, mapped, size_t(range.End));
        const D3D12_RANGE none{0, 0};
        list.set->readback->Unmap(0, &none);
        for (uint32_t i = 0; i < list.scopes.count; ++i)
        {
            const uint64_t begin = stamps[2 * i], end = stamps[2 * i + 1];
            const uint64_t beginNs = ticksToNanoseconds(begin, frequency_), endNs = ticksToNanoseconds(end, frequency_);
            out.push_back({list.scopes.names[i], list.fence, end > begin ? ticksToNanoseconds(end - begin, frequency_) : 0, beginNs, endNs, hostNanoseconds(calibration, endNs)});
        }
        free_.push_back(list.set);
        inFlight_.pop_front();
    }
}

} // namespace kamata::rhi::d3d12
