#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
export LIBGL_ALWAYS_SOFTWARE=1
exec xvfb-run -a -s '-screen 0 1440x600x24' python3 -u tools/dhu/nbt.py
