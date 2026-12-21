// An ini file as text (after Kamata's host/ini_document.h): `[section]` lines, `key = value` lines, comment lines
// starting with `;` or `#`. Kept line by line, so a value can be changed and the text written back with its comments
// and order as they were. Section and key names match without regard to ASCII case. Parsing only, no file I/O.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace spe::host {

struct IniProblem {
    std::size_t line = 0;  // 1 is the first
    std::string message;
};

class IniDocument {
public:
    // Reads `text` (LF or CRLF). A line that is not blank, a comment, a section or `key = value` is a problem; the
    // other lines are kept either way.
    static IniDocument parse(std::string_view text, std::vector<IniProblem>& problems);

    // The value of `key` in `section`, trimmed; the last line wins when a key is written twice.
    std::optional<std::string> value(std::string_view section, std::string_view key) const;

    // Sets `key` in `section`: rewrites the existing line in place, else adds a line at the end of the section (with
    // `comment` above it, a whole comment line, when not empty), else adds the section at the end.
    void set(std::string_view section, std::string_view key, std::string_view value, std::string_view comment = {});

    // The text, ending with a line end: CRLF line ends when the parsed text's first line ended with CRLF (a file saved
    // by Notepad keeps them, D0006), else LF.
    std::string text() const;

private:
    struct Line {
        std::string text, section, key, value;  // key empty: not a setting
    };
    std::vector<Line> lines_;
    bool crlf_ = false;
};

}  // namespace spe::host
