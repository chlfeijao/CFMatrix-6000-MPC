# Copyright (c) 2026 Conte Audio Lab
"""Our own operating system's tables (firmware/engine/os_tables.c), computed from laws written here.

The DCOs' counts and ramp heights are equal temperament on the board's clock. The rest are response curves: what a
parameter's 64 positions do, written as a few points with straight lines or constant ratios between them. They were
fitted to how a Matrix-1000 behaves (docs/rea.md), so that its patches sound as they do there; `--check ROM` compares
them with the tables of the player's own 1.11 ROM and fails beyond the tolerances given below.

    gen_os_tables.py            writes the C file
    gen_os_tables.py --check M1000-CAT27256P-17_v111.BIN
"""
import sys
from itertools import pairwise
from pathlib import Path

import patch

OUT = Path(__file__).resolve().parent.parent / "engine" / "os_tables.c"

DCO_CLOCK = 4_000_000.0
A4 = 45                  # the semitone of 440 Hz in the 129 of a pitch (its high byte)
FULL_RAMP = 120          # the semitone at which the converter's height is half its 16 bits
N_PITCHES = 129
N = 64
NOT_STORED = 0xFFFF      # a bit the record has no place for (the top one of ENV 2's delay)

# The LFO: its period in runs of the engine, from the fastest speed (63) down
LFO_STEPS = [(18, 1), (13, 2), (4, 3), (4, 4), (2, 5)]       # (how many times, longer by)
LFO_SLOW = [91, 100, 112, 126, 142, 160, 184, 210, 237.5, 271, 306, 341, 381, 390, 443, 496.5, 565, 642.5, 745, 886, 1057, 1489.5]

# The envelopes' rates: the fastest two, then down by ten to the middle, then by one
RATE = [(0, 255), (1, 254), (2, 254), (3, 230), (17, 90), (18, 79), (19, 69), (20, 60), (21, 52), (22, 47), (63, 6)]
GLIDE_SLOWEST = [170, 100, 50, 30, 20, 12, 10, 8, 6, 4, 2]   # after the rates' squares

DETUNE = [(0, 0), (8, 8), (11, 14), (13, 20), (29, 100), (30, 110), (31, 127)]

# The modulations' amounts, in the units of their finest range, at these positions; the last of each range
AMOUNT = {
    "pitch": (
        (42, 63),
        [(0, 0), (6, 6), (12, 18), (18, 36), (24, 60), (30, 90), (32, 104), (36, 144), (38, 168), (39, 181), (42, 255),
         (43, 320), (46, 512), (47, 544), (48, 608), (49, 704), (51, 832), (53, 1056), (54, 1152), (57, 1792),
         (58, 2080), (59, 2240), (60, 2592), (63, 4160)],
    ),
    "shape": (
        (24, 57),
        [(0, 0), (6, 24), (12, 72), (18, 144), (23, 224), (24, 255), (25, 288), (39, 736), (40, 800), (42, 1056),
         (44, 1376), (46, 1792), (48, 2336), (50, 3008), (52, 3936), (53, 4096), (54, 4608), (55, 5408), (57, 6816), (58, 8192),
         (59, 8832), (60, 10240), (63, 16384)],
    ),
    "other": (
        (16, 49),
        [(0, 0), (6, 48), (11, 128), (13, 168), (16, 240), (17, 288), (31, 736), (32, 800), (34, 1056), (36, 1376),
         (38, 1792), (40, 2336), (42, 3008), (44, 3936), (45, 4096), (46, 4608), (47, 5408), (49, 6816), (50, 8192), (51, 8832),
         (52, 10240), (63, 32640)],
    ),
}


def lines(points: list[tuple[int, float]]) -> list[float]:
    """The value at every position from the first point to the last, straight between them."""
    out = [float(points[0][1])]
    for (a, x), (b, y) in pairwise(points):
        out += [x + (y - x) * (i - a) / (b - a) for i in range(a + 1, b + 1)]
    return out


def counts() -> list[int]:
    out = [min(65535, round(DCO_CLOCK / (440 * 2 ** ((i - A4) / 12)))) for i in range(N_PITCHES)]
    out[-1] = 30         # the end of the range: out of hearing
    return out


def heights() -> list[int]:
    return [round(32768 * 2 ** ((i - FULL_RAMP) / 12)) for i in range(N_PITCHES)]


def lfo_steps() -> list[int]:
    periods = [2.0]
    for n, longer in LFO_STEPS:
        periods += [periods[-1] + longer * (i + 1) for i in range(n)]
    periods = (periods + LFO_SLOW)[::-1]
    assert len(periods) == N
    return [2 * round(32768 / p) + (2 if p <= 4 and p != 3 else 0) for p in periods]


def rates() -> list[int]:
    return [round(v) for v in lines(RATE)]


def glides() -> list[int]:
    out = [min(65535, r * r) for r in rates()[: N - len(GLIDE_SLOWEST)]]
    return [65535, *out[1:], *GLIDE_SLOWEST]


