"""LCI tailgate: keep the supplied glass, lamp guides and moulded recesses."""

def rear_glass(upper):
    """Two separate layers share one studio horizon as the camera orbits.
    Keep real transmission into the cabin and the lamp bowls behind the cover.
    """
    m=mat('Hatch / '+('heated screen' if upper else 'lamp cover'),
          (.0012,.002,.0036),.21,.096,.074,spec=.24)
    tree=m.node_tree
    n=tree.nodes;link=tree.links.new
    def put(a,b):
        if hasattr(a,'node'):link(a,b)
        else:b.default_value=a
    def calc(op,a,b=0.):
        g=n.new('ShaderNodeMath');g.operation=op
        put(a,g.inputs[0]);put(b,g.inputs[1])
        return g.outputs[0]
    def add(a,b):return calc('ADD',a,b)
    def mul(a,b):return calc('MULTIPLY',a,b)
    def split(src):
        g=n.new('ShaderNodeSeparateXYZ');link(src,g.inputs[0])
        return g.outputs
    def ramp(v,a,b,keys):
        mp=n.new('ShaderNodeMapRange')
        link(v,mp.inputs[0]);mp.inputs[1].default_value=a;mp.inputs[2].default_value=b
        g=n.new('ShaderNodeValToRGB')
        link(mp.outputs[0],g.inputs[0]);r=g.color_ramp
        r.elements.remove(r.elements[1])
        for i,(t,h) in enumerate(keys):
            e=r.elements.new(t) if i else r.elements[0]
            e.position=t;e.color=(*[(k/255.)**2.18 for k in bytes.fromhex(h)],1.)
        return g.outputs[0]
    def shade(a,b,kind='ADD',fraction=1.):
        g=n.new('ShaderNodeMixRGB');g.blend_type=kind
        put(fraction,g.inputs[0]);put(a,g.inputs[1]);put(b,g.inputs[2])
        return g.outputs[0]
    geom=n.new('ShaderNodeNewGeometry')
    x,y,z=split(geom.outputs['Position'])
    nx,ny,nz=split(geom.outputs['Normal'])
    ix,iy,iz=split(geom.outputs['Incoming'])
    radius=mul(y,y)
    lateral=mul(y,iy)
    if upper:
        # The heated window is dark enough to see the lower black mask and
        # the wiper. Leave a subdued view through to the opposite window.
        height=add(add(z,mul(-.175,radius)),mul(.119,lateral))
        light=ramp(height,1.12,1.467,[
            (0,'070d14'),(.137,'0a1017'),(.334,'0e1722'),(.468,'152332'),
            (.507,'223143'),(.602,'213046'),(.895,'0e1929'),(1,'070b11')])
        transmit=(.293,.321,.33,1)
    else:
        # The painted frit behind the lower glass remains black. This slim
        # horizon bends with the roll at the outer ends of the actual skin.
        height=add(add(z,mul(-.118,radius)),mul(.103,lateral))
        height=add(height,mul(.048,add(nz,-.17)))
        light=ramp(height,.796,1.159,[
            (0,'06080d'),(.097,'0c0d10'),(.19,'101115'),(.49,'090a0e'),
            (.625,'0c0f15'),(.628,'222735'),(.717,'232b3b'),(.87,'333c4b'),
            (.96,'1a212d'),(1,'101520')])
        # Bloom is measured at the physical glass from both LED strips.
        glow=n.new('ShaderNodeAttribute')
        glow.attribute_name='Rear guide scatter'
        light=shade(light,(.56,.0024,.0018,1),fraction=glow.outputs['Fac'])
        transmit=(.80,.81,.84,1)
    # The same long rim card continues up each side of the hatch.
    edge=add(calc('ABSOLUTE',ny),mul(.092,lateral))
    rim=ramp(edge,.275,.895,[(0,'000000'),(.392,'02050b'),(.56,'091423'),
                              (.663,'395175'),(.695,'435575'),(.754,'192433'),(1,'070911')])
    light=shade(light,rim)
    tr=n.new('ShaderNodeBsdfTransparent');tr.inputs[0].default_value=transmit
    glow=n.new('ShaderNodeEmission');link(light,glow.inputs[0])
    base=n.new('ShaderNodeAddShader')
    link(tr.outputs[0],base.inputs[0]);link(glow.outputs[0],base.inputs[1])
    gloss=n.new('ShaderNodeAddShader')
    link(base.outputs[0],gloss.inputs[0]);link(n.get('Principled BSDF').outputs[0],gloss.inputs[1])
    link(gloss.outputs[0],n.get('Material Output').inputs[0])
    return m

