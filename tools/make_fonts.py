#!/usr/bin/env python3
"""Turns the two Barlow faces into the bitmap fonts the display draws with.

Writes firmware/lib/dash/dash_fonts.cpp: for each size, each glyph as 8-bit coverage.
Run again only if a size or a character set changes:  python3 tools/make_fonts.py
Needs Pillow. The fonts are in tools/fonts, under the SIL Open Font License (OFL.txt there).
"""
import pathlib
from PIL import Image, ImageDraw, ImageFont

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE.parent / "firmware" / "lib" / "dash" / "dash_fonts.cpp"
NUM = str(HERE / "fonts" / "BarlowCondensed-SemiBoldItalic.ttf")
TXT = str(HERE / "fonts" / "Barlow-Medium.ttf")
DIGITS = "0123456789.-"
ASCII = "".join(chr(c) for c in range(32, 127))
# name, face, pixel size, characters
FONTS = [
    ("N170", NUM, 170, DIGITS), ("N150", NUM, 150, DIGITS), ("N104", NUM, 104, DIGITS), ("N54", NUM, 54, DIGITS),
    ("N40", NUM, 40, ASCII), ("N34", NUM, 34, ASCII + "°"),
    ("T26", TXT, 26, ASCII + "°×"), ("T22", TXT, 22, ASCII + "°×"), ("T18", TXT, 18, ASCII + "°×"), ("T15", TXT, 15, ASCII + "°×"),
]

def main():
    out = ["// Made by tools/make_fonts.py from the Barlow faces in tools/fonts. Do not edit.",
           '#include "dash_fonts.h"', "", "namespace dash {", ""]
    total = 0
    for name, face, size, chars in FONTS:
        font = ImageFont.truetype(face, size)
        blob, glyphs = bytearray(), []
        for ch in sorted(set(chars)):
            x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
            w, h = max(0, x1 - x0), max(0, y1 - y0)
            if w and h:
                im = Image.new("L", (w, h), 0)
                ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
                data = im.tobytes()
            else:
                w = h = 0
                data = b""
            glyphs.append((ord(ch), w, h, x0, y0, round(font.getlength(ch)), len(blob)))
            blob += data
        total += len(blob)
        out.append(f"static const uint8_t {name}_A[] = {{")
        for i in range(0, len(blob), 32):
            out.append("".join(f"{b}," for b in blob[i:i + 32]))
        out.append("};")
        out.append(f"static const Glyph {name}_G[] = {{")
        out += [f"    {{{c}, {w}, {h}, {xo}, {yo}, {adv}, {off}}}," for c, w, h, xo, yo, adv, off in glyphs]
        out.append("};")
        out.append(f"const Font {name} = {{{name}_G, {len(glyphs)}, {name}_A, {size}}};")
        out.append("")
    out.append("}  // namespace dash")
    OUT.write_text("\n".join(out) + "\n")
    print(f"{OUT.name}: {len(FONTS)} fonts, {total // 1024} KB of coverage")

if __name__ == "__main__":
    main()
