"""Assemble the actual Cycles angles as a silent review movie in Blender 5."""
import argparse
import json
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

import bpy
import numpy as np

parser = argparse.ArgumentParser()
parser.add_argument("frames", type=Path)
parser.add_argument("movie", type=Path)
parser.add_argument("--count", type=int, default=120, choices=range(1, 121), metavar="1..120")
parser.add_argument("--layer", default="body", choices=("body", "pack"))
args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])
args.movie = args.movie.resolve()
args.movie.parent.mkdir(exist_ok=True, parents=True)
paths = [args.frames.resolve() / f"{args.layer}-{(54 + i * 3) % 360:03}.png" for i in range(args.count)]
for p in paths:
    if not p.is_file() or not p.with_suffix(".json").is_file():
        raise ValueError(f"Missing studio view or projection coordinates for {p}")

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.resolution_x = 1568
scene.render.resolution_y = 716
scene.render.resolution_percentage = 100
scene.render.fps = 24
scene.view_settings.view_transform = "Standard"
scene.frame_start = 1
scene.frame_end = len(paths)
scene.render.use_sequencer = True
editor = scene.sequence_editor_create()
editor.use_prefetch = False

# The studio floor is a separate procedural plate. Every contact shadow
# sits on the ground points projected by that frame's original camera.
W, H = 784, 358
y, x = np.ogrid[H-1:-1:-1, :W]
x, y = x.astype("float32"), y.astype("float32")

def glow(cx, cy, w, h):
    return np.exp(-(((x - cx) / w) ** 2 + ((y - cy) / h) ** 2))

base = np.ones((H, W, 4), dtype=np.float32)
base[:, :, :3] = (.002, .005, .013)
for light, rgb in ((glow(383, 169, 356, 192), (.007, .028, .085)),
                   (glow(388, 278, 495, 71), (.014, .043, .083)),
                   (glow(401, 330, 299, 37), (.002, .013, .039))):
    base[:, :, :3] += light[:, :, None] * np.array(rgb, np.float32)
floor = bpy.data.images.new("Wayline floor", width=W, height=H, float_buffer=True)

def plate(camera, output):
    ground = np.array(json.loads(camera.read_text())["ground"], dtype=np.float32)
    # The same four edge distances as Frame::shadow. The wheel anchors
    # belong to this angle, including the elevated battery camera.
    pack = args.layer == "pack"
    end, inset, sx, sy = (.01, .055, 32, 28) if pack else (.15, .025, 52, 14)
    def point(u, v):
        return ((1-u)*((1-v)*ground[0] + v*ground[1]) +
                u*((1-v)*ground[2] + v*ground[3]))
    corners = [point(-end, inset), point(1+end, inset),
               point(1+end, 1-inset), point(-end, 1-inset)]
    cx, cy = point(.5, .5)
    mask = np.ones((H, W), dtype=np.float32)
    for a, b in zip(corners, corners[1:] + corners[:1]):
        nx, ny = b[1]-a[1], a[0]-b[0]
        sign = np.sign((cx-a[0])*nx + (cy-a[1])*ny)
        d = ((x-a[0])*nx + (y-a[1])*ny) * sign / np.hypot(nx*sx, ny*sy)
        t = np.clip(.5 + .5*d, 0, 1)
        mask *= t*t*(3-2*t)
    shade = 1 - .97*mask
    for px, py in ground:
        shade *= (1. - .88 * glow(px, py-2, 35, 10 if pack else 6))
        shade *= (1. - .98 * glow(px, py, 19, 6 if pack else 3))
    plane = base.copy()
    plane[:, :, :3] *= shade[:, :, None]
    floor.pixels.foreach_set(plane.ravel())
    floor.update()
    floor.save_render(str(output), scene=scene)

def sequence(name, frames, channel):
    strip = editor.strips.new_image(name, str(frames[0]), channel, 1, fit_method='FIT')
    for p in frames[1:]:
        strip.elements.append(p.name)
    strip.frame_final_duration = len(frames)
    strip.blend_type = "ALPHA_OVER" if channel == 2 else "REPLACE"

with TemporaryDirectory(dir=args.frames) as folder:
    plates = [Path(folder).resolve() / f"floor-{i:03}.png" for i in range(len(paths))]
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    for source, dest in zip(paths, plates):
        plate(source.with_suffix(".json"), dest)
    sequence("Ground", plates, 1)
    sequence("Car", paths, 2)
    scene.render.image_settings.media_type = "VIDEO"
    scene.render.image_settings.file_format = "FFMPEG"
    scene.render.ffmpeg.format = "MPEG4"
    scene.render.ffmpeg.codec = "H264"
    scene.render.ffmpeg.audio_codec = "NONE"
    scene.render.ffmpeg.constant_rate_factor = "PERC_LOSSLESS"
    scene.render.ffmpeg.ffmpeg_preset = "GOOD"
    scene.render.use_file_extension = False
    scene.render.filepath = str(args.movie)
    bpy.ops.render.render(animation=True)
    if not args.movie.is_file() or args.movie.stat().st_size < 1024:
        raise RuntimeError("No video produced")
