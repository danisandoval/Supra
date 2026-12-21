// Split out of src/gsx/gpu/d3d12/d3d12_impl.h and d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of those files: Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the files it comes from).
//
// rhi/d3d12/d3d12_queue.h -- the direct queue, its one fence, and the command allocators pooled by the fence value of their
// last submission. Private to rhi/d3d12/.
#pragma once

#include <atomic>
#include <mutex>
#include <utility>
#include <vector>

#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

class QueueAndAllocators
{
public:
    explicit QueueAndAllocators(ID3D12Device *device);

    ID3D12CommandQueue *queue() const { return queue_.Get(); }

    // A command allocator the GPU is past (else a new one), reset and held until submit() gives it its fence value.
    struct Allocator
    {
        size_t slot;
        ID3D12CommandAllocator *allocator;
    };
    Allocator acquire();
    // Gives back an allocator `acquire` handed out and no list was submitted on (the begin that failed after it): the GPU never saw it, so it is free at once.
    void giveBack(size_t slot);

    // Executes `list` and signals the fence; the allocator `slot` is free again once the GPU reaches the returned value.
    uint64_t submit(ID3D12CommandList *list, size_t slot);
    // A fence value the GPU reaches after everything submitted so far (a signal on the queue).
    uint64_t signal();
    uint64_t completed() const { return fence_->GetCompletedValue(); }
    // Blocks until the GPU reaches `value`.
    void waitFor(uint64_t value);

private:
    ID3D12Device *device_; // not owned: the device outlives its queue
    ComPtr<ID3D12CommandQueue> queue_;
    ComPtr<ID3D12Fence> fence_;
    std::atomic<uint64_t> fenceValue_{0};
    std::mutex queueLock_;

    std::mutex allocatorLock_;
    std::vector<std::pair<ComPtr<ID3D12CommandAllocator>, uint64_t>> allocators_; // and the fence value of the last submission
};

} // namespace kamata::rhi::d3d12
