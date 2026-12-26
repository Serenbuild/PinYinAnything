#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash Tools/compile.sh "$tmp/check" Tests/Restart.swift
ln -s "$root/Data" "$tmp/Data"
(
  cd "$tmp"
  ./check learn
  test "$(stat -f %Lp fixture.v1)" = 600
  ./check reload
  ./check cleared
)
echo "Three-process personal dictionary check passed"
