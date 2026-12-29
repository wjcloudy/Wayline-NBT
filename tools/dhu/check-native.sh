#!/usr/bin/env bash
# Validate the NBT artwork in a separate build while the USB worker stays up.
set -euo pipefail
cd "$(dirname "$0")/../.."
root="$PWD"
dest=build/dhu/native
mkdir -p "$dest"/{assets,tools,tests}
cp -u Makefile "$dest/"
cp -r src "$dest/"
cp -r assets/replay "$dest/assets/"
cp -u assets/{base.png,example.js,road.png,i3-side.png,i3-front.png,i3-nav.png,i3-top.png,symbols.png} "$dest/assets/"
cp -u tools/{assets.py,glass.py} "$dest/tools/"
cp tests/window.py "$dest/tests/"
cd "$dest"
make -s SDK="$root/deps/sdk" all
grep 'Sprite rearCar=' build/atlas.h
export LIBGL_ALWAYS_SOFTWARE=1
xvfb-run -a -s '-screen 0 1440x600x24' python3 -u tests/window.py
