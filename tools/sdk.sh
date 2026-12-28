#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
sdk=cc79fbdf0afd2ec16b7bcc3ea38d1556feef0e24
if ! [ -d deps/sdk ]; then
  git init -q deps/sdk
  git -C deps/sdk remote add origin https://github.com/NBTFoundry/sdk.git
  git -C deps/sdk fetch --depth=1 origin "$sdk"
  git -C deps/sdk checkout --detach FETCH_HEAD
fi
test "$(git -C deps/sdk rev-parse HEAD)" = "$sdk" || { echo "Expected SDK $sdk"; exit 1; }
make -j4
