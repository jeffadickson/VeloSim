#!/usr/bin/env bash
# Create a private documentation environment, never alter a shared interpreter.
set -euo pipefail
envdir=${1:?new private venv path required}
raw=${2:?existing private artifact root required}
here=$(cd "$(dirname "$0")" && pwd)
test -d "$(dirname "$envdir")" && test ! -e "$envdir" && test -d "$raw"
python3 -m venv "$envdir"
"$envdir/bin/pip" install -r "$here/docs-requirements.txt" > "$raw/docs-install.log" 2>&1
"$envdir/bin/pip" freeze > "$raw/docs-packages.txt"
