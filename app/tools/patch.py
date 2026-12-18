#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The Matrix-1000 / Matrix-6 / Matrix-6R patch (stdlib only): the 134 parameters, the 80-byte packed record the
Matrix-1000 stores (its 200 RAM patches and the 800 of its patch ROM) and the single-patch SysEx.

  patch.py rom PATCH_ROM [N]     the factory patches of a Matrix-1000 patch ROM (N: 200-999, else all), labelled
  patch.py syx FILE.syx          the single patches (F0 10 06 01) of a SysEx file, labelled

The parameters are the owner's manual's "Single Patch Data Format" (Matrix-1000 owner's manual, pp. 45-50): bytes
0-7 the name (the Matrix-1000 keeps none), 8-133 the sound. The OS holds them in that order in its edit buffer
($7237 in 1.11, $7237 + n = byte n), the signed ones sign-extended to eight bits.

The packed record, as OS 1.11 unpacks it ($E12D, docs/rea.md):
- pass 1 ($E19F with the steps at $DF85) slices the record into bytes 8-133. It keeps the current packed byte in A
  and a field being built in B; each step moves k bits from the bottom of A into the bottom of B, low bit first
  (LSRA; ROLB), then stores A (the byte's top bits: a field of its own) and loads the next packed byte, or stores B
  and clears it, or stores both (A then B) and loads. STEPS below is that list, written as kind and k; the bit map
  that follows from it is computed once (`FIELD_MAP`) and pack is its inverse.
- pass 2 ($E1A5 with the pairs at $E08B) sign-extends the signed parameters (DCO 2 detune from six bits, the 18
  fixed modulations and the ten matrix amounts from seven).
- then a matrix bus with a source and destination 0 gets destination 32 (the portamento time).
What the record keeps differs from the manual in three fields: ENV 2's delay has five bits (a delay of 40 comes back
as 8), the LFOs' retrigger points six. A dump (request type 1, or 4 for the edit buffer, answered as type 1 with the
current number) sends the stored patch with the name `dump_name` makes.
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

RECORD = 80
NPARAMS = 134
FIRST = 8                       # the record holds bytes 8-133
FACTORY_FIRST = 200             # the patch ROM holds patches 200-999
FACTORY_COUNT = 800
BANK_WINDOW = 0x2000            # each bank of 100 is an 8 KiB window of the patch ROM ($2000-$3FFF), 8000 bytes used

