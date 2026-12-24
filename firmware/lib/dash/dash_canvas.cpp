#include "dash_canvas.h"

#include <algorithm>
#include <cmath>

namespace dash {

namespace {
constexpr float PI_F = 3.14159265f;

/** How much of a pixel lies inside an edge `d` pixels away (positive inside), 0 to 255. */
inline int cover(float d) {
    float v = d + 0.5f;
    return v <= 0 ? 0 : v >= 1 ? 255 : int(v * 255);
}

const Glyph* find(const Font& f, uint32_t code) {
    int lo = 0, hi = int(f.count) - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f.glyphs[mid].code == code) return &f.glyphs[mid];
        if (f.glyphs[mid].code < code) lo = mid + 1; else hi = mid - 1;
    }
    return nullptr;
}

/** The next code point of a UTF-8 string, or 0 at the end. Bad bytes are skipped. */
uint32_t next(const char*& s) {
    while (*s) {
        uint8_t b = uint8_t(*s++);
        if (b < 0x80) return b;
        int more = (b & 0xE0) == 0xC0 ? 1 : (b & 0xF0) == 0xE0 ? 2 : (b & 0xF8) == 0xF0 ? 3 : -1;
        if (more < 0) continue;
        uint32_t code = b & (0x3F >> more);
        bool ok = true;
        for (int i = 0; i < more; i++) {
            if ((uint8_t(*s) & 0xC0) != 0x80) { ok = false; break; }
            code = code << 6 | (uint8_t(*s++) & 0x3F);
        }
        if (ok) return code;
    }
    return 0;
}
}  // namespace

void Canvas::blend(int x, int y, Colour c, int alpha) {
    x += ox; y += oy;
    if (alpha <= 0 || x < 0 || y < 0 || x >= SIZE || y >= SIZE) return;
    Colour& d = px[y * SIZE + x];
    if (alpha >= 255) { d = c; return; }
    int a = alpha + 1;
    int r = ((c >> 11) * a + (d >> 11) * (256 - a)) >> 8;
    int g = (((c >> 5) & 63) * a + ((d >> 5) & 63) * (256 - a)) >> 8;
    int b = ((c & 31) * a + (d & 31) * (256 - a)) >> 8;
    d = Colour(r << 11 | g << 5 | b);
}

void Canvas::clear(Colour c) { std::fill(px, px + SIZE * SIZE, c); }

void Canvas::arc(float from, float to, float radius, float width, Colour c) {
    const float half = width / 2, outer = radius + half + 1, inner = std::max(0.0f, radius - half - 1);
    const bool whole = to - from >= 360;
    const float a0 = from * PI_F / 180, a1 = to * PI_F / 180;
    // the two ends, as lines through the centre: a point is inside the sweep if it is past the first
    // and short of the second, measured along the ring
    const float c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
    const bool wide = to - from > 180;
    int lo = std::max(0, int(CENTRE - outer)), hi = std::min(SIZE - 1, int(CENTRE + outer) + 1);
    for (int y = lo; y <= hi; y++) {
        float dy = y - CENTRE;
        for (int x = lo; x <= hi; x++) {
            float dx = x - CENTRE;
            float d2 = dx * dx + dy * dy;
            if (d2 > outer * outer || d2 < inner * inner) continue;
            float d = std::sqrt(d2);
            int alpha = cover(half - std::fabs(d - radius));
            if (!alpha) continue;
            if (!whole) {
                float past = c0 * dy - s0 * dx;      // positive: clockwise of the start
                float short_ = s1 * dx - c1 * dy;    // positive: anticlockwise of the end
                float edge = wide ? std::max(past, short_) : std::min(past, short_);
                alpha = alpha * cover(edge) / 255;
            }
            blend(x, y, c, alpha);
        }
    }
}

void Canvas::line(float x0, float y0, float x1, float y1, float width, Colour c) {
    const float half = width / 2, vx = x1 - x0, vy = y1 - y0, len2 = vx * vx + vy * vy;
    int xa = int(std::floor(std::min(x0, x1) - half - 1)), xb = int(std::ceil(std::max(x0, x1) + half + 1));
    int ya = int(std::floor(std::min(y0, y1) - half - 1)), yb = int(std::ceil(std::max(y0, y1) + half + 1));
    for (int y = ya; y <= yb; y++)
        for (int x = xa; x <= xb; x++) {
            float t = len2 > 0 ? ((x - x0) * vx + (y - y0) * vy) / len2 : 0;
            t = std::min(1.0f, std::max(0.0f, t));
            float ex = x - (x0 + t * vx), ey = y - (y0 + t * vy);
            blend(x, y, c, cover(half - std::sqrt(ex * ex + ey * ey)));
        }
}

void Canvas::dashed(float x0, float y0, float x1, float y1, float width, float on, float off, Colour c) {
    const float vx = x1 - x0, vy = y1 - y0, len = std::sqrt(vx * vx + vy * vy);
    if (len <= 0 || on <= 0) return;
    for (float at = 0; at < len; at += on + off) {
        float end = std::min(len, at + on);
        line(x0 + vx * at / len, y0 + vy * at / len, x0 + vx * end / len, y0 + vy * end / len, width, c);
    }
}

void Canvas::disc(float cx, float cy, float radius, Colour c) {
    for (int y = int(cy - radius - 1); y <= int(cy + radius + 1); y++)
        for (int x = int(cx - radius - 1); x <= int(cx + radius + 1); x++) {
            float dx = x - cx, dy = y - cy;
            blend(x, y, c, cover(radius - std::sqrt(dx * dx + dy * dy)));
        }
}

void Canvas::box(int x, int y, int w, int h, Colour c, uint8_t alpha) {
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) blend(i, j, c, alpha);
}

int Canvas::width(const Font& f, const char* s) {
    int w = 0;
    while (uint32_t code = next(s))
        if (const Glyph* g = find(f, code)) w += g->advance;
    return w;
}

int Canvas::text(const Font& f, float x, float y, const char* s, Colour c, Anchor a) {
    const int w = width(f, s);
    int pen = int(std::lround(a == Anchor::Middle ? x - w / 2.0f : a == Anchor::End ? x - w : x));
    const int base = int(std::lround(y));
    while (uint32_t code = next(s)) {
        const Glyph* g = find(f, code);
        if (!g) continue;
        const uint8_t* cov = f.coverage + g->offset;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++)
                if (int alpha = cov[j * g->w + i]) blend(pen + g->x + i, base + g->y + j, c, alpha);
        pen += g->advance;
    }
    return w;
}

}  // namespace dash
