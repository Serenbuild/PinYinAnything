#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$HOME/Library/Input Methods/PinYinAnything.app"
if [[ -e "$dest" || -L "$dest" ]]; then
  echo "Existing install found. Switch inputs and remove the old app manually before retrying."
  exit 1
fi
mkdir -p "$HOME/Library/Input Methods"
codesign --verify --strict build/PinYinAnything.app
ditto build/PinYinAnything.app "$dest"
codesign --verify --strict "$dest"
xcrun swift Tools/Register.swift
echo "Installed for this user. Log out and back in, then add PinYinAnything in Keyboard settings."
