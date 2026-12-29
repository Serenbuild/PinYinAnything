#!/bin/bash
# No downloads, no personal dictionaries and no hosted runners.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
venv=build/local-venv
if [[ ! -x "$venv/bin/python3" ]]; then
  python3 -m venv --without-pip "$venv"
fi
export PATH="$PWD/$venv/bin:$PATH"
make test
if [[ "${PYA_SANITIZE:-0}" == 1 ]]; then
  "${CXX:-c++}" -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all \
    Core/Engine.cpp Core/Pack.cpp Core/Cells.cpp Core/Modes.cpp Core/Personal.cpp Core/Bridge.cpp Tests/CoreTests.cpp -o build/local-sanitized
  ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1}" ./build/local-sanitized
fi
