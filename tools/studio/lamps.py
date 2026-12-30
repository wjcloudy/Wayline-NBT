"""Model the curved LCI bezel from the approved illustration.

Redigitised rails are in artwork pixels. Convert them into bumper coordinates
at build time and keep the same UV landmarks for the curved satin surface.
The two lamps are independent meshes with a bevel, lens and a diffuser.
"""
from functools import lru_cache

def light_materials():
    image=bpy.data.images.load(str(root/'assets/i3-front.png'),check_existing=True)
    if tuple(image.size)!=(1752,897):raise ValueError('Need original 1752 x 897 front illustration')
    def surface(name,rgb,metal,spec,rough,emit):
        m=mat(name,rgb,metal,rough,.0,emit,spec=spec)
        tree=m.node_tree
        b=tree.nodes.get('Principled BSDF')
        t=tree.nodes.new('ShaderNodeTexImage')
        t.image=image;t.extension='CLIP'
        tree.links.new(t.outputs['Color'],b.inputs['Base Color'])
        tree.links.new(t.outputs['Color'],b.inputs['Emission Color'])
        return m
    return (surface('Satin black / U blade',(.037,.041,.055),.24,.077,.28,.83),
            surface('Lamp housing / smoked chrome',(.023,.03,.04),.39,.098,.19,.85),
            surface('Position light / opal',(.62,.8,1),.07,.14,.13,.99))

# y is distance across the car from centre. At a turn in the bumper the
# same distance in the picture covers a shorter piece of the moulding.
@lru_cache(None)
def cast(px,py):
    # Solve the reference camera equations once per vertex. Project both
    # sides to the same rail to avoid introducing the drawing's asymmetry.
    a,b=radians(54),radians(1.5)
    s,c=sin(a),cos(a);h,l=sin(b),cos(b)
    # Align the centre seam with the front plate and the outer tip with
    # the leading edge of the fender.
    px=px-21+11*smoothstep((px-290)/392)
    u=((px-20)*.742+150-828.84)/6058.5
    v=-((py-21)*.749+31-343.39)/6058.5
    y=clamp((px-277)/538,0,.799)
    z=.53+(613-py)/560.
    for i in range(7):
        x=apron(y,z)-.013
        # With x from the current surface estimate, solve y and z under
        # perspective. Dampen the last few millimetres of the outer return.
        k=(v*16.2-(h-v*l)*s*x)/(l+v*h)
        m=(h-v*l)*c/(l+v*h)
        new_y=(u*(16.2+l*s*x-h*k)-c*x)/(s+u*(l*c+h*m))
        y=clamp(y+(.86-.55*smoothstep((y-.64)/.14))*(new_y-y),0,.802)
        z=.79+k+m*y
    # Leave a rim of body colour on the outside of the moulding. On
    # a three-quarter view its far end must still sit inside the bumper.
    y-=.033*smoothstep((y-.517)/.185)
    return y,z,apron(y,z)

