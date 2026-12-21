// Imported from Fukami (rrv-recomp) src/gsx/freelist.h at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (1 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file).
//
// A first-fit range allocator over a buffer of `n` elements. Header only, no platform types.
#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace kamata::core {

struct FreeList
{
    std::vector<std::pair<uint32_t, uint32_t>> ranges; // (first, count), ascending, none adjacent

    explicit FreeList(uint32_t n = 0)
    {
        if (n)
            ranges.push_back({0u, n});
    }

    // The first range with room for n elements: its first element in `at`; false when none has.
    bool alloc(uint32_t n, uint32_t &at)
    {
        if (!n)
            return false;
        for (size_t i = 0; i < ranges.size(); ++i)
            if (ranges[i].second >= n)
            {
                at = ranges[i].first;
                ranges[i].first += n, ranges[i].second -= n;
                if (!ranges[i].second)
                    ranges.erase(ranges.begin() + std::ptrdiff_t(i));
                return true;
            }
        return false;
    }

    // Gives n elements from `at` back (a range alloc returned), joining the free ranges next to it.
    void release(uint32_t at, uint32_t n)
    {
        size_t i = 0;
        while (i < ranges.size() && ranges[i].first < at)
            ++i;
        ranges.insert(ranges.begin() + std::ptrdiff_t(i), {at, n});
        if (i + 1 < ranges.size() && ranges[i].first + ranges[i].second == ranges[i + 1].first)
            ranges[i].second += ranges[i + 1].second, ranges.erase(ranges.begin() + std::ptrdiff_t(i + 1));
        if (i > 0 && ranges[i - 1].first + ranges[i - 1].second == ranges[i].first)
            ranges[i - 1].second += ranges[i].second, ranges.erase(ranges.begin() + std::ptrdiff_t(i));
    }

    uint64_t freeElements() const
    {
        uint64_t n = 0;
        for (const auto &r : ranges)
            n += r.second;
        return n;
    }
};

} // namespace kamata::core
