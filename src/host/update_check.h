// The latest-version check and the updater's decisions (Stratos D0008, after Kamata's host/update_check.h, the owner's
// code): no network, no window and no file, so that a test can run them all. The request is host/update_net.h; the
// question, the swap and the start again are the port's app/update_launch.h (Stratos's src/app, see docs/NEW_PORT.md).
// The names (release repository, package, exe) come from host/port_identity.h; an empty kReleaseRepo turns it off.
// The comments' examples use Stratos's names ("Stratos-1.2.0-win64.zip", stratos.exe).
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace spe::host::update {

// A release number as the program (src/app/stratos.rc's ProductVersion) and the release tags write it.
struct Version {
    unsigned major = 0, minor = 0, patch = 0;
    friend bool operator==(const Version&, const Version&) = default;
};

// "1.2.0" or "v1.2.0" (a capital V too); nothing else. A pre-release ("1.2.0-rc1"), a build suffix, a missing or extra
// part, a sign or a space is refused (nullopt), so such a tag is never offered.
std::optional<Version> parse_version(std::string_view text);

// "1.2.0": the text a version is shown and recorded as (`update_notified`).
std::string version_text(const Version& v);

// True when `latest` is a later release than `current` (part by part: 1.10.0 is later than 1.9.0).
bool is_newer(const Version& latest, const Version& current);

// The `tag_name` of the top-level object of GitHub's "latest release" answer, or nullopt when the text is not a JSON
// object with that key as a plain string (one with an escape is refused: a real tag has none).
std::optional<std::string> extract_tag_name(std::string_view json);

// The SHA-256 (64 lower-case hex digits) GitHub gives as `digest` ("sha256:...") for the asset named `name` in the
// answer's top-level `assets` array, or nullopt (no such asset, no digest, another algorithm).
std::optional<std::string> extract_asset_sha256(std::string_view json, std::string_view name);

// What the start knows when it decides.
struct Question {
    bool enabled = true;                     // the ini's `check_updates` (and no SPE_NO_UPDATE_CHECK, kReleaseRepo set)
    Version current;                         // the running program
    std::optional<std::string> latest_tag;   // the answer's tag_name; nullopt when there was no answer
    std::string notified;                    // stratos.ini's `update_notified`: the version already asked about, or ""
};

// The release to offer, or nullopt: the check is on, there was an answer, its tag is a release later than the running
// program, and the player was not asked about it (or a later one) before.
std::optional<Version> update_to_offer(const Question& q);

// The release's package (scripts/package.py): "Stratos-1.2.0-win64.zip".
std::string asset_name(const Version& v);

// Where the package is: a fixed pattern from the version, never a URL out of the answer.
// "/danisandoval/Stratos/releases/download/v1.2.0/Stratos-1.2.0-win64.zip" on github.com.
std::string asset_path(const Version& v);

// A URL's parts, for the request and its redirects.
struct Url {
    bool https = true;
    std::string host;
    std::uint16_t port = 443;
    std::string path;  // with its query, starting with '/'
};

// "https://host[:port]/path" or "http://..."; nullopt for anything else (no user info, no fragment kept).
std::optional<Url> parse_url(std::string_view text);

// Whether the download may follow a redirect to `to`: HTTPS to github.com or a host under githubusercontent.com. With
// a test base (`test_host` not empty, SPE_UPDATE_BASE) only that host, over HTTP.
bool redirect_allowed(const Url& to, std::string_view test_host);

// The files an update puts in place, as the package names them (inside its folder kPackageName): kExeName first.
// Never the player's own files: <stem>.ini, <stem>.sav and, when the save has one, <stem>.pads.
const std::vector<std::string>& updated_files();

struct ZipEntry {
    std::string name;  // as in the zip ("Stratos/stratos.exe")
    std::string data;
};

// The entries of `zip` named in `wanted` (each must be there, stored or deflated, its CRC-32 right, at most 64 MiB
// inflated), in the order of `wanted`. False and `error` set otherwise. No encryption, no ZIP64, one disk.
bool read_zip(std::string_view zip, const std::vector<std::string>& wanted, std::vector<ZipEntry>& out,
              std::string& error);

}  // namespace spe::host::update
