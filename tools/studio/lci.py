"""I01 facelift. Dimensions are in metres in the converted FBX coordinate system.
Keep the paired eyebrows, bonnet and arch seams of the original. Reform the
outer bumper skin and manufacture full-depth horizontal light assemblies.
"""
import bmesh

def smoothstep(x):
    x=clamp(x)
    return x*x*(3-2*x)

def apron(y,z):
    # The facelift has a wide crease under the kidneys and a second,
    # narrower shoulder just above the lower air inlet. Keep both flowing
    # around the fenders. A flat centre would break the studio highlights.
    u=abs(y)
    leg=curve(u,[(0,2.002),(.17,1.999),(.33,1.987),(.455,1.966),(.53,1.946),
                 (.613,1.918),(.676,1.891),(.729,1.861),(.759,1.838),(.78,1.803),(.798,1.741)])
    # Slightly higher shoulders on the outboard sides.
    h=z-.017*smoothstep((u-.29)/.40)
    roll=curve(h,[(.125,-.212),(.146,-.094),(.159,-.042),(.177,-.029),(.202,-.021),
                  (.222,-.018),(.243,-.014),(.309,-.003),(.337,.0005),(.368,-.002),
                  (.405,-.006),(.463,-.005),(.518,-.002),(.548,.0015),
                  (.570,.004),(.582,.004),(.606,-.009),(.627,-.026),
                  (.659,-.06),(.690,-.105),(.713,-.158)])
    # The crease dies before reaching the floating upright. The diffuser
    # undercut tapers gently into the outer corners.
    roll+=.0055*math.exp(-((h-.348)/.019)**2)*(1-smoothstep((u-.567)/.107))
    roll-=.005*smoothstep((u-.56)/.132)*smoothstep((.28-h)/.08)
    # Recess the outboard part of the horizontal lamp. Leave the outer
    # bumper proud of the opal, including when seen from across the nose.
    pocket=.0154*smoothstep((u-.529)/.165)*(1-smoothstep((u-.708)/.072))
    pocket*=smoothstep((z-.387)/.117)*(1-smoothstep((z-.557)/.091))
    if u>.69:
        # Sampled at the tangent of the existing wheel arch. Carry its
        # surface and slope across the seam so highlights turn the corner.
        corner=curve(z,[(.153,1.58),(.187,1.705),(.205,1.746),(.221,1.763),
                         (.245,1.777),(.266,1.786),(.308,1.804),(.344,1.814),
                         (.368,1.818),(.409,1.822),(.475,1.824),(.515,1.823),
                         (.555,1.820),(.58,1.815),(.595,1.810),(.612,1.802),
                         (.64,1.784),(.672,1.759),(.70,1.729),(.718,1.689)])
        slope=1.17+.30*smoothstep((z-.54)/.07)+.14*smoothstep((.37-z)/.1)
        delta=u-.78
        edge=corner-slope*delta-7.8*delta*delta-.014*smoothstep((u-.786)/.025)
        mix=smoothstep((u-.69)/.099)
        return -((leg+roll)*(1-mix)+mix*edge)+pocket
    return -(leg+roll)+pocket

