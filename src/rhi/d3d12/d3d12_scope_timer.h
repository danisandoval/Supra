// rhi/d3d12/d3d12_scope_timer.h -- the GPU time of named scopes (CommandList::beginScope), kept by the device. Private to rhi/d3d12/.
//
// A list that has scopes takes a StampSet from the pool (a query heap and a readback buffer for two stamps a scope), stamps the beginning and the end of
// each scope into it, resolves them before it closes, and hands the set back with the fence value its submission got. The device collects a set once the
// GPU is past that value: it reads the stamps, turns the ticks into nanoseconds and gives the scopes back in the order they began. Nothing waits.
#pragma once

#include <deque>
#include <mutex>
#include <vector>

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/gpu.h"

namespace kamata::rhi::d3d12 {

// Ticks of a timestamp counter running at `frequency` a second as nanoseconds, with no overflow for any difference a frame can have (the whole seconds are
// scaled first). `frequency` is not 0.
inline uint64_t ticksToNanoseconds(uint64_t ticks, uint64_t frequency)
{
    return (ticks / frequency) * 1000000000ull + (ticks % frequency) * 1000000000ull / frequency;
}

constexpr uint32_t kStampsPerList = 2 * kMaxScopesPerList;

// The stamps of one list: a query heap, and the readback the resolved stamps are copied to.
struct StampSet
{
    ComPtr<ID3D12QueryHeap> heap;
    ComPtr<ID3D12Resource> readback;
};

// What a list remembers about its scopes while it is recorded.
struct ScopeNames
{
    const char *names[kMaxScopesPerList];
    uint32_t count = 0;
};

class ScopeTimer
{
public:
    // `queue` is the queue the lists run on: its clock calibration relates the GPU's stamps to the host's clock (`ScopeTime::endHostNs`).
    ScopeTimer(ID3D12Device *device, ID3D12CommandQueue *queue, uint64_t timestampFrequency);

    // A set no collected list is using (one is made when the pool is empty).
    StampSet *acquire();
    // A set taken by a list that is not submitted goes back to the pool.
    void release(StampSet *set);
    // The list that took `set` was submitted and the GPU reaches `fence` after it; its `scopes` are timed when it does.
    void submitted(StampSet *set, const ScopeNames &scopes, uint64_t fence);
    // The scopes of every submitted list the GPU is past (`completed` is the fence's completed value), oldest first; their sets go back to the pool.
    void collect(uint64_t completed, std::vector<ScopeTime> &out);

private:
    struct InFlight
    {
        StampSet *set;
        ScopeNames scopes;
        uint64_t fence;
    };

    ID3D12Device *device_;      // not owned: the device outlives its timer
    ID3D12CommandQueue *queue_; // not owned
    uint64_t frequency_;
    std::mutex lock_;
    std::vector<std::unique_ptr<StampSet>> all_;
    std::vector<StampSet *> free_;
    std::deque<InFlight> inFlight_;
};

} // namespace kamata::rhi::d3d12
