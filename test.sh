#!/usr/bin/env sh
# =============================================================================
# EH3D-NODE-PNP-FEEDER - test.sh
# Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
# GPL-3.0-or-later - see LICENSE
# =============================================================================
# Runs the host tests and the tests of the tools; it never changes the version.
# Without the pretty runner (no python3) the window still waits before it closes; NOPAUSE=1 skips the wait.
if [ -z "${NOPAUSE:-}" ] && [ -t 0 ]; then trap 'printf "\nPress Enter to close..."; read -r _' EXIT; fi
set -e
cd "$(dirname "$0")"
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python3 -I -m unittest discover -s tools -p "test_*.py"