def shape(m,code,electric,ink,silver,graphite,rail,handle,well):
    # Delete the predecessor's reflector bowls, clear circular lenses
    # and position-light internals only. Retain all rear optical parts.
    if code in ('81','95','102','161'):
        bm=bmesh.new()
        bm.from_mesh(m)
        dead=[f for f in bm.faces if all(v.co.x<-1.6 and v.co.z<.68 for v in f.verts)]
        bmesh.ops.delete(bm,geom=dead,context='FACES')
        if code=='161':
            # A second, small position lamp lens on the early car crosses
            # the top of the new guide. Remove just the two independent
            # inserts. The main cover and mirror indicators must remain.
            pending={v for v in bm.verts if v.co.x<-1.79 and .46<abs(v.co.y)<.53
                     and .793<v.co.z<.844}
            inserts=set()
            while pending:
                todo=[pending.pop()];island=set(todo)
                while todo:
                    v=todo.pop()
                    for edge in v.link_edges:
                        other=edge.other_vert(v)
                        if other not in island:
                            island.add(other)
                            todo.append(other)
                pending-=island
                if len(island)==17:inserts.update(island)
            if len(inserts)!=34:raise ValueError('Unexpected lens insert topology')
            bmesh.ops.delete(bm,geom=list(inserts),context='VERTS')
        bm.to_mesh(m);bm.free()
    if code=='161':
        lamp_assembly(m)
    if code=='102':
        # Flush washer jets on the black bonnet.
        for v in m.vertices:
            if -1.56<v.co.x<-1.5 and .24<abs(v.co.y)<.29 and 1.00<v.co.z<1.05:
                v.co.z-=.023
    if code=='110_T':
        # The antenna base and mast are two loose islands in the same
        # object as the roof. Remove just those islands, leaving the carbon
        # roof intact. Check the count to catch changes to the source FBX.
        bm=bmesh.new()
        bm.from_mesh(m)
        dead={v for v in bm.verts if v.co.x>.96 and abs(v.co.y)<.10
              and v.co.z>1.575 and v.co.x<1.32}
        todo=list(dead)
        while todo:
            v=todo.pop()
            for edge in v.link_edges:
                other=edge.other_vert(v)
                if other not in dead:
                    dead.add(other)
                    todo.append(other)
        if len(dead)!=430:
            raise ValueError('Antenna islands have changed: %s vertices'%len(dead))
        bmesh.ops.delete(bm,geom=list(dead),context='VERTS')
        bm.to_mesh(m);bm.free()
    if code=='8_T_new':
        # Two 35 mm parking sensors used 41,472 triangles. Replace those
        # minute details with turned caps at the true locations.
        bm=bmesh.new();bm.from_mesh(m)
        dead=[f for f in bm.faces if all(v.co.x<-1.83 and abs(v.co.y)>.63 and v.co.z<.4 for v in f.verts)]
        bmesh.ops.delete(bm,geom=dead,context='FACES')
        bm.to_mesh(m);bm.free()
    if code in ('8_T_new_2','8_T_new_3','110_T','8_T_new','102','8','168','169','172'):
        # New material breaks follow panel boundaries in the supplied skin.
        m.materials.append(ink)
        m.materials.append(electric)
        m.materials.append(silver)
        m.materials.append(graphite)
        m.materials.append(rail)
        m.materials.append(handle)
        m.materials.append(well)
        for face in m.polygons:
            x,y,h=face.center;y=abs(y)
            if code in ('8','168','169','172'):
                if abs(face.normal.y)<.45 or y<.819:face.material_index=1
            if code=='8_T_new_3' and h>.98:face.material_index=5
            if code=='8_T_new_2' and h>1.30:face.material_index=5
            if code=='8_T_new' and .045<x<.292 and .883<h<.94 and y>.84:
                face.material_index=6
            if code=='110_T':
                if x<-1.63 and h<.68:face.material_index=4
                if x<-1.65 and h>.38 and h<.68 and y>.484:face.material_index=2
            if code=='102' and x>1.85 and h>.8 and y>.38:face.material_index=3
    if code in ('8_T_new_3','110_T','8_T_new','102','103'):
        # Set the original skin back under the new apron. Preserve the wing
        # edges, wheel liners, sensors behind the fascia and mounting returns.
        for pt in m.vertices:
            x,y,z=pt.co
            if x>-1.66 or z>.693 or abs(y)>.788:continue
            weight=smoothstep((.788-abs(y))/.071)*smoothstep((.693-z)/.059)
            weight*=smoothstep((z-.142)/.064)*smoothstep((-x-1.66)/.096)
            target=-1.728 if z<.343 and abs(y)<.464 else apron(y,z)+.062
            pt.co.x=x+weight*max(0,target-x)
        m.update()

