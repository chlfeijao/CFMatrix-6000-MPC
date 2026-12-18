# Copyright (c) 2026 Conte Audio Lab
"""The instrument's own presets (ui/presets.h) from their list to C:

  gen_presets.py [--check]      presets/presets.tsv -> ui/presets_data.c (--check: only says whether it is current)

A line of the list: the number (000 to 199), the name (8 characters at most), the sound (the original's record, 80 bytes in
hexadecimal) and, for some, the extras: "arp" and "chord" when they are on, and the settings that differ from the
instrument's defaults, by ui/perform.h's numbers ("2=96"). Lines with # are comments; "# bank N NAME" names a bank."""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
LIST, OUT = HERE / "presets/presets.tsv", HERE / "ui/presets_data.c"
BANKS, PATCHES, RECORD, NAME, BANK_NAME, SETTINGS = 2, 100, 80, 8, 15, 12
ON = {"arp": 1, "chord": 4}                     # PX_ARP, PX_CHORD


def read(path: Path) -> tuple[list[str], list[tuple[str, bytes, list[str]]]]:
    banks: dict[int, str] = {}
    presets: dict[int, tuple[str, bytes, list[str]]] = {}
    for at, line in enumerate(path.read_text().splitlines(), 1):
        if m := re.match(r"# bank (\d) (.+)", line):
            banks[int(m[1])] = m[2].strip()
        if not line.strip() or line.startswith("#"):
            continue
        number, name, sound, *extras = line.split("\t")
        record = bytes.fromhex(sound)
        if len(record) != RECORD or not 1 <= len(name) <= NAME or int(number) in presets:
            raise SystemExit(f"{path}:{at}: a wrong sound, name or number")
        presets[int(number)] = (name, record, " ".join(extras).split())
    if sorted(presets) != list(range(BANKS * PATCHES)) or sorted(banks) != list(range(BANKS)):
        raise SystemExit(f"{path}: {len(presets)} presets and {len(banks)} banks, not {BANKS * PATCHES} and {BANKS}")
    if len({n.lower() for n, _, _ in presets.values()}) != len(presets) or max(map(len, banks.values())) > BANK_NAME:
        raise SystemExit(f"{path}: a name twice, or a bank's too long")
    return [banks[b] for b in range(BANKS)], [presets[n] for n in range(BANKS * PATCHES)]


def c_source(banks: list[str], presets: list[tuple[str, bytes, list[str]]]) -> str:
    text = ["/* Copyright (c) 2026 Conte Audio Lab */",
            "/* Made by tools/gen_presets.py from presets/presets.tsv: do not edit. */",
            '#include "presets.h"', "",
            "const char MX_BANK_NAME[MX_OWN_BANKS][16] = {" + ", ".join(f'"{b}"' for b in banks) + "};", "",
            "const char MX_PRESET_NAME[MX_OWN][MX_NAME_LEN + 1u] = {"]
    for i in range(0, len(presets), 8):
        text.append("    " + ", ".join(f'"{n}"' for n, _, _ in presets[i:i + 8]) + ",")
    text += ["};", "", "const uint8_t MX_PRESET[MX_OWN][MX_RECORD_BYTES] = {"]
    for _, record, _ in presets:
        half = RECORD // 2
        text.append("    {" + ",".join(map(str, record[:half])) + ",\n     " + ",".join(map(str, record[half:])) + "},")
    text += ["};", "", "const mx_own_extras_t MX_PRESET_EXTRAS[] = {"]
    for number, (_, _, extras) in enumerate(presets):
        if not extras:
            continue
        on = sum(ON[e] for e in extras if e in ON)
        settings = [tuple(map(int, e.split("="))) for e in extras if e not in ON]
        if len(settings) > SETTINGS:
            raise SystemExit(f"preset {number}: more than {SETTINGS} settings")
        pairs = ", ".join(f"{{{f}, {v}}}" for f, v in settings) or "{0}"
        text.append(f"    {{{number}, {on}, {len(settings)}, {{{pairs}}}}},")
    return "\n".join([*text, "    {MX_OWN, 0, 0, {{0}}}", "};", ""])


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    source = c_source(*read(LIST))
    if a.check:
        current = OUT.exists() and OUT.read_text() == source
        print(f"gen_presets: {OUT.name} is {'' if current else 'not '}current")
        return 0 if current else 1
    OUT.write_text(source)
    return 0


if __name__ == "__main__":
    sys.exit(main())
