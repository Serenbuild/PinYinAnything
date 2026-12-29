#!/bin/bash
# Measure key to candidate window with synthetic input in a temporary folder.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash Tools/compile.sh "$tmp/latency" Mac/Runtime.swift Mac/InputController.swift Mac/Panel.swift \
  Mac/DictionaryPanel.swift Tests/Latency.swift
xcrun clang++ -std=c++17 -O2 Tools/pack.cpp Core/Pack.cpp -o "$tmp/pack"
mkdir "$tmp/data"
"$tmp/pack" Data "$tmp/data/lexicon.pack"
cp Data/extras.tsv Data/symbols.tsv Data/context.tsv Data/common.tsv "$tmp/data/"
"$tmp/latency" "$tmp/data" "$tmp/fixture.v1"
"$tmp/latency" "$tmp/data" "$tmp/fixture.v1" prepared
