// Bitmap fonts: each glyph is a block of 8-bit coverage. Made by tools/make_fonts.py.
#pragma once
#include <cstdint>

namespace dash {

struct Glyph {
    uint16_t code;       // Unicode code point
    uint16_t w, h;       // size of the coverage block
    int16_t x, y;        // its top left, from the pen position on the baseline (y is negative above it)
    uint16_t advance;
    uint32_t offset;     // into the font's coverage
};

struct Font {
    const Glyph* glyphs;
    uint16_t count;      // sorted by code
    const uint8_t* coverage;
    uint16_t size;
};

// Numbers: Barlow Condensed SemiBold Italic. N170 to N54 hold only 0-9 . and -
extern const Font N170, N150, N104, N54, N40, N34;
// Names: Barlow Medium
extern const Font T26, T22, T18, T15;

}  // namespace dash
