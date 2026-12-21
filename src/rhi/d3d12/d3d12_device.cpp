// Imported from Fukami (rrv-recomp) src/gsx/gpu/d3d12/d3d12_device.cpp at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f, then adapted in Kamata; the verbatim copy is commit 1acf869 of k0/gpu-import.
// Authors by git log --follow (39 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for this file after the adaptation).
//
// Stratos: from Kamata b032b3ee (D0004 item 5). Adapted: the adapter "warp" (Microsoft's software rasterizer, for the
// faithful renderer's tests and `spe run`), no ray-tracing interface, and no vendor upscaler built in (FSR 2 and DLSS
// need third-party code Stratos has not fetched): Device::upscaler answers null with the reason.
//
// rhi/d3d12/d3d12_device.cpp -- the device: adapter choice, the pieces it is made of (d3d12_queue.h,
// d3d12_descriptor_pools.h, d3d12_root_sig.h, d3d12_caps.h), the pool of command-list wrappers, and the retire queue's hookup.
#include "rhi/d3d12/d3d12_caps.h"
#include "rhi/d3d12/d3d12_impl.h"
#include "rhi/d3d12/d3d12_removal.h"

#include <cassert>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>

namespace kamata::rhi {

const char *backendName(Backend b)
{
    return b == Backend::D3D12 ? "Direct3D 12" : "?";
}

#if defined(_WIN32)
namespace d3d12 {
std::unique_ptr<Device> create(const DeviceOptions &o);
std::vector<std::string> listAdapters();
}
#endif

std::vector<std::string> Device::adapters()
{
#if defined(_WIN32)
    return d3d12::listAdapters();
#else
    return {};
#endif
}

std::unique_ptr<Device> Device::create(Backend b, const DeviceOptions &o)
{
#if defined(_WIN32)
    if (b == Backend::D3D12)
        return d3d12::create(o);
#endif
    (void)o;
    char message[100];
    std::snprintf(message, sizeof message, "Device::create: the %s backend is not built into this program", backendName(b));
    fail(kLimitExceeded, message, __FILE__, __LINE__);
}

} // namespace kamata::rhi

namespace kamata::rhi::d3d12 {
namespace {

struct HardwareAdapter
{
    ComPtr<IDXGIAdapter1> adapter;
    std::string name;
};

// The hardware adapters (software ones left out) in enumeration order, with their names.
std::vector<HardwareAdapter> hardwareAdapters()
{
    std::vector<HardwareAdapter> out;
    ComPtr<IDXGIFactory4> dxgi;
    GPU_CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&dxgi)));
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; dxgi->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 desc{};
        if (FAILED(adapter->GetDesc1(&desc)) || (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
            continue;
        char name[256];
        WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name), nullptr, nullptr);
        out.push_back({adapter, name});
    }
    return out;
}

std::string lowerCase(std::string s)
{
    for (char &ch : s)
        ch = char(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

// A position in Device::adapters(), or a part of an adapter's name (case-insensitive); the system's default adapter (null) when
// `want` is empty; WARP for "warp" (Stratos).
ComPtr<IUnknown> chooseAdapter(const std::string &want)
{
    if (want.empty())
        return nullptr;
    if (lowerCase(want) == "warp")
    {
        ComPtr<IDXGIFactory4> dxgi;
        GPU_CHECK(CreateDXGIFactory1(IID_PPV_ARGS(&dxgi)));
        ComPtr<IDXGIAdapter> warp;
        GPU_CHECK(dxgi->EnumWarpAdapter(IID_PPV_ARGS(&warp)));
        return warp;
    }
    const std::vector<HardwareAdapter> all = hardwareAdapters();
    char *end = nullptr;
    const unsigned long index = std::strtoul(want.c_str(), &end, 10);
    if (end && end != want.c_str() && *end == '\0')
    {
        if (index < all.size())
            return all[index].adapter;
    }
    else
    {
        const std::string lower = lowerCase(want);
        for (const HardwareAdapter &a : all)
            if (lowerCase(a.name).find(lower) != std::string::npos)
                return a.adapter;
    }
    char message[200];
    std::snprintf(message, sizeof message, "adapter '%s': no hardware adapter matches", want.c_str());
    fail(kLimitExceeded, message, __FILE__, __LINE__);
}

ComPtr<ID3D12Device> createDevice(const DeviceOptions &o)
{
    if (o.debug)
    {
        ComPtr<ID3D12Debug> dbg;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&dbg))))
        {
            dbg->EnableDebugLayer();
            ComPtr<ID3D12Debug1> dbg1;
            if (o.gpuValidation && SUCCEEDED(dbg.As(&dbg1))) // the validation that runs on the GPU timeline: slow, finds what the CPU-side layer cannot
                dbg1->SetEnableGPUBasedValidation(TRUE);
        }
    }
    enableRemovalData(o.gpuCrashReport); // the page-fault data (and, asked for, the breadcrumbs) a lost device is explained with (rhi::Error::lossReport)
    ComPtr<ID3D12Device> device;
    GPU_CHECK(D3D12CreateDevice(chooseAdapter(o.adapter).Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)));
    requireBindingModel(device.Get(), o.maxShaderModel);
    return device;
}

} // namespace

