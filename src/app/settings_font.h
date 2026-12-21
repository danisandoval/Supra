// The settings menu's text in the game's own font (D0006), read from the player's disc at run time as the game reads
// it; nothing from the disc is built in or written out. STCC has no Rally-style Options font: the game's text printer
// (1.BIN, 0x0602aa74) draws each character as a pair of 8 x 8 cells side by side (16 x 8 dots), from MOJICG.BIN (70
// cells, 4 bits a dot, the high nibble the left dot) in the colours of MOJIPAL.BIN (16 RGB555 colours, big-endian).
// Glyph g is the cell pair at 1.BIN 0x0604131e + 4g; the characters are 1.BIN's list at 0x060412f4 (a space, A-Z, 0-9),
// '.' is glyph 37 and '-' glyph 38. The colon the rows need is the full stop drawn twice (the game has none).
//
// Colour: the glyph's body is drawn in the ink, its edge in the game's own edge colour (palette index 6). The game's
// own body colour is aqua; the menu's inks are its white, grey, yellow and orange (the rows' roles, as Stratos's).
//
// Read through the disc's file system (cd::Iso9660), never through game code: game memory is not touched.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "cd/iso9660.h"

namespace spe::app {

// An RGBA picture (straight alpha), rows top to bottom: what the settings menu draws into.
struct Canvas {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rgba;
    void reset(int w, int h);
    // A rectangle of one colour, blended over what is there by its alpha (0..255).
    void fill(int x, int y, int w, int h, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a);
};

enum class Ink : std::uint8_t { White, Grey, Yellow, Orange };

class SettingsFont {
public:
    static constexpr int kAdvance = 16, kWidth = 16, kHeight = 8;
    // Reads 1.BIN, MOJICG.BIN and MOJIPAL.BIN from the disc and builds the glyphs; false and `error` set when a file is
    // missing or not as expected.
    bool load(const cd::Iso9660& iso, std::string& error);
    bool loaded() const { return loaded_; }
    // Whether the font draws `c` (lower case is drawn as capitals; ':' is the two full stops).
    static bool has(char c);
    // Draws `text` with its top-left at (x, y) (each character 16 x 8 dots, one per 16 canvas pixels), at `alpha`
    // (0..255) over the canvas. Characters the font lacks are drawn as spaces. Returns the width drawn.
    int draw(Canvas& canvas, int x, int y, std::string_view text, Ink ink, std::uint8_t alpha = 255) const;
    // The glyph index of `c` (0 for a space, 1-26 A-Z, 27-36 0-9, 37 '.', 38 '-'), -1 for a character the font lacks.
    static int glyph(char c);

private:
    static constexpr int kGlyphs = 39;
    std::array<std::array<std::uint8_t, kWidth * kHeight>, kGlyphs> glyphs_{};  // palette indices, 0 = transparent
    std::array<std::uint8_t, 3> edge_{};                                        // the edge colour (palette 6)
    bool loaded_ = false;
};

}  // namespace spe::app
