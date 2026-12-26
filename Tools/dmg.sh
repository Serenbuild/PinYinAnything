#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
file="build/PinYinAnything-0.2.0-preview-$(uname -m).dmg"
ditto build/PinYinAnything.app "$stage/PinYinAnything.app"
cp README.md "$stage/README.txt"
hdiutil create -ov -format UDZO -volname PinYinAnything -srcfolder "$stage" "$file"
hdiutil verify "$file"
shasum -a 256 "$file"
