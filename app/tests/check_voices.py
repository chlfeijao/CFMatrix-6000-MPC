# Copyright (c) 2026 Conte Audio Lab
"""The voices under both operating systems, ours and the developer's 1.11 ROM, through build/render:

  check_voices.py RENDER MATERIAL

1.11's calibration ends without an error and where its own defaults are, which is what ours starts from; a RAM of either
runs under the other. Under each: an A4 is 440 Hz; factory patches that only a calibrated voice plays sound; a chord is
louder than its note, and low notes are not lost. And ours plays factory patches, their held notes and releases, as
loud as 1.11 does. Python's standard library only."""

from __future__ import annotations

import math
import struct
import subprocess
import sys
import tempfile
import wave
from array import array
from pathlib import Path

VOICE_BYTES = 0x300
CAL_ERRORS = slice(0x1225, 0x1228)          # $7225-$7227: a bit a voice, the DCOs, the resonance, the filter
CAL_DCO = (0x39, 0x3B, 0x3D, 0x3F)
DCO_DEFAULTS = (0x3800, 0x3800, 0x4700, 0x4700)
CAL_FILTER = 0x2AA                          # nine words a voice, the lowest point never measured
FILTER_DEFAULTS = [2841 - 200 * k for k in range(9)]
ONLY_CALIBRATED = (205, 312, 500, 700)      # pulse waves: a ramp too low never reaches their width
SAME_LEVEL = (200, 217, 234, 251, 268, 305, 342, 379, 416, 453, 490, 527, 564, 601, 638, 675, 712, 749, 786, 860, 934, 971)
PITCHED = 205                               # both DCOs at the key, the second 1.7 % above


def samples(path: Path) -> tuple[int, list[float]]:
    with wave.open(str(path)) as w:
        raw = array("h", w.readframes(w.getnframes()))[:: w.getnchannels()]
        return w.getframerate(), [v / 32768 for v in raw]


def rms(x: list[float]) -> float:
    mean = sum(x) / len(x)
    return math.sqrt(sum((v - mean) ** 2 for v in x) / len(x))


def pitch(rate: int, x: list[float]) -> float:
    """The strongest period between 60 Hz and 1 kHz, by autocorrelation."""
    n = 4096

    def corr(lag: int) -> float:
        return sum(x[i] * x[i + lag] for i in range(n))

    lags = range(rate // 1000, rate // 60)
    scores = [corr(lag) for lag in lags]
    best = max(scores)
    k = next(i for i in range(1, len(scores) - 1)
             if scores[i] > 0.95 * best and scores[i - 1] <= scores[i] >= scores[i + 1])
    a, b, c = scores[k - 1:k + 2]
    return rate / (lags[k] + 0.5 * (a - c) / (a - 2 * b + c))


class Voices:
    """One of the operating systems, its RAM made by its first start."""

    def __init__(self, render: Path, rom: str, material: Path, work: Path) -> None:
        self.cmd = [str(render), rom, str(material / "roms/raw/M1000-IC_C2DB.BIN")]
        self.work = work
        self.work.mkdir()
        self.ram = work / "first.ram"

    def play(self, program: int, notes: str, seconds: float = 1.0) -> tuple[int, list[float]]:
        """The notes held, without their first 0.3 s."""
        out = self.work / f"{program}-{notes}.wav"
        ram = str(self.ram) if self.ram.exists() else "-"
        subprocess.run([*self.cmd, str(program), notes, str(seconds), str(out), ram,
                        *([] if self.ram.exists() else [str(self.ram)])], check=True, capture_output=True)
        rate, x = samples(out)
        start = next((i for i, v in enumerate(x) if abs(v) > 1e-4), 0)
        return rate, x[start + int(0.3 * rate):start + int((seconds - 0.05) * rate)]


def check_calibration(ram: bytes) -> list[str]:
    bad = []
    if any(ram[CAL_ERRORS]):
        bad.append(f"the OS's calibration flags errors: {ram[CAL_ERRORS].hex()}")
    for v in range(6):
        at = v * VOICE_BYTES
        # (bit 15 goes unused: 1.11 halves a negative error as if it had no sign, and adds $8000 too much)
        dco = [struct.unpack_from(">H", ram, at + k)[0] & 0x7FFF for k in CAL_DCO]
        filt = struct.unpack_from(">9H", ram, at + CAL_FILTER)
        if any(abs(a - b) > 64 for a, b in zip(dco, DCO_DEFAULTS, strict=True)):
            bad.append(f"voice {v + 1}: the ramps at {dco}")
        if any(abs(a - b) > 130 for a, b in zip(filt, FILTER_DEFAULTS, strict=True)):
            bad.append(f"voice {v + 1}: the filter at {filt}")
    return bad


def check_same_level(ours: Voices, theirs: Voices) -> list[str]:
    """Whole notes with their releases. The oscillators run free, so a patch alone may differ by some dB, as 1.11's do
    between two notes of its own; half of them may not."""
    off = {}
    for p in SAME_LEVEL:
        levels = []
        for voices in (ours, theirs):
            voices.play(p, "48,60", 2.0)
            levels.append(rms(samples(voices.work / f"{p}-48,60.wav")[1]))
        off[p] = 20 * math.log10((levels[0] + 1e-6) / (levels[1] + 1e-6))
    bad = [f"patch {p}: {db:+.1f} dB from 1.11's" for p, db in off.items() if abs(db) > 8]
    median = sorted(map(abs, off.values()))[len(off) // 2]
    if median > 0.7:
        bad.append(f"ours against 1.11: {median:.2f} dB apart")
    return bad


def check_levels(voices: Voices) -> list[str]:
    bad = []
    rate, x = voices.play(PITCHED, "69")
    hz = pitch(rate, x)
    if abs(hz / 440 - 1) > 0.02:
        bad.append(f"A4 of patch {PITCHED} at {hz:.1f} Hz")
    for p in ONLY_CALIBRATED:
        level = rms(voices.play(p, "60")[1])
        if level < 0.002:
            bad.append(f"patch {p} is silent ({level:.5f})")
    note, chord = rms(voices.play(205, "60")[1]), rms(voices.play(205, "60,64,67,72")[1])
    if chord < 1.3 * note:
        bad.append(f"patch 205: a chord at {chord:.4f}, its note at {note:.4f}")
    low = rms(voices.play(205, "36")[1])
    if low < 0.5 * note:
        bad.append(f"patch 205: C2 at {low:.4f}, C4 at {note:.4f}")
    return bad


def main() -> int:
    render, material = (Path(a).resolve() for a in sys.argv[1:3])
    with tempfile.TemporaryDirectory() as tmp:
        ours = Voices(render, "-", material, Path(tmp) / "ours")
        theirs = Voices(render, str(material / "roms/raw/M1000-CAT27256P-17_v111.BIN"), material, Path(tmp) / "1.11")
        bad = []
        for voices in (ours, theirs):
            voices.play(205, "60")
            bad += check_calibration(voices.ram.read_bytes()) + check_levels(voices)
        ours.ram, theirs.ram = theirs.ram, ours.ram
        bad += check_levels(ours) + check_levels(theirs) + check_same_level(ours, theirs)
    for line in bad:
        print("FAIL", line)
    print("voices: calibration, pitch, levels, ours against 1.11:", "FAILED" if bad else "ok")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
