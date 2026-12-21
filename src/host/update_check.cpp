#include "host/update_check.h"

#include <cstring>

#include "host/port_identity.h"

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif
#include "miniz.h"  // (libchdr's miniz: tinfl and mz_crc32; its archive API is compiled out, D0008)
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace spe::host::update {

namespace {

// One decimal part of a version: 1 to 9 digits (it fits an unsigned without a check), nothing else.
bool read_part(std::string_view text, unsigned& out) {
    if (text.empty() || text.size() > 9) return false;
    unsigned value = 0;
    for (const char c : text) {
        if (c < '0' || c > '9') return false;
        value = value * 10 + unsigned(c - '0');
    }
    out = value;
    return true;
}

// ---- A small JSON reader: enough for GitHub's release answer (objects, arrays, strings, plain values) ----------------

struct Json {
    enum Kind { kNull, kPlain, kString, kArray, kObject } kind = kNull;
    std::string text;      // a string's value (escapes decoded), or a number's or literal's characters
    bool escaped = false;  // the string held a backslash
    std::vector<Json> items;
    std::vector<std::pair<std::string, Json>> members;

    const Json* member(std::string_view key) const {
        for (const auto& [k, v] : members)
            if (k == key) return &v;
        return nullptr;
    }
};

class Reader {
public:
    explicit Reader(std::string_view s) : s_(s) {}

    bool document(Json& out) {
        if (!value(out, 0)) return false;
        space();
        return i_ == s_.size();
    }

private:
    void space() {
        while (i_ < s_.size() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\r' || s_[i_] == '\n')) ++i_;
    }

    static void utf8(unsigned cp, std::string& out) {
        if (cp < 0x80) {
            out += char(cp);
        } else if (cp < 0x800) {
            out += char(0xc0 | (cp >> 6)), out += char(0x80 | (cp & 0x3f));
        } else {
            out += char(0xe0 | (cp >> 12)), out += char(0x80 | ((cp >> 6) & 0x3f)), out += char(0x80 | (cp & 0x3f));
        }
    }

    bool string(std::string& out, bool& escaped) {
        if (i_ >= s_.size() || s_[i_] != '"') return false;
        ++i_;
        escaped = false;
        while (i_ < s_.size()) {
            const char c = s_[i_++];
            if (c == '"') return true;
            if (static_cast<unsigned char>(c) < 0x20) return false;
            if (c != '\\') {
                out += c;
                continue;
            }
            escaped = true;
            if (i_ >= s_.size()) return false;
            const char e = s_[i_++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                if (i_ + 4 > s_.size()) return false;
                unsigned cp = 0;
                for (int k = 0; k < 4; ++k) {
                    const char h = s_[i_++];
                    cp <<= 4;
                    if (h >= '0' && h <= '9') cp |= unsigned(h - '0');
                    else if (h >= 'a' && h <= 'f') cp |= unsigned(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') cp |= unsigned(h - 'A' + 10);
                    else return false;
                }
                utf8(cp >= 0xd800 && cp <= 0xdfff ? unsigned('?') : cp, out);  // (a surrogate half: not needed here)
                break;
            }
            default: return false;
            }
        }
        return false;
    }

    bool value(Json& out, int depth) {
        if (depth > 64) return false;
        space();
        if (i_ >= s_.size()) return false;
        const char c = s_[i_];
        if (c == '"') {
            out.kind = Json::kString;
            return string(out.text, out.escaped);
        }
        if (c == '{') {
            out.kind = Json::kObject;
            ++i_;
            space();
            if (i_ < s_.size() && s_[i_] == '}') return ++i_, true;
            for (;;) {
                space();
                std::string key;
                bool escaped = false;
                if (!string(key, escaped)) return false;
                space();
                if (i_ >= s_.size() || s_[i_] != ':') return false;
                ++i_;
                Json v;
                if (!value(v, depth + 1)) return false;
                out.members.emplace_back(std::move(key), std::move(v));
                space();
                if (i_ < s_.size() && s_[i_] == ',') {
                    ++i_;
                    continue;
                }
                if (i_ < s_.size() && s_[i_] == '}') return ++i_, true;
                return false;
            }
        }
        if (c == '[') {
            out.kind = Json::kArray;
            ++i_;
            space();
            if (i_ < s_.size() && s_[i_] == ']') return ++i_, true;
            for (;;) {
                Json v;
                if (!value(v, depth + 1)) return false;
                out.items.push_back(std::move(v));
                space();
                if (i_ < s_.size() && s_[i_] == ',') {
                    ++i_;
                    continue;
                }
                if (i_ < s_.size() && s_[i_] == ']') return ++i_, true;
                return false;
            }
        }
        // A number or a literal: its characters as they are.
        const std::size_t from = i_;
        while (i_ < s_.size() && (std::strchr("-+.eE", s_[i_]) || (s_[i_] >= '0' && s_[i_] <= '9') ||
                                  (s_[i_] >= 'a' && s_[i_] <= 'z')))
            ++i_;
        if (i_ == from) return false;
        out.text = std::string(s_.substr(from, i_ - from));
        out.kind = out.text == "null" ? Json::kNull : Json::kPlain;
        return true;
    }

    std::string_view s_;
    std::size_t i_ = 0;
};

std::optional<Json> parse_json(std::string_view text) {
    Json j;
    if (!Reader(text).document(j) || j.kind != Json::kObject) return std::nullopt;
    return j;
}

// ---- Zip ---------------------------------------------------------------------------------------------------------

std::uint32_t le16(std::string_view s, std::size_t at) {
    return std::uint32_t(static_cast<unsigned char>(s[at])) | std::uint32_t(static_cast<unsigned char>(s[at + 1])) << 8;
}
std::uint32_t le32(std::string_view s, std::size_t at) { return le16(s, at) | le16(s, at + 2) << 16; }

constexpr std::uint32_t kMaxEntry = 64u << 20;

}  // namespace

std::optional<Version> parse_version(std::string_view text) {
    if (!text.empty() && (text.front() == 'v' || text.front() == 'V')) text.remove_prefix(1);
    const std::size_t first = text.find('.');
    if (first == std::string_view::npos) return std::nullopt;
    const std::size_t second = text.find('.', first + 1);
    if (second == std::string_view::npos) return std::nullopt;
    Version v;
    if (!read_part(text.substr(0, first), v.major) || !read_part(text.substr(first + 1, second - first - 1), v.minor) ||
        !read_part(text.substr(second + 1), v.patch))
        return std::nullopt;  // (a fourth part's dot makes the last one fail)
    return v;
}

std::string version_text(const Version& v) {
    return std::to_string(v.major) + "." + std::to_string(v.minor) + "." + std::to_string(v.patch);
}

bool is_newer(const Version& latest, const Version& current) {
    if (latest.major != current.major) return latest.major > current.major;
    if (latest.minor != current.minor) return latest.minor > current.minor;
    return latest.patch > current.patch;
}

std::optional<std::string> extract_tag_name(std::string_view json) {
    const std::optional<Json> j = parse_json(json);
    if (!j) return std::nullopt;
    const Json* tag = j->member("tag_name");
    if (!tag || tag->kind != Json::kString || tag->escaped) return std::nullopt;
    return tag->text;
}

std::optional<std::string> extract_asset_sha256(std::string_view json, std::string_view name) {
    const std::optional<Json> j = parse_json(json);
    if (!j) return std::nullopt;
    const Json* assets = j->member("assets");
    if (!assets || assets->kind != Json::kArray) return std::nullopt;
    for (const Json& a : assets->items) {
        if (a.kind != Json::kObject) continue;
        const Json* n = a.member("name");
        if (!n || n->kind != Json::kString || n->text != name) continue;
        const Json* d = a.member("digest");
        if (!d || d->kind != Json::kString || d->text.size() != 7 + 64 || d->text.rfind("sha256:", 0) != 0)
            return std::nullopt;
        std::string hex = d->text.substr(7);
        for (char& c : hex) {
            if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return std::nullopt;
        }
        return hex;
    }
    return std::nullopt;
}

std::optional<Version> update_to_offer(const Question& q) {
    if (!q.enabled || !q.latest_tag) return std::nullopt;
    const std::optional<Version> latest = parse_version(*q.latest_tag);
    if (!latest || !is_newer(*latest, q.current)) return std::nullopt;
    if (const std::optional<Version> told = parse_version(q.notified); told && !is_newer(*latest, *told))
        return std::nullopt;  // asked about this release (or a later one) already
    return latest;
}

std::string asset_name(const Version& v) { return std::string(kPackageName) + "-" + version_text(v) + "-win64.zip"; }

std::string asset_path(const Version& v) {
    return "/" + std::string(kReleaseRepo) + "/releases/download/v" + version_text(v) + "/" + asset_name(v);
}

std::optional<Url> parse_url(std::string_view text) {
    Url u;
    if (text.rfind("https://", 0) == 0) {
        text.remove_prefix(8);
    } else if (text.rfind("http://", 0) == 0) {
        text.remove_prefix(7);
        u.https = false, u.port = 80;
    } else {
        return std::nullopt;
    }
    const std::size_t slash = text.find_first_of("/?#");
    std::string_view authority = text.substr(0, slash);
    std::string_view rest = slash == std::string_view::npos ? std::string_view() : text.substr(slash);
    if (authority.empty() || authority.find('@') != std::string_view::npos) return std::nullopt;
    if (const std::size_t colon = authority.find(':'); colon != std::string_view::npos) {
        const std::string_view port = authority.substr(colon + 1);
        unsigned p = 0;
        if (!read_part(port, p) || p == 0 || p > 65535) return std::nullopt;
        u.port = std::uint16_t(p);
        authority = authority.substr(0, colon);
    }
    for (const char c : authority)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return std::nullopt;
    u.host = std::string(authority);
    for (char& c : u.host)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    if (const std::size_t hash = rest.find('#'); hash != std::string_view::npos) rest = rest.substr(0, hash);
    u.path = rest.empty() ? std::string("/") : rest.front() == '?' ? "/" + std::string(rest) : std::string(rest);
    return u;
}

bool redirect_allowed(const Url& to, std::string_view test_host) {
    if (!test_host.empty()) return !to.https && to.host == test_host;
    if (!to.https) return false;
    const std::string_view h = to.host;
    const std::string_view gh = ".githubusercontent.com";
    return h == "github.com" || (h.size() > gh.size() && h.substr(h.size() - gh.size()) == gh);
}

const std::vector<std::string>& updated_files() {
    static const std::vector<std::string> files = {kExeName, "README.txt", "LICENSE", "THIRD_PARTY_NOTICES.txt"};
    return files;
}

bool read_zip(std::string_view zip, const std::vector<std::string>& wanted, std::vector<ZipEntry>& out,
              std::string& error) {
    out.clear();
    // The end of the central directory: 22 bytes and a comment of at most 65535, at the very end.
    if (zip.size() < 22) return error = "not a zip (too short)", false;
    std::size_t eocd = std::string_view::npos;
    for (std::size_t at = zip.size() - 22 + 1; at-- > 0 && zip.size() - at <= 22 + 65535;)
        if (le32(zip, at) == 0x06054b50u) {
            eocd = at;
            break;
        }
    if (eocd == std::string_view::npos) return error = "not a zip (no end record)", false;
    if (le16(zip, eocd + 4) != 0 || le16(zip, eocd + 6) != 0) return error = "a zip on several disks", false;
    const std::uint32_t count = le16(zip, eocd + 10), cd_size = le32(zip, eocd + 12), cd_at = le32(zip, eocd + 16);
    if (count == 0xffff || cd_at == 0xffffffffu) return error = "a ZIP64 zip", false;
    if (std::size_t(cd_at) + cd_size > eocd) return error = "the zip's directory lies outside it", false;
    out.resize(wanted.size());
    std::vector<bool> found(wanted.size(), false);
    std::size_t p = cd_at;
    for (std::uint32_t n = 0; n < count; ++n) {
        if (p + 46 > eocd || le32(zip, p) != 0x02014b50u) return error = "a broken zip directory", false;
        const std::uint32_t flags = le16(zip, p + 8), method = le16(zip, p + 10), crc = le32(zip, p + 16),
                            csize = le32(zip, p + 20), usize = le32(zip, p + 24), name_len = le16(zip, p + 28),
                            extra_len = le16(zip, p + 30), comment_len = le16(zip, p + 32), local = le32(zip, p + 42);
        if (p + 46 + name_len > eocd) return error = "a broken zip directory", false;
        const std::string name(zip.substr(p + 46, name_len));
        p += 46 + std::size_t(name_len) + extra_len + comment_len;
        std::size_t k = 0;
        while (k < wanted.size() && wanted[k] != name) ++k;
        if (k == wanted.size()) continue;
        if (found[k]) return error = "the zip holds " + name + " twice", false;
        if (flags & 1u) return error = name + " is encrypted", false;
        if (method != 0 && method != 8) return error = name + ": compression method " + std::to_string(method), false;
        if (usize > kMaxEntry) return error = name + " is too large", false;
        if (std::size_t(local) + 30 > cd_at || le32(zip, local) != 0x04034b50u) return error = name + ": no local header", false;
        const std::size_t data = std::size_t(local) + 30 + le16(zip, local + 26) + le16(zip, local + 28);
        if (data + csize > cd_at) return error = name + " is cut short", false;
        std::string bytes;
        if (method == 0) {
            if (csize != usize) return error = name + ": stored with two sizes", false;
            bytes.assign(zip.substr(data, csize));
        } else {
            bytes.resize(usize);
            const std::size_t got = tinfl_decompress_mem_to_mem(bytes.data(), bytes.size(), zip.data() + data, csize, 0);
            if (got == TINFL_DECOMPRESS_MEM_TO_MEM_FAILED || got != usize) return error = name + " does not inflate", false;
        }
        const auto c = std::uint32_t(mz_crc32(MZ_CRC32_INIT, reinterpret_cast<const unsigned char*>(bytes.data()), bytes.size()));
        if (c != crc) return error = name + ": wrong CRC-32", false;
        out[k] = ZipEntry{name, std::move(bytes)};
        found[k] = true;
    }
    for (std::size_t k = 0; k < wanted.size(); ++k)
        if (!found[k]) return error = "the zip has no " + wanted[k], false;
    return true;
}

}  // namespace spe::host::update
