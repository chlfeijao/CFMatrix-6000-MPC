#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# The firmware's tests (app/run_tests.sh): the FM-1 compile, the panel, the simulator's scripts, the page's modules.
# The release builder runs this from the repository's root.
set -e
cd "$(dirname "$0")/.."
BASE="${BASE:-$(pwd)/base}"
cd app
BASE="$BASE" exec sh run_tests.sh
