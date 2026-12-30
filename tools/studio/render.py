"""Wayline studio. Build the chassis or a personalised i3 from the supplied FBX.

Run Blender in background. Geometry is in metres with -X forward and -Y left.
The same camera produces colour and live signal projection coordinates.
"""
from pathlib import Path
import argparse, sys, math, json, os
from math import sin, cos, pi, radians, sqrt, atan2
import bpy
import numpy as np
from mathutils import Vector, Quaternion

root=Path(__file__).resolve().parents[2]
ap=argparse.ArgumentParser()
ap.add_argument('--fbx',default='build/cockpit/input/model/bmw_i3.fbx')
ap.add_argument('--dump',action='store_true')
ap.add_argument('--original',action='store_true')
ap.add_argument('--stock-wheels',action='store_true')
ap.add_argument('--sport',action='store_true',help='i3s stance, wheel arches and 431 double spokes')
ap.add_argument('--wheel-detail',action='store_true',help='Inspect the front wheel in isolation from orbit export')
ap.add_argument('--out',default='build/cockpit/studio')
ap.add_argument('--az',default='45,0,-40,90')
ap.add_argument('--mode',choices=['body','pack'],default='body')
ap.add_argument('--samples',type=int,default=10)
ap.add_argument('--scale',type=int,default=115)
ap.add_argument('--distance',type=float,default=11.8,help='Exterior camera radius in metres')
ap.add_argument('--height',type=float,default=1.214,help='Exterior camera height in metres')
ap.add_argument('--camera-check',action='store_true',help='Render the reference pose with a range of lenses')
ap.add_argument('--detail-check',action='store_true',help='Inspect bumper, lights, handle and roof at higher resolution')
ap.add_argument('--save',action='store_true')
ap.add_argument('--scene-only',action='store_true',help='Build editable turntable without rendering PNGs')
args=ap.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
out=root/args.out
out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
prefs=bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for d in prefs.devices:d.use=d.type=='OPTIX'
    if any(d.use for d in prefs.devices):scene.cycles.device='GPU'
except (TypeError,RuntimeError):
    scene.cycles.device='CPU'
scene.cycles.samples=args.samples
scene.cycles.max_bounces=5
scene.cycles.diffuse_bounces=2
scene.cycles.glossy_bounces=3
scene.cycles.transparent_max_bounces=8
scene.cycles.use_denoising=True
scene.cycles.use_adaptive_sampling=True
scene.cycles.adaptive_threshold=.018
scene.render.use_persistent_data=True
scene.render.resolution_x=784;scene.render.resolution_y=358
scene.render.resolution_percentage=args.scale
scene.render.film_transparent=True
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.render.image_settings.color_depth='8'
scene.render.image_settings.compression=20
scene.render.dither_intensity=.35
scene.view_settings.view_transform='Standard'
scene.world=bpy.data.worlds.new('Night studio')
scene.world.color=(.082,.112,.17)
scene.world.use_nodes=True
sky=scene.world.node_tree.nodes.get('Background')
sky.inputs[0].default_value=(.115,.16,.245,1)
sky.inputs[1].default_value=.64

def clamp(x,a=0,b=1):return min(b,max(a,x))
def curve(x,knots):
    # Local monotone Hermite segments without overshoot at a tangent change.
    if x<=knots[0][0]:return knots[0][1]
    if x>=knots[-1][0]:return knots[-1][1]
    for i in range(len(knots)-1):
        a,b=knots[i],knots[i+1]
        if a[0]<=x<=b[0]:
            h=b[0]-a[0];u=(x-a[0])/h;s=(b[1]-a[1])/h
            def slope(i):
                if i<=0 or i>=len(knots)-1:return s
                x0,y0=knots[i-1];x1,y1=knots[i];x2,y2=knots[i+1]
                f=(y1-y0)/(x1-x0);g=(y2-y1)/(x2-x1)
                return 2*f*g/(f+g) if f*g>0 else 0.
            return a[1]+(b[1]-a[1])*(3-2*u)*u*u+h*u*(1-u)*((1-u)*slope(i)-u*slope(i+1))
