// Crash log the agent can read (STATUS week-1 kit): on a fatal error or an unhandled exception, writes
// <dir>/crash-<time>.txt (reason, context lines, symbolised stack) and <dir>/crash-<time>.dmp (minidump).
#pragma once

#include <functional>
#include <string>

namespace spe::core {

// Installs the unhandled-exception filter. `context` adds lines to every report (field number, recent calls...).
void install_crash_handler(const std::string& dir, std::function<std::string()> context);

// Writes a report for `reason` and exits the process with code 3.
[[noreturn]] void crash(const std::string& reason);

}  // namespace spe::core
