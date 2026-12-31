"""Collect the two sets of Blender camera views into the app source assets."""
import json
from pathlib import Path
import io
import struct
import zlib
import sys
from zipfile import ZipFile, ZipInfo

root = Path(__file__).resolve().parents[2]
layers = ['chase', 'plan'] + [f'lane-{n}-{i}' for n in range(2, 9) for i in range(n)]


def clean_png(raw):
    """Remove paths, render notes, build times and EXIF without re-encoding IDAT."""
    if not raw.startswith(b'\x89PNG\r\n\x1a\n'):
        raise ValueError('Expected a PNG')
    result = bytearray(raw[:8])
    offset = 8
    while offset + 12 <= len(raw):
        length, kind = struct.unpack_from('>I4s', raw, offset)
        end = offset + 8 + length
        if end + 4 > len(raw) or zlib.crc32(raw[offset+4:end]) != struct.unpack_from('>I', raw, end)[0]:
            raise ValueError('Corrupt PNG chunk')
        if kind not in (b'tEXt', b'iTXt', b'zTXt', b'eXIf', b'tIME'):
            result.extend(raw[offset:end+4])
        offset = end + 4
        if kind == b'IEND':
            if offset != len(raw):
                raise ValueError('Unexpected trailing data')
            return bytes(result)
    raise ValueError('Truncated PNG')


def clean_markers(raw):
    """Also support older camera archives made with Blender's default metadata."""
    result = io.BytesIO()
    with ZipFile(io.BytesIO(raw)) as source, ZipFile(result, 'w') as out:
        for name in source.namelist():
            if name != 'index.json' and not name.endswith('.png'):
                raise ValueError('Unknown marker asset')
            content = source.read(name)
            out.writestr(ZipInfo(name), clean_png(content) if name.endswith('.png') else content)
    return result.getvalue()


def collect(source, model):
    folder = source / model
    metadata = json.loads((folder / 'index.json').read_bytes())
    target = root / 'assets' / f'{model}-markers.zip'
    temp = target.with_suffix('.tmp')
    with ZipFile(temp, 'w') as bundle:
        # Stable entry times, original pixel data and only known camera names.
        cameras = {key: metadata[key] for key in layers}
        bundle.writestr(ZipInfo('index.json'), json.dumps(cameras, indent=1))
        for key in layers:
            bundle.writestr(ZipInfo(key+'.png'), clean_png((folder / (key+'.png')).read_bytes()))
    temp.replace(target)
    print(model, len(layers), 'camera views,', target.stat().st_size, 'bytes')


if __name__ == '__main__':
    folder = Path(sys.argv[1])
    for name in ('i3', 'i3s'):
        collect(folder, name)
    res = root / 'android-auto/app/src/main/res/drawable-nodpi'
    for view, marker in (('android', 'i3_rear'), ('plan', 'i3_plan')):
        (res / (marker + '.png')).write_bytes(clean_png((folder / 'i3' / (view + '.png')).read_bytes()))
