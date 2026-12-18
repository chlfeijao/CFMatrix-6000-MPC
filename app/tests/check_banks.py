#!/usr/bin/env python3
# Copyright (c) 2026 Conte Audio Lab
"""The instrument's two banks, asked from the OS by SysEx in the host simulator and compared with their list
(presets/presets.tsv): after a first start, and after a start with a kept RAM whose bank 0 is empty and whose bank 1 has
one patch of the player's (bank 0 comes back, bank 1 stays as it was, until it is restored).

  check_banks.py MATRIX6000_HOST     run where the files it writes may go (build/test-out)
"""
import struct
import subprocess
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(HERE / "tools"))
from gen_presets import LIST, read
from patch import FIRST, from_sysex, messages, unpack

COPIES = (0xB0000, 0xB9000)     # app.c's RAM_A and RAM_B: a 16-byte head, the RAM from RAM_DATA on
RAM_DATA, RAM_BYTES = 0x100, 0x8000
BANKS = (0x2000, 0x4000)
PROGRAM = 0x1AD7                 # where the OS keeps the program it plays
BANK_BYTES, RECORD = 8000, 80
MAGIC = 0x3252584D

host = sys.argv[1]
OURS = [unpack(record) for _, record, _ in read(LIST)[1]]


def run(name: str, start: list[str], asks: list[int], end: list[str]) -> list[bytes]:
    """The presets asked for, 0 to 199, as the OS dumps them: each one's bytes 8 to 133."""
    log = Path(f"{name}.syx")
    script, last = [*start, f"sysex_log {log}"], None
    for p in asks:
        if p // 100 != last:
            last = p // 100
            script += [f"sysex F0 10 06 0A {last:02X} F7", "wait 100"]
        script += [f"sysex F0 10 06 04 01 {p % 100:02X} F7", "wait 180"]
    Path(f"{name}.txt").write_text("\n".join(script + end) + "\n")
    log.unlink(missing_ok=True)
    done = subprocess.run([host, f"{name}.txt", "."], check=False, capture_output=True, text=True)
    if done.returncode:
        sys.exit(f"check_banks: {name}: {done.stdout[-600:]}{done.stderr[-300:]}")
    got = [from_sysex(m) for m in messages(log.read_bytes()) if len(m) == 275]
    if [n for n, _ in got] != [p % 100 for p in asks]:
        sys.exit(f"check_banks: {name}: {len(got)} dumps for {len(asks)} asked, or out of order")
    return [bytes(data[FIRST:]) for _, data in got]


def compare(name: str, asks: list[int], got: list[bytes]) -> None:
    wrong = [p for p, data in zip(asks, got, strict=True) if data != OURS[p]]
    if wrong:
        sys.exit(f"check_banks: {name}: {len(wrong)} presets differ: {wrong[:10]}")


every = list(range(len(OURS)))
compare("first start", every, run("banks", ["wait 2500", "expect booted 1"], every, ["wait 30000", "flash_dump banks.bin"]))

image = bytearray(Path("banks.bin").read_bytes())
kept = 0
for base in COPIES:
    magic, seq = struct.unpack_from("<II", image, base)
    if magic != MAGIC:
        continue
    kept += 1
    ram = image[base + RAM_DATA:base + RAM_DATA + RAM_BYTES]
    mine = ram[BANKS[1] + 3 * RECORD:BANKS[1] + 4 * RECORD]
    for at in BANKS:
        ram[at:at + BANK_BYTES] = bytes(BANK_BYTES)
    ram[BANKS[1] + 3 * RECORD:BANKS[1] + 4 * RECORD] = mine
    head = struct.pack("<III", magic, seq, zlib.crc32(ram))
    image[base:base + 16] = head + struct.pack("<I", zlib.crc32(head))
    image[base + RAM_DATA:base + RAM_DATA + RAM_BYTES] = ram
if not kept:
    sys.exit("check_banks: no RAM kept in the flash")
Path("banks-empty.bin").write_bytes(image)
start = ["flash_load banks-empty.bin", "power", "wait 2500", "expect booted 1", "expect kept 1"]
asks = [0, 57, 99, 103, 104]                          # (the last one ours no more: no name)
got = run("banks-kept", start, asks, ["turn PRESET 3", "wait 1500", "expect program 103", "expect named 1",
                                      "turn PRESET 1", "wait 1500", "expect program 104", "expect named 0"])
compare("kept RAM", asks[:4], got[:4])
if got[4] == OURS[104]:
    sys.exit("check_banks: bank 1, the player's, was written over")
restored = run("banks-restored", [*start, "sysex F0 7D 44 4D 0B 01 F7", "wait 300"], asks,
               ["turn PRESET 4", "wait 1500", "expect program 104", "expect named 1"])
compare("bank 1 restored", asks, restored)
# a kept RAM on a program there is no more (a patch ROM's, removed): the instrument starts on 000
image = bytearray(Path("banks.bin").read_bytes())
for base in COPIES:
    magic, seq = struct.unpack_from("<II", image, base)
    if magic != MAGIC:
        continue
    ram = image[base + RAM_DATA:base + RAM_DATA + RAM_BYTES]
    ram[PROGRAM:PROGRAM + 2] = (248).to_bytes(2, "big")
    head = struct.pack("<III", magic, seq, zlib.crc32(ram))
    image[base:base + 16] = head + struct.pack("<I", zlib.crc32(head))
    image[base + RAM_DATA:base + RAM_DATA + RAM_BYTES] = ram
Path("banks-gone.bin").write_bytes(image)
run("banks-gone", ["flash_load banks-gone.bin", "power", "wait 2500", "expect kept 1", "expect program 0"], [0], [])
print("check_banks: the 200 presets equal; an empty bank filled, the player's kept until it is restored")
