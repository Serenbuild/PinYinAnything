#!/bin/bash
# Only for synthetic tests on a Linux runner, never for user typing.
set -euo pipefail
cd "$(dirname "$0")/.."
trace=$(mktemp)
trap 'rm -f "$trace"' EXIT
strace -qq -f -e trace=%network,%file,write,writev,pwrite64 -o "$trace" ./build/tests
python3 - "$trace" <<'PY'
import pathlib, re, sys
lines=pathlib.Path(sys.argv[1]).read_text().splitlines()
if not any('hanzi.tsv' in l and 'O_RDONLY' in l for l in lines):
    sys.exit('Expected dictionary read was not observed')
for line in lines:
    if re.search(r'(O_WRONLY|O_RDWR|O_CREAT|O_TRUNC|O_APPEND)|'
                 r'\b(socket\w*|connect|bind|listen|accept\w*|send\w*|recv\w*|'
                 r'unlink\w*|rename\w*|creat|truncate|mkdir\w*|link\w*|symlink\w*)\(',line):
        sys.exit('Unexpected network or filesystem operation')
    if re.search(r'\b(p?writev?)\((?![12],)',line):
        sys.exit('Unexpected write outside standard output')
print('Core fixtures: no traced socket activity or writable file opens')
PY
