#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
xcrun clang++ -std=c++17 -fobjc-arc -O1 -Wall -Wextra -framework Foundation \
  Tests/Restart.mm Core/Engine.cpp Core/Personal.cpp -o "$tmp/check"
ln -s "$root/Data" "$tmp/Data"
(
  cd "$tmp"
  ./check learn
  test "$(stat -f %Lp fixture.v1)" = 600
  ./check reload
  ./check cleared
)
echo "Three-process personal dictionary check passed"
