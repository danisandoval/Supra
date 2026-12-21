// Split out of src/gsx/gpu/d3d12/d3d12_layout.cpp of Fukami (rrv-recomp) at commit a8f9d66b23607a8492b85311743d8dcc9da4a64f; imported in K0 (commit 1acf869 of k0/gpu-import) and adapted in Kamata.
// Authors by git log --follow (2 commits): Dani Sandoval. GPL-3.0; imported with the owner's OK (2026-11-01).
// Audit: docs/research/gsx-import-audit.md (name scan clean for the file it comes from).
//
// rhi/d3d12/d3d12_root_sig.cpp -- the cache of root signatures (see d3d12_root_sig.h): each distinct set of bindings is validated and built
// once, with the arrays that find a register's root parameter without a lookup.
#include "rhi/d3d12/d3d12_root_sig.h"

#include <cstdio>
#include <cstring>

#include "rhi/d3d12/d3d12_layout.h"

namespace kamata::rhi::d3d12 {

RootSig *RootSigCache::get(const Layout &l)
{
    std::lock_guard<std::mutex> lock(lock_);
    for (const std::unique_ptr<RootSig> &known : sigs_)
        if (sameBindings(known->layout, l))
            return known.get();
    if (!valid(l))
    {
        char message[160];
        std::snprintf(message, sizeof message, "layout '%s' is not valid (limits or a register used twice)", l.name);
        fail(kLimitExceeded, message, __FILE__, __LINE__);
    }
    ComPtr<ID3DBlob> blob = serializeLayout(l, anisotropy_);

    auto rs = std::make_unique<RootSig>();
    rs->layout = l;
    GPU_CHECK(device_->CreateRootSignature(0, blob->GetBufferPointer(), blob->GetBufferSize(), IID_PPV_ARGS(&rs->sig)));
    std::memset(rs->constants, -1, sizeof rs->constants);
    std::memset(rs->srv, -1, sizeof rs->srv);
    std::memset(rs->uav, -1, sizeof rs->uav);
    rs->heapTables = l.paramCount;
    for (uint8_t p = 0; p < l.paramCount; ++p)
    {
        const Param &q = l.params[p];
        switch (q.kind)
        {
        case ParamKind::Constants: rs->constants[q.reg] = int8_t(p); break;
        case ParamKind::Buffer: rs->srv[q.reg] = int8_t(p); break;
        case ParamKind::RwBuffer: rs->uav[q.reg] = int8_t(p); break;
        }
    }
    sigs_.push_back(std::move(rs));
    return sigs_.back().get();
}

} // namespace kamata::rhi::d3d12