std::unique_ptr<Device> create(const DeviceOptions &o) { return std::make_unique<DeviceImpl>(o); }

std::vector<std::string> listAdapters()
{
    std::vector<std::string> names;
    for (const HardwareAdapter &a : hardwareAdapters())
        names.push_back(a.name);
    return names;
}

DeviceImpl::DeviceImpl(const DeviceOptions &o)
    : options_(o), device_(createDevice(o)), debug_(o.debug ? DebugSink(device_.Get(), !o.debugCollect) : DebugSink()), queue_(device_.Get()),
      profiler_(device_.Get(), queue_.queue()), pools_(device_.Get()), rootSigs_(device_.Get(), o.anisotropy),
      caps_(probeCaps(device_.Get(), queue_.queue(), o)), scopeTimer_(device_.Get(), queue_.queue(), caps_.timestampFrequency), retire_(o.parkedMs)
{
    trackDevice(device_.Get()); // after every member is made: a constructor that throws leaves no pointer to a device that is gone
}

DeviceImpl::~DeviceImpl()
{
    flushForTeardown(); // (a lost device has nothing left to wait for, and a layer error after the wait does not matter: the device is going away)
    // The passes and recorders are gone (rhi/gpu.h): no view is left in either upscaler. A recorder's last release is only queued (it has no later call to act on it): settled here, then checked.
    if (fsr_)
        fsr_->settleReleases();
    if (dlss_)
        dlss_->settleReleases();
    assert((!fsr_ || fsr_->viewCount() == 0) && (!dlss_ || dlss_->viewCount() == 0) && "a recorder outlived the device it draws with");
    fsr_.reset();    // its contexts go to the retire queue
    retire_.clear(); // the objects it holds release their descriptors into this device; the retired DLSS views free their resources into a Streamline that is still up
    dlssHooks_ = nullptr;
    dlss_.reset();   // the GPU is idle: what is left of its resources is freed and Streamline shut down
    lists_.clear();
    untrackDevice(device_.Get());
}

bool DeviceImpl::supports(Format f, uint32_t formatUse) const { return formatSupports(device_.Get(), f, formatUse); }

std::string DeviceImpl::adapterName() const
{
    ComPtr<IDXGIFactory4> dxgi;
    if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&dxgi))))
        return "?";
    const LUID luid = device_->GetAdapterLuid();
    ComPtr<IDXGIAdapter1> adapter;
    for (UINT i = 0; dxgi->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        DXGI_ADAPTER_DESC1 desc{};
        if (SUCCEEDED(adapter->GetDesc1(&desc)) && std::memcmp(&desc.AdapterLuid, &luid, sizeof(luid)) == 0)
        {
            char name[256];
            WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name), nullptr, nullptr);
            return name;
        }
    }
    return "?";
}

MemoryInfo DeviceImpl::memoryInfo()
{
    std::call_once(adapter3Once_, [&] {
        ComPtr<IDXGIFactory4> f;
        if (SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&f))))
            f->EnumAdapterByLuid(device_->GetAdapterLuid(), IID_PPV_ARGS(&adapter3_));
    });
    MemoryInfo m;
    DXGI_QUERY_VIDEO_MEMORY_INFO l{}, n{};
    if (adapter3_ && SUCCEEDED(adapter3_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &l)) &&
        SUCCEEDED(adapter3_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &n)))
    {
        m.valid = true;
        m.localUsage = l.CurrentUsage, m.localBudget = l.Budget, m.nonLocalUsage = n.CurrentUsage, m.nonLocalBudget = n.Budget;
    }
    return m;
}

void DeviceImpl::takeScopeTimes(std::vector<ScopeTime> &out) { scopeTimer_.collect(queue_.completed(), out); }

// The vendor halves (Kamata: FSR 2 and DLSS in DLAA mode). Stratos builds neither yet: null with the reason, unless a test installed one.
TemporalUpscaler *DeviceImpl::upscaler(UpscalerKind kind, std::string &why)
{
    if (kind == UpscalerKind::Fsr)
    {
        if (!fsrTried_)
        {
            fsrTried_ = true;
            fsrWhy_ = "no vendor upscaler is built into this program";
        }
        why = fsrWhy_;
        return fsr_.get();
    }
    if (!dlssTried_)
    {
        dlssTried_ = true;
        dlssWhy_ = "no vendor upscaler is built into this program";
    }
    why = dlssWhy_;
    return dlss_.get();
}