def rear_optic(name,colour,scale,amount,low,high):
    """Prismatic inner lens, with recesses visible through the smoked cover."""
    # The top clear flutes are unlit. Their silver colour comes from
    # the reflector behind them catching the overhead studio light.
    m=mat('Hatch / '+name,colour,.51 if low>1 else .306,
          .279 if low>1 else .189,.106 if low>1 else .174,spec=.308)
    tree=m.node_tree;n=tree.nodes;link=tree.links.new
    xyz=n.new('ShaderNodeSeparateXYZ')
    link(n.new('ShaderNodeNewGeometry').outputs['Position'],xyz.inputs[0])
    def op(a,f,b):
        node=n.new('ShaderNodeMath');node.operation=f
        link(a,node.inputs[0])
        if hasattr(b,'node'):link(b,node.inputs[1])
        else:node.inputs[1].default_value=b
        return node.outputs[0]
    u=op(xyz.outputs[1],'ABSOLUTE',0.)
    h=op(xyz.outputs[2],'ADD',op(u,'MULTIPLY',-.101 if low>1. else -.013))
    c=op(op(u,'MULTIPLY',2*pi/scale),'COSINE',0.)
    d=op(op(h,'MULTIPLY',416.),'COSINE',0.)
    grooves=op(op(op(c,'MULTIPLY',.214),'ADD',op(d,'MULTIPLY',.122)),'ADD',.743)
    strength=op(grooves,'MULTIPLY',amount)
    bevel=op(op(h,'ADD',-(low+high)/2),'ABSOLUTE',0.)
    mix=n.new('ShaderNodeMapRange')
    link(bevel,mix.inputs[0])
    mix.inputs[1].default_value=(high-low)*.245
    mix.inputs[2].default_value=(high-low)*.515
    mix.inputs[3].default_value=1.;mix.inputs[4].default_value=.31
    s=n.get('Principled BSDF')
    link(op(strength,'MULTIPLY',mix.outputs[0]),s.inputs['Emission Strength'])
    bump=n.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.25
    bump.inputs['Distance'].default_value=.0016
    link(grooves,bump.inputs['Height']);link(bump.outputs[0],s.inputs['Normal'])
    return m

def rear_apron():
    # Preserve the original pressing, including the reflector sockets.
    # A long card rolls across the upper and lower returns of the bumper.
    material=mat('Hatch / Imperial blue bumper',(.00066,.0032,.0189),.758,.151,.17,spec=.232)
    nt=material.node_tree;n=nt.nodes;link=nt.links.new
    position=n.new('ShaderNodeSeparateXYZ')
    link(n.new('ShaderNodeNewGeometry').outputs['Position'],position.inputs[0])
    ramp=n.new('ShaderNodeValToRGB')
    link(position.outputs[2],ramp.inputs[0])
    r=ramp.color_ramp;r.elements.remove(r.elements[1])
    for i,(t,h) in enumerate([(.29,'080b12'),(.415,'06091a'),(.442,'07112a'),
            (.486,'152955'),(.493,'1a3874'),(.496,'0e2754'),(.503,'040e20'),
            (.523,'030919'),(.573,'020c23'),(.612,'0c1c41'),(.663,'0a183a'),
            (.679,'05091a'),(.691,'040b1c'),(.713,'0b1939'),(.723,'284674'),
            (.728,'5682be'),(.731,'0a1423'),(.739,'020611'),
            (.751,'04050a'),(.798,'080a0f'),(.823,'10131a')]):
        e=r.elements.new(t) if i else r.elements[0]
        e.position=t;e.color=(*[(a/255)**2.18 for a in bytes.fromhex(h)],1.)
    s=n.get('Principled BSDF')
    link(ramp.outputs[0],s.inputs['Emission Color'])
    s.inputs['Emission Strength'].default_value=.72
    # The lower valance has continuous dark trim. Define its break on
    # the surface so it cannot zigzag along the donor's long triangles.
    square=n.new('ShaderNodeMath');square.operation='MULTIPLY'
    for dest in (square.inputs[0],square.inputs[1]):link(position.outputs[1],dest)
    height=n.new('ShaderNodeMath');height.operation='MULTIPLY_ADD'
    link(square.outputs[0],height.inputs[0]);height.inputs[1].default_value=-.126
    link(position.outputs[2],height.inputs[2])
    roll=n.new('ShaderNodeValToRGB')
    link(height.outputs[0],roll.inputs[0]);r=roll.color_ramp;r.elements.remove(r.elements[1])
    for i,(t,h) in enumerate([(.196,'06070a'),(.241,'151922'),(.247,'080910'),
            (.284,'02040a'),(.325,'0c1017'),(.349,'15171d'),(.37,'242730'),
            (.375,'0d0e15'),(.397,'03040a'),(.414,'080914')]):
        e=r.elements.new(t) if i else r.elements[0]
        e.position=t;e.color=(*[(a/255)**2.18 for a in bytes.fromhex(h)],1.)
    matt=n.new('ShaderNodeBsdfPrincipled')
    matt.inputs['Base Color'].default_value=(.002,.0024,.0031,1.)
    matt.inputs['Roughness'].default_value=.288
    matt.inputs['Specular IOR Level'].default_value=.18
    link(roll.outputs[0],matt.inputs['Emission Color'])
    matt.inputs['Emission Strength'].default_value=.66
    transition=n.new('ShaderNodeMapRange')
    transition.inputs[1].default_value=.39;transition.inputs[2].default_value=.401
    link(height.outputs[0],transition.inputs[0])
    mix=n.new('ShaderNodeMixShader')
    link(transition.outputs[0],mix.inputs[0])
    link(matt.outputs[0],mix.inputs[1]);link(s.outputs[0],mix.inputs[2])
    link(mix.outputs[0],n.get('Material Output').inputs[0])
    return material

