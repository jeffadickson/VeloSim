#!/usr/bin/env bash
# Fixed generated-model instrumentation; invocation and this wrapper are hashed.
set -euo pipefail
exec /usr/bin/clang++-19 -fsanitize=address,undefined -fno-omit-frame-pointer "$@"
