#!/bin/bash
# Link the same engine and Swift disk adapter into the app and restart fixture.
set -euo pipefail
out="$1"
shift
objects=$(mktemp -d)
trap 'rm -rf "$objects"' EXIT
for part in Engine Pack Cells Modes Personal Bridge; do
  xcrun clang++ -std=c++17 -O2 -Wall -Wextra -mmacosx-version-min=13.0 \
    -c "Core/$part.cpp" -o "$objects/$part.o"
done
xcrun clang -fobjc-arc -O2 -Wall -Wextra -mmacosx-version-min=13.0 \
    -c Mac/HostGuard.m -o "$objects/Guard.o"
xcrun swiftc -swift-version 5 -parse-as-library -whole-module-optimization -Osize \
    -target "$(uname -m)-apple-macosx13.0" -import-objc-header Mac/Bridge.h \
    -framework Cocoa -framework Carbon -framework InputMethodKit -framework QuartzCore \
    -lc++ "$objects"/*.o Mac/Engine.swift Mac/Store.swift "$@" -o "$out"
