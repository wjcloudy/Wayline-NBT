#!/usr/bin/env bash
# Run from Linux or WSL. No vehicle, publisher keys or full map download needed.
set -euo pipefail
cd "$(dirname "$0")/../.."
export LIBGL_ALWAYS_SOFTWARE=1 PYTHONDONTWRITEBYTECODE=1
export WAYLINE_PREVIEWS="$PWD/build/ui-tests"
mkdir -p "$WAYLINE_PREVIEWS" build/guide/native
bash tools/evo.sh
bash tools/ci/package-smoke.sh
make -s -j2 test-core
make -s build/playback
make -s test-ui
xvfb-run -a -s "-screen 0 1440x600x24" python3 -B -u tests/dhu_replay.py
WAYLINE_PREVIEWS="$PWD/build/guide/native" xvfb-run -a -s "-screen 0 1440x600x24" python3 -B -u tests/guide.py
