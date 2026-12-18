#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The boot screen's lettering from the owner's drawing (brand/splash-reference.jpg in the material folder): "M-Vave"
(solid white) and "Matrix 6000" (a white outline over its blue shadow), each scaled to the 240 x 240 screen and
written as 4-bit coverage, two pixels a byte, the left one in the low nibble.

  splash_art.py SPLASH_JPG OUT_H     writes OUT_H (ui/logo_art.h); needs Pillow

The lettering is cut from the drawing, its pixel-grid texture averaged away by the scaling. Boxes are the drawing's
pixels (2720 x 1530).
"""
from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image

SIZE = (2720, 1530)
MAKER = (648, 356, 1124, 482)           # "M-Vave", without the registered sign after it
MODEL = (1188, 356, 2084, 490)          # "Matrix 6000" and its shadow
MAKER_W = 124                           # on the screen, pixels
MODEL_W = 220


def curve(v: float, lo: float, hi: float) -> int:
    return round(15 * min(1.0, max(0.0, (v - lo) / (hi - lo))))


def coverage(im: Image.Image, box: tuple[int, int, int, int], width: int) -> tuple[int, int, list[int], list[int]]:
    """(width, height, white, blue): red is the white's (the blue has little), blue less red the shadow's"""
    cut = im.crop(box)
    height = round(cut.height * width / cut.width)
    red, _, blue = cut.resize((width, height), Image.Resampling.BOX).split()
    r, b = red.tobytes(), blue.tobytes()
    return width, height, [curve(v, 64, 180) for v in r], [curve(q - p, 22, 120) for p, q in zip(r, b)]


def packed(name: str, width: int, height: int, levels: list[int]) -> str:
    stride = (width + 1) // 2
    out = []
    for y in range(height):
        row = levels[y * width:(y + 1) * width] + [0] * (width % 2)
        out += [row[2 * i] | row[2 * i + 1] << 4 for i in range(stride)]
    lines = [", ".join(f"0x{v:02X}" for v in out[i:i + 20]) for i in range(0, len(out), 20)]
    return f"static const uint8_t {name}[{len(out)}] = {{\n    " + ",\n    ".join(lines) + ",\n};\n"


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("drawing", type=Path)
    ap.add_argument("out", type=Path)
    args = ap.parse_args()
    im = Image.open(args.drawing).convert("RGB")
    if im.size != SIZE:
        raise SystemExit(f"{args.drawing}: {im.size}, the drawing is {SIZE[0]} x {SIZE[1]}")
    w0, h0, white0, _ = coverage(im, MAKER, MAKER_W)
    w1, h1, white1, blue1 = coverage(im, MODEL, MODEL_W)
    args.out.write_text(
        "/* Copyright (c) 2026 Conte Audio Lab */\n"
        "/* Written by tools/splash_art.py from the owner's drawing: 4-bit coverage, the left pixel in the low nibble */\n"
        "#pragma once\n#include <stdint.h>\n\n"
        f"#define MAKER_W {w0}\n#define MAKER_H {h0}\n#define MODEL_W {w1}\n#define MODEL_H {h1}\n\n"
        + packed("MAKER_WHITE", w0, h0, white0) + packed("MODEL_WHITE", w1, h1, white1)
        + packed("MODEL_BLUE", w1, h1, blue1))
    print(f"{args.out}: M-Vave {w0} x {h0}, Matrix 6000 {w1} x {h1}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
