#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The page's panel from the owner's drawing (brand/editor-reference.jpg in the material folder): the drawing itself,
with what moves or changes taken out (fader caps, lit LEDs, curves, the matrix's cells, the display's text: the page
draws them over it) and the labels of what a Matrix-1000 does not have lettered again with its own parameters; and
the moving parts as sprites.

  panel_art.py EDITOR_JPG ROBOTO_TTF WEB_DIR     writes WEB_DIR/panel.jpg and WEB_DIR/parts/*.png; needs Pillow

Coordinates are the drawing's pixels (2720 x 1530), as in web/layout.mjs; the page's are the same less CROP's origin.
"""
from __future__ import annotations

import argparse
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont, ImageStat

Box = tuple[int, int, int, int]
Color = tuple[int, int, int]

SIZE = (2720, 1530)
CROP: Box = (218, 210, 2502, 1422)
SILK: Color = (226, 227, 229)
SOFT: Color = (176, 177, 180)
BLUE: Color = (0, 112, 208)
PLAIN: Box = (268, 700, 376, 826)        # plain panel, under DCO 1's waveforms
KNOB = (439, 631)                        # DCO 1's FREQUENCY, its pointer up: every knob is this one
KNOB_R = 52                              # with its scale


class Panel:
    def __init__(self, drawing: Image.Image, font: Path) -> None:
        self.im = drawing.convert("RGB")
        self.font_path = font
        self.grain = random.Random(6809)

    def font(self, size: float, weight: int) -> ImageFont.FreeTypeFont:
        f = ImageFont.truetype(str(self.font_path), size)
        f.set_variation_by_axes([weight, 100])
        return f

    def text(self, x: float, y: float, s: str, size: float = 19, weight: int = 450, color: Color = SILK,
             anchor: str = "mm") -> None:
        """s with its capitals' middle at y; its middle (anchor mm) or left end (lm) at x"""
        f = self.font(size, weight)
        _, top, _, foot = f.getbbox("H", anchor="ls")
        ImageDraw.Draw(self.im).text((x, y - (top + foot) / 2), s, font=f, fill=color, anchor=f"{anchor[0]}s")

    def wipe(self, *box: int) -> None:
        """box painted over, each row running from what is left of it to what is right of it, with the panel's grain"""
        x0, y0, x1, y1 = box
        px = self.im.load()
        assert px is not None
        for y in range(y0, y1):
            ends = [[sum(px[x, yy][c] for x in xs for yy in (y - 1, y, y + 1)) / (3 * len(xs)) for c in range(3)]
                    for xs in (range(x0 - 5, x0), range(x1, x1 + 5))]
            for x in range(x0, x1):
                t, g = (x - x0) / (x1 - x0), self.grain.gauss(0, 1.1)
                px[x, y] = tuple(round(ends[0][c] * (1 - t) + ends[1][c] * t + g) for c in range(3))

    def plain(self, *box: int) -> None:
        """box filled with plain panel, for what is too large to wipe"""
        x0, y0, x1, y1 = box
        src = self.im.crop(PLAIN)
        piece = Image.new("RGB", (x1 - x0, y1 - y0))
        for ty in range(0, piece.height, src.height):
            for tx in range(0, piece.width, src.width):
                tile = src if (tx // src.width) % 2 == 0 else src.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
                piece.paste(tile if (ty // src.height) % 2 == 0 else tile.transpose(Image.Transpose.FLIP_TOP_BOTTOM),
                            (tx, ty))
        mask = Image.new("L", piece.size, 0)
        ImageDraw.Draw(mask).rectangle((5, 5, piece.width - 6, piece.height - 6), fill=255)
        self.im.paste(piece, (x0, y0), mask.filter(ImageFilter.GaussianBlur(2.5)))

    def copy(self, src: Box, x: int, y: int) -> None:
        self.im.paste(self.im.crop(src), (x, y))

    def rows(self, box: Box, x: int) -> None:
        """box filled with the rows of the six columns from x on: a key's plain face"""
        x0, y0, x1, y1 = box
        self.im.paste(self.im.crop((x, y0, x + 6, y1)).resize((1, y1 - y0), Image.Resampling.BOX).resize(
            (x1 - x0, y1 - y0)), (x0, y0))

    def relabel(self, cx: int, y: int, half: int, s: str, size: float = 19) -> None:
        """the label within half of cx wiped and s put in its place"""
        self.wipe(cx - half, y - 13, cx + half, y + 13)
        self.text(cx, y, s, size)


def disc(piece: Image.Image, feather: float = 1.2) -> Image.Image:
    out = piece.convert("RGBA")
    big = Image.new("L", (piece.width * 4, piece.height * 4), 0)
    ImageDraw.Draw(big).ellipse((4 * feather, 4 * feather, big.width - 4 * feather, big.height - 4 * feather), fill=255)
    out.putalpha(big.resize(piece.size, Image.Resampling.LANCZOS))
    return out


def parts(im: Image.Image) -> dict[str, Image.Image]:
    """the moving parts, cut from the drawing before it is changed"""
    x, y = KNOB
    return {
        "knob": disc(im.crop((x - 34, y - 34, x + 34, y + 34))),
        "cutoff-cap": im.crop((2013, 680, 2089, 718)),       # its white line at 19
        "volume-cap": im.crop((1955, 1035, 2000, 1071)),     # its white line at 18
        "row-on": im.crop((266, 589, 296, 612)),             # a switch column's lit cell
        "led-on": disc(im.crop((2422, 601, 2443, 622))),     # a toggle's LED
        "mode-nub": im.crop((2339, 1008, 2362, 1030)),       # VOICE MODE's
    }


def head(p: Panel) -> None:
    p.wipe(2195, 228, 2466, 254)                             # CONNECTED: the page's
    p.wipe(1386, 320, 1896, 366)                             # the display's text
    for cx, s in ((2010, ""), (2108, "MASTER"), (2206, "BANKS"), (2303, "ROM"), (2401, "HELP")):
        p.wipe(cx - 38, 330, cx + 38, 356)
        if s:
            p.text(cx, 343, s)
    p.rows((1965, 324, 2059, 364), 2066)                     # PATCH as the tabs not chosen: the page lights one
    p.text(2010, 343, "PATCH")
    p.wipe(2286, 402, 2444, 428)                             # FIRMWARE: the page's


def dco(p: Panel) -> None:
    kit = p.im.crop((KNOB[0] - KNOB_R, KNOB[1] - KNOB_R, KNOB[0] + KNOB_R, KNOB[1] + KNOB_R))
    # the waveforms: the lit cell and the lever's out, the rows' names
    for x, names in ((266, ("Saw / Tri", "Pulse", "Click", "Portam.")), (818, ("Saw / Tri", "Pulse", "Noise", "Click"))):
        for y in (589, 613, 661):
            p.copy((x, 637, x + 30, 661), x, y)
        p.wipe(x + 34, 586, x + 94, 686)
        for i, s in enumerate(names):
            p.text(x + 38, 598 + 24.7 * i, s, 18, 400, SOFT, "lm")
    # DCO 1
    p.relabel(564, 567, 48, "SHAPE")
    p.wipe(526, 660, 546, 680)                               # its - and +
    p.wipe(584, 660, 604, 680)
    p.relabel(690, 567, 56, "WIDTH")
    p.relabel(439, 711, 48, "LFO 1 PITCH")
    p.relabel(564, 711, 56, "LFO 2 PWM")
    # DCO 2: a row of four knobs under FREQUENCY, DETUNE and its keyboard switch
    p.relabel(1221, 567, 32, "KEYB")
    p.plain(800, 696, 1258, 830)
    for cx, s in ((858, "SHAPE"), (975, "WIDTH"), (1092, "LFO 1 PITCH"), (1209, "LFO 2 PWM")):
        p.im.paste(kit, (cx - KNOB_R, 776 - KNOB_R), disc(kit, 4).getchannel("A").filter(ImageFilter.GaussianBlur(2)))
        p.text(cx, 711, s)


def mix(p: Panel) -> None:
    """the drawing's FM OPERATORS: the VCF's FM, the mix, the VCAs and the ramps"""
    p.plain(1298, 494, 1916, 534)
    p.text(1307, 514, "MIX, FM & RAMPS", 27, 700, (240, 241, 243), "lm")
    ImageDraw.Draw(p.im).rectangle((1546, 502, 1911, 525), fill=BLUE)
    p.text(1554, 514, "VCF FM, VCA LEVELS, RAMP 1-2", 18, 400, (222, 234, 246), "lm")
    p.relabel(1418, 567, 122, "VCF FM: ENV 3 & PRESSURE")
    p.relabel(1608, 567, 34, "MIX")
    p.relabel(1737, 567, 52, "VCF FM")
    p.relabel(1865, 567, 56, "VCA 1")
    p.relabel(1418, 711, 106, "RAMP 1 & RAMP 2")
    p.relabel(1608, 711, 54, "RAMP TRIG")
    p.relabel(1737, 711, 56, "VCA 1 VEL")
    p.relabel(1865, 711, 54, "VCA 2 ENV")
    p.wipe(1405, 762, 1432, 822)                             # between the ramps' knobs: a ramp
    ImageDraw.Draw(p.im).line([(1407, 786), (1420, 768), (1431, 768)], fill=(150, 151, 154), width=2)
    p.wipe(1594, 746, 1652, 798)                             # the modes' names: the page's
    p.copy((1562, 775, 1590, 796), 1562, 748)                # both cells dark


def vcf(p: Panel) -> None:
    p.relabel(2201, 711, 60, "PRESSURE")
    p.wipe(2294, 554, 2414, 580)
    p.text(2329, 567, "ENV 1")
    p.text(2432, 567, "LEVERS")
    p.copy((1209, 600, 1232, 623), 2420, 600)                # its LED off
    p.copy((1988, 622, 2114, 672), 1988, 673)                # the cutoff's cap out: the scale three ticks up


def envelopes(p: Panel) -> None:
    draw = ImageDraw.Draw(p.im)
    for x0, x1 in ((412, 640), (676, 889), (924, 1138)):
        p.wipe(x0, 960, x1, 1090)
        shade = Image.new("L", (x1 - x0, 130), 0)            # the drawing's dark glass
        ImageDraw.Draw(shade).rectangle((4, 4, x1 - x0 - 5, 125), fill=130)
        p.im.paste((10, 10, 10), (x0, 960), shade.filter(ImageFilter.GaussianBlur(3)))
        for i in range(9):
            y = 979 + i * 12
            draw.line([(x0 + 15, y), (x1 - 15, y)], fill=(62, 62, 64))


def lfos(p: Panel) -> None:
    waves = (("Triangle", [(0, 1), (.5, 0), (1, 1)]), ("Saw up", [(0, 1), (1, 0), (1, 1)]),
             ("Saw down", [(0, 1), (0, 0), (1, 1)]), ("Square", [(0, 1), (0, 0), (.5, 0), (.5, 1), (1, 1), (1, 0)]),
             ("Random", [(0, .6), (.25, .6), (.25, 0), (.5, 0), (.5, 1), (.75, 1), (.75, .3), (1, .3)]),
             ("Noise", [(0, .5), (.15, 0), (.3, .9), (.45, .2), (.6, 1), (.75, .1), (.9, .8), (1, .4)]),
             ("Sampled", [(0, 1), (.25, 1), (.25, .7), (.5, .7), (.5, .35), (.75, .35), (.75, 0), (1, 0)]))
    draw = ImageDraw.Draw(p.im)
    for x in (266, 728):
        p.wipe(x - 8, 1250, x + 108, 1384)
        for i, (name, shape) in enumerate(waves):
            y = 1260 + i * 19.4
            draw.line([(x + 2 + u * 22, y - 6 + v * 12) for u, v in shape], fill=SOFT, width=2, joint="curve")
            p.text(x + 34, y, name, 16.5, 400, SOFT, "lm")
    for x in (551, 1013):
        p.relabel(x, 1261, 34, "LEVEL")
    p.copy((1100, 1294, 1122, 1316), 638, 1294)              # LFO 1's LED off


def matrix(p: Panel) -> None:
    p.plain(1356, 962, 1868, 1030)                           # the heads, the names and the cells: the page's
    p.plain(1234, 1014, 1868, 1390)


def master(p: Panel) -> None:
    p.copy((1953, 1084, 2002, 1124), 1953, 1033)             # the volume's cap out
    p.wipe(2292, 962, 2458, 985)
    for x, s in ((2309, "REAS"), (2353, "ROT"), (2393, "UNI"), (2436, "ROB")):
        p.text(x, 973, s, 16, 400, SOFT)
    p.copy((2370, 1008, 2393, 1030), 2339, 1008)             # the mode's nub out
    p.wipe(2346, 1212, 2418, 1238)
    p.text(2382, 1225, "BANKS", 19, 500)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("drawing", type=Path)
    ap.add_argument("font", type=Path)
    ap.add_argument("web_dir", type=Path)
    args = ap.parse_args()
    im = Image.open(args.drawing).convert("RGB")
    if im.size != SIZE:
        raise SystemExit(f"{args.drawing}: {im.size}, the drawing is {SIZE[0]} x {SIZE[1]}")
    cut = parts(im)
    p = Panel(im, args.font)
    for section in (head, dco, mix, vcf, envelopes, lfos, matrix, master):
        section(p)
    (args.web_dir / "parts").mkdir(parents=True, exist_ok=True)
    p.im.crop(CROP).save(args.web_dir / "panel.jpg", quality=88, optimize=True, progressive=True)
    for name, piece in cut.items():
        piece.save(args.web_dir / "parts" / f"{name}.png", optimize=True)
    print(f"panel.jpg: median {ImageStat.Stat(p.im.crop(CROP)).median}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
