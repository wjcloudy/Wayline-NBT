#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ -z "${DISPLAY:-}" ]; then
  echo "Wayline needs WSLg or a Linux X11 desktop." >&2
  exit 1
fi
export LIBGL_ALWAYS_SOFTWARE=1
exec ./build/wayline
