#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# Everything a push must pass: the tests, and the Python tools' lint (ruff, through uvx when it is there).
set -e
cd "$(dirname "$0")/.."
sh tests/run_tests.sh
if command -v uvx >/dev/null; then uvx ruff check app; else echo "verify: uvx not found, ruff skipped" >&2; fi
