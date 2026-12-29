#!/bin/bash
# Drive the real controller against a synthetic text field in a temporary folder.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash Tools/compile.sh "$tmp/host" Mac/Runtime.swift Mac/InputController.swift Mac/Panel.swift \
  Mac/DictionaryPanel.swift Tests/HostTests.swift
"$tmp/host" "$PWD/Data" "$tmp/fixture.v1"
