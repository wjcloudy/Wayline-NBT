"""Check a saved Wayline scene and the projection data used for its shadows.

Use Blender in background with --python-exit-code 9. Each argument following
-- is a body.blend or pack.blend and may have its PNG/JSON pairs alongside.
"""
from pathlib import Path
import json
import sys
import bpy
from bpy_extras.object_utils import world_to_camera_view
from mathutils import Vector


def require(valid, message):
    if not valid:
        raise ValueError(message)


def exterior(scene, track, widths):
    # These are parts of the local donor mesh, not generic material names.
    def part(name):
        return scene.objects['Studio / '+name]

    def hit(code):
        ob = part(code)
        inverse = ob.matrix_world.inverted()
        here = inverse @ Vector((2.5, 0, 1))
        ray = inverse.to_3x3() @ Vector((-1, 0, 0))
        ok, point, _, _ = ob.ray_cast(here, ray)
        require(ok, 'No surface at the rear badge on '+code)
        return (ob.matrix_world @ point).x

    height = (hit('102') - hit('76_new')) * 1000
    require(4 < height < 9, f'Rear badge stand-off {height:.2f} mm')
    require(part('113').active_material.name == 'Hatch / black plate', 'Check rear plate')
    sill = part('103').data
    trim = {sill.materials[p.material_index].name for p in sill.polygons if p.center.z < .50}
    require(trim == {'Body / black sill'}, f'Wrong sill finish {trim}')
    for code in ('73','74'):
        mesh = part(code).data
        require(any(mesh.materials[p.material_index].name == 'Hatch / smoked inner light'
                    for p in mesh.polygons), 'Lamp housing still illuminated on '+code)
    require(sum(o.name.startswith('Hatch / fluted upper lens') for o in scene.objects) == 2,
            'Missing lens in the tailgate')
    wheels = set()
    for ob in scene.objects:
        if not ob.name.startswith('Studio / GEO_TYRE_'):
            continue
        points = [ob.matrix_world @ v.co for v in ob.data.vertices]
        axle = int(points[0].x > 0)
        side = 1 if points[0].y > 0 else -1
        lateral = [side * v.y for v in points]
        lo, hi = min(lateral), max(lateral)
        require(abs(hi + lo - track[axle]) < .001, 'Incorrect track at '+ob.name)
        require(abs(hi - lo - widths[axle]) < .001, 'Incorrect tyre width at '+ob.name)
        wheels.add((axle, side))
    require(len(wheels) == 4, 'Check all four tyre meshes')
    print(f'  Black plate and sills, lamp guides, two glass lenses, four tyres and {height:.1f} mm badge relief')


def verify(path):
    bpy.ops.wm.open_mainfile(filepath=str(path.resolve()), load_ui=False, use_scripts=False)
    scene = bpy.context.scene
    print(path, scene.name)
    require(scene.frame_start == 1 and scene.frame_end == 120, 'Expected a complete orbit')
    require(scene.camera is not None, 'No active camera')
    files = [i.name for i in bpy.data.images if i.source == 'FILE' and i.users and not i.packed_file]
    require(not files, f'Unpacked images {files}')
    sport = scene.name.startswith('i3s')
    track, widths = ((1.592,1.578),(.175,.195)) if sport else ((1.571,1.556),(.155,.175))
    body = scene.name.endswith(' LCI')
    layer = 'body' if body else 'pack'
    scene.frame_set(1)
    bpy.context.view_layer.update()
    if body:
        exterior(scene, track, widths)
    checked = 0
    ground = [Vector((x, side * track[i] / 2, 0))
              for i,x in enumerate((-1.2869,1.2831)) for side in (-1,1)]
    for index in range(121):
        angle = (54-3*index) % 360
        scene.frame_set(1+index)
        cam = scene.camera
        projected = [world_to_camera_view(scene,cam,p) for p in ground]
        points = [(784*p.x, 358*(1-p.y)) for p in projected]
        require(all(0<x<784 and 0<y<358 for x,y in points), f'Contact outside camera at {angle}°')
        if index==0:
            first = points
        if index==120:
            expected = first
        else:
            data = path.parent / f'{layer}-{angle:03}.json'
            if not data.exists():
                continue
            expected = json.loads(data.read_text())['ground']
            checked += 1
        require(len(expected) == 4, f'Missing contact at {angle}°')
        delta = max(abs(a-b) for xy,uv in zip(points,expected) for a,b in zip(xy,uv))
        require(delta < .05, f'Shadow projection error {delta:.3f} pixels at {angle}°')
    print(f'PASS {scene.name}, 120 camera angles, loop seam, packed files and {checked} shadow projections')


if __name__ == '__main__':
    paths = sys.argv[sys.argv.index('--')+1:]
    if not paths:
        raise ValueError('Pass one or more saved studio scenes')
    for filename in paths:
        verify(Path(filename))
