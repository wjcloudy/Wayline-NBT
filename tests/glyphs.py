"""Make sure every native glyph mask and its C++ offset land within the shipped resource."""
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
import glass


def expect_bad(contents):
    try:
        list(glass.faces(contents))
    except ValueError:
        return
    raise AssertionError('Damaged text atlas accepted')


raw = Path('assets/type.wli').read_bytes()
expect_bad(b'')
expect_bad(raw[:-1])
expect_bad(raw + b'\0')
expect_bad(glass.MAGIC + bytes(glass.METRICS.size))
payload = Path('build/resources/wayline.bin').read_bytes()
header = Path('build/atlas.h').read_text().split('glyphs[][96]={', 1)[1].split('};', 1)[0]
glyphs = iter(re.findall(r'^\{([0-9,-]*)\},$', header, re.M))
assert len(glass.CHARS) == 96 and len(glass.FACES) == 16
end = None
count = 0
for row in glass.faces(raw):
    assert len(row) == 96
    for glyph in row:
        entry = next(glyphs)
        if glyph is None:
            assert not entry
            continue
        offset, x, y, w, h, advance = map(int, entry.split(','))
        metrics, mask = glyph
        assert (x, y, w, h, advance) == metrics
        assert end is None or end == offset
        end = offset + w*h
        assert payload[offset:end] == mask
        count += 1
assert next(glyphs, None) is None and end == len(payload)
print(f'PASS {count} native glyph masks, offsets and advances across {len(glass.FACES)} text sizes')
