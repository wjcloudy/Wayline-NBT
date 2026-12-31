"""Build the small closed vocabulary used for native directions.

The processed bank under assets is the input to the regular build. To edit
the bank, pass the private directory of original recordings (A to D) and
ffmpeg. The pack contains mono 16000 Hz mu-law plus offsets. The host audio
callback consumes a separate, short PCM buffer for just one direction.
"""
import argparse
from array import array
from pathlib import Path
import math
import struct
import subprocess
import sys
import zlib

HZ = 16000
# Each range is an individual prompt, in seconds. We retain the natural
# edges of syllables from the surrounding silence. D corrects 'fifth'.
SOURCES = [
    [(0.4,1.4), (2.2,3.2), (4.1,5.1), (6,7), (8,9.4), (10.3,11.7), (12.6,14.6), (15.5,16.8), (17.7,19.1), (20,21.9), (22.8,24.3), (25.2,26.7)],
    [(0.4,1.7), (2.7,4.1), (5,6.5), (7.4,8.8), (9.8,11.2), (12.2,13.6), (14.6,16.1), (17.1,18.7), (19.7,21.2), (22.2,23.6), (24.6,26.5)],
    [(0.4,1.7), (2.6,3.9), (4.8,6.4), (7.3,8.9), (9.9,11.4), (12.3,13.8), (14.8,16.1), (17.1,18.6), (19.6,21.4), (22.3,23.8), (24.8,26.3)],
    [(0.4,2.1)],
]


def encode(v):
    sign = 128 if v < 0 else 0
    a = min(abs(v), 32635) + 132
    exponent = a.bit_length() - 8
    return 255 ^ (sign | (exponent << 4) | ((a >> (exponent + 3)) & 15))


def load(name, ffmpeg):
    b = subprocess.check_output([ffmpeg, '-v', 'error', '-i', str(name), '-ar', str(HZ),
                                 '-af', 'highpass=f=68', '-ac', '1', '-f', 's16le', '-'])
    samples = array('h', b)
    if sys.byteorder != 'little':
        samples.byteswap()
    return samples


def cut(samples, start, stop):
    x = samples[int((start - .29) * HZ):int((stop + .32) * HZ)]
    lo = next(i for i, v in enumerate(x) if abs(v) > 90)
    hi = len(x) - next(i for i, v in enumerate(reversed(x)) if abs(v) > 90)
    # Retain short unvoiced consonants and natural tails.
    x = x[max(0, lo - int(.047 * HZ)):hi + int(.075 * HZ)]
    peak = max(map(abs, x))
    rms = math.sqrt(sum(float(v) * v for v in x) / len(x))
    gain = min(27900 / peak, 4300 / rms)
    assert .35 * HZ < len(x) < HZ * 3
    return bytes(encode(round(gain * v * min(1., i / 130., (len(x) - i - 1) / 190.)))
                 for i, v in enumerate(x))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("originals", type=Path)
    ap.add_argument("--ffmpeg", default="ffmpeg")
    ap.add_argument("--output", type=Path, default=Path("assets/english.wlvoice"))
    args = ap.parse_args()
    clips = []
    for ch, ranges in zip("abcd", SOURCES):
        wav, = (args.originals / ("nav58" + ch)).glob("*.wav")
        samples = load(wav, args.ffmpeg)
        clips.extend(cut(samples, *r) for r in ranges)
    clips[17] = clips.pop()
    assert len(clips) == 34
    offsets = [0]
    for clip in clips:
        offsets.append(offsets[-1] + len(clip))
    body = struct.pack("<35I", *offsets) + b"".join(clips)
    data = struct.pack("<8s3I", b"WLPROM01", HZ, len(clips), zlib.crc32(body)) + body
    assert len(data) <= 1024 * 1024
    args.output.write_bytes(data)
    print(f"{len(clips)} directions and distance fragments, {len(data)} bytes")


if __name__ == '__main__':
    main()
