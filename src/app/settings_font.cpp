#include "app/settings_font.h"

#include <algorithm>
#include <cstring>

namespace spe::app {

namespace {

// 1.BIN is loaded at 0x06018000; the text printer's list and cell pairs are in it (code_0602a.cpp, 0x0602aa74).
constexpr std::uint32_t kProgramBase = 0x06018000;
constexpr std::uint32_t kCharsAt = 0x060412f4;  // the characters, in glyph order (a space, A-Z, 0-9)
constexpr std::uint32_t kPairsAt = 0x0604131e;  // glyph g's two cell numbers (big-endian halfwords) at + 4g
constexpr char kCharsInOrder[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
constexpr std::size_t kCharsCount = sizeof kCharsInOrder - 1;  // 37: indices 0-36
constexpr int kStop = 37;                                      // '.' (glyph 37)
constexpr int kDash = 38;                                      // '-' (glyph 38)
constexpr std::size_t kCellBytes = 32;                         // an 8 x 8 cell, 4 bits a dot
constexpr std::size_t kCells = 70;                             // MOJICG.BIN
constexpr std::uint8_t kEdgeIndex = 6;                         // the glyphs' outline in MOJIPAL

// The Options screen's inks: a row's name white, a value not chosen grey, the chosen name or the selected row's
// yellow, the chosen value on the selected row orange.
struct Rgb {
    std::uint8_t r, g, b;
};
Rgb ink_rgb(Ink ink) {
    switch (ink) {
    case Ink::White: return {255, 255, 255};
    case Ink::Grey: return {150, 150, 150};
    case Ink::Yellow: return {255, 224, 64};
    case Ink::Orange: return {255, 144, 48};
    }
    return {255, 255, 255};
}

std::uint16_t be16(const std::vector<std::uint8_t>& d, std::size_t at) {
    return std::uint16_t(d[at] << 8 | d[at + 1]);
}

// A Saturn colour (RGB 5:5:5, red low) as its 8-bit channels.
Rgb rgb_of(std::uint16_t c) {
    const auto x = [](unsigned v) { return std::uint8_t((v << 3) | (v >> 2)); };
    return {x(c & 31), x((c >> 5) & 31), x((c >> 10) & 31)};
}

}  // namespace

void Canvas::reset(int w, int h) {
    width = w, height = h;
    rgba.assign(std::size_t(w) * std::size_t(h) * 4, 0);
}

void Canvas::fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    const int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(width, x + w), y1 = std::min(height, y + h);
    for (int yy = y0; yy < y1; ++yy)
        for (int xx = x0; xx < x1; ++xx) {
            std::uint8_t* p = &rgba[(std::size_t(yy) * std::size_t(width) + std::size_t(xx)) * 4];
            // "over" with straight alpha
            const unsigned sa = a, da = p[3];
            const unsigned oa = sa + da * (255 - sa) / 255;
            if (oa == 0) continue;
            const auto mix = [&](unsigned s, unsigned d) { return std::uint8_t((s * sa + d * da * (255 - sa) / 255) / oa); };
            p[0] = mix(r, p[0]), p[1] = mix(g, p[1]), p[2] = mix(b, p[2]), p[3] = std::uint8_t(oa);
        }
}

bool SettingsFont::load(const cd::Iso9660& iso, std::string& error) {
    const cd::FileEntry* program = iso.find("0STC/1.BIN");
    const cd::FileEntry* cells = iso.find("0STC/MOJICG.BIN");
    const cd::FileEntry* palette = iso.find("0STC/MOJIPAL.BIN");
    if (!program || !cells || !palette)
        return error = "settings menu: the font (1.BIN, MOJICG.BIN, MOJIPAL.BIN) is not on the disc", false;
    std::vector<std::uint8_t> p, c, k;
    if (!iso.read(*program, p, error) || !iso.read(*cells, c, error) || !iso.read(*palette, k, error)) return false;
    const std::size_t chars = kCharsAt - kProgramBase, pairs = kPairsAt - kProgramBase;
    if (p.size() < pairs + kGlyphs * 4 || chars + kCharsCount > p.size() ||
        std::memcmp(&p[chars], kCharsInOrder, kCharsCount) != 0)
        return error = "settings menu: 1.BIN's font list is not as expected", false;
    if (c.size() < kCells * kCellBytes || k.size() < 16 * 2)
        return error = "settings menu: MOJICG.BIN or MOJIPAL.BIN is not as expected", false;
    for (int g = 0; g < kGlyphs; ++g) {
        const std::size_t at = pairs + std::size_t(g) * 4;
        const std::uint16_t cell[2] = {be16(p, at), be16(p, at + 2)};
        if (cell[0] >= kCells || cell[1] >= kCells)
            return error = "settings menu: a glyph names a cell past MOJICG.BIN", false;
        // Each cell's 8 rows of 4 bytes: the left 8 dots, then the right ones (the high nibble the left dot).
        for (int half = 0; half < 2; ++half)
            for (int row = 0; row < 8; ++row)
                for (int col = 0; col < 8; ++col) {
                    const std::size_t byte = std::size_t(cell[half]) * kCellBytes + std::size_t(row) * 4 + std::size_t(col) / 2;
                    const std::uint8_t v = (col & 1) ? (c[byte] & 15) : (c[byte] >> 4);
                    glyphs_[std::size_t(g)][std::size_t(row) * kWidth + std::size_t(half * 8 + col)] = v;
                }
    }
    const Rgb edge = rgb_of(be16(k, kEdgeIndex * 2));
    edge_ = {edge.r, edge.g, edge.b};
    loaded_ = true;
    return true;
}

int SettingsFont::glyph(char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
    if (c == ' ') return 0;
    if (c >= '0' && c <= '9') return 27 + (c - '0');
    if (c >= 'A' && c <= 'Z') return 1 + (c - 'A');
    if (c == '.') return kStop;
    if (c == '-') return kDash;
    return -1;
}

bool SettingsFont::has(char c) { return c == ':' || glyph(c) >= 0; }

int SettingsFont::draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha) const {
    const Rgb body = ink_rgb(ink);
    int at = x;
    const auto draw_glyph = [&](int g, int gx, int gy) {
        const auto& pixels = glyphs_[std::size_t(g)];
        for (int row = 0; row < kHeight; ++row)
            for (int col = 0; col < kWidth; ++col) {
                const std::uint8_t v = pixels[std::size_t(row) * kWidth + std::size_t(col)];
                if (v == 0) continue;
                const Rgb q = v == kEdgeIndex ? Rgb{edge_[0], edge_[1], edge_[2]} : body;
                canvas.fill(gx + col, gy + row, 1, 1, q.r, q.g, q.b, alpha);
            }
    };
    for (const char c : text) {
        if (c == ':' && loaded_) {  // the colon: the full stop, twice (its dots sit three rows apart)
            draw_glyph(kStop, at, y - 3);
            draw_glyph(kStop, at, y);
        } else if (const int g = glyph(c); g >= 0 && loaded_) {
            draw_glyph(g, at, y);
        }
        at += kAdvance;
    }
    return at - x;
}

}  // namespace spe::app
