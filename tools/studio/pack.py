"""Package real Blender views for the Evo. Run after render.py, never on the HU.

A small seek table and one compressed strip palette per 32 rows. Each scanline
contains a clipped span, an index per pixel and literal RGBA values only for
translucent edges or large quantisation errors. An arbitrary angle takes one
contiguous read, with no dependency on any other view, codec or keyframe.
"""
from pathlib import Path
import argparse
import json
import struct
import zlib
import numpy as np
from PIL import Image

W, H, STEP, BAND = 784, 358, 3, 32
VIEWS = 360 // STEP
LAYERS = ('body', 'pack')
HEADER = struct.Struct('<4sHHHHI')
RECORD = struct.Struct('<III')
MAX_FRAME = 512 * 1024


def frame(path):
    with Image.open(path) as original:
        if original.mode != 'RGBA' or original.size != (2 * W, 2 * H):
            raise ValueError(f'Need a 2x RGBA studio render for {path}')
        box = original.getchannel('A').getbbox()
        if box is None or min(box[0], box[1], 2*W - box[2], 2*H - box[3]) < 6:
            raise ValueError(f'Clipped silhouette for {path}')
        pixels = np.asarray(original.resize((W, H), Image.Resampling.LANCZOS))
    metadata = json.loads(path.with_suffix('.json').read_text())
    anchors = np.asarray(metadata['wheels'] + metadata['ground'] + metadata['cells'])
    if anchors.shape != (45, 2) or not ((anchors >= 0) & (anchors < [W, H])).all():
        raise ValueError(f'Invalid projection in {path}')
    data = bytearray(np.rint(anchors * 16).astype('<u2').tobytes())
    for first in range(0, H, BAND):
        strip = pixels[first:first+BAND]
        rgb = strip[:, :, :3].copy()
        alpha = strip[:, :, 3]
        rgb[alpha != 255] = 0
        pal = Image.fromarray(rgb).quantize(colors=254, method=Image.Quantize.MEDIANCUT,
                                           dither=Image.Dither.NONE)
        palette = bytes(pal.getpalette()).ljust(254 * 3, b'\0')[:254 * 3]
        data += palette
        code = np.asarray(pal) + 1
        error = np.abs(np.asarray(pal.convert('RGB')).astype(np.int16) - rgb)
        code[(alpha != 255) | (error.max(axis=2) > 9)] = 255
        code[alpha == 0] = 0
        for row, tokens in zip(strip, code):
            active = tokens.nonzero()[0]
            if not active.size:
                data += bytes(6)
                continue
            left, right = int(active[0]), int(active[-1]) + 1
            other = row[tokens == 255]
            data += struct.pack('<HHH', left, right-left, len(other))
            data += tokens[left:right].tobytes()
            data += other.tobytes()
    if len(data) > MAX_FRAME:
        raise ValueError(f'Excessive payload in {path} ({len(data)} bytes)')
    return data


def package(directory, output, cabin=False):
    # Write to a temporary sibling so an interrupted build cannot replace
    # the last complete, reviewed set of views.
    tmp = output.with_suffix('.tmp')
    layers = ('cool', 'warm') if cabin else LAYERS
    views = 25 if cabin else VIEWS
    count = views * len(layers)
    records = bytearray()
    peak = 0
    with tmp.open('wb') as dest:
        dest.seek(HEADER.size + RECORD.size * count)
        for kind in layers:
            start = dest.tell()
            for i in range(views):
                filename = directory / f'{kind}-{i if cabin else i*STEP:03d}.png'
                payload = frame(filename)
                peak = max(peak, len(payload))
                records += RECORD.pack(dest.tell(), len(payload), zlib.crc32(payload))
                dest.write(payload)
            print(kind, dest.tell()-start, 'bytes for', views, 'views', flush=True)
        end = dest.tell()
        dest.seek(0)
        dest.write(HEADER.pack(b'WLC3' if cabin else b'WL3D', 1, W, H, count, zlib.crc32(records)))
        dest.write(records)
    tmp.replace(output)
    print(f'{output}  {end} bytes total, {peak} largest frame')


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('directory', type=Path, nargs='?', default=Path('build/cockpit/turntable'))
    ap.add_argument('-o', '--output', type=Path, default=Path('assets/i3.wl3'))
    ap.add_argument('--cabin', action='store_true', help='Pack the climate cutaway and its driver lighting')
    options = ap.parse_args()
    package(options.directory, options.output, options.cabin)
