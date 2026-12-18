#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The firmware on a connected FM-1: the 200 presets read back, then the render's load and
dropouts while random chords, programs, banks and the mod wheel are played, with the extras off and on.

  uv run --project FM1_BASE python tests/measure_device.py FM1_BASE [--seconds N] [--only NAME,...] [--no-wheel]

It presses the panel's buttons and plays, so nobody else should meanwhile. Leaves the extras and the Wi-Fi off.
"""
import argparse
import random
import subprocess
import sys
import time
from pathlib import Path

import mido

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from gen_presets import LIST, read
from patch import FIRST, from_sysex, unpack

ap = argparse.ArgumentParser()
ap.add_argument("base", type=Path)
ap.add_argument("--port", default="Felucca")
ap.add_argument("--seconds", type=float, default=60)
ap.add_argument("--only", default="")
ap.add_argument("--no-wheel", action="store_true", help="leave the mod wheel at 0: the patches as they are")
a = ap.parse_args()
name_in = next(n for n in mido.get_input_names() if a.port in n)
name_out = next(n for n in mido.get_output_names() if a.port in n)
pin, pout = mido.open_input(name_in), mido.open_output(name_out)


def sysex(*data: int) -> None:
    pout.send(mido.Message("sysex", data=data))


def answer(match, timeout: float = 1.5) -> list[int] | None:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        for m in pin.iter_pending():
            if m.type == "sysex" and match(m.data):
                return list(m.data)
        time.sleep(0.001)
    return None


def status() -> dict[str, int | str] | None:
    sysex(0x7D, 0x44, 0x4D, 0x01)
    r = answer(lambda d: len(d) == 36 and tuple(d[:4]) == (0x7D, 0x44, 0x4D, 0x01))
    if r is None:
        return None
    def two(i: int) -> int:     # the frame's field at i, as app_sysex numbers them (F0 is 0)
        return r[i - 1] << 7 | r[i]
    return {"load": two(5), "max": two(7), "cpu": r[8], "xruns": two(10), "voices": r[11].bit_count(),
            "boot": r[12], "patch": bytes(r[13:16]).decode("ascii", "replace"), "core2": r[17], "gave_up": r[18],
            "lost": r[19], "board": two(21), "render": two(23), "wait": two(25), "on": r[34], "page": r[35]}


counted = 0                     # the dropouts already told


def dropouts(step: str) -> None:
    """Tells the dropouts since the last call, as the step's: none goes unseen between two scenarios."""
    global counted
    s = status()
    if s is None:
        print(f"    no answer after {step}", flush=True)
    elif s["xruns"] != counted:
        print(f"    {(s['xruns'] - counted) % 16384} dropouts in: {step}  (max {s['max'] / 10} %, patch {s['patch']}, "
              f"on {s['on']}, page {s['page']})", flush=True)
        counted = s["xruns"]


def remote(*words: str) -> str:
    p = subprocess.run([sys.executable, str(a.base / "tools/fm1_remote.py"), *words], capture_output=True, text=True,
                       check=False)
    dropouts(" ".join(words))
    return (p.stdout + p.stderr).strip()


