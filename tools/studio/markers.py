"""Render road-aligned markers in Blender, including each lateral lane view."""
from pathlib import Path
import math
import json
from bpy_extras.object_utils import world_to_camera_view
import sys
import bpy
import numpy as np
from mathutils import Vector

source, target = sys.argv[sys.argv.index('--') + 1:]
target=Path(target).resolve()
target.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(Path(source).resolve()), load_ui=False, use_scripts=False)
scene = bpy.context.scene
if not scene.name.endswith(" LCI"):
    raise ValueError("Use the complete exterior scene")
cam = scene.camera
cam.animation_data_clear()
cam.data.animation_data_clear()
scene.render.resolution_percentage = 100
scene.render.film_transparent = True
scene.cycles.samples = 10
scene.render.use_persistent_data = True
prefs=bpy.context.preferences.addons['cycles'].preferences
try:
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    for d in prefs.devices:
        d.use=d.type=='OPTIX'
    if any(d.use for d in prefs.devices):
        scene.cycles.device='GPU'
except (TypeError,RuntimeError):
    pass
bpy.context.view_layer.update()
# Small icons require large, readable planes of light. A pair of diagonal
# bands across the actual glass and roof replace the low camera's softboxes.
def graphic(material, palette, band=.0, edge=None, strength=1.):
    m=bpy.data.materials[material]
    links=m.node_tree.links
    n=m.node_tree.nodes
    n.clear()
    geo=n.new('ShaderNodeNewGeometry')
    def dot(source, axis):
        node=n.new('ShaderNodeVectorMath')
        node.operation='DOT_PRODUCT'
        links.new(geo.outputs[source],node.inputs[0])
        node.inputs[1].default_value=axis
        return node.outputs['Value']
    def math_node(op,a,b):
        node=n.new('ShaderNodeMath')
        node.operation=op
        links.new(a,node.inputs[0])
        node.inputs[1].default_value=b
        return node.outputs[0]
    def ramp(source, stops):
        node=n.new('ShaderNodeValToRGB')
        r=node.color_ramp
        r.elements.remove(r.elements[1])
        for i,(t,col) in enumerate(stops):
            el=r.elements.new(t) if i else r.elements[0]
            el.position=t
            el.color=(*[(x/255)**2.2 for x in bytes.fromhex(col)],1)
        links.new(source,node.inputs[0])
        return node.outputs[0]
    if band:
        t=math_node('ADD',dot('Position',(.184,.218,-.079)),band)
    else:
        t=dot('Normal',(.5,0,.866))
    rgb=ramp(t,palette)
    if edge:
        tint=ramp(dot('Normal',(.5,0,.866)),edge)
        add=n.new('ShaderNodeMixRGB')
        add.blend_type='ADD'
        add.inputs[0].default_value=1.
        links.new(rgb,add.inputs[1])
        links.new(tint,add.inputs[2])
        rgb=add.outputs[0]
    if material == 'Hatch / Imperial blue bumper':
        # The unpainted lower valance stays graphite.
        h=dot('Position',(0,0,1))
        mix=n.new('ShaderNodeMixRGB')
        links.new(math_node('GREATER_THAN',h,.398),mix.inputs[0])
        mix.inputs[1].default_value=(.006,.010,.024,1.)
        links.new(rgb,mix.inputs[2])
        rgb=mix.outputs[0]
    emission=n.new('ShaderNodeEmission')
    emission.inputs[1].default_value=strength
    links.new(rgb,emission.inputs[0])
    links.new(emission.outputs[0],n.new('ShaderNodeOutputMaterial').inputs[0])

sky=[(.0,'192537'),(.30,'253653'),(.41,'344964'),(.414,'1c2c49'),
     (.60,'15263a'),(.605,'273a55'),(.8,'101b2c'),(1,'1c2d49')]
rim=[(.0,'19345d'),(.18,'446391'),(.5,'040e20'),(.81,'01040a'),(1,'000000')]
navy=[(.0,'09244f'),(.16,'377dc7'),(.24,'4088df'),(.29,'123e85'),
      (.54,'112c5c'),(.7,'143e84'),(.95,'285699'),(1,'1a3872')]
graphic('Ink black',sky,.62,rim)
graphic('Smoked glass',[(0,'293956'),(.25,'415d7c'),(.29,'54769c'),(.295,'243952'),
                        (.61,'122439'),(1,'0e1725')],.62,rim)
graphic('Hatch / heated screen',[(0,'101e34'),(.5,'111c2b'),(.7,'172537'),
                                (.76,'142035'),(.762,'2a4062'),(1,'101e35')],.62)
