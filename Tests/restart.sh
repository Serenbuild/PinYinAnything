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
  bash Tools/install.sh
fi
