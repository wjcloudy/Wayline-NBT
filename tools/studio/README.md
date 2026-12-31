# Wayline vehicle studio

Run the commands from the Wayline repository root. Normal app builds use the prepared `assets/i3.wl3` and `assets/i3s.wl3` files. Blender is only needed for changing the model, relighting it or rendering a new camera angle.

## Inputs

* The studio was built with Blender 5.3.1 and Cycles. An OptiX device is used if available. Other machines can use CPU rendering.
* Extract the owner's `bmw-i3.zip` and the FBX archive within it. Put `bmw_i3.fbx` and the original texture files together in `build/cockpit/input/model`. An alternative location can be passed with `--fbx`. The source mesh and its textures are private local inputs. Check the model notice before distributing any renders.
* Keep the original 1752 × 897 `assets/i3-front.png`. It supplies the comparison reference and the surface artwork on the lower running lights and their trim. The bonnet, metallic paint, upper lights, black seals, wheel faces and panel edges are built and lit independently in 3D.
* The packer runs in ordinary Python 3 with NumPy and Pillow. The optional comparison script uses Node, Playwright and Edge. The movie encoder runs inside Blender.

## Review the front

```sh
blender -b --factory-startup --disable-autoexec --python-exit-code 9 --python tools/studio/render.py -- --mode body --az 54 --samples 40 --scale 600 --save --out build/cockpit/front
node tools/studio/comparison.cjs build/cockpit/front/body-054.png output/wayline-studio
```

Open `output/wayline-studio/i3-comparison.html` or the comparison PNGs. The two headlight pairs are uniform crops of the same full-car images. The script adds a background and a ground shadow to the full views. It does not change the model lighting. `body-054.png` in the render directory is the transparent 4704 × 2148 image. The saved `body.blend` has packed textures and a looped camera. Use frame 1 and rendered shading to inspect the 54° result.

Angle zero is the left profile. The front is 90°, the other side 180° and the rear 270°. The camera orbits at 11.8 m by default. The wheelbase remains 2.57 m. Change camera distance or height with `--distance` or `--height`. The camera fits the complete silhouette with a single scale factor. Moving a panel to match an illustration's screen coordinates would also change the side and rear views.

## Rebuild the in-car views

The commands below are for a shell with Blender on the path. Both layers of a given variant must have the same sport setting. Use separate fresh working directories for any change to the camera or geometry.

```sh
set -eu
render_layer() {
    blender -b --factory-startup --disable-autoexec --python-exit-code 9 \
        --python tools/studio/render.py -- --mode "$1" --az all --samples 14 \
        --scale 200 --save --out "$2" "${@:3}"
}
for layer in body pack
do
    render_layer "$layer" build/cockpit/studioI3
    render_layer "$layer" build/cockpit/studioI3s --sport
done
python3 tools/studio/pack.py build/cockpit/studioI3 -o assets/i3.wl3
python3 tools/studio/pack.py build/cockpit/studioI3s -o assets/i3s.wl3
make -s -j2 all build/i3-test
./build/i3-test
```

Use Bash for the shell function. All 120 angles in each layer are 1568 × 716 RGBA frames paired with 45 projected points in JSON. The packer checks the bounds, resamples at 784 × 358 and writes a temporary file before replacing the chosen output. Keep the projections with their exact source images. Swapping projections between angles will put the wheel selection and shadows in the wrong places.

WL3D and WLC3 version 2 use the same frame layout. A checked seek table leads to projections, strip palettes, clipped row spans and two stream lengths. A modulo-256 index delta stream uses 128 followed by zero for a literal 128, or 128 followed by N for N+2 zeroes. Indices carry across rows. Index 255 consumes one RGB residual (R−G, G, B−G modulo 256) and one inverted opacity. Opacity uses the same zero-run coding. The decoder checks bounds, per-frame CRC and exact stream consumption. The format preserves the original quantised pixels. Rebuild all four studio files when changing the format and ship them with the matching binary.

The host test draws both variants through the native decoder and checks truncated files, corrupted frames, invalid spans, clipping and memory bounds. Run `make -s test-ui` in the Linux simulator environment for the controller tests. They check both lamps at 54°, the direct and rotary profile views, the battery and wheels, and saving or cancelling the i3s selection on a compact display. Actual head-unit performance must be measured in the parked car.

## Render navigation markers

Both saved body scenes must match the packed models. The program opens them with embedded scripts disabled. It renders a chase view, an orthographic plan and 35 lane cameras at four times the native dimensions. The standard i3 also supplies the Android chase camera. The front and rear axle projections are checked before each marker is accepted. Blender is unnecessary on the head unit.

```sh
blender -b --factory-startup --disable-autoexec --python-exit-code 9 --python tools/studio/check.py -- build/cockpit/studioI3/body.blend build/cockpit/studioI3s/body.blend
blender -b --factory-startup --disable-autoexec --python-exit-code 9 --python tools/studio/markers.py -- build/cockpit/studioI3/body.blend build/cockpit/navigation/i3
blender -b --factory-startup --disable-autoexec --python-exit-code 9 --python tools/studio/markers.py -- build/cockpit/studioI3s/body.blend build/cockpit/navigation/i3s
python3 tools/studio/pack_markers.py build/cockpit/navigation
make -s -j2 all
make -s test-ui
```

The native asset builder checks image bounds, transparent margins and axle alignment when it reads both ZIPs. It stores the final pixels at the size used by the renderer. The Android app reads its two separate resources in `drawable-nodpi`. See [Navigation marker](../../docs/NavigationMarker.md) for the controller flow and the meaning of the highlighted lanes.

For a local comparison, run `node tools/studio/navigation.cjs output/wayline-studio CURRENT PREVIOUS` with Node, Playwright and Edge. CURRENT holds the six full and split views and the additional junction captures from the replay tests. PREVIOUS holds the earlier `lanes.png`, `lanes-i3.png` and `compact-lanes-i3.png`. The page displays the original frames, plus enlarged details for comparison.

## Overhead climate view

The cabin file contains exactly two 784 × 358 frames per variant. Camera 012 is directly above the car. The first layer shows the unlit UK cabin. The second adds illumination at the driver’s seat. The output keeps its projected door, bonnet, boot and heat positions. The renderer draws the three heat levels, animated glow and open-door indicators from those positions.

```sh
blender -b build/cockpit/studioI3/body.blend --disable-autoexec --python tools/studio/cabin.py -- --out build/cockpit/climate
python3 tools/studio/pack.py build/cockpit/climate --cabin -o assets/cabin.wl3
blender -b build/cockpit/studioI3s/body.blend --disable-autoexec --python tools/studio/cabin.py -- --out build/cockpit/climateSport
python3 tools/studio/pack.py build/cockpit/climateSport --cabin -o assets/cabins.wl3
```

## Review the rotation

```sh
blender -b --factory-startup --disable-autoexec --python-exit-code 9 --python tools/studio/orbit.py -- build/cockpit/studioI3 output/wayline-studio/i3-orbit.mp4
```

The silent 24 fps clip uses each original three-degree camera position once, starting at 54°. The studio floor uses the projected tyre contact positions. This clip shows the source frames before colour quantisation. The native app handles the knob timing separately.
