// rhi/d3d12/d3d12_swapchain.cpp -- the flip-model swap chain on the device's direct queue (see rhi/present/swapchain.h).
#include "rhi/present/swapchain.h"

#include <chrono>
#include <vector>

#include "rhi/d3d12/d3d12_impl.h"

#include <dwmapi.h>
#include <dxgi1_6.h>

namespace kamata::rhi::d3d12 {
namespace {

constexpr DXGI_FORMAT kFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

[[noreturn]] void refuse(const char *what) { fail(kLimitExceeded, what, __FILE__, __LINE__); }

bool systemAllowsTearing(IDXGIFactory4 *factory)
{
    ComPtr<IDXGIFactory5> factory5;
    BOOL allowed = FALSE;
    return SUCCEEDED(factory->QueryInterface(IID_PPV_ARGS(&factory5))) &&
           SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &allowed, sizeof allowed)) && allowed;
}

// Query-performance-counter ticks on the timeline of std::chrono::steady_clock (nanoseconds). MSVC's steady_clock is the performance counter; the swap
// chain's test compares the two clocks, so this is observed and not assumed.
int64_t ticksToNs(uint64_t ticks)
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    const uint64_t f = uint64_t(frequency.QuadPart);
    return int64_t((ticks / f) * 1000000000ull + (ticks % f) * 1000000000ull / f);
}

class D3D12Swapchain final : public Swapchain
{
public:
    D3D12Swapchain(DeviceImpl &device, const SwapchainDesc &d);
    ~D3D12Swapchain() override;

    uint32_t width() const override { return width_; }
    uint32_t height() const override { return height_; }
    bool tearingAvailable() const override { return tearing_; }
    bool waitForFrame(uint32_t timeoutMs, FrameWait *wait) override;
    Texture *backBuffer() override { return buffers_[chain_->GetCurrentBackBufferIndex()].get(); }
    PresentStatus present(PresentMode mode) override;
    void resize(uint32_t w, uint32_t h) override;
    DisplayTiming displayTiming() override;
    OutputColour outputColour() override;

private:
    UINT flags() const;
    void wrapBuffers();

    DeviceImpl &device_;
    uint32_t count_;
    bool tearing_;
    uint32_t width_ = 0, height_ = 0;
    ComPtr<IDXGISwapChain3> chain_;
    HANDLE latency_ = nullptr; // the waitable object: a handle this class closes
    std::vector<std::shared_ptr<TextureImpl>> buffers_;
};

UINT D3D12Swapchain::flags() const
{
    return DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT | (tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u);
}

D3D12Swapchain::D3D12Swapchain(DeviceImpl &device, const SwapchainDesc &d) : device_(device), count_(d.bufferCount)
{
    HWND window = static_cast<HWND>(d.nativeWindow);
    if (!window || !IsWindow(window))
        refuse("Swapchain::create: nativeWindow is not a window");
    if (count_ < 2 || count_ > 4)
        refuse("Swapchain::create: bufferCount is 2 to 4");
    if (d.maxLatency < 1 || d.maxLatency > count_)
        refuse("Swapchain::create: maxLatency is 1 to bufferCount");
    RECT client{};
    if (!GetClientRect(window, &client))
        refuse("Swapchain::create: the window has no client rectangle");
    width_ = d.width ? d.width : uint32_t(client.right);
    height_ = d.height ? d.height : uint32_t(client.bottom);
    if (width_ == 0 || height_ == 0)
        refuse("Swapchain::create: the size is 0 (give one, the window has no client area)");

    ComPtr<IDXGIFactory4> factory;
    GPU_CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
    tearing_ = d.allowTearing && systemAllowsTearing(factory.Get());
    DXGI_SWAP_CHAIN_DESC1 sd{};
    sd.Width = width_;
    sd.Height = height_;
    sd.Format = kFormat;
    sd.SampleDesc.Count = 1;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.BufferCount = count_;
    sd.Scaling = DXGI_SCALING_STRETCH;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    sd.AlphaMode = DXGI_ALPHA_MODE_IGNORE;
    sd.Flags = flags();
    ComPtr<IDXGISwapChain1> chain1;
    GPU_CHECK(factory->CreateSwapChainForHwnd(device.queue(), window, &sd, nullptr, nullptr, &chain1));
    GPU_CHECK(factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES)); // never full screen on a key press
    GPU_CHECK(chain1.As(&chain_));
    GPU_CHECK(chain_->SetMaximumFrameLatency(d.maxLatency));
    latency_ = chain_->GetFrameLatencyWaitableObject();
    wrapBuffers();
}

D3D12Swapchain::~D3D12Swapchain()
{
    device_.flushForTeardown(); // the GPU is done with the buffers before they go
    buffers_.clear();
    if (latency_)
        CloseHandle(latency_);
}