def banks() -> bool:
    ours, wrong = [unpack(record) for _, record, _ in read(LIST)[1]], []
    for bank in range(len(ours) // 100):
        sysex(0x10, 0x06, 0x0A, bank)
        time.sleep(0.3)
        for n in range(100):
            sysex(0x10, 0x06, 0x04, 0x01, n)
            d = answer(lambda d: len(d) == 273 and tuple(d[:3]) == (0x10, 0x06, 0x01))
            if d is None or bytes(from_sysex(bytes([0xF0, *d, 0xF7]))[1][FIRST:]) != ours[bank * 100 + n]:
                wrong.append(bank * 100 + n)
    print(f"{len(ours) - len(wrong)} of {len(ours)} presets as they came; others: {wrong[:20]}", flush=True)
    return not wrong


def play(name: str, seconds: float) -> None:
    rnd = random.Random(6000)           # every scenario plays the same
    start = status()
    if start is None:
        sys.exit(f"{name}: no answer from the FM-1")
    held: list[int] = []
    worst, seen, missed, loads = start, time.monotonic(), 0, []
    end = time.monotonic() + seconds
    last = start
    while time.monotonic() < end:
        for n in held:
            pout.send(mido.Message("note_off", note=n))
        if rnd.random() < 0.25:
            sysex(0x10, 0x06, 0x0A, rnd.randrange(5))
        if rnd.random() < 0.5:
            pout.send(mido.Message("program_change", program=rnd.randrange(100)))
        held = rnd.sample(range(36, 85), rnd.randint(3, 6))
        for n in held:
            pout.send(mido.Message("note_on", note=n, velocity=rnd.randint(40, 127)))
        for _ in range(rnd.randint(2, 8)):
            value = rnd.randrange(128)
            if not a.no_wheel:
                pout.send(mido.Message("control_change", control=1, value=value))
            time.sleep(0.06)
        if time.monotonic() - seen > 1:
            seen = time.monotonic()
            s = status()
            if s is None:
                missed += 1
                continue
            last = s
            loads.append(s["max"])
            if s["max"] > worst["max"] or worst is start:
                worst = s
    for n in held:
        pout.send(mido.Message("note_off", note=n))
    pout.send(mido.Message("control_change", control=1, value=0))
    loads.sort()
    dropouts(f"playing {name}")
    time.sleep(3)
    dropouts(f"the 3 s after {name}")
    print(f"{name:16} xruns {last['xruns'] - start['xruns']:3}  max {worst['max'] / 10:5.1f} %  median of the seconds' "
          f"max {loads[len(loads) // 2] / 10:5.1f} %  lost {last['lost']} core2 {last['core2']} gave_up {last['gave_up']} "
          f"no answer {missed}  worst: patch {worst['patch']} board {worst['board']} us voices {worst['render']} "
          f"wait {worst['wait']}", flush=True)


first = status()
if first is None:
    sys.exit("no answer from the FM-1")
counted = first["xruns"]
print("start:", first, flush=True)
remote("tap", "HOME")
only = [n for n in a.only.split(",") if n]
ok = banks() if not only or "banks" in only else True
ARP, SEQ, CHORD = 1, 2, 4       # the status's "on" bits
BUTTON = {ARP: "ARP", SEQ: "PLAY", CHORD: "REC"}
PAGE = {"main": 0, "arp": 1, "seq": 2}


def extras(want: int, page: str) -> None:
    """The extras on as asked and the page shown, checked against what the FM-1 says."""
    for _ in range(12):
        s = status()
        if s is None:
            sys.exit("no answer from the FM-1")
        differ = [bit for bit in BUTTON if (s["on"] ^ want) & bit]
        if differ:
            remote("tap", BUTTON[differ[0]], "wait", "200")     # (from another page ARP and REC show theirs first)
        elif s["page"] != PAGE[page]:
            remote("tap", {"main": "HOME", "arp": "ARP", "seq": "SEQ"}[page], "wait", "200")
        else:
            return
    sys.exit(f"the extras did not become {want} on {page}: {status()}")


def wifi(on: bool) -> None:
    said = remote("wifi", "on" if on else "off", "wait", "3000", "wifi", "status")
    if not said.startswith("wifi: " + ("on" if on else "off")):
        sys.exit(f"the Wi-Fi did not turn {'on' if on else 'off'}: {said}")


SCENARIOS = {"plain": (0, "main", False), "arp": (ARP, "arp", False), "chords": (CHORD, "main", False),
             "sequencer": (SEQ, "seq", False),
             "chords-seq": (SEQ | CHORD, "seq", False), "all": (ARP | SEQ | CHORD, "seq", False),
             "wifi": (0, "main", True), "wifi-all": (ARP | SEQ | CHORD, "seq", True)}
for name, (on, page, radio) in SCENARIOS.items():
    if only and name not in only:
        continue
    wifi(radio)
    extras(on, page)
    play(name, a.seconds)
extras(0, "main")
wifi(False)
for k in range(6):
    time.sleep(5)
    dropouts(f"quiet, {5 * k} to {5 * k + 5} s after the end")     # (the RAM goes to the flash then)
print("end:", status(), flush=True)
sys.exit(0 if ok else 1)