def housing(side,materials):
    satin,black_lens,opal=materials
    # The paired points describe the outer and inner edges of a single
    # continuous swept part. Include the turn underneath the intake.
    rails=[
        (0,488,614,488,614),(.044,518,585,511,620),
        (.105,567,570,548,629),(.17,633,557,625,625),
        (.219,673,553,659,623),(.251,695,559,666,625),
        (.295,706,578,667,640),(.325,709,601,666,655),
        (.39,709,650,664,680),(.462,707,701,661,714),
        (.518,704,743,654,736),(.556,701,779,637,750),
        (.602,687,806,609,759),(.659,634,811,568,765),
        (.731,537,811,502,773),(.78,485,811,469,775),
        (.888,390,807,384,775),(1,292,801,292,771)]
    def tables(table):
        return [[(r[0],r[i]) for r in table] for i in range(1,len(table[0]))]
    edges=tables(rails)
    @lru_cache(None)
    def rail(u):return tuple(curve(u,t) for t in edges)
    def contour(u,v):
        a,b,c,d=rail(u)
        return a+v*(c-a), b+v*(d-b)
    def lamp_shape(u,v):
        # An angular inboard tip, nearly level lower edge and upright end
        # radius. Follow the edge of the lens, including its black plinth.
        x=511+u*164
        high=curve(x,[(511,615),(523,604),(541,600),(625,591),(660,589),(671,594),(675,610)])
        low=curve(x,[(511,615),(526,620),(544,624),(626,621),(670,620),(675,610)])
        return x,high+(low-high)*v
    def white_shape(u,v):
        x=527+140*u
        high=curve(x,[(527,614),(541,605),(565,603),(633,597),(660,597),(665,599),(667,612)])
        low=curve(x,[(527,614),(540,619),(566,619),(659,615),(665,614),(667,612)])
        return x,high+(low-high)*v
    def component(name,points,material,nu,nv,relief):
        def geometry(u,v):
            y,z,x=cast(*points(u,v))
            return (x-relief(u,v),side*y,z)
        def image_uv(u,v):
            x,y=points(u,v)
            return x/1752,1-y/897
        grid(name,geometry,nu,nv,material,texture=image_uv,flip=side<0)
        return geometry
    def depth(u,v):
        e=smoothstep((1-u)/.35)
        return .006+.004*sin(pi*v)+.0055*sin(pi*v)*e
    mould=component('LCI / curved surround',contour,satin,182,21,depth)
    # A thin clear-coated blue edge above the black moulding catches the
    # same strip light as the flared front wing.
    glint=mat('LCI / lacquered lip',(.047,.141,.327),.52,.168,.089,.598)
    path('LCI / upper edge',[vec(mould(u,0))+vec((-.0006,side*.0003,.0013))
          for u in np.linspace(.021,.298,108)],.00101,glint)
    # Closed, rolled edges are visible from the side as the dial turns.
    for v in [0,1]:
        def edge(u,h):
            a,b,c=mould(u,v)
            return (a+h*(depth(u,v)+.004),b,c)
        grid('LCI / return',edge,182,5,graphite,flip=(side<0)==v)
    lamp=component('LCI / chamfered bezel',lamp_shape,black_lens,62,13,
                   lambda u,v:.015+.003*sin(v*pi)*sin(u*pi)-.003*smoothstep((u-.71)/.24))
    lens=component('LCI / light guide',white_shape,opal,54,9,
                   lambda u,v:.018+.003*sin(v*pi)*sin(u*pi)-.0031*smoothstep((u-.71)/.24))
    for v in [0,1]:
        for part,dep,material in [(lamp,.011,piano),(lens,.004,graphite)]:
            def side_wall(u,h):
                x,y,z=part(u,v)
                return (x+dep*h,y,z)
            grid('LCI / lens wall',side_wall,64,4,material,flip=(side<0)==v)
    return mould(0,0)

