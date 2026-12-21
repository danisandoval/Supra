#include "host/update_net.h"

#include <cstdlib>
#include <string>

#include "host/port_identity.h"

#ifdef _WIN32
#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#endif

namespace spe::host::update {

namespace {

constexpr std::size_t kAnswerCap = 256 * 1024;  // a longer answer is no release record
constexpr std::size_t kPackageCap = 64u << 20;
constexpr std::chrono::milliseconds kAnswerTime{3000}, kPackageTime{60000};
constexpr int kStepTimeoutMs = 2500, kPackageStepTimeoutMs = 15000;
constexpr int kMaxRedirects = 5;

// (host/port_identity.h's kReleaseRepo: "owner/repo")
std::string latest_path() { return "/repos/" + std::string(kReleaseRepo) + "/releases/latest"; }
const char* kGithub = "https://github.com";

}  // namespace

Endpoints endpoints() {
    Endpoints e{*parse_url("https://api.github.com" + latest_path()), *parse_url(kGithub), {}};
    if (const char* base = std::getenv("SPE_UPDATE_BASE"); base && *base) {
        const std::optional<Url> u = parse_url(base);
        if (u && !u->https && (u->host == "localhost" || u->host == "127.0.0.1")) {
            e.api = *u, e.api.path = latest_path();
            e.download = *u, e.download.path = "/";
            e.test_host = u->host;
        }
    }
    return e;
}

#ifdef _WIN32

namespace {

struct Handle {
    HINTERNET h = nullptr;
    explicit Handle(HINTERNET v = nullptr) : h(v) {}
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    ~Handle() {
        if (h) WinHttpCloseHandle(h);
    }
};

std::wstring widen(std::string_view text) {
    std::wstring out;
    for (const char c : text) out.push_back(static_cast<unsigned char>(c));  // ASCII only: hosts, paths, versions
    return out;
}

struct Got {
    bool ok = false;
    DWORD status = 0;
    std::string body, location, why;
};

// One GET with no redirect followed: the status, the Location of a redirect, the body of a 200 (at most `cap` bytes,
// read within `total`).
Got get_once(const Url& url, const std::string& version, const wchar_t* accept, std::size_t cap,
             std::chrono::milliseconds total, int step) {
    Got g;
    const auto start = std::chrono::steady_clock::now();
    const auto fail = [&g](const std::string& why) {
        g.ok = false, g.body.clear();
        g.why = why + " (" + std::to_string(GetLastError()) + ")";
        return g;
    };
    Handle session(WinHttpOpen((widen(kPackageName) + L"/" + widen(version)).c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                               WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.h) return fail("WinHTTP did not start");
    WinHttpSetTimeouts(session.h, step, step, step, step);
    DWORD protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2 | WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_3;
    if (!WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof protocols)) {
        protocols = WINHTTP_FLAG_SECURE_PROTOCOL_TLS1_2;  // (a Windows without TLS 1.3 in WinHTTP)
        WinHttpSetOption(session.h, WINHTTP_OPTION_SECURE_PROTOCOLS, &protocols, sizeof protocols);
    }
    Handle connection(WinHttpConnect(session.h, widen(url.host).c_str(), url.port, 0));
    if (!connection.h) return fail("could not connect to " + url.host);
    Handle request(WinHttpOpenRequest(connection.h, L"GET", widen(url.path).c_str(), nullptr, WINHTTP_NO_REFERER,
                                      WINHTTP_DEFAULT_ACCEPT_TYPES, url.https ? WINHTTP_FLAG_SECURE : 0));
    if (!request.h) return fail("could not open the request");
    DWORD disable = WINHTTP_DISABLE_REDIRECTS;
    WinHttpSetOption(request.h, WINHTTP_OPTION_DISABLE_FEATURE, &disable, sizeof disable);
    const std::wstring headers = std::wstring(L"Accept: ") + accept + L"\r\n";
    if (!WinHttpSendRequest(request.h, headers.c_str(), DWORD(-1L), WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(request.h, nullptr))
        return fail("no answer from " + url.host);
    DWORD size = sizeof g.status;
    if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                             WINHTTP_HEADER_NAME_BY_INDEX, &g.status, &size, WINHTTP_NO_HEADER_INDEX))
        return fail("no status from " + url.host);
    if (g.status == 301 || g.status == 302 || g.status == 303 || g.status == 307 || g.status == 308) {
        // The place's length first (a signed asset URL is long), then the place.
        DWORD bytes = 0;
        WinHttpQueryHeaders(request.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER,
                            &bytes, WINHTTP_NO_HEADER_INDEX);
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || bytes == 0 || bytes > 64 * 1024)
            return fail("a redirect from " + url.host + " with no place");
        std::wstring loc(bytes / sizeof(wchar_t) + 1, L'\0');
        if (!WinHttpQueryHeaders(request.h, WINHTTP_QUERY_LOCATION, WINHTTP_HEADER_NAME_BY_INDEX, loc.data(), &bytes,
                                 WINHTTP_NO_HEADER_INDEX))
            return fail("a redirect from " + url.host + " with no place");
        for (DWORD i = 0; i < bytes / sizeof(wchar_t); ++i) g.location += loc[i] < 0x80 ? char(loc[i]) : '?';
        g.ok = true;
        return g;
    }
    if (g.status != 200) {
        g.why = url.host + " answered HTTP " + std::to_string(g.status);
        return g;
    }
    std::string buffer(64 * 1024, '\0');
    for (;;) {
        if (std::chrono::steady_clock::now() - start > total) {
            g.body.clear();
            g.why = "the answer from " + url.host + " took too long";
            return g;
        }
        DWORD got = 0;
        if (!WinHttpReadData(request.h, buffer.data(), DWORD(buffer.size()), &got)) return fail("the answer stopped");
        if (got == 0) break;
        if (g.body.size() + got > cap) {
            g.body.clear();
            g.why = "the answer from " + url.host + " is longer than " + std::to_string(cap) + " bytes";
            return g;
        }
        g.body.append(buffer.data(), got);
    }
    g.ok = true;
    return g;
}

}  // namespace

