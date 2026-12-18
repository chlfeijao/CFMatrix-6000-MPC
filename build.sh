#!/bin/sh
# Copyright (c) 2026 Conte Audio Lab
# Build the M-Vave Matrix 6000 with fm1-base (base/): ./build.sh [--release X.Y] [--host | --web | --rfm1] (base/tools/build.py)
# PYTHON picks the Python; else fm1-base's pinned one (base/.venv, from base/tools/setup_toolchain.sh), else python3.
set -e
cd "$(dirname "$0")"
if [ -z "$PYTHON" ]; then
    if [ -x base/.venv/bin/python ]; then PYTHON=base/.venv/bin/python; else PYTHON=python3; fi
fi
exec "$PYTHON" base/tools/build.py app "$@"
