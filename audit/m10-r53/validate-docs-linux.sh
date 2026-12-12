#!/usr/bin/env bash
# Use a private CWD so documentation caches never enter the source checkout.
set -euo pipefail
envdir=${1:?private documentation venv required}
out=${2:?new documentation output root required}
here=$(cd "$(dirname "$0")" && pwd)
test -x "$envdir/bin/strictdoc" && test -x "$envdir/bin/sphinx-build"
test -d "$(dirname "$out")" && test ! -e "$out"
mkdir "$out"
cd "$out"
"$envdir/bin/strictdoc" --version > strictdoc-version.txt
"$envdir/bin/strictdoc" export "$here/requirements.sdoc" --output-dir "$out/strictdoc" > strictdoc.log 2>&1
"$envdir/bin/sphinx-build" -W --keep-going -b html "$here" "$out/sphinx" > sphinx.log 2>&1
