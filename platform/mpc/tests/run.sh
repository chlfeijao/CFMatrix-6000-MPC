#!/bin/sh
# Run after building the native and ARM targets. Optional arguments are local SYX files.
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d)
python3 tests/controls.py
sh tests/integration.sh
g++ -std=c++17 -O2 -pthread -DCFM_GEN1_TEST -I../../app/engine -I../../third_party/mpc-plugin-sdk/framework tests/rom_catalog.cpp CFMatrix/build/engine-obj/native/*.o -o "$T/catalog"
"$T/catalog" "$T/sim104" ${PATCH104:+"$PATCH104"}
sh tests/startup.sh
g++ -std=c++17 tests/mounts.cpp -o "$T/mounts"
mkdir "$T/drives"
"$T/mounts" "$T/drives"
g++ -std=c++17 tests/import.cpp -o "$T/import"
"$T/import" "$@"
if [ -n "${OS111:-}" ]; then
    mkdir -p "$T/DATA/Roms"
    cp "$OS111" "$T/test-image"
    g++ -std=c++17 -O2 -pthread -DCFM_TEST_VOLUME='"."' -I../../app/engine -I../../third_party/mpc-plugin-sdk/framework tests/rom.cpp CFMatrix/build/engine-obj/native/*.o -o "$T/romtest"
    (cd "$T"; ./romtest)
    mkdir -p "$T/MPC-SSD/VST2 Plugins/Test/data/Roms" "$T/MPC-SSD/CFMatrix/Matrix-1000" "$T/MPC-SSD/VST2 Plugins/Test"
    mkdir -p "$T/MPC-SSD/VST2 Plugins/Test/data/B1" "$T/MPC-SSD/VST2 Plugins/Test/data/B2"
    touch "$T/MPC-SSD/VST2 Plugins/Test/data/B1/Pad.syx" "$T/MPC-SSD/VST2 Plugins/Test/data/B2/Pad2.syx"
    cp "$OS111" "$T/MPC-SSD/VST2 Plugins/Test/data/Roms/OS111.bin"
    g++ -std=c++17 -I../../third_party/mpc-plugin-sdk/framework tests/idle_host.cpp -ldl -o "$T/idle"
    MPC_PLUGIN_FOLDER="$T/MPC-SSD/VST2 Plugins/Test/VST/" "$T/idle" CFMatrix/build/native/cfmatrix-6000.so
fi
python3 tests/effects.py
python3 tests/smoke.py
python3 tests/state.py
python3 tests/resonance.py
# The scaled Vault 1.1 artwork has two documented SDK size advisories.
python3 ../../third_party/mpc-plugin-sdk/tools/validate.py CFMatrix >"$T/report"
cat "$T/report"
if grep '^WARN' "$T/report" | grep -Ev '^WARN +TUI.json: (10 labels with text smaller than 22 px|33 controls smaller than 48 x 48 px)'; then exit 1; fi
