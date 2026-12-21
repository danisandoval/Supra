#include "core/profile.h"

#include <windows.h>

#include <dbghelp.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

namespace spe::core {

namespace {

constexpr int kDepth = 48;

struct Profile {
    std::string path;
    HANDLE target = nullptr;
    std::atomic<bool> stop{false};
    std::thread sampler;
    std::mutex mutex;
    std::vector<std::vector<DWORD64>> stacks;  // innermost first
};

Profile* g_profile = nullptr;

void sample(Profile& p) {
    std::vector<DWORD64> frames;
    frames.reserve(kDepth);
    while (!p.stop.load()) {
        Sleep(1);
        if (SuspendThread(p.target) == DWORD(-1)) continue;
        // While the thread is held nothing here allocates (it may hold the heap's lock): the x64 unwinder only.
        CONTEXT ctx{};
        ctx.ContextFlags = CONTEXT_FULL;
        frames.clear();
        if (GetThreadContext(p.target, &ctx)) {
            for (int i = 0; i < kDepth && ctx.Rip; ++i) {
                frames.push_back(ctx.Rip);
                DWORD64 image = 0;
                PRUNTIME_FUNCTION fn = RtlLookupFunctionEntry(ctx.Rip, &image, nullptr);
                if (!fn) {  // a leaf: the return address is at the stack pointer
                    ctx.Rip = *reinterpret_cast<const DWORD64*>(ctx.Rsp);
                    ctx.Rsp += 8;
                } else {
                    PVOID data = nullptr;
                    DWORD64 establisher = 0;
                    RtlVirtualUnwind(UNW_FLAG_NHANDLER, image, ctx.Rip, fn, &ctx, &data, &establisher, nullptr);
                }
            }
        }
        ResumeThread(p.target);
        if (!frames.empty()) {
            std::lock_guard lock(p.mutex);
            p.stacks.push_back(frames);
        }
    }
}

std::string name_of(DWORD64 address, std::unordered_map<DWORD64, std::string>& cache) {
    HANDLE proc = GetCurrentProcess();
    char buf[sizeof(SYMBOL_INFO) + 512] = {};
    auto* s = reinterpret_cast<SYMBOL_INFO*>(buf);
    s->SizeOfStruct = sizeof(SYMBOL_INFO);
    s->MaxNameLen = 511;
    DWORD64 displacement = 0;
    if (!SymFromAddr(proc, address, &displacement, s)) return "?";
    const DWORD64 start = address - displacement;
    if (auto it = cache.find(start); it != cache.end()) return it->second;
    return cache[start] = s->Name;
}

void report() {
    Profile& p = *g_profile;
    p.stop = true;
    if (p.sampler.joinable()) p.sampler.join();
    std::unordered_map<DWORD64, std::string> cache;
    std::map<std::string, std::pair<std::size_t, std::size_t>> counts;  // name -> self, inclusive
    for (const auto& st : p.stacks) {
        std::vector<std::string> seen;
        for (std::size_t i = 0; i < st.size(); ++i) {
            const std::string n = name_of(st[i], cache);
            if (i == 0) ++counts[n].first;
            if (std::find(seen.begin(), seen.end(), n) == seen.end()) {
                seen.push_back(n);
                ++counts[n].second;
            }
        }
    }
    std::vector<std::pair<std::string, std::pair<std::size_t, std::size_t>>> rows(counts.begin(), counts.end());
    FILE* f = std::fopen(p.path.c_str(), "w");
    if (!f) return;
    const double total = double(std::max<std::size_t>(1, p.stacks.size()));
    std::fprintf(f, "samples %zu\n\n== self ==\n", p.stacks.size());
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.first > b.second.first; });
    for (std::size_t i = 0; i < rows.size() && i < 80; ++i)
        std::fprintf(f, "%6.2f%%  %6.2f%%  %s\n", 100.0 * double(rows[i].second.first) / total,
                     100.0 * double(rows[i].second.second) / total, rows[i].first.c_str());
    std::fprintf(f, "\n== inclusive ==\n");
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second.second > b.second.second; });
    for (std::size_t i = 0; i < rows.size() && i < 150; ++i)
        std::fprintf(f, "%6.2f%%  %6.2f%%  %s\n", 100.0 * double(rows[i].second.second) / total,
                     100.0 * double(rows[i].second.first) / total, rows[i].first.c_str());
    std::fclose(f);
}

}  // namespace

void start_profile_from_env() {
    const char* path = std::getenv("SPE_PROFILE");
    if (!path || !*path || g_profile) return;
    g_profile = new Profile;
    g_profile->path = path;
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    DuplicateHandle(proc, GetCurrentThread(), proc, &g_profile->target,
                    THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0);
    g_profile->sampler = std::thread(sample, std::ref(*g_profile));
    std::atexit(report);
}

}  // namespace spe::core
