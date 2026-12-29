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
# The app maps one prebuilt dictionary instead of parsing the text files.
xcrun clang++ -std=c++17 -O2 -Wall -Wextra Tools/pack.cpp Core/Pack.cpp -o build/pack
build/pack Data "$res/lexicon.pack"
cp Data/AOSP-NOTICE.txt Data/JIEBA-LICENSE.txt Data/CHAIZI-NOTICE.txt Data/extras.tsv Data/symbols.tsv Data/context.tsv Data/common.tsv Data/UNICODE-LICENSE.txt LICENSE "$res/"
plutil -lint "$app/Contents/Info.plist"
for locale in en zh-Hans; do
  mkdir -p "$res/$locale.lproj"
  plutil -lint "Mac/$locale.lproj/InfoPlist.strings"
  cp "Mac/$locale.lproj/InfoPlist.strings" "$res/$locale.lproj/"
done
art=$(mktemp -d)
trap 'rm -rf "$art"' EXIT
xcrun swift Tools/Icon.swift "$art"
iconutil -c icns "$art/PinYinAnything.iconset" -o "$res/PinYinAnything.icns"
cp "$art/PinTemplate.tiff" "$res/"
iconutil -c iconset "$res/PinYinAnything.icns" -o "$art/Check.iconset"
xcrun swift Tests/Icons.swift "$app" "$art/Check.iconset"
bash Tools/compile.sh "$bin" Mac/Application.swift Mac/Runtime.swift Mac/InputController.swift Mac/Panel.swift Mac/DictionaryPanel.swift
codesign --force --sign - --timestamp=none --entitlements Mac/Sandbox.entitlements "$app"
codesign --verify --strict --verbose=2 "$app"
rm -f build/signed.plist
codesign -d --entitlements build/signed.plist --xml "$app"
plutil -lint build/signed.plist
python3 Tests/privacy.py build/signed.plist
"$bin" --self-test
echo "Bundled dictionary and controller check passed"
