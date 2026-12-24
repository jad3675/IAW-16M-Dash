// A 466 x 466 picture in memory, and the few shapes the pages are made of. Nothing here knows
// about the panel, so the same code draws on the board and into a file on a computer.
#pragma once
#include <cstdint>
#include "dash_fonts.h"

namespace dash {

constexpr int SIZE = 466;
constexpr int CENTRE = 233;

using Colour = uint16_t;   // RGB565
constexpr Colour rgb(uint8_t r, uint8_t g, uint8_t b) { return Colour((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)); }

constexpr Colour BLACK = 0;
constexpr Colour INK = rgb(0xF4, 0xF4, 0xF2);
constexpr Colour DIM = rgb(0x8C, 0x8C, 0x88);
constexpr Colour FAINT = rgb(0x2A, 0x2A, 0x2A);
constexpr Colour RED = rgb(0xE5, 0x26, 0x1F);
constexpr Colour DARK_RED = rgb(0x5A, 0x15, 0x12);
constexpr Colour AMBER = rgb(0xFF, 0xB0, 0x20);
constexpr Colour GREEN = rgb(0x35, 0xC2, 0x5A);

enum class Anchor { Start, Middle, End };

class Canvas {
public:
    /** `pixels` is SIZE * SIZE, owned by the caller. */
    explicit Canvas(Colour* pixels) : px(pixels) {}

    /** Moves everything drawn afterwards, a few pixels at most: the burn-in shift. */
    void shift(int dx, int dy) { ox = dx; oy = dy; }

    void clear(Colour c = BLACK);
    /** Part of a ring, clockwise from `from` to `to` in degrees, 0 at three o'clock, 90 at six. */
    void arc(float from, float to, float radius, float width, Colour c);
    void ring(float radius, float width, Colour c) { arc(0, 360, radius, width, c); }
    void line(float x0, float y0, float x1, float y1, float width, Colour c);
    void dashed(float x0, float y0, float x1, float y1, float width, float on, float off, Colour c);
    void disc(float x, float y, float radius, Colour c);
    /** A filled rectangle, mixed in at `alpha` of 255. */
    void box(int x, int y, int w, int h, Colour c, uint8_t alpha = 255);
    /** Text on the baseline `y`. Returns its width. Characters the font lacks are skipped. */
    int text(const Font& f, float x, float y, const char* utf8, Colour c, Anchor a = Anchor::Middle);
    static int width(const Font& f, const char* utf8);

    Colour* pixels() { return px; }

private:
    void blend(int x, int y, Colour c, int alpha);
    Colour* px;
    int ox = 0, oy = 0;
};

}  // namespace dash