def lens_shade():
    """Low absorption looking into the projector, much brighter from the side."""
    cover=mat('Optics / hard coated lens',(.025,.043,.077),.18,.132,.33,spec=.46)
    tree=cover.node_tree;n=tree.nodes;wire=tree.links.new
    shader=n.get('Principled BSDF')
    geo=n.new('ShaderNodeNewGeometry')
    dot=n.new('ShaderNodeVectorMath');dot.operation='DOT_PRODUCT'
    wire(geo.outputs['Normal'],dot.inputs[0])
    wire(geo.outputs['Incoming'],dot.inputs[1])
    cos=n.new('ShaderNodeMath');cos.operation='ABSOLUTE';wire(dot.outputs[1],cos.inputs[0])
    color=n.new('ShaderNodeValToRGB')
    ramp=color.color_ramp
    ramp.elements.remove(ramp.elements[1])
    for j,(t,r,g,b,alpha) in enumerate([
          # The very edge is dark. At a shallow angle the curved cover
          # picks up a thin reflection from the white vertical strip box.
          (0,.0002,.001,.002,1.),(.136,.0004,.0007,.0012,1.),
          (.158,.074,.128,.196,.98),(.182,.567,.741,1.,.95),
          (.209,1.21,1.33,1.44,.98),(.235,.84,.956,1.,.93),
          (.264,.186,.303,.469,.63),(.318,.089,.143,.25,.523),
          (.413,.055,.097,.167,.391),
          (.56,.039,.07,.122,.281),(.72,.03,.054,.086,.257),
          (.93,.029,.048,.079,.236),(1,.026,.042,.066,.213)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(r,g,b,alpha)
    wire(cos.outputs[0],color.inputs[0])
    wire(color.outputs['Color'],shader.inputs['Emission Color'])
    shader.inputs['Emission Strength'].default_value=1.
    trans=n.new('ShaderNodeBsdfTransparent')
    mix=n.new('ShaderNodeMixShader')
    wire(color.outputs['Alpha'],mix.inputs[0]);wire(trans.outputs[0],mix.inputs[1])
    wire(shader.outputs[0],mix.inputs[2])
    wire(mix.outputs[0],n.get('Material Output').inputs[0])
    return cover

def lamp_assembly(m):
    """Keep the source lens, fit a recess to its exact rim, and retain its
    surface for setting back the LED guide. The boundary includes the top
    edge under the bonnet as well as the tapered return into the wing."""
    from mathutils.bvhtree import BVHTree
    from collections import Counter
    shade=lens_shade()
    seal=mat('Optics / EPDM gasket',(.00051,.00064,.00097),.045,.482,spec=.051)
    lip=mat('Optics / reflected edge',(.062,.091,.139),.34,.245,.075,.39,spec=.18)
    cut=mat('Optics / bonnet roll',(.226,.267,.325),.48,.18,.058,.445,spec=.12)
    m.materials.append(shade)
    glass_index=len(m.materials)-1
    for side in (-1,1):
        # This object also contains the mirror indicators and small interior
        # lenses. Only use the connected, open outer cover on this side.
        faces=[f for f in m.polygons if f.center.x<-1.4 and f.center.y*side>.403 and f.center.z>.713]
        seed=max(faces,key=lambda f:side*f.center.y)
        group=set(seed.vertices)
        while True:
            before=len(group)
            for f in faces:
                if group.intersection(f.vertices):group.update(f.vertices)
            if len(group)==before:break
        faces=[f for f in faces if f.vertices[0] in group]
        for f in faces:
            f.material_index=glass_index
            f.use_smooth=True
        edges=Counter(e for f in faces for e in f.edge_keys)
        rim=[e for e,count in edges.items() if count==1]
        if len(rim)!=48:raise ValueError('Unexpected lamp boundary '+str(len(rim)))
        loop=[rim[0][0]]
        for i in range(1,len(rim)):
            loop.append(next(k for e in rim if loop[-1] in e for k in e if k not in loop))
        lamp_shell=BVHTree.FromPolygons([v.co.copy() for v in m.vertices],
                                        [tuple(f.vertices) for f in faces])
        centre=vec((-1.702,.585*side,.809))
        outside=[];inside=[];upper=[]
        for j,i in enumerate(loop):
            p=m.vertices[i].co.copy()
            normal=m.vertices[i].normal.normalized()
            if normal.x>0:normal=-normal
            radius=p-centre
            tangent=m.vertices[loop[(j+1)%len(loop)]].co-m.vertices[loop[j-1]].co
            radial=tangent.cross(normal).normalized()
            if radial.dot(radius)<0:radial=-radial
            # The last few millimetres of the triangular cover are narrower
            # than the seal. Reduce both radii there to avoid a pinched end.
            taper=.24+.76*smoothstep((-p.x-1.452)/.042)
            outside.append(p+.0025*taper*radial+.0006*normal)
            inner=p-.0081*taper*radial
            # The narrow machined return is visible over the rubber
            # only on the top arc. The lower side is a plain black seal.
            if p.z>max(.827+.142*(abs(p.y)-.45),.821+.219*(p.x+1.82)) and p.x<-1.474:
                # Clearance to the actual hood varies along the lens.
                # Follow it into the wing rather than leaving a projecting
                # strand at the outside of the lamp.
                d=curve(abs(p.y),[(.45,.01),(.488,.0088),(.545,.0066),
                    (.587,.0078),(.622,.0073),(.65,.0087),(.687,.00565),
                    (.706,.00436),(.72,.0025),(.731,.0011),(.738,.00066)])
                upper.append(p+vec((-d,side*d,.01085)))
                inner=p+vec((0,0,-.0091*taper))
            # Keep the silver internal moulding inside the cover so
            # that the outer reflection passes continuously over it.
            pt,n,_,_=lamp_shell.find_nearest(inner)
            if n.x>0:n=-n
            inside.append(pt-.00132*n)
        def ringline(name,points,depth,finish,looped=True):
            # Subdivide the original rim using a gentle corner cut.
            for _ in range(2):
                pairs=zip(points,points[1:]+(points[:1] if looped else []))
                points=[a.lerp(b,f) for a,b in pairs for f in (.134,.866)]
            ob=path(name,points,depth,finish,looped)
            for j,v in enumerate(ob.data.splines[0].points):
                falloff=.27+.73*smoothstep((-v.co.x-1.449)/.033)
                if not looped:
                    falloff*=min(1.,(j+1)/5.,(len(points)-j)/13.)
                v.radius=falloff
        ringline('Optics / panel gap',outside,.0081,seal)
        ringline('Optics / polished inner lip',inside,.00094,lip)
        upper.insert(0,vec((-1.859,side*.387,.8351)))
        upper.insert(1,vec((-1.843,side*.422,.8361)))
        upper.sort(key=lambda p:p.x)
        # A recessed black return connects the hood's lower edge to the
        # rubber seal all the way down to the inboard edge by the grille.
        def skirt(u,v):
            p=u*(len(upper)-1);j=min(int(p),len(upper)-2)
            q=upper[j].lerp(upper[j+1],p-j)
            return q+v*vec((.0034,-side*.0025,-.0108))
        grid('Optics / brow shadow',skirt,156,3,seal,flip=side<0)
        grid('Optics / hood return',lambda u,v:skirt(u,0)+vec((.008,-side*.008,0))*v,
             156,3,seal,flip=side>0)
        ringline('Optics / bonnet rolled edge',upper,.00114,cut,False)
        # The return wraps around the original curved lens. The rear
        # surface of the flange is opaque at the outer silhouette, while
        # the front stays clear. This gives a rim even at grazing angles.
        surround=mat('Optics / smoked flange',(.00046,.00119,.003),.06,.319,spec=.047)
        t=surround.node_tree;n=t.nodes
        g=n.new('ShaderNodeNewGeometry')
        mix=n.new('ShaderNodeMixShader')
        t.links.new(g.outputs['Backfacing'],mix.inputs[0])
        t.links.new(n.new('ShaderNodeBsdfTransparent').outputs[0],mix.inputs[1])
        t.links.new(n.get('Principled BSDF').outputs[0],mix.inputs[2])
        t.links.new(mix.outputs[0],n.get('Material Output').inputs[0])
        ids=sorted(group)
        offset={v:i for i,v in enumerate(ids)}
        face_axis=vec((-.79,side*.59,.25))
        outer=[]
        for i in ids:
            v=m.vertices[i]
            outer.append(v.co+.0041*v.normal*(1 if v.normal.dot(face_axis)>0 else -1))
        polygons=[]
        for f in faces:
            polygon=tuple(offset[j] for j in f.vertices)
            polygons.append(polygon if f.normal.dot(face_axis)>0 else polygon[::-1])
        mesh('Optics / lens return',outer,polygons,surround)
        running_light(side,lamp_shell)

def mist():
    m=mat('Optics / diffuser falloff',(.18,.38,.60),.04,.34,.12,.89,spec=.14)
    n=m.node_tree.nodes;wire=m.node_tree.links.new
    uv=n.new('ShaderNodeTexCoord')
    value=n.new('ShaderNodeSeparateXYZ');wire(uv.outputs['UV'],value.inputs[0])
    power=n.new('ShaderNodeMath');power.operation='POWER'
    wire(value.outputs[1],power.inputs[0]);power.inputs[1].default_value=2.94
    intensity=n.new('ShaderNodeMath');intensity.operation='MULTIPLY'
    wire(power.outputs[0],intensity.inputs[0]);intensity.inputs[1].default_value=.78
    mix=n.new('ShaderNodeMixShader')
    wire(intensity.outputs[0],mix.inputs[0])
    wire(n.new('ShaderNodeBsdfTransparent').outputs[0],mix.inputs[1])
    wire(n.get('Principled BSDF').outputs[0],mix.inputs[2])
    wire(mix.outputs[0],n.get('Material Output').inputs[0])
    return m

def running_light(side,shell):
    """The white channel, diffuser and halo follow a single open U, with a
    longer raked outer horn. The lens sits behind the clear main cover."""
    # Artwork edge pairs and longitudinal depth, following the lens surface.
    data=[
        (0,558,450,573,448,-1.788),(.067,560,471,575,467,-1.809),
        (.128,565,488,581,483,-1.813),(.180,576,499,589,488,-1.810),
        (.246,592,504,599,490,-1.803),(.325,610,503,612,489,-1.792),
        (.448,642,499,641,486,-1.765),(.557,674,494,670,481,-1.730),
        (.635,691,489,684,475,-1.705),(.708,702,481,692,467,-1.681),
        (.811,713,461,701,450,-1.654),(.92,724,433,710,429,-1.618),
        (1,731,419,714,423,-1.593)]
    knots=[[(line[0],line[i]) for line in data] for i in range(1,6)]
    @lru_cache(None)
    def sample(u):return tuple(curve(u,k) for k in knots)
    @lru_cache(None)
    def pt(u,v):
        outer_x,outer_y,inner_x,inner_y,x=sample(u)
        x0=(outer_x*(1-v)+inner_x*v)
        y0=(outer_y*(1-v)+inner_y*v)
        # Clearance between the two tips and the underside of the visor.
        y0+=7.2*(1-smoothstep(u/.139))+7.3*smoothstep((u-.847)/.153)
        y0-=1.68*sin(pi*u)**2
        y,z=reference_ray(x0,y0-10.3,x)
        focus=vec((x,side*y,z))
        ray=(focus-eye).normalized()
        hit,normal,index,distance=shell.ray_cast(eye,ray,18.)
        if hit is not None:
            return hit,ray
        # Only the transparent outer halo can cross the boundary. Hold
        # its last valid edge under the black seal there.
        if v<0 or v>1:return pt(u,clamp(v))
        return focus,ray
    eye=vec((-sin(REF_A)*cos(REF_B)*REF_D,side*cos(REF_A)*cos(REF_B)*REF_D,.79+sin(REF_B)*REF_D))
    channel=mat('Angel / opal core',(.806,.937,1),.074,.235,.13,1.366)
    n=channel.node_tree.nodes;wire=channel.node_tree.links.new
    tube=n.new('ShaderNodeSeparateXYZ')
    wire(n.new('ShaderNodeTexCoord').outputs['UV'],tube.inputs[0])
    gradient=n.new('ShaderNodeValToRGB');wire(tube.outputs[1],gradient.inputs[0])
    ramp=gradient.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,rgb) in enumerate([(0,(.194,.416,.649)),(.126,(.72,.875,1.)),
                  (.285,(.917,.973,1.)),(.729,(.939,.986,1.)),
                  (.879,(.752,.893,1.)),(1,(.191,.396,.614))]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(*rgb,1.)
    wire(gradient.outputs[0],n.get('Principled BSDF').inputs['Emission Color'])
    diffuser=mat('Angel / rim',(.204,.347,.51),.138,.22,.19,.792)
    def lens(u,v):
        hit,direction=pt(u,v)
        return hit+direction*(.0045-.00086*sin(pi*v))
    grid('Angel / light pipe',lens,130,12,channel,texture=lambda u,v:(u,v),flip=side<0)
    glow=mist()
    for b in [0,1]:
        def wall(u,v):
            p,d=pt(u,b)
            return p+d*(.00437+.013*v)
        grid('Angel / moulded sidewall',wall,130,5,diffuser,flip=(side<0)==b)
        def halo(u,v):
            p,d=pt(u,b+(2*b-1)*v*1.021)
            return p+d*.0032
        grid('Angel / diffuser',halo,130,14,glow,texture=lambda u,v:(u,1-v),flip=(side<0)==b)
