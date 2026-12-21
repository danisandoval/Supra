// The updater's requests (D0008, after Kamata's host/live/update_fetch.h): GitHub's "latest release" answer and the
// release's package, over HTTPS, and the SHA-256 the package is checked by. Windows only (WinHTTP, BCrypt); elsewhere
// they never answer. No window and no file.
#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <string_view>

#include "host/update_check.h"

namespace spe::host::update {

struct Answer {
    bool ok = false;   // HTTP 200 and a body within its cap
    std::string body;
    std::string why;   // when not ok: one line for the log and the message
};

// Where the requests go: GitHub (port_identity.h's kReleaseRepo), or with SPE_UPDATE_BASE=http://localhost:<port> (a developer's test server, any
// other value is refused and GitHub kept) that server for both the answer and the package.
struct Endpoints {
    Url api;          // the "latest release" answer
    Url download;     // the package's host (its path: asset_path)
    std::string test_host;  // not empty with a test base: the one host redirects may go to
};
Endpoints endpoints();

// GET the "latest release" answer (`User-Agent: <kPackageName>/<version>`, `Accept: application/vnd.github+json`): no
// redirect followed, 256 KiB at most, about 3 s.
Answer fetch_latest(const Endpoints& e, const std::string& version);

// GET the package of `v` (asset_path on e.download), following at most 5 redirects that redirect_allowed takes: 64 MiB
// at most, 60 s.
Answer fetch_package(const Endpoints& e, const Version& v, const std::string& version);

// The SHA-256 of `bytes` as 64 lower-case hex digits ("" when the system cannot make one).
std::string sha256_hex(std::string_view bytes);

}  // namespace spe::host::update
