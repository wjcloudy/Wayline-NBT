#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
sdk=eacb0088501d7a9792f8f5a72b4c65ac287cda1c
if ! [ -d deps/sdk ]; then
  git init -q deps/sdk
  git -C deps/sdk remote add origin https://github.com/NBTFoundry/sdk.git
  git -C deps/sdk fetch --depth=1 origin "$sdk"
  git -C deps/sdk checkout --detach FETCH_HEAD
fi
test "$(git -C deps/sdk rev-parse HEAD)" = "$sdk" || { echo "Expected SDK $sdk"; exit 1; }
make -j4
