// Imported from Fukami (rrv-recomp) src/gsx/gpu/retire_queue.h at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (1 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/retire_queue.h -- the retire and park queue. An object a submitted command list may still use is retired with a fence
// value and released once the GPU is past it. A large batch is not released at once (releasing hundreds of uploaded textures in
// one call stalls the frame that makes it in the driver): of a batch of 64 or more only the last references are parked, and parked
// objects are released a few at a time under a budget of `parkedMs` per 1/60 s of wall time; wait() releases them while it
// would only wait. Portable C++.
#pragma once

#include <chrono>
#include <deque>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "rhi/gpu.h"

namespace kamata::rhi {

class RetireQueue
{
public:
    explicit RetireQueue(double parkedMs) : parkedMs_(parkedMs) {}

    // Keeps `o` until collect() is told the GPU is past `tag`. Thread-safe. Tags should not decrease: an object retired with a lower tag than one before it waits
    // behind it (released late, never early).
    void retire(std::shared_ptr<Object> o, uint64_t tag);

    // Submit thread only (as releaseWhile and clear). The start of Device::begin(): releases what the GPU (`done` = the last completed fence value) is past, parking large
    // batches and every buffer, texture and pipeline (a parked staging buffer stays in video memory about a frame per free: accepted), then spends the parked objects' budget.
    void collect(uint64_t done);

    // Device::wait(): releases parked objects one at a time while `keepGoing()` (the GPU is still short of the value).
    template <class KeepGoing>
    void releaseWhile(KeepGoing &&keepGoing)
    {
        while (keepGoing())
        {
            std::shared_ptr<Object> o;
            {
                std::lock_guard<std::mutex> lock(lock_);
                if (parked_.empty())
                    return;
                o = std::move(parked_.back());
                parked_.pop_back();
                ++stats_.parkedReleased, ++stats_.parkedInWaits;
            }
            o.reset();
        }
    }

    // Destroys everything retired and parked, whatever its fence value (the device is idle: Device's destructor).
    void clear();

    RetireStats stats() const;

private:
    mutable std::mutex lock_; // guards everything below: retire() and stats() may come from any thread, collect() and releaseWhile() from the submit thread
    std::deque<std::pair<uint64_t, std::shared_ptr<Object>>> retired_;
    std::vector<std::shared_ptr<Object>> parked_;
    RetireStats stats_;
    double parkedMs_;
    std::chrono::steady_clock::time_point budgetAt_{};
    double budgetMs_ = 0.0;
};

} // namespace kamata::rhi
