#!/bin/bash
# Drive the real controller against a synthetic text field in a temporary folder.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash Tools/compile.sh "$tmp/host" Mac/Runtime.swift Mac/InputController.swift Mac/Panel.swift \
  Mac/DictionaryPanel.swift Tests/HostTests.swift
cat > "$tmp/cell.cpp" <<'CPP'
#include <algorithm>
#include "Tests/Cell.hpp"
#include <fstream>
int main(int,char** v) { std::ofstream(v[1],std::ios::binary)<<cellFile("测试词库",{{"qiong'qi'lou","琼奇楼"}}); }
CPP
xcrun clang++ -std=c++17 -I. "$tmp/cell.cpp" -o "$tmp/cell"
"$tmp/cell" "$tmp/test.scel"
"$tmp/host" "$PWD/Data" "$tmp/fixture.v1" "$tmp/test.scel"