def tail_materials():
    return dict(
        cover=rear_glass(False),window=rear_glass(True),
        paint=rear_apron(),
        under=mat('Floor pan / shadow',(.00065,.00085,.00115),.02,.76,spec=.011),
        guide=mat('Hatch / two ruby light guides',(.835,.0083,.0038),.102,.156,.185,1.28,spec=.255),
        guide_edge=mat('Hatch / red edges',(.351,.0016,.0014),.364,.206,.119,.421),
        bowl=mat('Hatch / smoked inner light',(.027,.0016,.0021),.284,.219,.14,.13),
        frit=mat('Hatch / black backing',(.00033,.00049,.00067),.1,.36,spec=.061),
        plate=mat('Hatch / black plate',(.0036,.0045,.0067),.161,.373,.036,.515,spec=.135),
        bezel=mat('Hatch / mounting lip',(.0012,.0015,.002),.08,.35,.053,.394),
        sill=mat('Body / black sill',(.006,.0064,.0081),.325,.252,.168,.541,spec=.259),
        blue=mat('Hatch / roundel edge',(.00235,.175,.506),.536,.158,.28,.933),
        chrome=mat('Hatch / brightwork',(.428,.469,.533),.823,.209,.089,.314),
        mark=mat('Hatch / type badge',(.412,.51,.6),.591,.212,.156,.776),
        wiper=mat('Hatch / wiper',(.007,.009,.0131),.156,.311,.067,.147),
        signal=rear_optic('clear upper lens',(.34,.41,.512),.0126,.221,1.019,1.047),
        reverse=rear_optic('clear reversing lens',(.594,.661,.738),.0084,.855,.62,.665),
        reflector=rear_optic('lower red lens',(.662,.008,.0035),.0081,.863,.62,.665))

def boot_tree(m):
    from mathutils.bvhtree import BVHTree
    return BVHTree.FromPolygons([v.co.copy() for v in m.vertices],
                                [tuple(p.vertices) for p in m.polygons])

def guide_ends(mesh,cap):
    # The lamp guides include thin ribs which continue past the emitting
    # faces under the cover. Split the inner and outer ends at their seats
    # and assign those ribs the unlit housing material on both sides.
    bm=bmesh.new()
    bm.from_mesh(mesh)
    mesh.materials.append(cap)
    for side in (-1,1):
        for inner,h,slope in [(True,1.0005,.10),(False,1.084,.062)]:
            faces=[f for f in bm.faces if side*f.calc_center_median().y>0 and
                   (abs(f.calc_center_median().y)<.48)==inner]
            geom=faces+list({e for f in faces for e in f.edges})+list({v for f in faces for v in f.verts})
            bmesh.ops.bisect_plane(bm,geom=geom,dist=.000001,
                                   plane_co=(0,0,h),plane_no=(0,-side*slope,1))
            for face in bm.faces:
                p=face.calc_center_median()
                if side*p.y>0 and (abs(p.y)<.48)==inner and p.z>h+slope*abs(p.y):
                    face.material_index=len(mesh.materials)-1
    bm.to_mesh(mesh);bm.free();mesh.update()

