#!/usr/bin/env sh
# Runs the host tests and the tests of the tools; it never changes the version.
# Without the pretty runner (no python3) the window still waits before it closes; NOPAUSE=1 skips the wait.
if [ -z "${NOPAUSE:-}" ] && [ -t 0 ]; then trap 'printf "\nPress Enter to close..."; read -r _' EXIT; fi
set -e
cd "$(dirname "$0")"
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python3 -I -m unittest discover -s tools -p "test_*.py"
