#!/usr/bin/env python3
"""Builds and runs the tests that need no board, and optionally redraws the pictures of the pages.

    python3 run_tests.py              the tests
    python3 run_tests.py --pictures   the tests, then docs/screens/*.png from the real drawing code

Needs g++. With the box's repo beside this one (or its path in M16_BOX), the reader is also
checked against the box's own code that writes the lines. --pictures needs Pillow.
"""
import os, pathlib, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
LIB = HERE / "firmware" / "lib" / "dash"
HOST = HERE / "firmware" / "host"

def box():
    for p in [os.environ.get("M16_BOX"), HERE.parent / "IAW-16M-Box", HERE.parent / "iaw-16m-box"]:
        if p and (pathlib.Path(p) / "firmware" / "lib" / "m16box" / "m16_text.h").exists():
            return pathlib.Path(p) / "firmware" / "lib" / "m16box"
    return None

def build(out, main, extra=()):
    cmd = ["g++", "-std=c++17", "-O2", "-Wall", "-Wextra", "-Werror", f"-I{LIB}", str(HOST / main),
           *[str(p) for p in sorted(LIB.glob("*.cpp"))], "-o", str(out), *extra]
    subprocess.run(cmd, check=True)

def main():
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="dash-"))
    b = box()
    build(tmp / "test", "test.cpp", [f"-I{b}", "-DM16_BOX"] if b else [])
    if subprocess.run([str(tmp / "test")]).returncode:
        sys.exit("FAILED")
    if "--pictures" in sys.argv:
        from PIL import Image, ImageDraw
        build(tmp / "render", "render.cpp")
        subprocess.run([str(tmp / "render"), str(tmp)], check=True)
        out = HERE / "docs" / "screens"
        mask = Image.new("L", (466, 466), 0)
        ImageDraw.Draw(mask).ellipse((0, 0, 465, 465), fill=255)
        for ppm in sorted(tmp.glob("*.ppm")):
            im = Image.open(ppm).convert("RGB")
            round_ = Image.new("RGB", im.size, (0, 0, 0))
            round_.paste(im, mask=mask)                       # the panel is round: its corners do not exist
            round_.save(out / (ppm.stem + ".png"))
        names = ["ride", "mixture", "engine", "link", "warning"]
        sheet = Image.new("RGB", (len(names) * 506 + 40, 566), (27, 27, 27))
        for i, n in enumerate(names):
            sheet.paste(Image.open(out / (n + ".png")), (40 + i * 506, 50))
        sheet.save(out / "all.png")
        print(f"pictures in {out}")
    print("All passed" + ("" if b else " (the check against the box's firmware was skipped)"))

if __name__ == "__main__":
    main()