def finish_tail(pieces,m,code,tail):
    if code in ('73','74'):
        guide_ends(m,tail['bowl'])
    elif code=='110_T' or code=='8_T_new':
        m.materials.append(tail['paint'])
        for f in m.polygons:
            x,y,z=f.center
            if x>1.627 and z<.820:
                f.material_index=len(m.materials)-1
    elif code=='100':
        m.materials.append(tail['under'])
        for f in m.polygons:
            if f.center.z<.336:f.material_index=len(m.materials)-1
    elif code=='103':
        # The full-length rocker insert shares a material with the blue
        # kidney rings in the donor. Keep it in place as black trim.
        m.materials.append(tail['sill'])
        for f in m.polygons:
            if f.center.z<.50:f.material_index=len(m.materials)-1
    elif code=='104':
        m.materials.append(tail['window'])
        for f in m.polygons:
            if f.center.x>1.37 and f.normal.x>.49:
                f.material_index=len(m.materials)-1
    elif code=='102':
        # The donor mounted its roundel ~3.5 mm behind the face of the
        # panel. Keep the factory UVs, crown and seat together as one part.
        for vertex in m.vertices:
            x,y,z=vertex.co
            if x>1.889 and abs(y)<.060 and .931<z<1.068:
                vertex.co.x+=.0101
            elif x>1.801 and .818<z<.925 and .417<abs(y)<.56:
                vertex.co.x+=.0095
        m.update()
        # Keep the eDrive characters separate from the tiny backing piece.
        adj={}
        for e in m.edges:
            a,b=e.vertices
            if m.vertices[a].co.x>1.81 and m.vertices[a].co.y<-.407:
                adj.setdefault(a,set()).add(b);adj.setdefault(b,set()).add(a)
        backing=set()
        while adj:
            group=set()
            todo=[next(iter(adj))]
            while todo:
                k=todo.pop()
                if k in group:continue
                group.add(k);todo.extend(adj.pop(k,()))
            if len(group)<180:
                ys=[m.vertices[i].co.y for i in group]
                if max(ys)-min(ys)>.059:backing.update(group)
        m.materials.append(tail['bezel'])
        m.materials.append(tail['mark'])
        for f in m.polygons:
            x,y,z=f.center
            if x>1.807 and .818<z<.925 and .417<abs(y)<.56:
                f.material_index=len(m.materials)-(2 if f.vertices[0] in backing else 1)
    elif code=='76_new':
        # Evaluate transmission haze as a smooth attribute on the cover
        # itself. No marks are painted onto the rendered frames.
        ref=boot_tree(pieces['73'])
        tmp=bmesh.new();tmp.from_mesh(m)
        bmesh.ops.subdivide_edges(tmp,edges=list(tmp.edges),cuts=5,use_grid_fill=True)
        tmp.to_mesh(m);tmp.free();m.update()
        data=m.attributes.new(name='Rear guide scatter',type='FLOAT',domain='POINT')
        for v in m.vertices:
            if abs(v.co.y)<.167:continue
            _,_,_,distance=ref.find_nearest(v.co-vec((.0185,0,0)))
            data.data[v.index].value=.097*math.exp(-(distance/.018)**2)+.024*math.exp(-(distance/.047)**2)
        for f in m.polygons:f.use_smooth=True

