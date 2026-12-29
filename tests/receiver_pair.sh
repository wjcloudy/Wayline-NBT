#!/usr/bin/env bash
# Before running, launch the Linux i3 replay and compile the three Java classes.
set -euo pipefail
cd "$(dirname "$0")/.."
export WAYLINE_MANAGER="${WAYLINE_MANAGER:-$PWD/build/manager-matrix/v0.57.4/manager}"
export NBT_BUILD_DIR="${NBT_BUILD_DIR:-$WAYLINE_MANAGER/build}"
java=java
if ! command -v "$java" >/dev/null; then java="$(cat build/geodata/path.txt)/jre/usr/lib/jvm/java-21-openjdk-amd64/bin/java"; fi
test -x "$NBT_BUILD_DIR/managerd-test"
test -s build/dhu/live/page.txt
python3 tests/auto_worker.py "$java" --beside
