#include "rhi/error.h"

#include <cstdio>

namespace kamata::rhi {

Error::Error(long code_, const char *what_, const char *file_, int line_, bool deviceLost_, uint64_t bytes_, std::shared_ptr<const std::string> lossReport_)
    : code(code_), deviceLost(deviceLost_), bytes(bytes_), lossReport(std::move(lossReport_))
{
    std::snprintf(text, sizeof text, "%s failed: 0x%08lX (%s:%d)", what_ ? what_ : "?", static_cast<unsigned long>(code_),
                  file_ ? file_ : "?", line_);
}

void fail(long code, const char *what, const char *file, int line, bool deviceLost, std::shared_ptr<const std::string> lossReport)
{
    throw Error(code, what, file, line, deviceLost, 0, std::move(lossReport));
}

void failAllocation(long code, const char *what, uint64_t bytes, const char *file, int line)
{
    char message[300];
    const double mib = static_cast<double>(bytes) / (1024.0 * 1024.0);
    std::snprintf(message, sizeof message, "%sallocating %s (%.1f MiB)", code == kOutOfMemory ? "out of memory " : "", what ? what : "?", mib);
    throw Error(code, message, file, line, false, bytes);
}

} // namespace kamata::rhi
