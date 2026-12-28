#!/bin/bash
set -eu
cd "$(dirname "$0")"
if [ -z "${DISPLAY:-}" ]; then
  echo "Wayline needs WSLg or a Linux X11 desktop." >&2
  exit 1
fi
export WAYLINE_DESKTOP_PREFS="${WAYLINE_DESKTOP_PREFS:-${XDG_CONFIG_HOME:-$HOME/.config}/wayline-nbt}"
mkdir -p -- "$WAYLINE_DESKTOP_PREFS"
exec ./build/wayline --replay "$@"
