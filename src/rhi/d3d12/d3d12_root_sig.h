// Split out of src/gsx/gpu/d3d12/d3d12_impl.h and d3d12_layout.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow of those files: Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the files it comes from).
//
// rhi/d3d12/d3d12_root_sig.h -- a Layout as a Direct3D 12 root signature with the tables that find a register's parameter
// without a lookup, and the cache that builds each one once. Private to rhi/d3d12/.
#pragma once

#include <memory>
#include <mutex>
#include <vector>

#include "rhi/d3d12/d3d12_common.h"
#include "rhi/layout.h"

namespace kamata::rhi::d3d12 {

// A root signature built from a Layout, and the arrays that find a register's root parameter without a lookup.
struct RootSig
{
    Layout layout; // the bindings of the first layout that asked for this root signature (its name is only a label)
    ComPtr<ID3D12RootSignature> sig;
    // Root parameter of a register: [0] constants / [1] root SRV / [2] root UAV by register; -1: none.
    int8_t constants[32], srv[32], uav[32];
    uint8_t heapTables = 0; // the root parameter of the first heap table (rhi/layout.h kHeapSpaces): after the layout's own
};

// The root signatures of a device, built on first use. Thread-safe; a returned pointer stays valid for the cache's life.
class RootSigCache
{
public:
    RootSigCache(ID3D12Device *device, uint32_t anisotropy)
        : device_(device), anisotropy_(anisotropy < 1 ? 1 : anisotropy > 16 ? 16 : anisotropy) // 1 to 16 is what every device accepts
    {
    }

    // Throws rhi::Error when the layout is not valid or the API refuses it.
    RootSig *get(const Layout &l);

private:
    ID3D12Device *device_; // not owned: the device outlives its root signatures
    uint32_t anisotropy_;
    std::mutex lock_;
    std::vector<std::unique_ptr<RootSig>> sigs_; // few: found by their bindings, a pipeline keeps its pointer
};

} // namespace kamata::rhi::d3d12
