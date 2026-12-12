#!/usr/bin/env bash
# Bounded Native AOT compatibility attempt in a private source/build snapshot.
# TreatWarningsAsErrors is retained; do not suppress trimming/AOT diagnostics.
set -euo pipefail
out=${1:?new Linux-native helper build root required}
here=$(cd "$(dirname "$0")/tool" && pwd)
test -d "$(dirname "$out")" && test ! -e "$out"
mkdir "$out" "$out/src"
cp "$here"/*.cs "$here/Qualification.csproj" "$here/packages.lock.json" "$out/src/"
dotnet --info > "$out/dotnet-info.txt"
dotnet publish "$out/src/Qualification.csproj" -r linux-x64 -p:PublishAot=true \
  --artifacts-path "$out/artifacts" --output "$out/publish" > "$out/publish.log" 2>&1
