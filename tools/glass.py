"""Pack native text once so the ARM and desktop builds consume identical glyphs.

Run this module only to refresh the bitmap source. Lato is distributed under
the SIL Open Font License in assets/Lato.txt. The output contains alpha masks
at the sizes used by Wayline and their metrics. No TTF is installed on iDrive.
"""
from argparse import ArgumentParser
from pathlib import Path
from struct import Struct

FACES = (
    (16, 'Regular'), (20, 'Regular'), (23, 'Regular'), (24, 'Semibold'),
    (26, 'Regular'), (28, 'Bold'), (30, 'Semibold'), (34, 'Semibold'),
    (40, 'Regular'), (79, 'Medium'), (100, 'Medium'), (132, 'Medium'),
    (18, 'Semibold'), (43, 'Semibold'), (53, 'Semibold'), (62, 'Medium'),
)
# The native renderer uses the ASCII tilde slot for copyright and one slot for degrees.
CHARS = ''.join(chr(c) for c in range(32, 126)) + '©°'
MAGIC = b'WLGlyph1'
METRICS = Struct('<hhHHH')  # left, baseline offset, width, height, advance


def used(size, ch):
    return size < 79 or ch in '0123456789.-:'


def rasterise(folder):
    from PIL import Image, ImageDraw, ImageFont
    data = bytearray(MAGIC)
    for size, weight in FACES:
        font = ImageFont.truetype(str(folder / f'Lato-{weight}.ttf'), size)
        for ch in CHARS:
            if not used(size, ch):
                continue
            x, y, right, bottom = font.getbbox(ch, anchor='ls')
            glyph = Image.new('L', (right-x, bottom-y))
            ImageDraw.Draw(glyph).text((-x, -y), ch, font=font, fill=255, anchor='ls')
            advance = round(font.getlength(ch)) - (3 if size >= 79 else 0)
            data.extend(METRICS.pack(x, y, *glyph.size, advance))
            data.extend(glyph.tobytes())
    return bytes(data)


def faces(data):
    if not data.startswith(MAGIC):
        raise ValueError('Unknown native font format')
    at = len(MAGIC)
    for size, _ in FACES:
        row = []
        for ch in CHARS:
            if not used(size, ch):
                row.append(None)
                continue
            if at + METRICS.size > len(data):
                raise ValueError('Missing glyph metrics')
            metrics = METRICS.unpack_from(data, at)
            x, y, width, height, advance = metrics
            at += METRICS.size
            end = at + width * height
            if (not width or not advance or (not height and ch != ' ')
                    or max(abs(x), abs(y), width, height, advance) > 2*size or end > len(data)):
                raise ValueError('Invalid native glyph')
            row.append((metrics, data[at:end]))
            at = end
        yield row
    if at != len(data):
        raise ValueError('Extra native font data')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    parser.add_argument('--fonts', type=Path, default=Path('/usr/share/fonts/truetype/lato'))
    args = parser.parse_args()
    result = rasterise(args.fonts)
    list(faces(result))
    args.output.write_bytes(result)
