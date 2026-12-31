#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
bash tools/sdk.sh
manager=8bb8696bb7091321833f838ab0c44be06bc669d2
if [ ! -d deps/manager ]; then
  git init -q deps/manager
  git -C deps/manager remote add origin https://github.com/NBTFoundry/manager.git
  git -C deps/manager fetch --depth=1 origin "$manager"
  git -C deps/manager checkout --detach FETCH_HEAD
fi
test "$(git -C deps/manager rev-parse HEAD)" = "$manager" || { echo "Expected Manager $manager"; exit 1; }
git -C deps/manager -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth 1 third_party/zstd
git -C deps/sdk -c url.https://github.com/.insteadOf=git@github.com: submodule update --init --depth 1 -j4 third_party/OpenGL-Registry third_party/EGL-Registry
python3 deps/sdk/tools/get_toolchain.py 1.6.0 deps/sdk/module/toolchain.sha256 "$HOME/.cache/wayline"
make -s -C deps/manager -j4 "$PWD/deps/manager/build/nbt-verify"
make -j4 module
