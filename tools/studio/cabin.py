"""Render the RHD interior from an orbit scene, preserving its actual geometry."""
from pathlib import Path
import sys, argparse, math, json
import bpy, bmesh
from mathutils import Vector, Euler
from bpy_extras.object_utils import world_to_camera_view
ap=argparse.ArgumentParser()
ap.add_argument('--out',default='build/cockpit/cabin')
ap.add_argument('--scale',type=int,default=115)
ap.add_argument('--samples',type=int,default=9)
ap.add_argument('--orbit',action='store_true',help='Bake a 72 degree arc through the roof')
ap.add_argument('--views',default='0,12,24')
args=ap.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
out=Path(args.out).resolve()
out.mkdir(exist_ok=True,parents=True)
scene=bpy.context.scene
scene.camera.animation_data_clear()
scene.camera.data.animation_data_clear()
camera=scene.camera
prefs=bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for dev in prefs.devices:dev.use=dev.type=='OPTIX'
    if any(dev.use for dev in prefs.devices):scene.cycles.device='GPU'
except (TypeError,RuntimeError):
    scene.cycles.device='CPU'
scene.cycles.samples=args.samples
scene.render.resolution_x=784
scene.render.resolution_y=358
scene.render.resolution_percentage=args.scale
scene.render.film_transparent=True
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.render.use_persistent_data=True
scene.render.use_compositing=False

def shader(name, colour, rough=.5, metal=.1):
    material=bpy.data.materials.new(name)
    material.use_nodes=True
    node=material.node_tree.nodes.get('Principled BSDF')
    node.inputs['Base Color'].default_value=(*colour,1)
    node.inputs['Roughness'].default_value=rough
    node.inputs['Metallic'].default_value=metal
    return material

def area(name,pos,target,power,w,h,colour):
    light=bpy.data.lights.new(name,'AREA')
    light.shape='RECTANGLE'
    light.size=w;light.size_y=h;light.energy=power;light.color=colour
    ob=bpy.data.objects.new(name,light);scene.collection.objects.link(ob)
    ob.location=pos
    ob.rotation_euler=(Vector(target)-Vector(pos)).to_track_quat('-Z','Y').to_euler()
    ob.visible_glossy=False
    return ob

def cut(ob,z):
    m=ob.data
    bm=bmesh.new();bm.from_mesh(m)
    v=ob.matrix_world.inverted() @ Vector((0,0,z))
    n=ob.matrix_world.to_3x3().transposed() @ Vector((0,0,1))
    bmesh.ops.bisect_plane(bm,geom=list(bm.verts)+list(bm.edges)+list(bm.faces),
        plane_co=v,plane_no=n,dist=.00001,clear_outer=True)
    bm.to_mesh(m);bm.free();m.update()

def piping(name,points,material,radius=.003):
    curve=bpy.data.curves.new(name,'CURVE');curve.dimensions='3D';curve.bevel_depth=radius
    curve.bevel_resolution=2;curve.resolution_u=9
    spline=curve.splines.new('BEZIER');spline.bezier_points.add(len(points)-1)
    for point,p in zip(spline.bezier_points,points):
        point.co=p;point.handle_left_type=point.handle_right_type='AUTO'
    obj=bpy.data.objects.new(name,curve);scene.collection.objects.link(obj);curve.materials.append(material)

def luminous(m,colour,power):
    node=m.node_tree.nodes.get('Principled BSDF')
    node.inputs['Emission Color'].default_value=(*colour,1)
    node.inputs['Emission Strength'].default_value=power

heated=[]
slate=shader('Aragats / slate textile',(.062,.089,.123),.54,.06)
for ob in list(scene.objects):
    if ob.type!='MESH' or ob.hide_render:continue
    label=ob.name.removeprefix('Studio / ')
    if label in ('39','24','144','115_2','142','157','Roof antenna','104','76','82','81','Wiper_sp1'):
        ob.hide_render=True;ob.hide_set(True);ob.hide_viewport=True;continue
    if label in ('8_T_new_3','8_T_new_2','110_T','14','43','3','17','16','35','15','28'):
        cut(ob,1.065)
    if label=='58_new':
        ob.data.materials[0]=slate
    if label in ('18','58_new'):
        # Restrict the two radiant surfaces to the UK driver's cushion
        # and backrest. Passenger upholstery never inherits the heat colour.
        m=ob.data
        base=m.materials[0]
        amber=base.copy();amber.name='Driver heater / '+label
        m.materials.append(amber)
        for face in m.polygons:
            x,y,z=ob.matrix_world@face.center
            if .098<y<.603 and -.401<x<.346 and .584<z<1.084:
                face.material_index=len(m.materials)-1
        heated.append((amber,label))
    if label=='41':
        ob.data.materials[0]=shader('Ash / IP',(.059,.043,.035),.48)
