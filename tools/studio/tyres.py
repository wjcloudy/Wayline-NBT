"""Tread and sidewall details shared by the exterior and battery assembly.

The owner's normal map carries lettering on the body mesh. Widths and
grooves here are illustrative, with no claim about the fitted tyre brand.
"""
def tyre_profile(rear):
    radius=(.354 if rear else .352) if args.mode=='body' else .349
    centre=(.3566 if rear else .3526) if args.mode=='body' else .348
    track,width,_,_=FIT[rear]
    return radius,centre,track*.5,width*.5

def stipple(m,amount):
    tree=m.node_tree
    n=tree.nodes
    wire=tree.links.new
    noise=n.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=860
    noise.inputs['Detail'].default_value=2.35
    noise.inputs['Roughness'].default_value=.58
    tex=n.new('ShaderNodeTexCoord')
    wire(tex.outputs['Object'],noise.inputs[0])
    bump=n.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=amount
    bump.inputs['Distance'].default_value=.00031
    wire(noise.outputs['Fac'],bump.inputs['Height'])
    base=n.get('Principled BSDF').inputs['Normal']
    if base.links:wire(base.links[0].from_socket,bump.inputs['Normal'])
    wire(bump.outputs['Normal'],base)

def tread_faces(ax,s):
    radius,z,centre,w=tyre_profile(ax)
    road=mat('Tyre / high silica tread',(.004,.0047,.0054),.065,.547,spec=.188)
    well=mat('Tyre / channel',(.0015,.0017,.0022),.02,.585,spec=.12)
    shoulder=mat('Tyre / shoulder roll',(.010,.0115,.0138),.044,.481,spec=.301)
    stipple(road,.344)
    stipple(shoulder,.215)
    def locus(a,v,d=0):
        r=radius-.0053*abs(v)**3-.024*abs(v)**16-d
        return (AX[ax]+r*cos(a),s*(centre+v*w*.939),max(.00086,z+r*sin(a)))
    grid('Tyre / under tread',lambda u,v:locus(2*pi*u,2*v-1,.0066),
         164,28,well,flip=s>0)
    # Each block has actual rounded edges and a recessed channel between
    # it and its neighbour. The diagonal cuts cross the shoulder into the
    # sidewall. Deliberately stagger them between bands.
    vertices=[];faces=[]
    rows=[(-1,-.515,62,.09),(-.438,-.069,31,.64),(.016,.442,37,.947),(.525,1,64,.68)]
    for row,(low,high,count,phase) in enumerate(rows):
        end=row in (0,3)
        width=.00355 if end else .00198
        for i in range(count):
            for j in range(17 if end else 11):
                last=16 if end else 10
                t=[0,.018,.044]+list(np.linspace(.091,.909,last-5))+[.956,.982,1.]
                v=low+(high-low)*t[j]
                dip=.0066 if j in (0,last) else .0011 if j in (1,last-1) else 0
                turn=(1 if row<2 else -1)
                a=(i+phase)*2*pi/count+.036*abs(v)**1.15+turn*.013*sin(t[j]*pi)
                b=a+2*pi/count
                gap=width*(.56+.49*abs(v))/radius
                if end and abs(v)>.88:gap*=max(.38,1-3.2*(abs(v)-.88))
                a+=gap/2;b-=gap/2
                points=[(a,.0066),(a+.0016,.001),(a+.004,0),
                        ((a+b)*.5,0),(b-.004,0),(b-.0016,.001),(b,.0066)]
                for k,(angle,depth) in enumerate(points):
                    idx=len(vertices)
                    vertices.append(locus(angle,v,max(dip,depth)))
                    if k and j:
                        quad=(idx-8,idx-7,idx,idx-1)
                        faces.append(quad if s<0 else quad[::-1])
    mesh('Tyre / siped tread',vertices,faces,road)
    # Finely raised concentric bands at the rim protector and the end of
    # the shoulder. Ribs sit on the outer sidewall, never on the wheel face.
    if args.mode=='body':
        for r,at,depth in [(.288,.0004,.00106),(.293,.0008,.00072),
                           (.31,.0003,.00064),(.32,-.0006,.00105),(.324,-.0017,.00081)]:
            loop('Tyre / rim guard',(AX[ax],s*(centre+w+at),z),r,depth,shoulder)
    else:
        for r,at in [(.29,-.0009),(.311,.0002),(.323,-.0027)]:
            loop('Tyre / rim guard',(AX[ax],s*(centre+w+at),z),r,.00112,shoulder)
