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
cp -u assets/{base.png,example.js,road.png,i3-side.png,i3-front.png,i3-top.png,symbols.png,i3-markers.zip,i3s-markers.zip} "$dest/assets/"
cp -u assets/{instruments.wli,type.wli,*.wl3,english.wlvoice,*-NOTICE.txt,Tabler-LICENSE.txt,Lato.txt,MPL-2.0.txt} "$dest/assets/"
cp -u tools/{assets.py,glass.py} "$dest/tools/"
cp tests/window.py "$dest/tests/"
cd "$dest"
make -s SDK="$root/deps/sdk" all
grep 'RoadCar roadCars' build/atlas.h
export LIBGL_ALWAYS_SOFTWARE=1
xvfb-run -a -s '-screen 0 1440x600x24' python3 -u tests/window.py