def tail_details(pieces,tail):
    cover=boot_tree(pieces['76_new'])
    def cast(tree,y,z):
        hit=tree.ray_cast(vec((2.138,y,z)),vec((-1,0,0)),.74)[0]
        if hit is None:raise RuntimeError('No glass at %.4f, %.4f'%(y,z))
        return hit.x
    def glass(y,z,offset):
        return (cast(cover,y,z)+offset,y,z)

    # Follow the actual convex face of the hatch instead of floating in
    # front of the number-plate lights on the bumper below it.
    for name,offset,rise,size,material in [
            ('shadow',.0002,-.001,.00745,'bezel'),
            ('inlay',.0019,0,.00643,'chrome'),
            ('lip',.005,.0032,.00114,'mark')]:
        points=[]
        for y in np.linspace(-.665,.665,205):
            points.append(glass(float(y),.8345+.0062*y*y+rise,offset))
        path('Hatch / waist '+name,points,size,tail[material])
    # The raised, domed centre of the factory badge sits just outside the
    # glass, on a dark gasket and a blue and polished metal bezel.
    for name,radius,offset,size,material in [
            ('shadow',.0507,.00157,.0035,'bezel'),('edge',.0464,.0044,.00254,'blue'),
            ('rim',.0427,.00585,.00121,'chrome')]:
        ringpoints=[]
        for a in np.linspace(0,2*pi,119,endpoint=False):
            yy=radius*math.cos(a);zz=1.00141+radius*math.sin(a)
            ringpoints.append(glass(yy,zz,offset))
        path('Hatch / badge '+name,ringpoints,size,tail[material],True)

    # Preserve the original aperture. Fit a faceted surface just behind
    # its outer pane where the donor's unlit, black lens used to sit.
    for side in (-1,1):
        def lens(u,v):
            y=.3156+.249*u
            bottom=curve(y,[(.3156,1.051),(.372,1.055),(.454,1.063),
                            (.497,1.0669),(.533,1.071),(.565,1.075)])
            top=curve(y,[(.3156,1.0515),(.328,1.068),(.341,1.081),(.353,1.083),
                         (.454,1.0925),(.533,1.10),(.565,1.103)])
            return glass(y*side,bottom+v*(top-bottom),-.0158+.00049*cos(u*2*pi*20))
        grid('Hatch / fluted upper lens',lens,168,8,tail['signal'],flip=side<0)
    # Narrow seal on the join between the rear windscreen and the lamp cover.
    top=[(0,1.1315),(.142,1.1323),(.24,1.13384),(.312,1.1372),(.369,1.1426),
         (.406,1.1481),(.445,1.1547),(.483,1.1624),(.539,1.1734),(.583,1.1798)]
    path('Hatch / glass reveal',[glass(float(y),curve(abs(y),top)-.0026,.0001)
                                 for y in np.linspace(-.581,.581,155)],.00189,tail['bezel'])
    # Fine conductors on the inside of the original convex rear window.
    window=boot_tree(pieces['104'])
    line=mat('Hatch / heater traces',(.083,.072,.063),.36,.358,.042,.25)
    for k in range(10):
        z=1.181+.0238*k
        extent=.454-.003*k
        path('Hatch / heated window',[(cast(window,y,z)-.00095,y,z)
              for y in np.linspace(-extent,extent,89)],.00048,line)
    # The original number plate is convex. Keep its mounting recess and
    # put a small rolled edge on the black blank.
    blank=boot_tree(pieces['113'])
    rim=mat('Hatch / blank edge',(.057,.067,.081),.36,.307,.076,.396)
    corners=[]
    for cy,cz,start in [(.243,.636,0),(-.247,.636,90),(-.247,.551,180),(.243,.551,270)]:
        for a in np.linspace(start,start+90,11):
            y=cy+.007*cos(radians(a));z=cz+.007*sin(radians(a))
            corners.append((y,z))
    pts=[]
    for i,(y,z) in enumerate(corners):
        yy,zz=corners[(i+1)%len(corners)]
        for t in np.linspace(0,1,1+int(math.hypot(y-yy,z-zz)*90),endpoint=False):
            u=y+(yy-y)*t;v=z+(zz-z)*t
            pts.append((cast(blank,u,v)+.0003,u,v))
    path('Hatch / plate surround',pts,.00191,rim,True)
    if args.sport:
        # Small slanted 's' in the same plane as the raised factory script.
        points=[(.579,.881),(.558,.881),(.553,.879),(.552,.875),
                (.554,.872),(.573,.868),(.575,.865),(.574,.861),
                (.570,.860),(.549,.860)]
        for i in range(3):
            points=([points[0]]+
                    [(u+(s-u)*t,v+(z-v)*t) for (u,v),(s,z) in zip(points,points[1:]) for t in (.25,.75)]+
                    [points[-1]])
        path('Hatch / Sport lettering',[glass(a,b,.00356) for a,b in points],.00337,tail['mark'])