def mat(name,rgb,metal=.0,rough=.23,coat=0,emission=0,texture=None,spec=.5,opacity=1):
    q=bpy.data.materials.new(name);q.use_nodes=True
    q.diffuse_color=(*rgb,opacity)
    n=q.node_tree.nodes;l=q.node_tree.links
    b=n.get('Principled BSDF')
    def put(k,v):b.inputs[k].default_value=v
    put('Base Color',(*rgb,1));put('Metallic',metal);put('Roughness',rough)
    put('Coat Weight',coat);put('Coat Roughness',.13);put('Specular IOR Level',spec)
    put('Emission Color',(*rgb,1));put('Emission Strength',emission)
    if texture:
        tex=n.new('ShaderNodeTexImage')
        tex.image=texture
        tex.interpolation='Linear'
        l.new(tex.outputs['Color'],b.inputs['Base Color'])
        l.new(tex.outputs['Color'],b.inputs['Emission Color'])
        geo=n.new('ShaderNodeNewGeometry')
        mx=n.new('ShaderNodeMixShader');inside=n.new('ShaderNodeBsdfDiffuse')
        inside.inputs[0].default_value=(.011,.013,.016,1)
        l.new(geo.outputs['Backfacing'],mx.inputs[0])
        l.new(b.outputs[0],mx.inputs[1]);l.new(inside.outputs[0],mx.inputs[2])
        l.new(mx.outputs[0],n.get("Material Output").inputs[0])
    if name in ('Smoked glass','Carbon glass','Frit','Ink black'):
        # Soft rim only at grazing angles, for the canopy outline.
        facing=n.new('ShaderNodeLayerWeight')
        ramp=n.new('ShaderNodeValToRGB')
        ramp.color_ramp.elements[0].color=(.003,.006,.014,1)
        ramp.color_ramp.elements[0].position=.48
        ramp.color_ramp.elements[1].color=(.29,.393,.54,1)
        ramp.color_ramp.elements[1].position=.986
        l.new(facing.outputs['Facing'],ramp.inputs[0])
        l.new(ramp.outputs[0],b.inputs['Emission Color'])
        put('Emission Strength',.74 if name=='Smoked glass' else .29)
        if name=='Smoked glass':
            ramp.color_ramp.elements[0].color=(.006,.016,.026,1)
    if opacity<1:
        out=n.get('Material Output')
        mx=n.new('ShaderNodeMixShader');tr=n.new('ShaderNodeBsdfTransparent')
        mx.inputs[0].default_value=opacity
        l.new(tr.outputs[0],mx.inputs[1]);l.new(b.outputs[0],mx.inputs[2])
        l.new(mx.outputs[0],out.inputs[0])
    return q
def vec(a):return Vector(a)
def mesh(name,verts,faces,m,uv=None,smooth=True,bevel=0):
    data=bpy.data.meshes.new(name)
    data.from_pydata(verts,[],faces);data.update()
    if uv:
        tex=data.uv_layers.new(name="Livery")
        for loop in data.loops:tex.data[loop.index].uv=uv[loop.vertex_index]
    ob=bpy.data.objects.new(name,data);scene.collection.objects.link(ob)
    if m:data.materials.append(m)
    if smooth:
        for p in data.polygons:p.use_smooth=True
    if bevel:
        mod=ob.modifiers.new('Roundover','BEVEL');mod.width=bevel;mod.segments=4;mod.harden_normals=True
        normal=ob.modifiers.new('Polish','WEIGHTED_NORMAL');normal.keep_sharp=True
    return ob
def grid(name,f,n,m,material,texture=None,flip=False):
    v=[];faces=[];uv=[];w=m+1
    for j in range(n+1):
        for k in range(m+1):
            a=j/n;b=k/m
            v.append(f(a,b))
            if texture:uv.append(texture(a,b))
            i=j*w+k
            if k and j:
                face=(i-w-1,i-1,i,i-w)
                faces.append(tuple(reversed(face)) if flip else face)
    return mesh(name,v,faces,material,uv)
def path(name,points,radius,material,closed=False):
    c=bpy.data.curves.new(name,'CURVE');c.dimensions='3D';c.resolution_u=2
    c.bevel_depth=radius;c.bevel_resolution=3;c.use_fill_caps=True
    s=c.splines.new('POLY')
    s.points.add(len(points)-1)
    for node,p in zip(s.points,points):node.co=(*p,1)
    s.use_cyclic_u=closed
    ob=bpy.data.objects.new(name,c);scene.collection.objects.link(ob)
    c.materials.append(material);return ob
