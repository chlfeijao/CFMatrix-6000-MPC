#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# Build the host tools into build/: the panel's tests (arp, seq, chord, Link's clock, perform, extras, beam, romload), the renderer (render) and the
# comparison of our own OS with the 1.11 ROM (shadow, shadow_midi).
set -e
cd "$(dirname "$0")"
CC="${CC:-cc}"
mkdir -p build
FLAGS="-O2 -std=c99 -Wall -Wextra -Wshadow -Wdouble-promotion -ffp-contract=off -Iengine -Iui -Itests -Ihost"
ENGINE="engine/mx_synth.c engine/mx_cem.c engine/mx_board.c engine/os.c engine/os_voice.c engine/os_tables.c"
$CC $FLAGS -o build/render host/render.c host/hostio.c $ENGINE -lm
$CC $FLAGS -o build/shadow tests/shadow.c engine/os_voice.c -lm
$CC $FLAGS -o build/shadow_midi tests/shadow_midi.c engine/os.c engine/os_voice.c engine/os_tables.c -lm
$CC $FLAGS -o build/test_beam tests/test_beam.c ui/beam.c
$CC $FLAGS -o build/test_arp tests/test_arp.c ui/arp.c
$CC $FLAGS -o build/test_seq tests/test_seq.c ui/seq.c ui/arp.c
$CC $FLAGS -o build/test_chord tests/test_chord.c ui/chord.c
$CC $FLAGS -o build/test_link tests/test_link.c ui/link_clock.c
$CC $FLAGS -o build/test_romload tests/test_romload.c ui/romload.c
$CC $FLAGS -o build/test_extras tests/test_extras.c ui/extras.c ui/presets.c ui/presets_data.c ui/perform.c ui/arp.c ui/seq.c ui/chord.c
$CC $FLAGS -o build/test_perform tests/test_perform.c ui/perform.c ui/arp.c ui/seq.c ui/chord.c
echo "built: build/render build/test_beam build/test_arp build/test_seq build/test_chord build/test_link build/test_romload build/test_perform build/test_extras"