void DeviceImpl::presentBegin(IDXGISwapChain *chain, UINT syncInterval, UINT flags)
{
    if (dlssHooks_)
        dlssHooks_->presentBegin(chain, syncInterval, flags);
}

void DeviceImpl::presentEnd(UINT flags)
{
    if (dlssHooks_)
        dlssHooks_->presentEnd(flags);
}

void DeviceImpl::installUpscaler(UpscalerKind kind, std::unique_ptr<TemporalUpscaler> u)
{
    flush();
    if (kind == UpscalerKind::Fsr)
    {
        fsr_ = std::move(u);
        fsrWhy_.clear();
        fsrTried_ = fsr_ != nullptr; // none installed: the device makes its own at the next request
    }
    else
    {
        dlssHooks_ = nullptr; // (before the old one is destroyed)
        dlss_ = std::move(u);
        dlssHooks_ = dynamic_cast<PresentHooks *>(dlss_.get());
        dlssWhy_.clear();
        dlssTried_ = dlss_ != nullptr;
    }
}

bool DeviceImpl::removeDevice()
{
    ComPtr<ID3D12Device5> d5;
    if (SUCCEEDED(device_.As(&d5)))
    {
        d5->RemoveDevice();
        return true;
    }
    return false;
}

// ---- command lists and the fence ---------------------------------------------------------------------------------------------------

CommandList *DeviceImpl::begin()
{
    retire_.collect(queue_.completed());
    profiler_.collect();
    const QueueAndAllocators::Allocator a = queue_.acquire();
    CommandListImpl *w;
    {
        std::lock_guard<std::mutex> lock(listLock_);
        if (!freeLists_.empty())
        {
            w = freeLists_.back();
            freeLists_.pop_back();
        }
        else
        {
            lists_.push_back(std::make_unique<CommandListImpl>(rootSigs_, pools_.shader, scopeTimer_, profiler_));
            w = lists_.back().get();
        }
    }
    try
    {
        w->open(device_.Get(), a.allocator, a.slot); // driver calls, outside the lock
    }
    catch (...)
    {
        std::lock_guard<std::mutex> lock(listLock_);
        freeLists_.push_back(w); // a failed open (a lost device) does not lose the wrapper or the allocator
        queue_.giveBack(a.slot);
        throw;
    }
    return w;
}

uint64_t DeviceImpl::submit(CommandList *cl)
{
    CommandListImpl *c = static_cast<CommandListImpl *>(cl);
    if (c->openScopeCount() != 0) // a misuse: the list goes back (its allocator and wrapper too) and the caller is told
    {
        c->abandon();
        queue_.giveBack(c->allocator());
        {
            std::lock_guard<std::mutex> lock(listLock_);
            freeLists_.push_back(c);
        }
        fail(kLimitExceeded, "submit: a scope is still open (every beginScope needs its endScope); the list was not submitted", __FILE__, __LINE__);
    }
    c->close();
    const uint64_t value = queue_.submit(c->list(), c->allocator());
    if (c->stamps())
        scopeTimer_.submitted(c->stamps(), c->scopeNames(), value); // timed once the GPU is past `value`
    {
        std::lock_guard<std::mutex> lock(listLock_);
        freeLists_.push_back(c);
    }
    debug_.check(); // an invalid call in the list, or in the submit itself, fails here
    return value;
}

uint64_t DeviceImpl::mark() { return queue_.signal(); } // a fence value the GPU reaches after everything submitted so far

double DeviceImpl::wait(uint64_t value)
{
    // A lost device completes every fence (its value reads as the maximum), so the early return below would hide the loss: the reason is asked first, and any reason is a lost device.
    if (const HRESULT removed = device_->GetDeviceRemovedReason(); FAILED(removed))
        failDeviceRemoved(removed, "the wait for the GPU (the device was lost)", __FILE__, __LINE__);
    if (queue_.completed() >= value)
        return 0.0;
    const auto t0 = std::chrono::steady_clock::now();
    // The parked objects (begin) released one at a time while the GPU is still short of the value: the
    // thread would only wait here (at most one release past the fence).
    retire_.releaseWhile([&] { return queue_.completed() < value; });
    queue_.waitFor(value);
    if (const HRESULT removed = device_->GetDeviceRemovedReason(); FAILED(removed)) // the device was lost while the wait ran: the wait returned, and this says why
        failDeviceRemoved(removed,"the wait for the GPU (the device was lost)", __FILE__, __LINE__);
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    debug_.check(); // what the GPU found while it ran the lists
    return ms;
}

} // namespace kamata::rhi::d3d12