def box(name,p,d,m,b=.006,angle=0):
    pts=[(x*d[0]/2,y*d[1]/2,z*d[2]/2) for z in [-1,1] for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    ob=mesh(name,pts,[(0,3,2,1),(4,5,6,7),(0,1,5,4),(2,3,7,6),(1,2,6,5),(3,0,4,7)],m,
            bevel=min(b,min(d)*.49))
    ob.location=p;ob.rotation_euler[1]=angle
    return ob
def ball(name,p,d,m):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40,ring_count=24,location=p)
    ob=bpy.context.object;ob.name=name;ob.scale=d
    ob.data.materials.append(m)
    for poly in ob.data.polygons:poly.use_smooth=True
    return ob
def cyl(name,p,r,length,m,orient='Y',bevel=.004,vertices=48):
    rot=(pi/2,0,0) if orient=='Y' else (0,pi/2,0) if orient=='X' else (0,0,0)
    bpy.ops.mesh.primitive_cylinder_add(radius=r,depth=length,vertices=vertices,location=p,rotation=rot)
    ob=bpy.context.object;ob.name=name;ob.data.materials.append(m)
    if bevel:
        mod=ob.modifiers.new('Bevel','BEVEL');mod.width=bevel;mod.segments=3;mod.harden_normals=True
    return ob
def ring(name,o,sign,profile,m):
    def f(a,b):
        i=min(len(profile)-1,round(b*(len(profile)-1)))
        r,t=profile[i];d=a*2*pi
        return (o[0]+r*cos(d),o[1]+sign*t,o[2]+r*sin(d))
    return grid(name,f,96,len(profile)-1,m,flip=sign<0)
def loop(name,p,r,tube,m):
    return path(name,[(p[0]+r*cos(i*pi/48),p[1],p[2]+r*sin(i*pi/48)) for i in range(96)],tube,m,True)
graphite=mat('Shadow trim',(.004,.005,.008),.18,.34,spec=.27)
carbon=mat('Carbon glass',(.007,.009,.014),.34,.26,.053,spec=.26)
rubber=mat('Satin tyre',(.005,.006,.008),.14,.46,spec=.34)
tread=mat('Tyre ridges',(.009,.011,.014),.13,.43,spec=.34)
black=mat('Arch lining',(.001,.001,.002),0,.63,spec=.08)
piano=mat('Gloss black',(.006,.008,.01),.44,.185,.29)
alloy=mat('Machined aluminium',(.593,.613,.643),.69,.255,.19,.212)
edge=mat('Trim aluminium',(.59,.68,.76),.88,.19)
smoke=mat('Smoked glass',(.012,.026,.048),.22,.209,.095,.14,spec=.27,opacity=.34)
bronze=mat('Hub steel',(.1,.124,.155),.78,.32)
seat=mat('Leather',(.017,.022,.032),.08,.47)
brake=mat('Steel disc',(.072,.079,.093),.66,.4)
navy=mat('Imperial navy',(.008,.029,.109),.61,.235,.35)
blue=mat('Electric accent',(.008,.25,.66),.38,.23,.21,.18)
white=mat('Running light',(.72,.91,1),.12,.25,.2,1.62)
red=mat('Tail LED',(1.,.025,.008),.2,.28,.18,.98)
light=mat('Control lettering',(.84,.92,.99),.13,.28,.14,.48)
glassband=mat('Frit',(.006,.009,.014),.21,.21,.11)
AX=[-1.2869,1.2831]
# Staggered 20-inch fitments, front and rear. Track is the *full*
# distance between tyre centres. Keep the wheel seat separate from the
# widest point on the tyre and project the overlays from the same datums.
# (track in m, nominal tyre width in m, rim width in inches, offset in m)
FIT=((1.592,.175,5.5,.033),(1.578,.195,6.,.039)) if args.sport else (
     (1.571,.155,5.,.043),(1.556,.175,5.5,.053))
def rim_half(ax):
    return FIT[ax][2]*.0254*.5+.0058  # flange beyond the bead seat
def face_plane(ax):
    return FIT[ax][0]*.5+rim_half(ax)
