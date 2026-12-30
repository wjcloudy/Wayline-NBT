"""Collect the two sets of Blender camera views into the app source assets."""
import json
from pathlib import Path
import shutil
import sys
from zipfile import ZipFile, ZipInfo

root = Path(__file__).resolve().parents[2]
layers = ['chase', 'plan'] + [f'lane-{n}-{i}' for n in range(2, 9) for i in range(n)]


def collect(source, model):
    folder = source / model
    metadata = json.loads((folder / 'index.json').read_bytes())
    target = root / 'assets' / f'{model}-markers.zip'
    temp = target.with_suffix('.tmp')
    with ZipFile(temp, 'w') as bundle:
        # Stable entry times, original PNG bytes and only known camera names.
        cameras = {key: metadata[key] for key in layers}
        bundle.writestr(ZipInfo('index.json'), json.dumps(cameras, indent=1))
        for key in layers:
            bundle.writestr(ZipInfo(key+'.png'), (folder / (key+'.png')).read_bytes())
    temp.replace(target)
    print(model, len(layers), 'camera views,', target.stat().st_size, 'bytes')


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    for name in ('i3', 'i3s'):
        collect(folder, name)
    res = root / 'android-auto/app/src/main/res/drawable-nodpi'
    shutil.copyfile(folder / 'i3/android.png', res / 'i3_rear.png')
    shutil.copyfile(folder / 'i3/plan.png', res / 'i3_plan.png')
