// rhi/present/swapchain.cpp -- Swapchain::create: the backend's swap chain for the device's backend (see swapchain.h).
#include "rhi/present/swapchain.h"

#include "rhi/error.h"

namespace kamata::rhi {

#if defined(_WIN32)
namespace d3d12 {
std::unique_ptr<Swapchain> createSwapchain(Device &device, const SwapchainDesc &d);
}
#endif

std::unique_ptr<Swapchain> Swapchain::create(Device &device, const SwapchainDesc &d)
{
#if defined(_WIN32)
    if (device.backend() == Backend::D3D12)
        return d3d12::createSwapchain(device, d);
#endif
    (void)d;
    fail(kLimitExceeded, "Swapchain::create: the device's backend has no swap chain built into this program", __FILE__, __LINE__);
}

} // namespace kamata::rhi