exec((Path(__file__).parent/'sport.py').read_text())
exec((Path(__file__).parent/'tyres.py').read_text())
exec((Path(__file__).parent/'turbine.py').read_text())
exec((Path(__file__).parent/'finish_alloy.py').read_text())
def wheel(ax,s):
    radius,centre,lateral,w=tyre_profile(ax)
    o=(AX[ax],lateral*s,centre)
    x,y,z=o
    def pt(a,r,t):return (x+r*cos(a),y+s*t,z+r*sin(a))
    lip=rim_half(ax)
    ring('Tyre carcass',o,s,[(.256,-lip),(.296,-w),(.323,-w+.002),(.333,-w+.014),(.34,-w+.032),
        (.34,w-.033),(.333,w-.016),(.324,w-.004),(.322,w-.002),(.313,w),(.295,w),
        (.286,w-.002),(.279,lip-.002),(.269,lip-.006),(.260,lip-.013),(.256,-lip)],rubber)
    turbine(ax,s)
    return o

def turbine(ax,s):
    # Five polished aero blades over inset black pockets, using the
    # imported spindle and cap positions. Keep the original tyre mesh.
    exterior=args.mode=='body'
    x=AX[ax]
    z=(.3566 if ax else .3526) if exterior else .348
    y=face_plane(ax)
    o=(x,s*y,z)
    tread_faces(ax,s)
    def pt(a,r,t):return (x+r*cos(a),s*(y+t),z+r*sin(a))
    # Extend the machined faces out to the polished lip. The sidewall,
    # hub, bolt pattern, wheelbase and contact patch stay at their datums.
    width=2*rim_half(ax)
    ring('Wheel barrel',o,s,[(.257,-width),(.267,-width),(.273,-.031),
         (.281,-.014),(.282,-.006),(.278,.001),(.267,.001),(.264,-.005),
         (.252,-.026),(.249,.004-width),(.257,-width)],piano)
    loop('Polished rim',o,.270,.0045 if args.sport else .0038,alloy)
    loop('Rim shoulder',pt(0,0,-.001),.275,.0019,edge)
    loop('Lip',pt(0,0,-.002),.279,.0019,bronze)
    cyl('Disc',pt(0,0,FIT[ax][3]-rim_half(ax)-.044),.185,.017,brake)
    if args.sport:
        doublespoke(s,pt)
        return
    aero_wheel(s,pt)
def softbox(name,position,target,power,width,height,tint):
    source=bpy.data.lights.new(name=name,type='AREA')
    source.shape='RECTANGLE';source.energy=power;source.size=width;source.size_y=height;source.color=tint
    ob=bpy.data.objects.new(name,source);scene.collection.objects.link(ob)
    if args.mode=='body':
        ob.visible_glossy=name in ('Soft','Rim')
    else:ob.visible_glossy=True
    ob.location=position;ob.rotation_euler=(vec(target)-vec(position)).to_track_quat('-Z','Y').to_euler()
    return ob
if args.mode=='body':
    exec((Path(__file__).parent/'lci.py').read_text())
    exec((Path(__file__).parent/'lamps.py').read_text())
    exec((Path(__file__).parent/'finish.py').read_text())
    exec((Path(__file__).parent/'tailgate.py').read_text())
    exec((Path(__file__).parent/'vehicle.py').read_text())
    vehicle()
else:
    for i in range(2):
        for s in (-1,1):wheel(i,s)
    exec((Path(__file__).parent/'parts.py').read_text())
    pack()
softbox('Zenith',(-1,0,6),(0,0,0),128,5.6,2.8,(.84,.91,1))
softbox('Key',(-4.7,-3,3.34),(0,0,.8),155,4.8,1.34,(.91,.94,1))
softbox('Bonnet light',(-3.46,2.84,4),(-1,0,.57),92,4.4,.42,(.79,.89,1))
softbox('Roof reflection',(3.75,1.6,4.5),(0,0,1.23),101,5.3,1.7,(.89,.936,1))
softbox('Tail key',(4.6,-2,2.4),(0,0,.81),142,2.1,1.62,(.69,.81,1))
for sign in (-1,1):
    softbox('Studio strip',(0,sign*4.36,1.84),(0,0,.72),82,7,.21,(.52,.72,1))
    softbox('Lower rim',(-.6,sign*3.64,-.68),(0,0,.23),8,5,.2,(.32,.64,1))
    softbox('Soft',(-1.2,sign*4.62,3.46),(.2,.01,.98),14,5.8,.83,(.84,.91,1))
    softbox('Rim',(3.82,sign*2.56,3.91),(.1,.01,1),23,4.9,.65,(.77,.87,1))
    softbox('Halo',(1.32,sign*3.91,3.51),(.85,.02,1.42),27,3.8,.11,(.79,.916,1))
    softbox('Window reflection',(-1.73,sign*5.55,4.14),(.2,0,.6),142,5.1,2.81,(.76,.86,1))