Answer fetch_latest(const Endpoints& e, const std::string& version) {
    Answer a;
    const Got g = get_once(e.api, version, L"application/vnd.github+json", kAnswerCap, kAnswerTime, kStepTimeoutMs);
    if (!g.ok || g.status != 200) {
        a.why = g.ok ? e.api.host + " answered HTTP " + std::to_string(g.status) + " (a redirect: not followed)" : g.why;
        return a;
    }
    a.ok = true, a.body = g.body;
    return a;
}

Answer fetch_package(const Endpoints& e, const Version& v, const std::string& version) {
    Answer a;
    Url url = e.download;
    url.path = asset_path(v);
    const auto start = std::chrono::steady_clock::now();
    for (int hop = 0;; ++hop) {
        const auto left = kPackageTime - std::chrono::duration_cast<std::chrono::milliseconds>(
                                             std::chrono::steady_clock::now() - start);
        if (left.count() <= 0) {
            a.why = "the download took too long";
            return a;
        }
        const Got g = get_once(url, version, L"application/octet-stream", kPackageCap, left, kPackageStepTimeoutMs);
        if (!g.ok) {
            a.why = g.why;
            return a;
        }
        if (g.status == 200) {
            a.ok = true, a.body = g.body;
            return a;
        }
        if (hop == kMaxRedirects) {
            a.why = "too many redirects";
            return a;
        }
        std::optional<Url> to = parse_url(g.location);
        if (!to && !g.location.empty() && g.location.front() == '/') {  // (a path on the same host)
            to = url;
            to->path = g.location;
        }
        if (!to || !redirect_allowed(*to, e.test_host)) {
            a.why = "a redirect to a place that is not GitHub's (" + g.location.substr(0, 80) + ")";
            return a;
        }
        url = *to;
    }
}

std::string sha256_hex(std::string_view bytes) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
    unsigned char digest[32] = {};
    BCRYPT_HASH_HANDLE hash = nullptr;
    bool ok = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0;
    for (std::size_t at = 0; ok && at < bytes.size(); at += 1u << 30) {
        const std::size_t n = std::min<std::size_t>(bytes.size() - at, 1u << 30);
        ok = BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(bytes.data() + at)), ULONG(n), 0) == 0;
    }
    ok = ok && BCryptFinishHash(hash, digest, sizeof digest, 0) == 0;
    if (hash) BCryptDestroyHash(hash);
    BCryptCloseAlgorithmProvider(alg, 0);
    if (!ok) return {};
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (const unsigned char b : digest) out += hex[b >> 4], out += hex[b & 15];
    return out;
}

#else

Answer fetch_latest(const Endpoints&, const std::string&) { return Answer{false, {}, "no update check on this system"}; }
Answer fetch_package(const Endpoints&, const Version&, const std::string&) {
    return Answer{false, {}, "no update on this system"};
}
std::string sha256_hex(std::string_view) { return {}; }

#endif

}  // namespace spe::host::update
