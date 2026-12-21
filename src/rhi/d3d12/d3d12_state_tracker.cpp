// rhi/d3d12/d3d12_state_tracker.cpp -- the resource-state bookkeeping of use() (see d3d12_state_tracker.h).
#include "rhi/d3d12/d3d12_state_tracker.h"

#include <algorithm>

namespace kamata::rhi::d3d12 {

void planBufferUse(D3D12_RESOURCE_STATES &state, D3D12_RESOURCE_STATES to, std::vector<Transition> &out)
{
    if (state == to)
        return;
    out.push_back({kAllSubresources, state, to});
    state = to;
}

void planTextureUse(std::vector<D3D12_RESOURCE_STATES> &mips, D3D12_RESOURCE_STATES to, int mip, std::vector<Transition> &out)
{
    if (mip >= 0 && mips.size() > 1)
    {
        D3D12_RESOURCE_STATES &state = mips[size_t(mip)]; // one mip: a transition of its own subresource
        if (state != to)
        {
            out.push_back({UINT(mip), state, to});
            state = to;
        }
        return;
    }
    const bool uniform = std::all_of(mips.begin(), mips.end(), [&](D3D12_RESOURCE_STATES s) { return s == mips[0]; });
    if (uniform)
    {
        if (mips[0] == to)
            return;
        out.push_back({kAllSubresources, mips[0], to});
        std::fill(mips.begin(), mips.end(), to);
        return;
    }
    for (size_t m = 0; m < mips.size(); ++m) // the mips are in different states: each to `to`
        if (mips[m] != to)
        {
            out.push_back({UINT(m), mips[m], to});
            mips[m] = to;
        }
}

D3D12_RESOURCE_BARRIER transitionBarrier(ID3D12Resource *resource, const Transition &t)
{
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = resource;
    b.Transition.Subresource = t.subresource;
    b.Transition.StateBefore = t.from;
    b.Transition.StateAfter = t.to;
    return b;
}

bool BarrierBatch::conflicts(const D3D12_RESOURCE_BARRIER &b) const
{
    if (b.Type != D3D12_RESOURCE_BARRIER_TYPE_TRANSITION)
        return false;
    return std::any_of(pending_.begin(), pending_.end(), [&](const D3D12_RESOURCE_BARRIER &p) {
        return p.Type == D3D12_RESOURCE_BARRIER_TYPE_TRANSITION && p.Transition.pResource == b.Transition.pResource &&
               (p.Transition.Subresource == b.Transition.Subresource || p.Transition.Subresource == kAllSubresources ||
                b.Transition.Subresource == kAllSubresources);
    });
}

} // namespace kamata::rhi::d3d12