bpy.ops.object.camera_add()
cam=bpy.context.object;scene.camera=cam
cam.data.lens=86;cam.data.sensor_width=36
cam.data.clip_end=80
def silhouette():
    """Fit the entire assembly including trim, tyre contact and mirrors."""
    bpy.context.view_layer.update()
    cloud=[]
    for obj in scene.objects:
        if obj.type!='MESH':continue
        pts=np.empty(len(obj.data.vertices)*3,dtype=np.float32)
        obj.data.vertices.foreach_get('co',pts)
        matrix=np.array(obj.matrix_world)
        cloud.append(pts.reshape(-1,3)@matrix[:3,:3].T+matrix[:3,3])
    return np.concatenate(cloud)

cloud=silhouette()
if args.dump:
    np.savez(out/'model.npz',cloud=cloud)
def pose(angle,lens_distance=None):
    if args.mode=='pack':
        tilt=radians(31);height=.41;distance=12.8
    else:
        height=.79;distance=lens_distance or args.distance
        tilt=math.asin((args.height-height)/distance)
    az=radians(angle)
    point=vec((0,0,height))
    cam.location=point+distance*vec((-sin(az)*cos(tilt),-cos(az)*cos(tilt),sin(tilt)))
    cam.rotation_euler=(point-cam.location).to_track_quat('-Z','Y').to_euler()
    bpy.context.view_layer.update()
    world=np.array(cam.matrix_world.inverted())
    xyz=cloud@world[:3,:3].T+world[:3,3]
    uv=-xyz[:,:2]/xyz[:,2:]
    lo=uv.min(axis=0);hi=uv.max(axis=0)
    zoom=min(724/(hi[0]-lo[0]),327/(hi[1]-lo[1]))
    cam.data.lens=zoom*36/784
    cam.data.shift_x,cam.data.shift_y=(lo+hi)*.5*zoom/784
    if args.dump and angle==54:
        print('Projection',zoom,cam.data.shift_x,cam.data.shift_y)
    bpy.context.view_layer.update()
def project(p):
    import bpy_extras.object_utils
    v=bpy_extras.object_utils.world_to_camera_view(scene,cam,vec(p))
    return [round(v.x*784,2),round(358-v.y*358,2)]
def camera_sample():
    return cam.location.copy(),cam.rotation_euler.copy(),cam.data.lens,cam.data.shift_x,cam.data.shift_y
samples={}
def save_scene():
    # Save the same camera that generated the runtime frames, with a full
    # orbit that can also be scrubbed or re-rendered without this script.
    cam.name='Studio orbit'
    scene.name=('i3s' if args.sport else 'i3')+(' LCI' if args.mode=='body' else ' chassis illustration')
    scene.frame_start=1;scene.frame_end=120;scene.render.fps=24
    for angle in range(0,360,3):
        if angle not in samples:
            pose(angle)
            samples[angle]=camera_sample()
    bpy.context.preferences.edit.keyframe_new_interpolation_type='LINEAR'
    prev=None
    for i in range(121):
        angle=(54-3*i)%360
        location,rotation,lens,dx,dy=samples[angle]
        e=rotation.copy()
        if prev is not None:e.make_compatible(prev)
        prev=e
        cam.location=location;cam.rotation_euler=e
        cam.data.lens=lens;cam.data.shift_x=dx;cam.data.shift_y=dy
        for key in ['location','rotation_euler']:
            cam.keyframe_insert(data_path=key,frame=i+1)
        for key in ['lens','shift_x','shift_y']:
            cam.data.keyframe_insert(data_path=key,frame=i+1)
        if angle in [54,0,270,180,90]:
            scene.timeline_markers.new({54:'Three quarter',0:'Left',270:'Rear',180:'Right',90:'Front'}[angle],frame=i+1)
    scene.frame_set(1)
    scene.render.filepath='//renders/'+args.mode+'-'
    scene.render.use_persistent_data=False
    scene.cycles.device='CPU'
    scene.cycles.samples=64
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type!='VIEW_3D':continue
            for space in area.spaces:
                if space.type!='VIEW_3D':continue
                space.shading.color_type='MATERIAL'
                space.shading.light='STUDIO'
                space.overlay.show_overlays=False
                space.region_3d.view_perspective='CAMERA'
                space.region_3d.view_camera_zoom=13
    if args.mode=='body':
        notice=root/'assets/i3-NOTICE.txt'
        if notice.exists():bpy.data.texts.new('About the model').write(notice.read_text(encoding='utf-8'))
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(out/(args.mode+'.blend')))

