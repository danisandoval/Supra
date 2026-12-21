#include "host/ini.h"

namespace spe::host {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

bool same(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); ++i) {
        const auto lower = [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; };
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}

}  // namespace

IniDocument IniDocument::parse(std::string_view text, std::vector<IniProblem>& problems) {
    IniDocument doc;
    std::string section;
    std::size_t number = 0;
    if (const std::size_t first = text.find('\n'); first != std::string_view::npos && first > 0 && text[first - 1] == '\r')
        doc.crlf_ = true;
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        std::string_view raw = text.substr(0, end);
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        ++number;
        if (!raw.empty() && raw.back() == '\r') raw.remove_suffix(1);
        Line line;
        line.text = std::string(raw);
        const std::string_view t = trim(raw);
        if (t.empty() || t.front() == ';' || t.front() == '#') {
        } else if (t.front() == '[') {
            if (t.back() != ']') problems.push_back({number, "a section line must end with ]"});
            else section = std::string(trim(t.substr(1, t.size() - 2)));
        } else if (const std::size_t eq = t.find('='); eq != std::string_view::npos && eq > 0) {
            line.key = std::string(trim(t.substr(0, eq)));
            line.value = std::string(trim(t.substr(eq + 1)));
        } else {
            problems.push_back({number, "not a section, a comment or key = value"});
        }
        line.section = section;
        doc.lines_.push_back(std::move(line));
    }
    return doc;
}

std::optional<std::string> IniDocument::value(std::string_view section, std::string_view key) const {
    std::optional<std::string> found;
    for (const Line& l : lines_)
        if (!l.key.empty() && same(l.section, section) && same(l.key, key)) found = l.value;
    return found;
}

void IniDocument::set(std::string_view section, std::string_view key, std::string_view value,
                      std::string_view comment) {
    const std::string text = std::string(key) + " = " + std::string(value);
    for (std::size_t i = lines_.size(); i-- > 0;)
        if (!lines_[i].key.empty() && same(lines_[i].section, section) && same(lines_[i].key, key)) {
            lines_[i].text = text;
            lines_[i].value = std::string(value);
            return;
        }
    // After the section's last non-blank line, or a new section at the end.
    std::size_t at = lines_.size();
    bool has_section = false;
    for (std::size_t i = 0; i < lines_.size(); ++i)
        if (same(lines_[i].section, section) && !trim(lines_[i].text).empty()) {
            at = i + 1;
            has_section = true;
        }
    std::vector<Line> add;
    if (!has_section) {
        if (!lines_.empty() && !trim(lines_.back().text).empty()) add.push_back({"", std::string(section), "", ""});
        add.push_back({"[" + std::string(section) + "]", std::string(section), "", ""});
    }
    if (!comment.empty()) add.push_back({std::string(comment), std::string(section), "", ""});
    add.push_back({text, std::string(section), std::string(key), std::string(value)});
    lines_.insert(lines_.begin() + std::ptrdiff_t(at), add.begin(), add.end());
}

std::string IniDocument::text() const {
    std::string out;
    // A comment given to set() may hold line ends of its own: written with the file's.
    const char* eol = crlf_ ? "\r\n" : "\n";
    for (const Line& l : lines_) {
        for (const char c : l.text) {
            if (c == '\r') continue;
            if (c == '\n') out += eol;
            else out += c;
        }
        out += eol;
    }
    return out;
}

}  // namespace spe::host
