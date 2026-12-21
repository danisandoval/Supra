// rhi/d3d12/d3d12_removal.h -- what the backend keeps for a lost device (DRED) and for the allocation test hook. Private to rhi/d3d12/.
#pragma once

#include "rhi/d3d12/d3d12_common.h"

namespace kamata::rhi::d3d12 {

// Switches on the device-removed extended data for the devices made after it: the page-fault data always (measured: no cost), the auto breadcrumbs only when asked for (`breadcrumbs`: 8 to 10% of the GPU frame time at 1440p, measured: docs/status/k10/real-machine.md). Called before D3D12CreateDevice; where the system does not offer it, nothing happens.
void enableRemovalData(bool breadcrumbs);

// The device whose loss `noteDeviceLost` reads (the last one made: the program has one). The device's constructor and destructor.
void trackDevice(ID3D12Device *device);
void untrackDevice(ID3D12Device *device);

// (`noteDeviceLost` and `checkAllocationHook`, which the macros of d3d12_common.h call, are declared there.)

// Sets the allocation test hook (rhi/test_hooks.h): the `afterAllocations`-th allocation from now on fails (0: the next; negative: off), once.
void setAllocationFailure(long afterAllocations);

} // namespace kamata::rhi::d3d12
