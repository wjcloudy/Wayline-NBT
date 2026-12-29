#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
third="${1:-build/receiver}"
here="$third/milestone-7/src"
[[ -s "$here/cluster/nav_msg.hpp" && -s "$here/aa_proto.hpp" ]] || {
    echo 'Pass the pinned NBT-AAD source folder as the first argument, see docs/Hybrid.md.' >&2; exit 2;
}
mkdir -p build/receiver
make -s build/atlas.h build/resources/wayline.bin
g++ -std=c++11 -O2 -Wall -Wextra -Werror -I"$here" -Ireceiver -Isrc -Ibuild tests/receiver_panel.cpp -o build/receiver/panel
build/receiver/panel
python3 - <<'PY'
from pathlib import Path
from PIL import Image
for name in ('driving','waiting','lost','reserve','charging','bench'):
    target=Path('build/receiver',name)
    data=target.with_suffix('.rgb').read_bytes()
    assert len(data)==432*540*3
    frame=Image.frombytes('RGB',(432,540),data)
    assert len(frame.getcolors(432*540))>500
    frame.save(target.with_suffix('.png'))
print('PASS rendered six genuine 432 x 540 receiver bench frames')
PY
