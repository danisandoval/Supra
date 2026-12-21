// rhi/d3d12/d3d12_state_tracker.h -- the resource-state bookkeeping of use(), with no device and no command list: which transitions a use needs, and the
// batch they wait in before the next command. Private to rhi/d3d12/. CommandListImpl owns the resources and the list; this is its arithmetic, so that
// it can be tested on the CPU (register row D12).
//
// A buffer has one state. A texture has one state per mip, and a use of a mip of a texture of one mip is a use of the whole resource. The planning
// functions change the state they are given (the state the commands recorded so far leave the resource in) and append the transitions that take it
// there; they never emit a transition from a state to itself.
//
// A texture with a stencil plane (D32S8) has one mip (createTexture refuses more): the planes move together under the all-subresources transition, which is
// the only one the single-mip path makes, while a per-mip transition names plane 0's subresource only.
#pragma once

#include <vector>

#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

// A state change of one subresource, or of all of them (kAllSubresources).
struct Transition
{
    UINT subresource;
    D3D12_RESOURCE_STATES from, to;
};
constexpr UINT kAllSubresources = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;

// A buffer going to `to`: nothing when it is there already.
void planBufferUse(D3D12_RESOURCE_STATES &state, D3D12_RESOURCE_STATES to, std::vector<Transition> &out);

// A texture (one state per mip) going to `to`. `mip` >= 0 names one mip of a texture that has several; -1, or any mip of a one-mip texture, is every mip.
// When the mips are in one state, one all-subresources transition moves them; when they are not, each mip not in `to` moves on its own.
void planTextureUse(std::vector<D3D12_RESOURCE_STATES> &mips, D3D12_RESOURCE_STATES to, int mip, std::vector<Transition> &out);

D3D12_RESOURCE_BARRIER transitionBarrier(ID3D12Resource *resource, const Transition &t);

// The barriers waiting for the next command that reads or writes. A second transition of a subresource already waiting in the batch needs the batch sent
// first (conflicts), and the all-subresources transition overlaps every subresource of its resource; transitions of different subresources of one resource
// share a batch. Other barriers (UAV) never conflict. (Moved here from CommandListImpl::addBarrier in d3d12_commands.cpp, which made the rule per resource.)
class BarrierBatch
{
public:
    bool conflicts(const D3D12_RESOURCE_BARRIER &b) const;
    void push(const D3D12_RESOURCE_BARRIER &b) { pending_.push_back(b); }
    bool empty() const { return pending_.empty(); }
    const std::vector<D3D12_RESOURCE_BARRIER> &pending() const { return pending_; }
    void clear() { pending_.clear(); }

private:
    std::vector<D3D12_RESOURCE_BARRIER> pending_;
};

} // namespace kamata::rhi::d3d12
