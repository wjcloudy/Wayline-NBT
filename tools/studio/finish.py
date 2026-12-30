"""Physical studio materials and a drafting plane for individual lamp sections."""
# Reference camera (focal length and principal point in artwork pixels).
REF_A=radians(54)
REF_B=radians(1.5)
REF_D=16.2
REF_F=8099.5
REF_U,REF_V=942.1,437.67

def reference_ray(px,py,x):
    """Intersect a designer's mark with a chosen depth in the lamp bowl."""
    u=(px-REF_U)/REF_F
    v=(REF_V-py)/REF_F
    s,c=sin(REF_A),cos(REF_A)
    h,l=sin(REF_B),cos(REF_B)
    k=(v*REF_D-(h-v*l)*s*x)/(l+v*h)
    m=(h-v*l)*c/(l+v*h)
    y=(u*(REF_D+l*s*x-h*k)-c*x)/(s+u*(l*c+h*m))
    return y,.79+k+m*y

def paint_light(m,body):
    """Use the same physical paint and light gradients throughout the orbit."""
    n=m.node_tree.nodes
    link=m.node_tree.links.new
    surface=n.get('Principled BSDF')
    dest=surface.inputs['Emission Color']
    base=dest.links[0].from_socket
    geo=n.new('ShaderNodeNewGeometry')
    xyz=n.new('ShaderNodeSeparateXYZ')
    link(geo.outputs['Position'],xyz.inputs[0])
    x,y,z=xyz.outputs
    def wire(src,d):
        if hasattr(src,'node'):link(src,d)
        else:d.default_value=src
    def ar(op,a,b=0.):
        g=n.new('ShaderNodeMath');g.operation=op
        wire(a,g.inputs[0]);wire(b,g.inputs[1]);return g.outputs[0]
    def remap(o,a,b,c=0,d=1):
        r=n.new('ShaderNodeMapRange')
        link(o,r.inputs[0])
        for index,value in enumerate([a,b,c,d]):r.inputs[index+1].default_value=value
        return r.outputs[0]
    def paint(o,colors):
        g=n.new('ShaderNodeValToRGB')
        link(o,g.inputs[0]);r=g.color_ramp
        r.elements.remove(r.elements[1])
        for i,(t,rgb) in enumerate(colors):
            e=r.elements.new(t) if i else r.elements[0]
            e.position=t
            e.color=(*[(col/255.)**2.18 for col in bytes.fromhex(rgb)],1)
        return g.outputs[0]
    def blend(a,b,f):
        mix=n.new('ShaderNodeMixRGB')
        for src,d in zip([f,a,b],mix.inputs):wire(src,d)
        return mix.outputs[0]
    u=ar('ABSOLUTE',y)
    def add(a,b):return ar('ADD',a,b)
    def sub(a,b):return ar('SUBTRACT',a,b)
    def mul(a,b):return ar('MULTIPLY',a,b)
    def dist(a,b):return ar('SQRT',add(mul(a,a),mul(b,b)))
    normals=n.new('ShaderNodeSeparateXYZ')
    link(geo.outputs['Normal'],normals.inputs[0])
    nx,ny,nz=normals.outputs
    view=n.new('ShaderNodeSeparateXYZ')
    link(geo.outputs['Incoming'],view.inputs[0])
    ix,iy,iz=view.outputs
    spec=n.new('ShaderNodeSeparateXYZ')
    link(n.new('ShaderNodeTexCoord').outputs['Reflection'],spec.inputs[0])
    rx,ry,rz=spec.outputs
    if body:
        # A sharp shoulder and a wider, softer lower reflection that dies
        # into each wheel arch. Its height follows the rising waistline.
        height=ar('SUBTRACT',z,remap(x,-.95,.88,-.034,.052))
        sides=paint(height,[(0,'00020e'),(.318,'010714'),(.362,'020b1d'),
            (.368,'0a1324'),(.372,'253958'),(.379,'1e3256'),(.404,'102349'),
            (.425,'081936'),(.449,'010a1d'),(.49,'00081a'),(.495,'19243b'),
            (.56,'121b2f'),(.63,'050e1d'),(.69,'010619'),(.755,'00081d'),
            (.756,'04102a'),(.81,'011035'),(.893,'010d2d'),(.902,'011337'),
            (.904,'a9d1ff'),(.908,'618edb'),(.927,'355490'),(.986,'1a2c57'),(1,'1b2d53')])
        window=ar('MULTIPLY',remap(u,.651,.795),remap(x,-1.157,-.741))
        window=ar('MULTIPLY',window,remap(x,1.876,1.135))
        sides=blend(base,sides,ar('MULTIPLY',window,.961))
        # A wider white softbox rises at either end of the flanks.
        side=ar('ABSOLUTE',ar('SUBTRACT',x,.095))
        end=ar('MULTIPLY',remap(u,.61,.83),remap(side,.618,1.05))
        relative=ar('SUBTRACT',z,remap(x,-1.52,1.7,-.03,.074))
        flank=paint(relative,[(0,'030715'),(.41,'01081c'),(.612,'000b1e'),
               (.741,'020a18'),(.772,'031332'),(.803,'0a2452'),(.823,'193967'),
               (.859,'1a3879'),(.904,'091e49'),(.96,'061636'),(1,'0d2050')])
        finish=blend(sides,flank,mul(mul(end,.416),remap(z,1.069,.82)))
        # A shaped strip box on the rolled wings. The upper return catches
        # the bright edge of the card. The vertical lip reflects the floor.
        front=remap(x,-.63,-1.1)
        rear=remap(x,.65,1.08)
        offset=sub(ar('ABSOLUTE',x),1.286)
        r=dist(offset,sub(z,.354))
        rise=add(mul(.077,mul(offset,offset)),mul(offset,.041))
        outer=add(.439,add(rise,mul(.009,rear)))
        elevation=sub(r,outer)
        glint=paint(remap(elevation,-.10,.25),[
             (0,'010413'),(.17,'010820'),(.259,'031035'),(.28,'102b5a'),
             (.285,'e6f3ff'),(.291,'8fb8ff'),(.347,'4a77c3'),
             (.451,'1c428d'),(.618,'092155'),(.829,'031137'),(1,'020d25')])
        angle=add(add(x,mul(-1.46,z)),mul(sub(ix,-.775),.17))
        # The front strip ends before the door. The rear quarter reflects
        # a separate, taller card rather than an arc around the tyre.
        cutoff=remap(angle,-2.288,-2.397)
        strength=mul(mul(remap(z,.5,.738),remap(u,.629,.774)),
                     mul(remap(elevation,.319,.143),front))
        gloss=mul(strength,add(.018,mul(.982,cutoff)))
        top=blend(finish,glint,gloss)
        # Deepen the shadow on the lip below each reflection, including
        # the end facing the lamp. The rim stays under the actual arch.
        amount=mul(mul(strength,remap(elevation,.0,-.012)),.83)
        finish=blend(top,(.0001,.0029,.0185,1),amount)
        # The narrow studio strip reflects across the LCI crease and
        # dies away where the painted bumper meets the wheel arch.
        light=sub(z,add(.566,mul(.076,remap(u,.685,.863))))
        rise=paint(remap(light,-.154,.208),[(0,'010517'),(.336,'010b21'),
                (.415,'062053'),(.423,'1c4196'),(.429,'e7f6ff'),
                (.448,'98baff'),(.509,'436dbe'),(.633,'1b407e'),
                (.827,'071940'),(1,'031539')])
        outer=mul(mul(remap(x,-1.625,-1.739),remap(u,.638,.788)),remap(z,.793,.655))
        finish=blend(finish,rise,mul(outer,remap(z,.248,.513)))
        # Continue the crest around the C pillar as the back window rises.
        rear_card=paint(remap(height,.764,1.164),[
                 (0,'061329'),(.298,'031434'),(.391,'0b1a3c'),(.40,'7398d5'),
                 (.47,'365694'),(.685,'1c315c'),(.755,'142346'),(.862,'263758'),
                 (.875,'334461'),(.897,'232d46'),(1,'070d17')])
        rear_weight=mul(remap(x,.896,1.231),remap(u,.603,.733))
        finish=blend(finish,rear_card,mul(mul(rear_weight,.816),remap(z,.901,1.034)))
        # A short vertical softbox reflected in the rolled rear quarter.
        # It falls off as the metal turns in at the tail and it moves with
        # the viewer. No circular ramp or hard diagonal cut across the paint.
        def feather(value,a,b):
            t=remap(value,a,b)
            return mul(mul(t,t),sub(3,mul(2,t)))
        across=add(x,add(mul(.071,ix),mul(1.54,sub(z,.863))))
        reach=mul(feather(across,.829,1.378),feather(across,1.898,1.424))
        roll=mul(feather(nz,.027,.41),feather(nx,.402,.116))
        softbox=paint(remap(add(z,mul(.152,sub(x,1.33))),.642,.999),[
                (0,'030917'),(.24,'142959'),(.456,'567db9'),(.54,'41629f'),
                (.738,'234276'),(.88,'172d5a'),(1,'061535')])
        extent=mul(feather(z,.609,.817),feather(z,.987,.902))
        weight=mul(mul(extent,reach),mul(roll,remap(u,.7,.82)))
        finish=blend(finish,softbox,mul(weight,remap(ix,-.778,.819,.79,.48)))
        # The pressed pull pocket interrupts the reflected light.
        # A continuous falloff here avoids a blocky edge on the recess.
        dx=ar('MULTIPLY',ar('SUBTRACT',x,.145),10.64)
        dz=ar('MULTIPLY',ar('SUBTRACT',z,.910),18.52)
        footprint=ar('ADD',ar('MULTIPLY',dx,dx),ar('MULTIPLY',dz,dz))
        cup=ar('MULTIPLY',remap(footprint,.945,.63),remap(u,.81,.849))
        clear=blend(finish,(.00056,.0017,.0057,1),cup)
        link(clear,dest)
        surface.inputs['Emission Strength'].default_value=.881
        # A sharp shoulder should not become a broad grey veil on the
        # vertical door panels when they also catch the main sky strip.
        link(sub(.19,mul(.166,window)),surface.inputs['Coat Weight'])
    else:
        # Model a soft overhead reflection on the black bonnet, split by
        # the centre crease. Preserve the roof and drivetrain materials.
        # Large diffuse light to one side, with a narrow dark flag down
        # the centre. The brighter edge moves with the view in the gloss.
        across=mul(mul(y,iy),-1.4)
        soft=remap(add(x,mul(.269,across)),-1.966,-1.227)
        band=paint(soft,[(0,'171c29'),(.109,'0b101a'),(.294,'11151c'),
             (.39,'12161c'),(.504,'1b1f28'),(.623,'343947'),(.761,'525969'),
             (.925,'9199a8'),(1,'bfc5d2')])
        strength=mul(remap(x,-1.177,-1.346),remap(z,.791,.844))
        strength=mul(strength,remap(u,.819,.738))
        stripe=remap(u,.074,.076,.017,1.)
        card=blend((.0016,.002,.0035,1),band,stripe)
        # Inclined light card on the side return of the black bonnet.
        # Follow its folded edge upwards from the pair of grilles.
        edge=add(u,mul(-1.845,sub(z,.9)))
        edge=add(edge,mul(add(ix,.773),.101))
        flag=paint(remap(edge,.302,.745),[(0,'0c0f16'),(.253,'10151e'),
                    (.359,'181c25'),(.37,'242a31'),(.375,'e4ebff'),
                    (.382,'333946'),(.471,'3d4452'),(.565,'252b38'),
                    (.615,'0b0e14'),(.8,'090b12'),(1,'02060d')])
        card=blend(card,flag,mul(mul(remap(edge,.303,.456),remap(across,.11,-.094)),
                                 remap(u,.36,.539)))
        brow=add(.827,mul(.246,add(x,1.82)))
        graphite=paint(remap(u,.375,.754),[(0,'171921'),(.234,'222735'),(.674,'4b5160'),
                               (.699,'262c35'),(.83,'11141a'),(1,'07090e')])
        card=blend(card,graphite,mul(mul(remap(sub(z,brow),.073,.014),
                               remap(u,.317,.45)),remap(across,-.024,-.29)))
        # Narrow highlight on the convex far corner, above the lens.
        roll=add(across,mul(-1.018,sub(z,.882)))
        rim=paint(remap(roll,.44,.661),[(0,'121621'),(.267,'262d3b'),(.445,'485063'),
                (.599,'8995aa'),(.648,'f2f6ff'),(.678,'8b9ab1'),(.789,'0a0d16'),(1,'06070d')])
        card=blend(card,rim,mul(remap(roll,.414,.512),remap(z,.997,.90)))
        finish=blend(base,card,strength)
        # Crisp edge on the roof and the mirror cap, without bright trim.
        steel=paint(remap(rz,.468,1),[(0,'000106'),(.585,'10141d'),
                   (.793,'464f65'),(.92,'94a1b6'),(.961,'eef6ff'),(1,'171d26')])
        trim=mul(remap(z,1.024,1.076),remap(u,.76,.90))
        trim=add(trim,mul(remap(z,1.440,1.564),.574))
        finish=blend(finish,steel,trim)
        link(finish,dest)
        link(add(.144,add(mul(.799,strength),mul(trim,.565))),surface.inputs['Emission Strength'])
        # Vary the lacquer facing the overhead softbox. The centre strip
        # reflects a black flag rather than the light behind it.
        strength=mul(strength,remap(u,.80,.681))
        # A black flag between the roof strip and the hood suppresses the
        # second, ghost reflection of the bright strip seen in the windshield.
        reflection=n.new('ShaderNodeMixShader')
        emission=n.new('ShaderNodeEmission')
        link(card,emission.inputs[0])
        link(mul(strength,.893),reflection.inputs[0])
        link(surface.outputs[0],reflection.inputs[1]);link(emission.outputs[0],reflection.inputs[2])
        link(reflection.outputs[0],n.get('Material Output').inputs[0])
        finish=blend((.00064,.001,.0026,1),(.00035,.00055,.00116,1),strength)
        link(finish,surface.inputs['Base Color'])
        coat=mul(.113,sub(1,mul(.995,strength)))
        link(coat,surface.inputs['Coat Weight'])
        link(add(.006,mul(.19,sub(1,strength))),surface.inputs['Specular IOR Level'])
