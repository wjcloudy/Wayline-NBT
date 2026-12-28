#!/usr/bin/env bash
# Test the packaged application's grant set against a real Manager checkout.
set -euo pipefail
cd "$(dirname "$0")/.."
mgr=${1:-deps/manager}
kit=${2:-release}
lib="$mgr/build/libnbt-verify.a"
if [[ ! -s $lib ]]; then lib="$mgr/build/libnbt.a"; fi
mkdir -p build
g++ -std=c++11 -I"$mgr/include" tests/manager.cpp "$lib" -pthread -lm -o build/manager-check
for edition in core full; do
  suffix=""
  if [[ $edition == core ]]; then suffix="-core"; fi
  version=$(awk '/^VER := / {print $3}' Makefile)
  "$mgr/build/nbt-verify" "$kit/wayline-$version$suffix.nbt" "$kit/wayline-public.pem" wayline nbt_6.5_armv7 |
    build/manager-check "$edition"
done
