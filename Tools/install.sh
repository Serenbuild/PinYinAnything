#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
dest="$HOME/Library/Input Methods/PinYinAnything.app"
if [[ -e "$dest" || -L "$dest" ]]; then
  echo "Existing install found. Open the preview installer for a guided upgrade."
  exit 1
fi
bash Tools/installer.sh
"build/PinYinAnything 安装器.app/Contents/MacOS/Setup" --install
echo "Installed for this user. Add PinYinAnything in Keyboard settings."