def curve() -> list[int]:
    """As it is up to 44, then each position some 9 % more, with a step where it would be late for the end."""
    out = [*range(45)] + [round(44 * 1.0909**i) for i in range(1, 11)]
    out += [round(125 * 1.0895**i) for i in range(N - 1 - len(out))]
    return [*out, 255]


def amounts(name: str) -> list[int]:
    (fine, middle), points = AMOUNT[name]
    return [round(v / (1 if i <= fine else 32 if i <= middle else 128)) for i, v in enumerate(lines(points))]


def tables() -> dict[str, list[int]]:
    return {
        "count": counts(),
        "height": heights(),
        "lfo_step": lfo_steps(),
        "glide": glides(),
        "rate": rates(),
        "curve": curve(),
        "amount pitch": amounts("pitch"),
        "amount shape": amounts("shape"),
        "amount other": amounts("other"),
        "detune": [round(v) for v in lines(DETUNE)],
    }


def rows(values: list[int], indent: str) -> str:
    text, line = [], indent
    for v in values:
        item = f"{v}, "
        if len(line) + len(item) > 118:
            text.append(line.rstrip())
            line = indent
        line += item
    return "\n".join([*text, line.rstrip().rstrip(",")])


def packing() -> tuple[list[int], list[int]]:
    """A stored patch's fields (tools/patch.py): each one's bits, negative when signed, and then every bit's place in
    the 80-byte record (byte x 8 + bit), the lowest first; NOT_STORED for none."""
    fields = patch.PARAMS[patch.FIRST :]
    places = [field[::-1] for field in patch.FIELD_MAP]
    # (an LFO's retrigger point has a sixth bit in the record that the manual leaves out)
    sizes = [max(n, sum(p is not None for p in field)) for (_, n, _), field in zip(fields, places, strict=True)]
    bits = [-n if signed else n for (_, _, signed), n in zip(fields, sizes, strict=True)]
    at = [NOT_STORED if p is None else 8 * p[0] + p[1] for n, field in zip(sizes, places, strict=True) for p in field[:n]]
    return bits, at


def c_file() -> str:
    t = tables()
    out = [
        "/* Copyright (c) 2026 Conte Audio Lab */",
        "/* Made by tools/gen_os_tables.py (the laws are there): do not edit. */",
        '#include "os_voice.h"',
        "",
        "const os_tables_t OS_TABLES = {",
    ]
    for name in ("count", "height", "lfo_step", "glide", "rate", "curve"):
        out += [f"    .{name} = {{", rows(t[name], " " * 8), "    },"]
    out.append("    .amount = {")
    for name in ("pitch", "shape", "other"):
        out += ["        {", rows(t[f"amount {name}"], " " * 12), "        },"]
    out += ["    },", "    .detune = {", rows(t["detune"], " " * 8), "    }", "};", ""]
    bits, at = packing()
    out += ["const int8_t OS_FIELD_BITS[OS_FIELDS] = {", rows(bits, " " * 4), "};", ""]
    out += [f"const uint16_t OS_FIELD_AT[{len(at)}] = {{", rows(at, " " * 4), "};", ""]
    return "\n".join(out)


# where 1.11 keeps its own, the size of an entry, and how far ours may be: in units, and as a share
IN_ROM = {
    "count": (0xA652, 2, 1, 0.003), "height": (0xA752, 2, 3, 0.0), "lfo_step": (0xAA1C, 2, 2, 0.002),
    "glide": (0xAB1C, 2, 0, 0.0), "rate": (0xAA9C, 1, 0, 0.0), "curve": (0xAADC, 1, 1, 0.0),
    "amount pitch": (0xA95C, 1, 1, 0.0), "amount shape": (0xA99C, 1, 1, 0.0), "amount other": (0xA9DC, 1, 1, 0.0),
    "detune": (0xABBB, 1, 0, 0.0),
}


def check(path: str) -> int:
    rom = Path(path).read_bytes()
    bad = 0
    for name, ours in tables().items():
        at, size, units, share = IN_ROM[name]
        at -= 0x8000
        theirs = [int.from_bytes(rom[at + i * size : at + (i + 1) * size], "big") for i in range(len(ours))]
        off = [(i, a, b) for i, (a, b) in enumerate(zip(theirs, ours, strict=True)) if a != b]
        wrong = [x for x in off if abs(x[1] - x[2]) > max(units, share * x[1])]
        print(f"{name}: {len(off)} of {len(ours)} differ, {len(wrong)} too far" + (f": {wrong[:12]}" if wrong else ""))
        bad += len(wrong)
    if OUT.read_text() != c_file():
        print(f"{OUT.name} is not what this script writes: run it")
        bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    if sys.argv[1:2] == ["--check"]:
        sys.exit(check(sys.argv[2]))
    OUT.write_text(c_file())