def optics(electric,ink,polished,ivory,ivoryoff,silver):
    lamps=light_materials()
    shadow=mat('Intake cavity',(.0012,.0018,.0023),.045,.71,spec=.13)
    slat=mat('Active cooling louvre',(.019,.024,.03),.44,.302,.21,.264)
    bevel=mat('Satin blade return',(.038,.043,.058),.58,.273,.08,.67)
    # Soft sheen on the two long ridgelines. The sides keep their true
    # studio reflection and the apron picks up two restrained edge lights.
    finish=electric.copy()
    finish.name='Imperial blue / front apron'
    nodes=finish.node_tree.nodes
    links=finish.node_tree.links
    paint=nodes.get('Principled BSDF')
    paint.inputs['Metallic'].default_value=.83
    paint.inputs['Roughness'].default_value=.108
    paint.inputs['Coat Weight'].default_value=.017
    paint.inputs['Coat Roughness'].default_value=.125
    pos=nodes.new('ShaderNodeNewGeometry')
    coords=nodes.new('ShaderNodeSeparateXYZ')
    links.new(pos.outputs['Position'],coords.inputs[0])
    abs_y=nodes.new('ShaderNodeMath');abs_y.operation='ABSOLUTE'
    links.new(coords.outputs[1],abs_y.inputs[0])
    edges=nodes.new('ShaderNodeMapRange')
    edges.inputs[1].default_value=.33;edges.inputs[2].default_value=.733
    edges.inputs[3].default_value=0;edges.inputs[4].default_value=.024
    links.new(abs_y.outputs[0],edges.inputs[0])
    corrected=nodes.new('ShaderNodeMath');corrected.operation='SUBTRACT'
    links.new(coords.outputs[2],corrected.inputs[0]);links.new(edges.outputs[0],corrected.inputs[1])
    lines=nodes.new('ShaderNodeValToRGB')
    links.new(corrected.outputs[0],lines.inputs[0])
    ramp=lines.color_ramp
    ramp.elements.remove(ramp.elements[1])
    for i,(p,b) in enumerate([(.218,.002),(.307,.006),(.323,.009),(.325,.494),
                              (.334,.169),(.35,.084),(.361,.034),(.399,.016),(.446,.009),
                              (.497,.004),(.55,.003),(.566,.016),(.57,.022),(.572,.689),
                              (.574,.257),(.589,.119),(.61,.075),(.657,.048),(.684,.014)]):
        e=ramp.elements.new(p) if i else ramp.elements[0]
        e.color=(b*.047,b*.251,b*1.289,1)
    shoulder=nodes.new('ShaderNodeMapRange')
    shoulder.inputs[1].default_value=.663;shoulder.inputs[2].default_value=.779
    links.new(abs_y.outputs[0],shoulder.inputs[0])
    mix=nodes.new('ShaderNodeMixRGB')
    links.new(shoulder.outputs[0],mix.inputs[0])
    # Accent at the two outer returns. The middle of the bumper is in
    # shade under the grille and the number plate.
    corner=nodes.new('ShaderNodeMapRange')
    corner.inputs[1].default_value=.10;corner.inputs[2].default_value=.622
    corner.inputs[3].default_value=.51;corner.inputs[4].default_value=1.61
    links.new(abs_y.outputs[0],corner.inputs[0])
    edgeLight=nodes.new('ShaderNodeVectorMath');edgeLight.operation='SCALE'
    links.new(lines.outputs[0],edgeLight.inputs[0]);links.new(corner.outputs[0],edgeLight.inputs['Scale'])
    links.new(edgeLight.outputs[0],mix.inputs[1])
    links.new(paint.inputs['Emission Color'].links[0].from_socket,mix.inputs[2])
    # Soft vertical strip reflected across the return of the bumper. Use
    # the viewing angle of the surface so that this moves with the camera.
    dot=nodes.new('ShaderNodeVectorMath');dot.operation='DOT_PRODUCT'
    links.new(pos.outputs['Normal'],dot.inputs[0]);links.new(pos.outputs['Incoming'],dot.inputs[1])
    cosine=nodes.new('ShaderNodeMath');cosine.operation='ABSOLUTE'
    links.new(dot.outputs[1],cosine.inputs[0])
    card=nodes.new('ShaderNodeValToRGB')
    links.new(cosine.outputs[0],card.inputs[0])
    r=card.color_ramp;r.elements.remove(r.elements[1])
    for i,(t,level) in enumerate([(0,.003),(.076,.01),(.19,.024),(.263,.18),
                                 (.294,.538),(.315,.223),(.423,.081),(.51,.052),(.63,.0)]):
        e=r.elements.new(t) if i else r.elements[0]
        e.color=(level*.735,level*.82,level,1)
    # Darker reflection below the lamps extends up around the tip of
    # the leading crease, with a small crisp specular return at its top.
    light=nodes.new('ShaderNodeValToRGB')
    links.new(corrected.outputs[0],light.inputs[0])
    r=light.color_ramp;r.elements.remove(r.elements[1])
    for i,(t,b) in enumerate([(0,.13),(.315,.192),(.391,.606),(.457,.442),
            (.532,.189),(.557,.11),(.568,.189),(.576,1.),(.623,.96),(.665,.603),(.705,.193)]):
        e=r.elements.new(t) if i else r.elements[0]
        e.color=(b,b,b,1)
    overlay=nodes.new('ShaderNodeMixRGB');overlay.blend_type='ADD'
    # Keep the centre clear even when the strip is seen at a grazing angle.
    amount=nodes.new('ShaderNodeMath');amount.operation='MULTIPLY'
    falloff=nodes.new('ShaderNodeMapRange')
    falloff.inputs[1].default_value=.171;falloff.inputs[2].default_value=.684
    links.new(abs_y.outputs[0],falloff.inputs[0])
    links.new(light.outputs[0],amount.inputs[0]);links.new(falloff.outputs[0],amount.inputs[1])
    links.new(amount.outputs[0],overlay.inputs[0])
    links.new(mix.outputs[0],overlay.inputs[1]);links.new(card.outputs[0],overlay.inputs[2])
    links.new(overlay.outputs[0],paint.inputs['Emission Color'])
    paint.inputs['Emission Strength'].default_value=.94
    def panel(y,z,offset=0):return (apron(y,z)-offset,y,z)
    # Three continuously curved surfaces form a real opening with a swept,
    # recessed lip and two horizontal cooling vanes in the throat.
    z0,z1=.221,.348
    def halfwidth(z):
        return curve(z,[(.221,.453),(.231,.449),(.255,.428),(.31,.384),(.341,.347),(.348,.321)])
    grid('Lower spoiler',lambda u,v:panel((u*2-1)*.805,.123+v*(z0-.123)),194,36,graphite,flip=True)
    grid('Painted apron',lambda u,v:panel((u*2-1)*.805,z1+v*(.709-z1)),212,142,finish,flip=True)
    for side in [-1,1]:
        def edgepos(v):
            z=z0+v*(z1-z0)
            return halfwidth(z),z
        def wing(u,v):
            y,z=edgepos(v)
            return panel(side*(y+(.805-y)*u),z)
        grid('Painted chin',wing,83,44,finish,flip=side>0)
        def edgepoint(u):
            if u<.36:return .321*u/.36,z1
            if u<.55:return edgepos(1-(u-.36)/.19)
            return (.453*(1-u)/.45),z0
        def scoop(u,v):
            y,z=edgepoint(u)
            factor=1-.086*smoothstep(v/.41)-.11*v
            inset=curve(v,[(0,.002),(.087,.004),(.12,.001),(.36,-.029),(.75,-.076),(1,-.111)])
            return (apron(y,z)-inset,side*y*factor,.278+(z-.278)*factor)
        grid('Intake surround',scoop,180,27,graphite,flip=side<0)
        path('Inlet rolled edge',[scoop(i/171,.094) for i in range(172)],.003,
             slat)
        def shroud(u,v):
            y,z=edgepos(v)
            return (apron(y,z)+.101,side*y*u,z)
        grid('Air inlet',shroud,42,12,shadow,flip=side>0)
        def frame(u,v):
            y,z=edgepoint(u*.57)
            y*=.853-.06*v
            z=.278+(z-.278)*(.661-.172*v)
            return panel(side*y,z,-.031-.008*sin(pi*v))
        grid('Raised intake blade',frame,116,9,slat,flip=side<0)
        path('Inner blade bevel',[frame(i/115,0) for i in range(116)],.0025,bronze)
        for k in range(2):
            def vane(u,v):
                y=side*(.365-.029*k)*u
                return panel(y,.245+k*.026+v*.011,-.047-.021*v)
            grid('Cooling vane',vane,51,6,slat,flip=side>0)
            path('Louvre leading edge',[vane(i/47,0) for i in range(48)],.0024,bevel)
        tip=housing(side,lamps)
        def crease(u):
            y=.26+u*(abs(tip[1])-.26)
            h=curve(u,[(0,.417),(.288,.417),(.433,.422),(.801,.496),(1,tip[2])])
            return panel(side*y,h,.0007)
        path('Bumper break',[crease(i/52) for i in range(53)],.0018,ink)
        # Visible projector and lens glints sit behind the clear main lens.
        axis=vec((-.80,.58*side,.052)).normalized()
        focus=vec((-1.714,.617*side,.814))
        tangent=vec((.58,.80*side,0))
        up=vec((0,0,1))
        def opticring(name,r,d,m):
            path(name,[focus+r*(tangent*cos(j*math.pi/42)+up*sin(j*math.pi/42)) for j in range(84)],d,m,True)
        opticring('Projector seat',.041,.005,piano)
        opticring('Projector bezel',.035,.0026,bronze)
        opticring('Projector glass',.027,.00175,bronze)
        ball('Fresnel lens',focus-axis*.009,(.024,.024,.027),carbon)
        # Two short reflections on the outer quarter of the projector rim.
        for r,depth,start,end in [(.0305,.00125,.178,.887),(.0358,.00105,.464,1.014)]:
            path('Projector reflection',[focus+axis*.0055+r*(tangent*cos(a)+up*sin(a))
                    for a in np.linspace(start,end,32)],depth,polished)
        ball('Projector glint',focus+axis*.015+vec((0,0,.012)),(.0018,.0018,.0018),bronze)
    # One swept, dark housing. The lower skirt extends into the sloping
    # roof and holds the seal down all the way to the blunt trailing end.
    def fin(u,v):
        a=pi*2*v
        h=curve(u,[(0,.0005),(.16,.031),(.36,.073),(.61,.126),(.83,.136),
                   (.925,.132),(.978,.112),(.997,.051),(1,.0005)])
        width=.041*pow(max(0.,sin(pi*u)),.487)
        bottom=1.521-.039*u
        return (1.166+.246*u,width*cos(a)*(.92-.33*sin(a)),bottom+h*(.45+.55*sin(a)))
    grid('Roof antenna',fin,82,36,ink)

