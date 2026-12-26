#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ $(uname -s) == Darwin ]] || { echo "A macOS SDK is required."; exit 1; }
app=build/PinYinAnything.app
bin="$app/Contents/MacOS/PinYinAnything"
res="$app/Contents/Resources"
mkdir -p build
[[ ! -L build && ! -L "$app" ]] || exit 2
rm -rf "$app"
mkdir -p "$res" "$app/Contents/MacOS"
cp Mac/Info.plist "$app/Contents/"
cp Data/hanzi.tsv Data/words.tsv Data/technical.tsv Data/extras.tsv Data/UNICODE-LICENSE.txt LICENSE "$res/"
plutil -lint "$app/Contents/Info.plist"
xcrun swift Tools/Icon.swift "$res/PinTemplate.tiff"
xcrun clang++ -std=c++17 -fobjc-arc -O2 -Wall -Wextra -mmacosx-version-min=13.0 \
    -framework Carbon -framework Cocoa -framework InputMethodKit -framework QuartzCore \
    Mac/Main.mm Core/Engine.cpp Core/Personal.cpp -o "$bin"
codesign --force --sign - --timestamp=none --entitlements Mac/Sandbox.entitlements "$app"
codesign --verify --strict --verbose=2 "$app"
rm -f build/signed.plist
codesign -d --entitlements build/signed.plist --xml "$app"
plutil -lint build/signed.plist
python3 Tests/privacy.py build/signed.plist
"$bin" --self-test
echo "Bundled dictionary and controller check passed"
