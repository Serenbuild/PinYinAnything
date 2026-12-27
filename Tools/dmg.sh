#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash Tools/installer.sh
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
version=$(plutil -extract CFBundleShortVersionString raw Mac/Info.plist)
file="build/PinYinAnything-$version-preview-$(uname -m).dmg"
installer="PinYinAnything 安装器.app"
ditto "build/$installer" "$stage/$installer"
codesign --verify --strict "$stage/$installer"
ln -s /Applications "$stage/Applications"
hdiutil create -ov -format UDZO -volname PinYinAnything -srcfolder "$stage" "$file"
hdiutil verify "$file"
shasum -a 256 "$file"