# (name, bits, signed) for SysEx bytes 0-133; the panel's number is in the manual's table, not needed here
PARAMS: list[tuple[str, int, bool]] = (
    [(f"NAME{i}", 6, False) for i in range(8)]
    + [
        ("KEYBOARD MODE", 2, False),
        ("DCO1 FREQ", 6, False), ("DCO1 WAVESHAPE", 6, False), ("DCO1 PW", 6, False),
        ("DCO1 FIXED MODS", 2, False), ("DCO1 WAVE ENABLE", 2, False),
        ("DCO2 FREQ", 6, False), ("DCO2 WAVESHAPE", 6, False), ("DCO2 PW", 6, False),
        ("DCO2 FIXED MODS", 2, False), ("DCO2 WAVE ENABLE", 3, False), ("DCO2 DETUNE", 6, True),
        ("MIX", 6, False),
        ("DCO1 PORTAMENTO", 2, False), ("DCO1 CLICK", 1, False),
        ("DCO2 KEYBOARD", 2, False), ("DCO2 CLICK", 1, False), ("SYNC MODE", 2, False),
        ("VCF FREQ", 7, False), ("VCF RESONANCE", 6, False), ("VCF FIXED MODS", 2, False),
        ("VCF KEYBOARD", 2, False), ("VCF FM", 6, False), ("VCA1", 6, False),
        ("PORTAMENTO RATE", 6, False), ("LAG MODE", 2, False), ("LEGATO", 1, False),
    ]
    + [p for n in (1, 2) for p in (
        (f"LFO{n} SPEED", 6, False), (f"LFO{n} TRIGGER", 2, False), (f"LFO{n} LAG", 1, False),
        (f"LFO{n} WAVESHAPE", 3, False), (f"LFO{n} RETRIGGER", 5, False), (f"LFO{n} SAMPLE SOURCE", 5, False),
        (f"LFO{n} AMPLITUDE", 6, False))]
    + [p for n in (1, 2, 3) for p in (
        (f"ENV{n} TRIGGER", 3, False), (f"ENV{n} DELAY", 6, False), (f"ENV{n} ATTACK", 6, False),
        (f"ENV{n} DECAY", 6, False), (f"ENV{n} SUSTAIN", 6, False), (f"ENV{n} RELEASE", 6, False),
        (f"ENV{n} AMPLITUDE", 6, False), (f"ENV{n} LFO TRIGGER", 2, False), (f"ENV{n} MODE", 2, False))]
    + [("TRACK SOURCE", 5, False)] + [(f"TRACK POINT{i}", 6, False) for i in range(1, 6)]
    + [("RAMP1 RATE", 6, False), ("RAMP1 MODE", 2, False), ("RAMP2 RATE", 6, False), ("RAMP2 MODE", 2, False)]
    + [(n, 7, True) for n in (
        "DCO1 FREQ BY LFO1", "DCO1 PW BY LFO2", "DCO2 FREQ BY LFO1", "DCO2 PW BY LFO2", "VCF FREQ BY ENV1",
        "VCF FREQ BY PRESSURE", "VCA1 BY VELOCITY", "VCA2 BY ENV2", "ENV1 AMP BY VELOCITY", "ENV2 AMP BY VELOCITY",
        "ENV3 AMP BY VELOCITY", "LFO1 AMP BY RAMP1", "LFO2 AMP BY RAMP2", "PORTAMENTO BY VELOCITY",
        "VCF FM BY ENV3", "VCF FM BY PRESSURE", "LFO1 SPEED BY PRESSURE", "LFO2 SPEED BY KEYBOARD")]
    + [p for n in range(10) for p in (
        (f"MOD{n} SOURCE", 5, False), (f"MOD{n} AMOUNT", 7, True), (f"MOD{n} DESTINATION", 5, False))]
)
INDEX = {name: i for i, (name, _, _) in enumerate(PARAMS)}
MATRIX = INDEX["MOD0 SOURCE"]
UNUSED_DEST_FIX = 32            # a bus with a source and no destination drives this one

SOURCES = ["unused", "ENV 1", "ENV 2", "ENV 3", "LFO 1", "LFO 2", "vibrato", "ramp 1", "ramp 2", "keyboard",
           "portamento", "tracking", "keyboard gate", "velocity", "release velocity", "pressure", "pedal 1",
           "pedal 2", "lever 1", "lever 2", "lever 3"]
DESTINATIONS = ["unused", "DCO 1 freq", "DCO 1 PW", "DCO 1 waveshape", "DCO 2 freq", "DCO 2 PW",
                "DCO 2 waveshape", "mix", "VCF FM", "VCF freq", "VCF resonance", "VCA 1", "VCA 2", "ENV 1 delay",
                "ENV 1 attack", "ENV 1 decay", "ENV 1 release", "ENV 1 amplitude", "ENV 2 delay", "ENV 2 attack",
                "ENV 2 decay", "ENV 2 release", "ENV 2 amplitude", "ENV 3 delay", "ENV 3 attack", "ENV 3 decay",
                "ENV 3 release", "ENV 3 amplitude", "LFO 1 speed", "LFO 1 amplitude", "LFO 2 speed",
                "LFO 2 amplitude", "portamento time"]
LFO_WAVES = ["triangle", "up saw", "down saw", "square", "random", "noise", "sampled", "unused"]

# Pass 1's steps (1.11 $DF85): A k = k bits from A into B, store A, load; B k = k bits, store B, clear it;
# D k = k bits, store A and B, clear B, load
_STEPS_TEXT = (
    "D6 A2 B4 D2 A2 A2 B2 B2 A1 A2 B3 B2 D2 B1 A5 D1 B2 A4 D2 D2 B1 A1 B1 B1 A3 D2 A2 B4 B2 A1 D5 A3 B3 A2 A2 D2 "
    "A2 A2 B2 B2 A2 B1 A2 A2 D2 A2 B4 D2 A5 B1 A1 A2 A2 B1 A1 B1 D5 A2 A2 D2 A2 B4 A2 B4 A2 A1 A1 A1 A1 D1 A1 A1 "
    "A1 A1 A1 A1 D1 A1 A1 A1 A1 D3 A3 A3 B1 A2 A3 B2 A1 A3 D1 A3 A1 B1 A2 A1 B2 A1 A1 D3 A1 A3 D3 A3 A3 B1 A2"
)
STEPS = _STEPS_TEXT.split()

