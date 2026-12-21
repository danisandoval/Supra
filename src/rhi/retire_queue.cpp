// Imported from Fukami (rrv-recomp) src/gsx/gpu/retire_queue.cpp at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (2 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// rhi/retire_queue.cpp -- see retire_queue.h.
#include "rhi/retire_queue.h"

#include <algorithm>

namespace kamata::rhi {

void RetireQueue::retire(std::shared_ptr<Object> o, uint64_t tag)
{
    std::lock_guard<std::mutex> lock(lock_);
    retired_.emplace_back(tag, std::move(o));
}

void RetireQueue::collect(uint64_t done)
{
    // What the GPU is past is taken out of the queue under the lock and destroyed outside it (an object's destructor may call retire() again). A large batch (a
    // scene upload that is replaced, hundreds of textures) is not destroyed at once: freeing that many resources in the driver in one call stalls the frame
    // that makes it.
    std::vector<std::shared_ptr<Object>> released;
    {
        std::lock_guard<std::mutex> lock(lock_);
        while (!retired_.empty() && retired_.front().first <= done)
        {
            released.push_back(std::move(retired_.front().second));
            retired_.pop_front();
        }
    }
    // Of a large batch only the last references are parked (their release frees the resource in the driver); the others are references that something else
    // shares (a set or a cache that still holds the object) and are dropped now: that costs a reference count. A buffer, a texture or a pipeline is parked whatever the
    // size of its batch: a scene upload's staging is a few dozen big buffers (a free of about a millisecond each, 40 to 60 ms in one `begin()`, measured on the menus' car
    // select, K8 R1 part 6) and a scene has dozens of pipelines, under the batch limit but as heavy as the hundreds of textures.
    const bool wholeBatch = released.size() >= 64;
    {
        std::lock_guard<std::mutex> lock(lock_);
        for (std::shared_ptr<Object> &o : released)
        {
            const bool resource = o->kind() == Object::Kind::Buffer || o->kind() == Object::Kind::Texture || o->kind() == Object::Kind::Pipeline;
            if ((wholeBatch || resource) && o.use_count() == 1 && !o->shared())
                parked_.push_back(std::move(o));
        }
    }
    released.clear();
    // The parked objects are released a few at a time, under a budget of DeviceOptions::parkedMs (default 0.5) per 1/60 s of wall time that accrues up to one
    // interval (not per command list: a frame records several); wait() also releases while it would wait anyway. Parked objects held for ever would grow the
    // video memory use without bound.
    bool any;
    double budget;
    {
        std::lock_guard<std::mutex> lock(lock_);
        const auto now = std::chrono::steady_clock::now();
        if (budgetAt_ != std::chrono::steady_clock::time_point{})
            budgetMs_ = std::min(parkedMs_, budgetMs_ + parkedMs_ * std::chrono::duration<double, std::milli>(
                                                                         now - budgetAt_).count() / 16.667);
        budgetAt_ = now;
        any = !parked_.empty();
        budget = budgetMs_;
    }
    if (any && parkedMs_ > 0.0 && budget > 0.0)
    {
        {
            std::lock_guard<std::mutex> lock(lock_);
            ++stats_.parkedFallbacks;
        }
        const auto t0 = std::chrono::steady_clock::now();
        double spent = 0.0;
        while (spent < budget)
        {
            std::shared_ptr<Object> o;
            {
                std::lock_guard<std::mutex> lock(lock_);
                if (parked_.empty())
                    break;
                o = std::move(parked_.back());
                parked_.pop_back();
                ++stats_.parkedReleased;
            }
            o.reset(); // the release, outside the lock: it is the driver's free
            spent = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        }
        std::lock_guard<std::mutex> lock(lock_);
        budgetMs_ -= spent; // may go below 0 (one release past the budget): repaid by the next interval
    }
}

void RetireQueue::clear()
{
    std::deque<std::pair<uint64_t, std::shared_ptr<Object>>> retired;
    std::vector<std::shared_ptr<Object>> parked;
    {
        std::lock_guard<std::mutex> lock(lock_);
        retired.swap(retired_);
        parked.swap(parked_);
    }
    retired.clear(); // destroyed outside the lock
    parked.clear();
}

RetireStats RetireQueue::stats() const
{
    std::lock_guard<std::mutex> lock(lock_);
    RetireStats s = stats_;
    s.waiting = retired_.size();
    s.parked = parked_.size();
    return s;
}

} // namespace kamata::rhi
