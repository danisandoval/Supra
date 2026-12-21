// Split out of src/gsx/gpu/d3d12/d3d12_device.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow (39 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_queue.cpp -- the direct queue, the fence and its CPU wait, the pooled command allocators.
#include "rhi/d3d12/d3d12_queue.h"

namespace kamata::rhi::d3d12 {

QueueAndAllocators::QueueAndAllocators(ID3D12Device *device) : device_(device)
{
    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    GPU_CHECK(device->CreateCommandQueue(&qd, IID_PPV_ARGS(&queue_)));
    GPU_CHECK(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence_)));
}

QueueAndAllocators::Allocator QueueAndAllocators::acquire()
{
    std::lock_guard<std::mutex> lock(allocatorLock_);
    const UINT64 done = fence_->GetCompletedValue();
    size_t which = allocators_.size();
    for (size_t i = 0; i < allocators_.size(); ++i)
        if (allocators_[i].second <= done)
        {
            which = i;
            break;
        }
    if (which == allocators_.size())
    {
        ComPtr<ID3D12CommandAllocator> a;
        GPU_CHECK(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&a)));
        allocators_.emplace_back(a, 0);
    }
    GPU_CHECK(allocators_[which].first->Reset());
    allocators_[which].second = ~0ull; // in use until submit() gives it its fence value
    return {which, allocators_[which].first.Get()};
}

void QueueAndAllocators::giveBack(size_t slot)
{
    std::lock_guard<std::mutex> lock(allocatorLock_);
    allocators_[slot].second = 0;
}

uint64_t QueueAndAllocators::submit(ID3D12CommandList *list, size_t slot)
{
    uint64_t value;
    {
        std::lock_guard<std::mutex> lock(queueLock_);
        queue_->ExecuteCommandLists(1, &list);
        value = ++fenceValue_;
        GPU_CHECK(queue_->Signal(fence_.Get(), value));
    }
    std::lock_guard<std::mutex> lock(allocatorLock_);
    allocators_[slot].second = value;
    return value;
}

uint64_t QueueAndAllocators::signal()
{
    std::lock_guard<std::mutex> lock(queueLock_);
    const uint64_t value = ++fenceValue_;
    GPU_CHECK(queue_->Signal(fence_.Get(), value));
    return value;
}

void QueueAndAllocators::waitFor(uint64_t value)
{
    struct Event
    {
        HANDLE handle = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        ~Event()
        {
            if (handle)
                CloseHandle(handle);
        }
    } ev;
    if (!ev.handle)
        fail(HRESULT_FROM_WIN32(GetLastError()), "CreateEventW", __FILE__, __LINE__);
    GPU_CHECK(fence_->SetEventOnCompletion(value, ev.handle));
    // In slices: if the fence event is never signalled the fence value itself is read every 250 ms.
    while (WaitForSingleObject(ev.handle, 250) == WAIT_TIMEOUT)
    {
        if (fence_->GetCompletedValue() >= value)
            break;
    }
}

} // namespace kamata::rhi::d3d12
