#include "core/crash.h"

#include <windows.h>
// dbghelp.h needs windows.h first.
#include <dbghelp.h>

#include <cstdio>
#include <ctime>
#include <filesystem>
#include <mutex>

namespace spe::core {

namespace {

std::string g_dir = "local/logs";
std::function<std::string()> g_context;
std::mutex g_lock;

std::string stamp() {
    std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_s(&tm, &t);
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", &tm);
    return buf;
}

std::string stack_text(CONTEXT* ctx) {
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_LOAD_LINES | SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(proc, nullptr, TRUE);
    std::string out;
    void* frames[48];
    USHORT n = 0;
    DWORD64 pcs[48];
    if (ctx) {
        STACKFRAME64 sf{};
        sf.AddrPC.Offset = ctx->Rip;
        sf.AddrFrame.Offset = ctx->Rbp;
        sf.AddrStack.Offset = ctx->Rsp;
        sf.AddrPC.Mode = sf.AddrFrame.Mode = sf.AddrStack.Mode = AddrModeFlat;
        CONTEXT copy = *ctx;
        while (n < 48 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &sf, &copy, nullptr,
                                     SymFunctionTableAccess64, SymGetModuleBase64, nullptr) &&
               sf.AddrPC.Offset)
            pcs[n++] = sf.AddrPC.Offset;
    } else {
        n = CaptureStackBackTrace(2, 48, frames, nullptr);
        for (USHORT i = 0; i < n; ++i) pcs[i] = reinterpret_cast<DWORD64>(frames[i]);
    }
    alignas(SYMBOL_INFO) char symbuf[sizeof(SYMBOL_INFO) + 256];
    for (USHORT i = 0; i < n; ++i) {
        auto* sym = reinterpret_cast<SYMBOL_INFO*>(symbuf);
        sym->SizeOfStruct = sizeof(SYMBOL_INFO);
        sym->MaxNameLen = 255;
        DWORD64 disp = 0;
        char line[512];
        if (SymFromAddr(proc, pcs[i], &disp, sym)) {
            IMAGEHLP_LINE64 li{};
            li.SizeOfStruct = sizeof li;
            DWORD ldisp = 0;
            if (SymGetLineFromAddr64(proc, pcs[i], &ldisp, &li))
                std::snprintf(line, sizeof line, "  %s  %s:%lu\n", sym->Name, li.FileName, li.LineNumber);
            else
                std::snprintf(line, sizeof line, "  %s+0x%llx\n", sym->Name, static_cast<unsigned long long>(disp));
        } else {
            std::snprintf(line, sizeof line, "  0x%016llx\n", static_cast<unsigned long long>(pcs[i]));
        }
        out += line;
    }
    SymCleanup(proc);
    return out;
}

void write_report(const std::string& reason, EXCEPTION_POINTERS* ep) {
    std::lock_guard<std::mutex> hold(g_lock);
    std::error_code ec;
    std::filesystem::create_directories(g_dir, ec);
    const std::string base = g_dir + "/crash-" + stamp();
    if (FILE* f = std::fopen((base + ".txt").c_str(), "w")) {
        std::fprintf(f, "reason: %s\n", reason.c_str());
        if (g_context) {
            try {
                std::fprintf(f, "%s", g_context().c_str());
            } catch (...) {
                std::fprintf(f, "(context unavailable)\n");
            }
        }
        std::fprintf(f, "stack:\n%s", stack_text(ep ? ep->ContextRecord : nullptr).c_str());
        std::fclose(f);
    }
    HANDLE h = CreateFileA((base + ".dmp").c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                           nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        MINIDUMP_EXCEPTION_INFORMATION mei{GetCurrentThreadId(), ep, FALSE};
        MiniDumpWriteDump(GetCurrentProcess(), GetCurrentProcessId(), h, MiniDumpNormal, ep ? &mei : nullptr, nullptr,
                          nullptr);
        CloseHandle(h);
    }
    std::fprintf(stderr, "spe: %s\ncrash report: %s.txt\n", reason.c_str(), base.c_str());
}

LONG WINAPI on_exception(EXCEPTION_POINTERS* ep) {
    char buf[96];
    std::snprintf(buf, sizeof buf, "unhandled exception 0x%08lX at 0x%p", ep->ExceptionRecord->ExceptionCode,
                  ep->ExceptionRecord->ExceptionAddress);
    write_report(buf, ep);
    return EXCEPTION_EXECUTE_HANDLER;
}

}  // namespace

void install_crash_handler(const std::string& dir, std::function<std::string()> context) {
    g_dir = dir;
    g_context = std::move(context);
    SetUnhandledExceptionFilter(on_exception);
}

void crash(const std::string& reason) {
    write_report(reason, nullptr);
    std::fflush(stdout);
    std::_Exit(3);
}

}  // namespace spe::core
