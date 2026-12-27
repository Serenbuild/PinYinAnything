#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app=build/PinYinAnything.app
out="build/PinYinAnything 安装器.app"
[[ ! -L build && ! -L "$out" ]]
codesign --verify --strict "$app"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
temp="$stage/Setup.app"
res="$temp/Contents/Resources"
plist="$temp/Contents/Info.plist"
mkdir -p "$temp/Contents/MacOS" "$res"
cp Installer/Info.plist "$plist"
cp "$app/Contents/Resources/PinYinAnything.icns" Tools/Install.txt "$res/"
ditto -c -k --keepParent "$app" "$res/Payload.zip"
for key in CFBundleShortVersionString CFBundleVersion; do
  plutil -insert "$key" -string "$(plutil -extract "$key" raw "$app/Contents/Info.plist")" "$plist"
done
plutil -insert PayloadSHA256 -string "$(shasum -a 256 "$res/Payload.zip" | cut -d' ' -f1)" "$plist"
plutil -lint "$plist"
xcrun swiftc -swift-version 5 -parse-as-library -whole-module-optimization -Osize \
  -target "$(uname -m)-apple-macosx13.0" -framework SwiftUI -framework Carbon -framework CryptoKit \
  Installer/Installation.swift Installer/Guide.swift -o "$temp/Contents/MacOS/Setup"
codesign --force --sign - --timestamp=none --options runtime "$temp"
codesign --verify --strict "$temp"
rm -rf "$out"
ditto "$temp" "$out"
codesign --verify --strict "$out"
