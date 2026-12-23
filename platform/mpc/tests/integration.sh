#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
T=$(mktemp -d)
g++ -std=c++17 -O2 -pthread -DCFM_TEST_VOLUME='"."' -I../../app/engine -I../../third_party/mpc-plugin-sdk/framework tests/integration.cpp CFMatrix/build/engine-obj/native/*.o -o "$T/test"
"$T/test" "$T"