graphic('Imperial blue metallic',navy)
graphic('Black window rail',[(0,'102240'),(.16,'4981c1'),(.4,'20447a'),(1,'0d1c32')])
graphic('Hatch / Imperial blue bumper',navy)
graphic('Hatch / two ruby light guides',[(0,'ff2310'),(1,'ff180a')],strength=2.1)

# Model coordinates in metres, +X rearwards and +Y to screen right.
# Principal point = vanishing point of the lane dividers. A level lens
# with a shifted sensor keeps verticals upright. Pitching the camera at the
# car, or rotating a single rear bitmap, would give a different projection.
cloud=[]
for ob in scene.objects:
    if ob.type!='MESH':
        continue
    data=np.empty(len(ob.data.vertices)*3, np.float32)
    ob.data.vertices.foreach_get('co',data)
    m=np.array(ob.matrix_world)
    cloud.append(data.reshape((-1,3))@m[:3,:3].T+m[:3,3])
X,Y,Z=np.concatenate(cloud).T
cam.data.sensor_fit='HORIZONTAL'
axle = 1.2831
samples={}
supersample=4

def emit(name,w,h):
    scene.render.resolution_x=w*supersample
    scene.render.resolution_y=h*supersample
    bpy.context.view_layer.update()
    scene.render.filepath=str(target/(name+'.png'))
    bpy.ops.render.render(write_still=True)

def perspective(name,f,rise,pixels,offset=0,android=False):
    # 'pixels' is a display scale at the rear axle. The symbol is enlarged
    # for readability while the focal length and horizon belong to the road.
    cam.data.type='PERSP'
    cam.location=(axle+f/pixels,-offset/pixels,rise/pixels)
    cam.rotation_euler=Vector((-1,0,0)).to_track_quat('-Z','Y').to_euler()
    k=f/(cam.location.x-X)
    xs=(Y-cam.location.y)*k-offset
    ys=(cam.location.z-Z)*k-rise
    left,top=math.floor(xs.min())-2,math.floor(ys.min())-2
    w,h=math.ceil(xs.max())-left+2,math.ceil(ys.max())-top+2
    if android:
        # Fixed canvas in Android's 480-high design space. The rear axle
        # is at (40,104) so the app can position the marker without a table.
        left,top,w,h=-40,-104,80,112
        assert xs.min()>left and xs.max()<left+w and ys.min()>top and ys.max()<top+h
    cam.data.lens=f*cam.data.sensor_width/w
    cam.data.shift_x=(left+w*.5+offset)/w
    cam.data.shift_y=-(top+h*.5+rise)/w
    emit(name,w,h)
    def project(x,y,z=0):
        q=world_to_camera_view(scene,cam,Vector((x,y,z)))
        return [round(q.x*w+left,4),round((1-q.y)*h+top,4)]
    a,b=project(axle,0),project(-1.2869,0)
    if max(map(abs,a))>.005 or abs(b[0]-b[1]*offset/rise)>.005:
        raise RuntimeError(f'Check the road projection for {name}: {a} / {b}')
    samples[name]=dict(box=[left,top,w,h],front=b,rear=a,offset=round(offset,6),
                       reach=round(rise,6),focal=round(f,6))
    print('Projected marker',name,flush=True)

def overhead():
    # A map which rotates with the route or stays north-up is a plan, so
    # the on-screen car can turn around its centre without tipping over.
    cam.data.type='ORTHO'
    cam.location=(0,0,10)
    cam.rotation_euler=(0,0,math.pi*.5)
    cam.data.shift_x=cam.data.shift_y=0.
    cam.data.ortho_scale=48/19
    emit('plan',48,80)
    samples['plan']=dict(box=[-24,-40,48,80])

# Focal length, distance to the horizon and ground anchor from Chase.
perspective('chase',180*2.93,350,31)
overhead()
if scene.name=='i3 LCI':
    perspective('android',480/.74,.86*480/.74,28,android=True)
# See lanePanel. Every possible suggestion has its own view, even on
# an eight-lane group. The road edges converge at the same point as the car.
for count in range(2,9):
    for lane in range(count):
        rise=426-164+.43*276/.71
        lane_width=min(432,count*124)/count*.71*rise/276
        distance=(lane+.5-count*.5)*lane_width
        perspective('lane-%d-%d'%(count,lane),690,rise,lane_width/3.95,distance)
(target/'index.json').write_text(json.dumps(samples,indent=1)+'\n',encoding='utf-8')