def panel_edges(pieces):
    """Catch the light on the individual panel returns of the supplied skin.

    The split lines are measured down the original door/fender edges. Sample
    the exterior at either side of each gap to place the fine rolled edge.
    Exclude handles and wheels from the surface used by the ray tests.
    """
    from mathutils.bvhtree import BVHTree
    gap=mat('Panel joint',(.00033,.00064,.002),.12,.44,spec=.056)
    glint=mat('Panel return',(.024,.065,.148),.63,.192,.09,.521,spec=.18)
    wing=mat('Wing return',(.078,.158,.304),.68,.11,.092,.681,spec=.17)
    shoulder=mat('Blue waist return',(.123,.193,.315),.62,.158,.065,.764,spec=.23)
    seams=[
        ('Front door',[(.285,-.798),(.37,-.810),(.54,-.832),(.686,-.845),
                       (.777,-.846),(.855,-.841),(.93,-.829),(1.006,-.803)]),
        ('Coach door',[(.365,.209),(.53,.255),(.732,.309),(.869,.338),(.954,.357),(1.007,.367)]),
        ('Rear quarter',[(.416,.795),(.546,.847),(.719,.901),(.819,.921),
                         (.954,.933),(1.011,.930),(1.067,.915)])]
    for side in [-1,1]:
        # The front joint initially runs almost horizontally before it
        # turns down the wing. Use arc stations on this one instead of z.
        front=[(-1.645,.713,.7866),(-1.648,.729,.7873),(-1.648,.741,.7841),
             (-1.646,.757,.7791),(-1.645,.771,.7747),(-1.642,.778,.7713),
             (-1.638,.785,.7666),(-1.631,.799,.7564),(-1.622,.813,.7454),
             (-1.611,.827,.7331),(-1.599,.841,.7201),(-1.586,.855,.7063),
             (-1.578,.862,.6984),(-1.569,.867,.689),(-1.547,.868,.668)]
        joint=[vec((x-.0006,side*y,z+.00068)) for x,y,z in front]
        for _ in range(3):
            joint=[joint[0]]+[a.lerp(b,t) for a,b in zip(joint,joint[1:]) for t in (.2,.8)]+[joint[-1]]
        path('Wing / gap',joint,.00196,gap)
        path('Wing / bevel',[p+vec((.0006,0,.003)) for p in joint],.00101,wing)
        vertices=[];faces=[]
        for code in ('8_T_new_3','8_T_new','8_T_new_2','8_T_st' if side<0 else '8_T_st001'):
            body=pieces[code]
            offset=len(vertices)
            vertices.extend(v.co.copy() for v in body.vertices)
            faces.extend(tuple(offset+i for i in face.vertices) for face in body.polygons
                if .566<side*face.center.y<.882 and face.center.z<1.208)
        shell=BVHTree.FromPolygons(vertices,faces)
        # A highlight on the paint just below the side glass, following the
        # change in height at the rear door. The window rail stays black.
        heights=[(.392,.999),(.565,1.005),(.702,1.014),(.789,1.029),(.879,1.058),
                 (.92,1.074),(.982,1.102),(1.106,1.153),(1.168,1.167),
                 (1.29,1.177),(1.541,1.183),(1.697,1.184)]
        edge=[]
        for x in np.linspace(.396,1.664,152):
            z=curve(x,heights)-.006
            hit,_,_,_=shell.ray_cast(vec((x,side*1.14,z)),vec((0,-side,0)),.592)
            if hit is not None:edge.append(hit+vec((0,side*.0007,0)))
        if len(edge)<144:raise ValueError('Rear window edge missing')
        for _ in range(3):
            edge=[edge[0]]+[(a+2*b+c)*.25 for a,b,c in zip(edge,edge[1:],edge[2:])]+[edge[-1]]
        ob=path('Body / rear shoulder',edge,.00244,shoulder)
        for p in ob.data.splines[0].points:
            p.radius=smoothstep((p.co.x-.393)/.083)*smoothstep((1.661-p.co.x)/.43)
        for name,rail in seams:
            line=[]
            for z in np.linspace(rail[0][0],rail[-1][0],76):
                x=curve(z,rail)
                ends=[]
                for dx in (-.009,-.005,.005,.009):
                    hit,_,_,_=shell.ray_cast(vec((x+dx,side*1.14,z)),vec((0,-side,0)),.49)
                    if hit is not None:ends.append(abs(hit.y))
                if not ends:continue
                y=side*(max(ends)+.00092)
                line.append(vec((x,y,z)))
            if len(line)<68:raise ValueError('Incomplete panel joint '+name)
            for _ in range(2):
                line=[line[0]]+[(a+2*b+c)*.25 for a,b,c in zip(line,line[1:],line[2:])]+[line[-1]]
            path(name+' / gap',line,.00182,gap)
            path(name+' / bevel',[p+vec((.00255,0,0)) for p in line],.00098,glint)
