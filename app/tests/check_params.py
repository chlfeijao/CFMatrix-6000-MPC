#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The page's parameter table (web/params.mjs) against the reference model's (tools/patch.py): the names in
the SysEx's order, the ranges within each parameter's bits, and the starting patch within the ranges. Then the page's
sections (SECTIONS) and the OS's parameter numbers (web/protocol.mjs) against the FM-1's pages (ui/patch.c)."""
import json
import re
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
from patch import PARAMS, UNUSED_DEST_FIX

WEB = HERE.parent / "web"
SCRIPT = f'''import {{PARAMS, SECTIONS, START}} from "{(WEB / "params.mjs").as_uri()}";
import {{PARAM_OF, pace}} from "{(WEB / "protocol.mjs").as_uri()}"; console.log(JSON.stringify([PARAMS, START, SECTIONS, PARAM_OF, PARAMS.map((_, i) => pace(i))]))'''
page, start, sections, numbers, paces = json.loads(subprocess.run(["node", "--input-type=module", "-e", SCRIPT], capture_output=True, text=True,
                                        check=True).stdout)
bad = [n for (n, _, _), p in zip(PARAMS, page) if p[0] != n]
bad += [p[0] for (_, bits, signed), p in zip(PARAMS, page)
        if p[2] >= 1 << (bits - signed) and not (p[0].endswith("DESTINATION") and p[2] == UNUSED_DEST_FIX)
        or (p[1] < 0) != signed]   # (destination 32: the OS's, for a bus with a source and none stored)
bad += [p[0] for p, v in zip(page, start) if not p[1] <= v <= p[2]]
if len(page) != len(PARAMS) or bad:
    sys.exit(f"check_params: {len(page)} parameters for {len(PARAMS)}, wrong: {bad}")

# {"FREQ", 9, 0, 0, 63, S_NUM}: the SysEx's byte, the OS's number, the range, the words ([S_KEYB] = {KEYB, 4})
source = (HERE.parent / "ui/patch.c").read_text()
lists = {name: re.findall(r'"([^"]*)"', body) for name, body in re.findall(r"const char \*const (\w+)\[\d*\] = \{(.*?)\};", source, re.DOTALL)}
words = {show: lists[name][:int(n)] if n.isdigit() else lists[name] for show, name, n in re.findall(r"\[(S_\w+)\] = \{(\w+), (\w+)\}", source)}
rows = {int(byte): (int(number), words.get(show)) for byte, number, show in
        re.findall(r'\{"[^"]+", (\d+), (\d+), -?\d+, \d+, (S_\w+)\}', source)}
shown = {name: (given[0] if given else None) for groups in sections.values() for _, items in groups for _, name, *given in items}
names = [p[0] for p in page]
sound = {i for i, n in enumerate(names) if not n.startswith(("NAME", "MOD"))}
bad = [names[i] for i in sound if i not in rows or numbers.get(names[i]) != rows[i][0]]
bad += [names[i] for i in sound if names[i] not in shown]
bad += [names[i] for i in sound & rows.keys() if rows[i][1] != words.get("S_SOURCE")       # (the sources' names are the drawing's)
        and [w.upper() for w in shown.get(names[i]) or []] != (rows[i][1] or [])]
compiled = {int(b) for b in re.search(r"COMPILED\[\] = \{(.*?)\};", source)[1].split(",")}
bad += [names[i] for i in range(8, len(names)) if (paces[i] > 30) != (i in compiled or i >= 86 and i != 93)]
if bad:
    sys.exit(f"check_params: not as ui/patch.c: {sorted(set(bad))}")
print(f"check_params: {len(page)} parameters as the reference model's and the FM-1's pages'")
