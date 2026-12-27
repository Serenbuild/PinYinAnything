#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
file="build/PinYinAnything-0.9.1-preview-$(uname -m).dmg"
ditto build/PinYinAnything.app "$stage/PinYinAnything.app"
cp Tools/Install.txt "$stage/01 先看这里 · 安装说明.txt"
cp README.md "$stage/README.txt"
hdiutil create -ov -format UDZO -volname PinYinAnything -srcfolder "$stage" "$file"
hdiutil verify "$file"
shasum -a 256 "$file"
