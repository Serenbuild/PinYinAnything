#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
bash Tools/compile.sh "$tmp/check" Mac/Panel.swift Tests/CandidateWindowTests.swift Tests/Restart.swift
ln -s "$root/Data" "$tmp/Data"
(
  cd "$tmp"
  ./check candidates
  test "$(stat -f %Lp candidates.v1)" = 600
  ./check candidate-reload
  ./check learn
  test "$(stat -f %Lp fixture.v1)" = 600
  test "$(stat -f %Lp AppLanguages.v1)" = 600
  ./check reload
  ./check cleared
  ./check manage
  test "$(stat -f %Lp Exchange)" = 700
  test "$(stat -f %Lp Exchange/*.pya)" = 600
  ./check verify
  ./check rollback
)
echo "Per-app language and six-process dictionary migration, backup and rollback checks passed"

# Only the disposable GitHub-hosted Mac gets an installation. Never touch a
# developer's input sources when running the restart tests on a personal Mac.
if [[ "${GITHUB_ACTIONS:-}" == true && "${RUNNER_ENVIRONMENT:-}" == github-hosted ]]; then
  installer="build/PinYinAnything 安装器.app/Contents/MacOS/Setup"
  "$installer" --install
  destination="$HOME/Library/Input Methods/PinYinAnything.app"
  codesign --verify --strict "$destination"
  cmp build/PinYinAnything.app/Contents/MacOS/PinYinAnything "$destination/Contents/MacOS/PinYinAnything"
  if "$installer" --install; then echo "Unexpected duplicate install"; exit 1; fi
  codesign --verify --strict "$destination"
  echo "Installer payload, registration and duplicate-install protection passed"

  # Only change the signature and version of the disposable copy just installed.
  # Run the same verified replacement as the UI, without adding a CLI overwrite.
  plist="$destination/Contents/Info.plist"
  plutil -replace CFBundleShortVersionString -string 0.9.1 "$plist"
  plutil -replace CFBundleVersion -string 10 "$plist"
  codesign --force --sign - --timestamp=none --entitlements Mac/Sandbox.entitlements "$destination"
  xcrun swiftc -swift-version 5 -parse-as-library -framework Carbon -framework CryptoKit \
    Installer/Installation.swift Tests/Upgrade.swift -o "$tmp/upgrade"
  "$tmp/upgrade" "$root/build/PinYinAnything 安装器.app"
  codesign --verify --strict "$destination"
  cmp build/PinYinAnything.app/Contents/Info.plist "$plist"

  # Simulate the path string that used to trigger a blocking modal dialog.
  relocated="$tmp/AppTranslocation/test/d/PinYinAnything.app"
  mkdir -p "$(dirname "$relocated")"
  ditto "$destination" "$relocated"
  python3 - "$destination" "$relocated" <<'PY'
from pathlib import Path
import subprocess, sys
for bundle in sys.argv[1:]:
    binary = Path(bundle, "Contents/MacOS/PinYinAnything")
    subprocess.run([str(binary), "--check-server"], check=True, timeout=15)
print("Verified IMKServer startup at installed and simulated relocated paths")
PY
fi