# The cargo cover is below the roof cut. Dark perforated shelf with
# two fine edges and a centre pull, so the rear is not an empty void.
def pad(name,p,d,material,r):
    bpy.ops.mesh.primitive_cube_add(location=p)
    item=bpy.context.object;item.name=name
    item.dimensions=d
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    item.data.materials.append(material)
    bevel=item.modifiers.new('Piped edges','BEVEL')
    bevel.width=r;bevel.segments=5
flock=shader('Cargo / charcoal',(.023,.032,.046),.87,0)
pad('Parcel shelf',(1.51,0,.917),(.538,1.22,.055),flock,.022)
for u in (-.44,.44):piping('Shelf welt',[(x,u,.946) for x in (1.325,1.708)],slate,.003)
pad('Parcel pull',(1.68,0,.946),(.063,.16,.013),slate,.006)
trim=shader('Porcelain car edge',(.16,.28,.42),.32,.52)
luminous(trim,(.06,.43,1.),1.15)
for side in (-1,1):
    piping('Lounge / ambient line',[(-.78,side*.68,1.023),(-.35,side*.724,1.036),(.2,side*.746,1.025),(.85,side*.70,1.05)],trim,.003)
piping('IP / ambient line',[(-.87,-.605,1.045),(-.833,-.38,1.025),(-.824,.08,1.028),(-.841,.56,1.045)],trim,.003)
area('Dashboard',(.09,.4,1.84),(-.66,.26,1.05),16,.92,.38,(.76,.86,1))
area('Interior key',(-1.,.12,2.4),(.08,0,.66),72,1.5,1.4,(.83,.92,1))
area('Interior rim',(.8,-.48,1.68),(.7,.4,.7),13,.85,.25,(.54,.78,1))
def project(p):
    q=world_to_camera_view(scene,camera,Vector(p))
    return (round(q.x*784,3),round((1-q.y)*358,3))

target=Vector((0,0,.59))
for idx in (range(25) if args.orbit else map(int,args.views.split(','))):
    rx=math.radians(54+idx*3)
    rz=math.radians((idx-12)*.28)
    camera.location=target+12*Vector((-math.sin(rz)*math.cos(rx),-math.cos(rz)*math.cos(rx),math.sin(rx)))
    camera.rotation_euler=Euler((math.pi/2-rx,0,-rz),'XYZ')
    camera.data.lens=80-4*math.sin(rx)
    camera.data.shift_x=0;camera.data.shift_y=.001
    bpy.context.view_layer.update()
    anchors=[project(p) for p in ((-.052,.84,1.023),(-.052,-.84,1.023),
               (.717,.815,1.025),(.717,-.815,1.025),(1.92,0,.9),(-.04,.35,.72),
               (-.51,.32,1.),(-.51,-.32,1.))]
    wheels=[project((x,y,.04)) for x,y in ((-1.32,-.76),(-1.32,.76),(1.25,-.76),(1.25,.76))]
    print('View',idx,anchors,flush=True)
    for lit in (False,True):
        for mat,label in heated:
            luminous(mat,(1.,.22,.016) if label=='18' else (1.,.134,.008),
                      (1.01 if label=='18' else .16) if lit else 0.)
        scene.render.use_border=lit
        if lit:
            # Save only the illuminated seat and the local bounce light.
            x,y=anchors[5]
            scene.render.border_min_x=(x-116)/784;scene.render.border_max_x=(x+116)/784
            scene.render.border_min_y=max(0,1-(y+104)/358);scene.render.border_max_y=min(1,1-(y-104)/358)
            scene.render.use_crop_to_border=False
        path=out/(('warm' if lit else 'cool')+'-%03d.png'%idx)
        scene.render.filepath=str(path)
        bpy.ops.render.render(write_still=True)
        path.with_suffix('.json').write_text(json.dumps(dict(wheels=anchors+[[0,0]]*12,ground=wheels,cells=[[0,0]]*21)))
