#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# The FM-1's freestanding compile, the panel's tests, the presets' tuning and the page's parameter table. With BASE set to fm1-base, also the
# host simulator: the scripts in tests/ and the 200 presets read back from the OS (tests/check_banks.py). With MATRIX_DATA
# set to the material folder, our own OS against Oberheim's 1.11 (the developer's ROM on the emulated board): its tables
# (tools/gen_os_tables.py), every step of the voices (tests/shadow.c), every MIDI byte's result (tests/shadow_midi.c)
# and what is heard (tests/check_voices.py); and with both, the player's way to load their ROMs (tests/rom.mjs).
set -e
cd "$(dirname "$0")"
tests/check_device.sh
python3 tests/check_params.py
python3 tools/gen_presets.py --check
python3 tests/check_tuning.py
node tests/wifi.mjs
node tests/protocol.mjs
node tests/extras.mjs
node tests/rom.mjs
./build_host.sh
for t in beam arp seq chord link perform extras romload; do
    ./build/test_$t
done
if [ -n "$MATRIX_DATA" ]; then
    os="$MATRIX_DATA/roms/raw/M1000-CAT27256P-17_v111.BIN"
    patches="$MATRIX_DATA/roms/raw/M1000-IC_C2DB.BIN"
    banks="$MATRIX_DATA/factory-bank/donsolaris/factory_extracted/Matrix1000 Factory Patches"
    python3 tools/gen_os_tables.py --check "$os"
    python3 tests/check_voices.py build/render "$MATRIX_DATA"
    ./build/render - "$patches" 0 60 1 build/first.wav - build/first.ram >/dev/null
    # the factory patches, then shuffled ones (from 1000 on); the last line of each says what differs
    ./build/shadow "$os" "$patches" "$banks/Bank0.syx" "$banks/Bank1.syx" build/first.ram 0 499 2 >build/shadow1.txt &
    s1=$!
    ./build/shadow "$os" "$patches" "$banks/Bank0.syx" "$banks/Bank1.syx" build/first.ram 500 999 2 >build/shadow2.txt &
    s2=$!
    ./build/shadow "$os" "$patches" "$banks/Bank0.syx" "$banks/Bank1.syx" build/first.ram 1000 1499 2 >build/shadow3.txt &
    s3=$!
    ./build/shadow_midi "$os" "$patches" build/first.ram 1 4000 >build/shadow4.txt &
    s4=$!
    ./build/shadow_midi "$os" "$patches" build/first.ram 2 4000 >build/shadow5.txt &
    s5=$!
    for s in $s1 $s2 $s3 $s4 $s5; do
        wait "$s" || { tail -n 3 build/shadow[1-5].txt; exit 1; }
    done
    echo "shadow: ours equal to 1.11 on 1500 patches and 8000 MIDI messages"
fi
if [ -n "$BASE" ]; then
    # fm1-base's pinned Python through uv; without uv (a CI runner), python3 with Pillow installed
    if command -v uv >/dev/null; then py="uv run -q --project $BASE python"; else py=python3; fi
    $py "$BASE/tools/build.py" . --host >build/host-build.log 2>&1 \
        || { tail -20 build/host-build.log; exit 1; }
    mkdir -p build/test-out
    cd build/test-out
    python3 ../../tests/check_banks.py ../host/matrix6000_host &
    banks=$!
    ../host/matrix6000_host ../../tests/basic.txt .      # its flash image is the next ones'
    ../host/matrix6000_host ../../tests/kept.txt . &
    kept=$!
    ../host/matrix6000_host ../../tests/patch.txt . &
    patch=$!
    node ../../tests/protocol.mjs ../host/matrix6000_host flash.bin &
    page=$!
    node ../../tests/extras.mjs ../host/matrix6000_host flash.bin &
    extras=$!
    rom=
    if [ -n "$MATRIX_DATA" ]; then       # (its flash images carry the ROMs' data: kept under build/)
        node ../../tests/rom.mjs ../host/matrix6000_host "$MATRIX_DATA" &
        rom=$!
    fi
    ../host/matrix6000_host ../../tests/perform.txt .
    wait $kept
    wait $patch
    wait $page
    wait $extras
    [ -z "$rom" ] || wait $rom
    wait $banks
fi
