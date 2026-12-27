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
fi