Bit = tuple[int, int] | None    # (record byte, bit) or a constant zero


def _field_map() -> list[list[Bit]]:
    """Pass 1 run on labels instead of bits: for each output byte, its eight bits (bit 7 first) as record bits."""
    def load(j: int) -> list[Bit]:
        return [(j, b) for b in range(7, -1, -1)]

    zero: list[Bit] = [None] * 8
    a, b, j = load(0), list(zero), 1
    out: list[list[Bit]] = []
    for step in STEPS:
        kind, k = step[0], int(step[1:])
        for _ in range(k):
            carry = a[7]
            a = [None] + a[:7]
            if b[0] is not None:
                raise AssertionError("pass 1 shifted a record bit out of B")
            b = b[1:] + [carry]
        if kind in "AD":
            out.append(a)
        if kind in "BD":
            out.append(b)
            b = list(zero)
        if kind in "AD":
            a, j = load(j), j + 1
    return out


FIELD_MAP = _field_map()


def _signed() -> list[tuple[int, int]]:
    """Pass 2's (shift, buffer index) pairs: the signed parameters, as $E08B lists them."""
    return [(8 - bits, i - FIRST) for i, (_, bits, signed) in enumerate(PARAMS) if signed]


SIGNED = _signed()


def _sign_extend(v: int, bits: int) -> int:
    v &= (1 << bits) - 1
    return (v - (1 << bits) if v >> (bits - 1) else v) & 0xFF


def unpack(rec: bytes) -> bytes:
    """An 80-byte record -> bytes 8-133 of the patch, as the OS's edit buffer holds them."""
    if len(rec) != RECORD:
        raise ValueError(f"a packed patch is {RECORD} bytes, not {len(rec)}")
    out = bytearray()
    for bits in FIELD_MAP:
        v = 0
        for bit in bits:
            v = v << 1 | (0 if bit is None else rec[bit[0]] >> bit[1] & 1)
        out.append(v)
    for shift, i in SIGNED:
        out[i] = _sign_extend(out[i], 8 - shift)
    for n in range(10):
        i = MATRIX - FIRST + 3 * n
        if out[i] and not out[i + 2]:
            out[i + 2] = UNUSED_DEST_FIX
    return bytes(out)


def pack(params: bytes) -> bytes:
    """Bytes 8-133 of a patch (or all 134) -> the 80-byte record; each parameter is kept to its bits."""
    if len(params) == NPARAMS:
        params = params[FIRST:]
    if len(params) != NPARAMS - FIRST:
        raise ValueError(f"a patch is {NPARAMS - FIRST} bytes after the name, not {len(params)}")
    rec = bytearray(RECORD)
    for v, bits in zip(params, FIELD_MAP):
        for pos, bit in enumerate(bits):
            if bit is not None and bit[0] < RECORD:
                rec[bit[0]] |= (v >> (7 - pos) & 1) << bit[1]
    return bytes(rec)


def normalize(params: bytes) -> bytes:
    """What the Matrix-1000 keeps of bytes 8-133 when it stores them: each parameter cut to its bits."""
    return unpack(pack(params))


def dump_name(bank: int, number: int) -> bytes:
    """The name the Matrix-1000 sends in its dumps of patch `number` of `bank` (it stores none): "BNK2: 05"."""
    return f"BNK{bank}: {number:02d}".encode()


def checksum(data: bytes) -> int:
    return sum(data) & 0x7F


