#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The instrument's own presets that are pitched by their filter (noise through it at full resonance, no wave on either
DCO) stay in tune however hard a key is struck or pressed: in them the cutoff is the pitch, so neither velocity nor
pressure may move it."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from gen_presets import LIST, read
from patch import DESTINATIONS, FIRST, INDEX, SOURCES, unpack

SINGS = 60                       # the resonance from which the filter makes a note of its own
TOUCH = {SOURCES.index("velocity"), SOURCES.index("pressure")}
CUTOFF = DESTINATIONS.index("VCF freq")


def touched(sound: bytes) -> list[str]:
    """The routes from the touch to the pitch of a filter-pitched patch; none for any other patch."""
    def at(name: str) -> int:
        return sound[INDEX[name] - FIRST]

    if at("DCO1 WAVE ENABLE") & 3 or at("DCO2 WAVE ENABLE") & 3 or at("VCF RESONANCE") < SINGS:
        return []
    found = ["VCF FREQ BY PRESSURE"] if at("VCF FREQ BY PRESSURE") else []
    return found + [f"MOD{i} ({SOURCES[at(f'MOD{i} SOURCE')]})" for i in range(10)
                    if at(f"MOD{i} SOURCE") in TOUCH and at(f"MOD{i} DESTINATION") == CUTOFF and at(f"MOD{i} AMOUNT")]


presets = [(n, name, touched(unpack(record))) for n, (name, record, _) in enumerate(read(LIST)[1])]
wrong = [f"{n:03} {name}: {', '.join(routes)}" for n, name, routes in presets if routes]
if wrong:
    sys.exit("check_tuning: the touch moves the pitch of\n  " + "\n  ".join(wrong))
print("check_tuning: no preset pitched by its filter goes out of tune with the touch")
