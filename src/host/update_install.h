// The updater's swap (D0008): a release's files put in place beside the running program. Files only (no network, no
// window), so that a test can run it in a folder of its own.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "host/update_check.h"

namespace spe::host::update {

// The package's entries an update takes: kPackageName + "/" + each of updated_files(), kExeName first.
std::vector<std::string> package_entries();

// Puts `entries` (package_entries' order, as read_zip gives them) in place beside `exe`, the running program:
// - the program: written as <exe>.new, the running one renamed to <exe>.old (Windows allows renaming a running exe),
//   then <exe>.new to <exe>; a failed step puts the old one back. It must start with "MZ".
// - the other files (README.txt, LICENSE, THIRD_PARTY_NOTICES.txt): replaced whole; a failure there is one line of
//   `notes`, not a failed update.
// Nothing else in the folder is touched (<stem>.ini, <stem>.sav, <stem>.pads). False and `error` set when the program
// stays as it was.
bool install(const std::filesystem::path& exe, const std::vector<ZipEntry>& entries, std::vector<std::string>& notes,
             std::string& error);

// Removes <exe>.old, which the last update left (the program it replaced may have still been running). Quiet: false
// when it is there and could not be removed yet.
bool remove_old_program(const std::filesystem::path& exe);

}  // namespace spe::host::update
