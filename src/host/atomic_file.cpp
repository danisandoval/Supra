#include "host/atomic_file.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <random>

#include <io.h>
#include <windows.h>

namespace spe::host {

namespace fs = std::filesystem;

namespace {

// A virus scanner, the search indexer or a sync client may hold one of our files for a few milliseconds; the open
// or the move then fails with a sharing error although nothing is wrong. Retried briefly (at most ~400 ms).
template <class Attempt>
DWORD retry_while_busy(Attempt attempt) {
    DWORD err = attempt();
    for (int retry = 0; retry < 10 && (err == ERROR_SHARING_VIOLATION || err == ERROR_LOCK_VIOLATION); ++retry) {
        Sleep(DWORD(std::min(10 * (retry + 1), 50)));
        err = attempt();
    }
    return err;
}

// Writes and flushes `bytes` to `file` (the rename must not reach the disk before the data does).
bool write_flushed(const fs::path& file, std::string_view bytes, std::string& error) {
    std::FILE* out = nullptr;
    const DWORD err = retry_while_busy([&]() -> DWORD {
        if (_wfopen_s(&out, file.c_str(), L"wb") == 0) return 0;
        unsigned long why = 0;
        _get_doserrno(&why);
        return why ? DWORD(why) : DWORD(ERROR_FILE_INVALID);
    });
    if (err || !out) return error = "cannot open " + file.string() + " to write (error " + std::to_string(err) + ")", false;
    bool good = std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
    good = good && std::fflush(out) == 0 && _commit(_fileno(out)) == 0;
    good = (std::fclose(out) == 0) && good;
    if (!good) return error = "cannot write " + file.string(), false;
    return true;
}

}  // namespace

bool write_file_atomic(const fs::path& target, std::string_view bytes, std::string& error) {
    std::error_code ec;
    if (target.has_parent_path()) fs::create_directories(target.parent_path(), ec);
    if (ec) return error = "cannot make the folder of " + target.string() + ": " + ec.message(), false;
    std::random_device entropy;
    fs::path temp = target;
    temp += ".tmp" + std::to_string((std::uint64_t(entropy()) << 32) ^ entropy());
    if (!write_flushed(temp, bytes, error)) {
        fs::remove(temp, ec);
        return false;
    }
    const DWORD err = retry_while_busy([&]() -> DWORD {
        return MoveFileExW(temp.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)
                   ? 0
                   : GetLastError();
    });
    if (err) {
        fs::remove(temp, ec);
        return error = "cannot replace " + target.string() + " (error " + std::to_string(err) + ")", false;
    }
    return true;
}

bool read_file(const fs::path& path, std::string& bytes, std::string& error) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return error = "cannot open " + path.string(), false;
    bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    if (in.bad()) return error = "cannot read " + path.string(), false;
    return true;
}

}  // namespace spe::host