void D3D12Swapchain::wrapBuffers()
{
    buffers_.clear();
    for (uint32_t i = 0; i < count_; ++i)
    {
        ComPtr<ID3D12Resource> buffer;
        GPU_CHECK(chain_->GetBuffer(i, IID_PPV_ARGS(&buffer)));
        TextureDesc td;
        td.fmt = Format::RGBA8Unorm;
        td.w = width_;
        td.h = height_;
        td.usage = UseRenderTarget | UseCopySrc;
        td.name = "swap chain buffer";
        buffers_.push_back(device_.adoptTexture(td, std::move(buffer), D3D12_RESOURCE_STATE_PRESENT));
    }
}

bool D3D12Swapchain::waitForFrame(uint32_t timeoutMs, FrameWait *wait)
{
    // A zero-time look first tells a wait that blocks (its return is the flip) from one that did not.
    DWORD r = WaitForSingleObject(latency_, 0);
    const bool blocked = r == WAIT_TIMEOUT && timeoutMs > 0;
    if (blocked)
        r = WaitForSingleObject(latency_, timeoutMs);
    if (wait)
    {
        wait->blocked = blocked && r == WAIT_OBJECT_0;
        wait->returnNs = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    if (r == WAIT_FAILED)
        fail(HRESULT_FROM_WIN32(GetLastError()), "WaitForSingleObject(frame latency)", __FILE__, __LINE__);
    return r == WAIT_OBJECT_0; // else WAIT_TIMEOUT
}

PresentStatus D3D12Swapchain::present(PresentMode mode)
{
    if (mode == PresentMode::Tearing && !tearing_)
        refuse("Swapchain::present: Tearing needs tearingAvailable()");
    if (static_cast<TextureImpl *>(backBuffer())->state[0] != D3D12_RESOURCE_STATE_PRESENT)
        refuse("Swapchain::present: the back buffer is not in the present state (use(UsePresent) is its last use)");
    const UINT interval = mode == PresentMode::Sync ? 1u : 0u;
    const UINT presentFlags = mode == PresentMode::Tearing ? DXGI_PRESENT_ALLOW_TEARING : 0u;
    device_.presentBegin(chain_.Get(), interval, presentFlags);
    const HRESULT hr = chain_->Present(interval, presentFlags);
    device_.presentEnd(presentFlags);
    if (FAILED(hr))
        failCall(hr, "IDXGISwapChain::Present", __FILE__, __LINE__);
    device_.checkDebugLayer();
    return hr == DXGI_STATUS_OCCLUDED ? PresentStatus::Occluded : PresentStatus::Shown;
}

void D3D12Swapchain::resize(uint32_t w, uint32_t h)
{
    if (w == 0 || h == 0)
        refuse("Swapchain::resize: the size is 0");
    device_.flush();
    for (const std::shared_ptr<TextureImpl> &b : buffers_)
        if (b.use_count() != 1)
            refuse("Swapchain::resize: a back buffer is still held or retired elsewhere (the buffers are the swap chain's own)");
    buffers_.clear(); // every reference to a buffer goes before ResizeBuffers
    GPU_CHECK(chain_->ResizeBuffers(count_, w, h, DXGI_FORMAT_UNKNOWN, flags()));
    width_ = w;
    height_ = h;
    wrapBuffers();
    device_.checkDebugLayer();
}

DisplayTiming D3D12Swapchain::displayTiming()
{
    DWM_TIMING_INFO info{};
    info.cbSize = sizeof info;
    DisplayTiming t;
    if (FAILED(DwmGetCompositionTimingInfo(nullptr, &info)) || info.qpcRefreshPeriod == 0 || info.qpcVBlank == 0)
        return t;
    t.valid = true;
    t.refreshNs = ticksToNs(info.qpcVBlank);
    t.refreshPeriodNs = ticksToNs(info.qpcRefreshPeriod);
    return t;
}

OutputColour D3D12Swapchain::outputColour()
{
    // The output holding the window, and its colour space: PQ (G2084) when the system sends HDR to the display.
    ComPtr<IDXGIOutput> output;
    ComPtr<IDXGIOutput6> output6;
    DXGI_OUTPUT_DESC1 desc{};
    if (FAILED(chain_->GetContainingOutput(&output)) || FAILED(output.As(&output6)) || FAILED(output6->GetDesc1(&desc)))
        return OutputColour::Unknown;
    return desc.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020 ? OutputColour::Hdr : OutputColour::Sdr;
}

} // namespace

std::unique_ptr<Swapchain> createSwapchain(Device &device, const SwapchainDesc &d)
{
    return std::make_unique<D3D12Swapchain>(static_cast<DeviceImpl &>(device), d);
}

} // namespace kamata::rhi::d3d12