def handle_light(m):
    # Specular cut on the upward-facing edge of the factory handle.
    n=m.node_tree.nodes;link=m.node_tree.links.new
    split=n.new('ShaderNodeSeparateXYZ')
    link(n.new('ShaderNodeNewGeometry').outputs['Normal'],split.inputs[0])
    slope=n.new('ShaderNodeMapRange')
    slope.inputs['From Min'].default_value=-1
    slope.inputs['From Max'].default_value=1
    link(split.outputs[2],slope.inputs[0])
    light=n.new('ShaderNodeValToRGB')
    ramp=light.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,amount) in enumerate([(0,.006),(.47,.028),(.58,.125),(.66,.624),(.72,.254),(.935,.102),(1,.065)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(amount*.173,amount*.445,amount,1)
    b=n.get('Principled BSDF')
    link(slope.outputs[0],light.inputs[0]);link(light.outputs[0],b.inputs['Emission Color'])
    b.inputs['Emission Strength'].default_value=.91

def grille_light(m):
    n=m.node_tree.nodes;wire=m.node_tree.links.new
    b=n.get('Principled BSDF')
    comp=n.new('ShaderNodeSeparateXYZ');wire(n.new('ShaderNodeNewGeometry').outputs['Position'],comp.inputs[0])
    sky=n.new('ShaderNodeValToRGB');wire(comp.outputs[2],sky.inputs[0])
    ramp=sky.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,level) in enumerate([(.699,.002),(.706,.006),(.71,.019),(.713,.736),(.716,.35),
                       (.719,.015),(.737,.062),(.774,.266),(.808,.101),(.824,.036),
                       (.833,.012),(.839,.453),(.847,.839),(.853,.908),(.858,.023)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(.88*level,.934*level,level,1)
    # The turned outer edge picks up the floor and a second ceiling card.
    # Dark in between, especially along the lower return.
    normal=n.new('ShaderNodeSeparateXYZ')
    wire(n.new('ShaderNodeNewGeometry').outputs['Normal'],normal.inputs[0])
    bevel=n.new('ShaderNodeValToRGB');wire(normal.outputs[2],bevel.inputs[0])
    ramp=bevel.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,s) in enumerate([(0,.251),(.08,.47),(.169,.99),(.244,.77),
                         (.319,.31),(.422,.57),(.62,.87),(.74,1.),(.84,.27),(1,.008)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(s,s,s,1)
    reflection=n.new('ShaderNodeMixRGB');reflection.blend_type='MULTIPLY'
    reflection.inputs[0].default_value=.67
    wire(sky.outputs[0],reflection.inputs[1]);wire(bevel.outputs[0],reflection.inputs[2])
    wire(reflection.outputs[0],b.inputs['Emission Color'])
    b.inputs['Emission Strength'].default_value=1.02

def accent_light(m):
    """Two-tone lacquer on the kidney rings. The sill inserts are black."""
    n=m.node_tree.nodes;link=m.node_tree.links.new
    xz=n.new('ShaderNodeSeparateXYZ')
    link(n.new('ShaderNodeNewGeometry').outputs['Position'],xz.inputs[0])
    shade=n.new('ShaderNodeValToRGB')
    link(xz.outputs[2],shade.inputs[0]);r=shade.color_ramp
    r.elements.remove(r.elements[1])
    for j,(t,s) in enumerate([(.710,'001b55'),
            (.737,'021333'),(.74,'00458c'),(.745,'00c7ff'),(.752,'009afb'),(.761,'004c9e'),
            (.793,'0066c9'),(.84,'0070e2'),(.858,'0099fd'),(.869,'0062ad'),(.872,'001e4d')]):
        e=r.elements.new(t) if j else r.elements[0]
        e.position=t-.0196;e.color=(*[(a/255.)**2.18 for a in bytes.fromhex(s)],1.)
    shader=n.get('Principled BSDF')
    link(shade.outputs[0],shader.inputs['Emission Color'])
    shader.inputs['Emission Strength'].default_value=.925

def glass_cards(m):
    """Reflection of the window and the dark studio ceiling on the glass."""
    n=m.node_tree.nodes;link=m.node_tree.links.new
    geo=n.new('ShaderNodeNewGeometry')
    def split(value):
        g=n.new('ShaderNodeSeparateXYZ');link(value,g.inputs[0])
        return g.outputs
    def num(op,a,b):
        g=n.new('ShaderNodeMath');g.operation=op
        for item,d in zip([a,b],g.inputs):
            if hasattr(item,'node'):link(item,d)
            else:d.default_value=item
        return g.outputs[0]
    def remap(x,a,b):
        q=n.new('ShaderNodeMapRange')
        link(x,q.inputs[0])
        q.inputs['From Min'].default_value=a;q.inputs['From Max'].default_value=b
        return q.outputs[0]
    def add(a,b):return num('ADD',a,b)
    def mul(a,b):return num('MULTIPLY',a,b)
    x,y,z=split(geo.outputs['Position'])
    vx,vy,vz=split(geo.outputs['Incoming'])
    nx,ny,nz=split(geo.outputs['Normal'])
    diagonal=add(mul(-1,mul(y,vy)),mul(.295,add(z,-1.34)))
    windshield=mul(remap(x,-.394,-.55),remap(nz,.57,.762))
    card=n.new('ShaderNodeValToRGB')
    link(remap(diagonal,.072,.442),card.inputs[0])
    ramp=card.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,col,weight) in enumerate([(0,(.006,.014,.029),0),(.169,(.01,.015,.028),0),
            (.184,(.026,.053,.085),.49),(.335,(.15,.206,.287),.61),
            (.52,(.42,.551,.704),.68),(.659,(.842,.901,1.),.94),
            (.781,(.25,.341,.49),.78),(.944,(.003,.009,.018),.24),(1,(.012,.02,.035),0)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(*col,weight)
    emit=n.new('ShaderNodeEmission')
    link(card.outputs[0],emit.inputs[0])
    dest=n.get('Material Output').inputs[0]
    old=dest.links[0].from_socket
    mix=n.new('ShaderNodeMixShader')
    link(mul(windshield,card.outputs[1]),mix.inputs[0])
    link(old,mix.inputs[1]);link(emit.outputs[0],mix.inputs[2])
    # The side glass sees the broad rectangular side card. A precise lower
    # cutoff keeps the lower part of each window clear and the seats legible.
    y_abs=num('ABSOLUTE',y,0.)
    side=mul(remap(y_abs,.5,.721),remap(x,-.888,-.594))
    side=mul(side,remap(x,1.782,1.256))
    height=add(z,mul(-.046,x))
    height=add(height,mul(.112,add(vx,.77)))
    card=n.new('ShaderNodeValToRGB');link(remap(height,1.03,1.517),card.inputs[0])
    ramp=card.color_ramp;ramp.elements.remove(ramp.elements[1])
    for j,(t,v,a) in enumerate([(0,.003,.036),(.29,.005,.033),(.297,.198,.307),
             (.405,.163,.169),(.675,.048,.173),(.854,.014,.267),(1,.002,.382)]):
        e=ramp.elements.new(t) if j else ramp.elements[0]
        e.position=t;e.color=(v*.69,v*.823,v,a)
    panel=n.new('ShaderNodeEmission');link(card.outputs[0],panel.inputs[0])
    side_mix=n.new('ShaderNodeMixShader')
    link(mul(side,card.outputs[1]),side_mix.inputs[0]);link(mix.outputs[0],side_mix.inputs[1])
    link(panel.outputs[0],side_mix.inputs[2])
    link(side_mix.outputs[0],dest)