angles=range(0,360,3) if args.az=='all' else [int(v) for v in args.az.split(',')]

if args.detail_check:
    assert args.mode=='body' and not args.save and not args.scene_only
    for name,point,field,d,az,tilt in [
            ('front',(-1.815,0,.60),2.15,8.8,62,2.9),
            ('eye',(-1.705,-.58,.794),.538,5,54,3.1),
            ('far',(-1.746,.576,.79),.412,10.24,60.8,2.6),
            ('pillar',(-.453,-.727,1.19),1.917,6,47,2.3),
            ('door',(.156,-.863,.901),.494,4.2,29,5.3),
            ('roof',(1.267,0,1.537),.693,3.83,-26,4.1)]:
        a,t=radians(az),radians(tilt)
        centre=vec(point)
        cam.location=centre+d*vec((-sin(a)*cos(t),-cos(a)*cos(t),sin(t)))
        cam.rotation_euler=(centre-cam.location).to_track_quat('-Z','Y').to_euler()
        cam.data.lens=d*36/field
        scene.render.filepath=str(out/(name+'.png'))
        bpy.ops.render.render(write_still=True)
if args.camera_check:
    for d in [16.2,12.2,9.8,8.4,6.6]:
        pose(54,d)
        print('Camera',round(d,1),'m',round(cam.data.lens,1),'mm',flush=True)
        scene.render.filepath=str(out/('lens-%03d.png'%round(d*10)))
        bpy.ops.render.render(write_still=True)
if args.wheel_detail:
    assert not args.save and not args.scene_only
    scene.render.resolution_x=scene.render.resolution_y=640
    for name,field,az,tilt in [('face',.619,0,0),('hub',.198,22,16),('alloy',.78,31,10)]:
        a,t=radians(az),radians(tilt)
        ctr=vec((AX[0],-face_plane(0),.3526 if args.mode=='body' else .348))
        cam.location=ctr+2.6*vec((-sin(a)*cos(t),-cos(a)*cos(t),sin(t)))
        cam.rotation_euler=(ctr-cam.location).to_track_quat('-Z','Y').to_euler()
        cam.data.lens=2.6*36/field
        scene.render.filepath=str(out/(name+'.png'))
        bpy.ops.render.render(write_still=True)
    scene.render.resolution_x=784
    scene.render.resolution_y=358

for a in ([] if args.scene_only else angles):
    angle=a%360;pose(angle)
    samples[angle]=camera_sample()
    pathbase=out/('%s-%03d'%(args.mode,angle))
    scene.render.filepath=str(pathbase)+'.png'
    coords=dict(wheels=[project((x+dx,s*face_plane(ax),tyre_profile(ax)[1]+dz))
                  for ax,x in enumerate(AX) for s in (-1,1)
                  for dx,dz in ((0,0),(.325,0),(0,.325),(-.325,0),(0,-.325))],
                ground=[project((x,s*FIT[ax][0]*.5,0)) for ax,x in enumerate(AX) for s in (-1,1)],
                cells=[project((-.81+i*.081,0,.472)) for i in range(21)])
    Path(str(pathbase)+'.json').write_text(json.dumps(coords))
    bpy.ops.render.render(write_still=True)
    print('Wayline frame',args.mode,angle,flush=True)
if args.save or args.scene_only:save_scene()