def sysex(data: bytes, number: int, opcode: int = 0x01) -> bytes:
    """134 patch bytes -> a single-patch message (opcode 01, or 0D for the edit buffer, which has a 0 for number)."""
    if len(data) != NPARAMS:
        raise ValueError(f"a patch is {NPARAMS} bytes, not {len(data)}")
    body = bytes(n for b in data for n in (b & 0x0F, b >> 4))
    return bytes([0xF0, 0x10, 0x06, opcode, number & 0x7F]) + body + bytes([checksum(data), 0xF7])


def from_sysex(msg: bytes) -> tuple[int, bytes]:
    """A single-patch message (01 or 0D) -> (patch number, 134 bytes); raises on a bad length or checksum."""
    if len(msg) != 275 or msg[:3] != b"\xf0\x10\x06" or msg[3] not in (0x01, 0x0D) or msg[-1] != 0xF7:
        raise ValueError("not a Matrix single-patch message")
    body = msg[5:-2]
    data = bytes(body[2 * k] | body[2 * k + 1] << 4 for k in range(NPARAMS))
    if checksum(data) != msg[-2]:
        raise ValueError("bad checksum")
    return msg[4], data


def messages(blob: bytes) -> list[bytes]:
    """The SysEx messages of a file, in order."""
    out, i = [], 0
    while (i := blob.find(0xF0, i)) >= 0:
        j = blob.index(0xF7, i)
        out.append(blob[i:j + 1])
        i = j + 1
    return out


def factory(patch_rom: bytes, number: int) -> bytes:
    """Patch 200-999 of a patch ROM, unpacked (bytes 8-133)."""
    if not FACTORY_FIRST <= number < FACTORY_FIRST + FACTORY_COUNT:
        raise ValueError(f"factory patches are {FACTORY_FIRST}-{FACTORY_FIRST + FACTORY_COUNT - 1}")
    bank, k = divmod(number - FACTORY_FIRST, 100)
    at = bank * BANK_WINDOW + k * RECORD
    return unpack(patch_rom[at:at + RECORD])


def signed(v: int) -> int:
    return v - 256 if v > 127 else v


def labelled(params: bytes) -> list[tuple[str, int]]:
    """Bytes 8-133 (or all 134) -> (name, value) pairs, signed values as such."""
    if len(params) == NPARAMS - FIRST:
        params = bytes(FIRST) + params
    return [(name, signed(v) if sig else v) for (name, _, sig), v in zip(PARAMS, params)][FIRST:]


def describe(params: bytes) -> str:
    lines, row = [], []
    for name, v in labelled(params):
        if name.startswith("MOD"):
            continue
        row.append(f"{name}={v}")
        if len(row) == 6:
            lines.append("  " + "  ".join(row))
            row = []
    if row:
        lines.append("  " + "  ".join(row))
    p = params if len(params) == NPARAMS else bytes(FIRST) + params
    def name(table: list[str], i: int) -> str:
        return table[i] if i < len(table) else f"?{i}"

    buses = []
    for n in range(10):
        src, amt, dst = p[MATRIX + 3 * n], signed(p[MATRIX + 3 * n + 1]), p[MATRIX + 3 * n + 2]
        if src or dst:
            buses.append(f"{name(SOURCES, src)} {amt:+d} > {name(DESTINATIONS, dst)}")
    lines.append("  matrix: " + ("; ".join(buses) if buses else "none"))
    return "\n".join(lines)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("rom")
    r.add_argument("patch_rom", type=Path)
    r.add_argument("number", type=int, nargs="?")
    s = sub.add_parser("syx")
    s.add_argument("file", type=Path)
    a = ap.parse_args()
    if a.cmd == "rom":
        rom = a.patch_rom.read_bytes()
        numbers = [a.number] if a.number is not None else range(FACTORY_FIRST, FACTORY_FIRST + FACTORY_COUNT)
        for n in numbers:
            print(f"patch {n}")
            print(describe(factory(rom, n)))
    else:
        for msg in messages(a.file.read_bytes()):
            if msg[3:4] in (b"\x01", b"\x0d"):
                number, data = from_sysex(msg)
                name = "".join(chr(c) if 32 <= c < 127 else "?" for c in data[:FIRST])
                print(f"patch {number} '{name}'")
                print(describe(data))
    return 0


if __name__ == "__main__":
    sys.exit(main())
