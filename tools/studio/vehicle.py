"""Import the owner-supplied BMW i3, light the individual materials and fit LCI trim."""

def vehicle():
    from mathutils import Matrix
    fbx=(root/args.fbx).resolve()
    if 'fbx_import' in dir(bpy.ops.wm):
        bpy.ops.wm.fbx_import(filepath=str(fbx))
    else:
        bpy.ops.import_scene.fbx(filepath=str(fbx),use_anim=False,use_image_search=False)
    bpy.context.view_layer.update()
    # The source is authored with its nose on -Y and right at -X.
    # True wheelbase 2.57 m. Level both axles without flattening tyres.
    rot=Matrix.Rotation(-pi/2,4,'Z')
    world=Matrix.Translation((.0314,0,.0207)) @ Matrix.Rotation(-.00565,4,'Y') @ Matrix.Scale(100,4) @ rot
    pieces={}
    names={}
    for o in list(scene.objects):
        if o.type!='MESH':continue
        m=o.data.copy()
        m.transform(world@o.matrix_world)
        pieces[o.name]=m
        names[o.name]=o.data.materials[0].name
    for o in list(scene.objects):bpy.data.objects.remove(o,do_unlink=True)
    if not {'110_T','8_T_new','8_T_new_3','104','76_new'}<=set(pieces):
        raise ValueError('Expect the supplied 2014 i3 FBX, not another vehicle')
    if args.dump:
        raw={}
        for name,m in pieces.items():
            v=np.empty(3*len(m.vertices),np.float32)
            m.vertices.foreach_get('co',v)
            m.calc_loop_triangles()
            t=np.empty(len(m.loop_triangles)*3,np.int32)
            m.loop_triangles.foreach_get('vertices',t)
            raw[name]=v.reshape((-1,3))
            raw[name+'_t']=t.reshape((-1,3))
        np.savez(out/'raw.npz',**raw)
    def tex(filename):
        return bpy.data.images.load(str(fbx.parent/filename),check_existing=True)
    def detail(name,filename,emit=0):
        return mat(name,(.1,.12,.18),.15,.34,.08,emit,tex(filename),.32)
    electric=mat('Imperial blue metallic',(.00038,.00175,.0126),.873,.119,.21,.025,spec=.218)
    pigment=mat('BMW i Blue',(.001,.239,.745),.69,.166,.217,.54)
    accent_light(pigment)
    ink=mat('Ink black',( .00064,.001,.0026),.64,.119,.128,spec=.198)
    kidney=mat('Polished kidney surround',(.215,.234,.264),.966,.093,.05,.29)
    grille_light(kidney)
    rail=mat('Black window rail',(.0007,.0011,.0023),.54,.163,.123,spec=.14)
    handle=mat('Door pull metallic blue',(.008,.029,.13),.55,.163,.38,.21)
    handle_light(handle)
    well=mat('Recess shadow',(.0007,.0012,.0037),.48,.288,.031,spec=.12)
    polished=mat('Diamond cut',(.59,.605,.66),.68,.27,.15,.155)
    lens=mat('Clear lens',(.034,.068,.105),.24,.096,.46,spec=.37,opacity=.15)
    scarlet=mat('LED red',(.804,.004,.003),.18,.121,.24,2.1)
    ivory=mat('LED white',(.79,.905,1),.13,.178,.26,1.6)
    ivoryoff=mat('Indicator lens',(.46,.64,.83),.44,.168,.42,.36)
    silver=mat('Plate edge',(.181,.195,.217),.82,.36)
    tyre=mat('Tread and sidewall',(.006,.007,.01),.09,.51,spec=.33)
    tree=tyre.node_tree
    rubber_shader=tree.nodes.get('Principled BSDF')
    normal=tree.nodes.new('ShaderNodeNormalMap')
    normal.inputs['Strength'].default_value=.72
    image=tree.nodes.new('ShaderNodeTexImage')
    image.image=tex('wheel_b_nm.dds')
    image.image.colorspace_settings.name='Non-Color'
    tree.links.new(image.outputs[0],normal.inputs['Color'])
    tree.links.new(normal.outputs['Normal'],rubber_shader.inputs['Normal'])
    stipple(tyre,.266)
    components={'Body':electric,'Ext_Black':ink,'Blue':pigment,'Chorme':edge,
        'Rim':bronze,'Rim_black':graphite,'Rim_2':polished,'Rim_Logo':detail('Alloy hub','3.dds',.22),
        'Material #25':graphite,'Material #27':ivoryoff,'Material #29':scarlet,
        'Material #30':ivory,'Material #31':scarlet,'Material #23':scarlet,'Material #22':scarlet,
        'Glass':lens,'Glass_sf':lens,'Mirror':polished,'Light':edge,'T_Light':ink,
        'Steer_1':graphite,'Steer_2':rubber,'brake':brake,'hub':bronze,'caliper':graphite,
        'Material #19':graphite,'Material #21':detail('Roundels','76.dds',.69),'int_glass':lens,
        'Leather_1':graphite,'Leather_2':seat,'Leather_3':seat,'Leather_4':graphite,'Wood':seat,
        'EXT_TYRES':tyre,'default':graphite}
    surface={'104':smoke,'114':graphite,'105_T_new':kidney,
             'T_Light3':ivoryoff,'T_Light4':ivoryoff,'95':edge}
    lighting(electric,ink)
    # Localised rear lamp lens emission instead of painting the whole
    # optical assembly a single red colour.
    tail=tail_materials()
    surface.update({'75':tail['bowl'],'73':tail['guide'],'74':tail['guide_edge'],
                    'Light_re':tail['reverse'],'Light_sp':tail['reflector'],'81':ink,
                    '76_new':tail['cover'],'166':tail['frit'],'113':tail['plate'],
                    'T_Light1':tail['signal'],'T_Light2':tail['signal'],
                    'Wiper_sp1':tail['wiper']})
    # The driver's seat is on the right of this UK car.
    import mathutils
    # Preserve the detailed cockpit. Do not draw duplicate low-detail meshes.
    for code,m in pieces.items():
        if '__' in str(code) or code.endswith('_001') or code.endswith('_002'):
            continue
        if code=='158':continue
        if not args.original and code in ('84','85','86'):continue  # Old guides and carriers.
        if not args.stock_wheels and names[code] in ('Rim','Rim_2'):continue
        if not args.stock_wheels and names[code]=='Rim_Logo':continue
        if not args.original and code in ('11','12','162'):continue
        if code in ('52','53','54','55','56','15','16','18','25','28','35','36','41','42','43','44','45','51','58_new','steer','hazard'):
            m.transform(mathutils.Matrix.Diagonal((1,-1,1,1)))
            m.flip_normals()
        # Fit each donor tyre around its actual axle centre. Pinning the
        # outside sidewall to the donor's coordinates put the i3s wheels
        # outside the rear flare even though the tyre widths were right.
        if names[code]=='EXT_TYRES':
            rear=m.vertices[0].co.x>0
            _,z0,lateral,w=tyre_profile(rear)
            x0=AX[rear]
            ys=[abs(v.co.y) for v in m.vertices]
            inner=min(ys);outer=max(ys)
            factor=2*w/(outer-inner)
            for vertex in m.vertices:
                x,y,z=vertex.co
                side=1 if y>0 else -1
                vertex.co.y=side*(lateral+w+(abs(y)-outer)*factor)
                if not args.stock_wheels:
                    # Compress only the inner sidewall into the new rim seat.
                    # Keep the rolling radius and shoulder profile undisturbed.
                    r=math.hypot(x-x0,z-z0)
                    if .16<r<.322:
                        t=clamp((.322-r)/.075)
                        scale=1+.017*t/r
                        vertex.co.x=x0+(x-x0)*scale
                        vertex.co.z=z0+(z-z0)*scale
                        if abs(vertex.co.y)>lateral:
                            # Turn the bead under the rim. The sidewall
                            # still reaches its full width above the lip.
                            turn=smoothstep((.287-r*scale)/.007)
                            vertex.co.y-=side*turn*(w-rim_half(rear)+.001)
                    if r>.321:
                        # Drop the former slick surface beneath the blocks.
                        scale=1-.013*smoothstep((r-.321)/.028)/r
                        vertex.co.x=x0+(x-x0)*scale
                        vertex.co.z=z0+(z-z0)*scale
            m.update()
        if names[code]=='Rim_black' and not args.stock_wheels:continue
        material=surface.get(code,components.get(names[code],graphite))
        m.materials.clear()
        m.materials.append(material)
        if not args.original:
            shape(m,code,electric,ink,polished,graphite,rail,handle,well)
            finish_tail(pieces,m,code,tail)
        ob=bpy.data.objects.new('Studio / '+code,m)
        scene.collection.objects.link(ob)
        if names[code] in ('EXT_TYRES','Rim_Logo','Rim','Rim_black','Rim_2','brake','caliper','hub'):
            ob['axle']=True
    if not args.original:
        tail_details(pieces,tail)
        optics(electric,ink,polished,ivory,ivoryoff,silver)
        panel_edges(pieces)
        if args.sport:arch_extensions()
    if not args.stock_wheels:
        first=set(scene.objects)
        for i in range(2):
            for s in (-1,1):turbine(i,s)
        for obj in set(scene.objects)-first:obj['axle']=True
    if not args.original:
        surround=mat('Plate rim',(.127,.136,.161),.67,.177,.082,.284)
        plate=mat('Plate blank',(.005,.0063,.0095),.42,.362,.065,.696)
        box('Plate surround',(-2.006,0,.475),(.011,.524,.122),surround,.005,-.02)
        box('Blank front plate',(-2.011,0,.475),(.009,.513,.112),plate,.004,-.02)
    if args.sport:
        for obj in scene.objects:
            if not obj.get('axle',False):obj.location.z-=.010
    backdrop()

def backdrop():
    """Continuous curved soft-box reflection, white horizon over a navy floor."""
    w=scene.world.node_tree
    n=w.nodes
    l=w.links
    env=n.new('ShaderNodeTexCoord')
    sep=n.new('ShaderNodeSeparateXYZ')
    mapped=n.new('ShaderNodeMapRange')
    mapped.inputs['From Min'].default_value=-1.
    mapped.inputs['From Max'].default_value=1.
    gradient=n.new('ShaderNodeValToRGB')
    l.new(env.outputs['Generated'],sep.inputs[0])
    l.new(sep.outputs[2],mapped.inputs[0])
    l.new(mapped.outputs[0],gradient.inputs[0])
    ramp=gradient.color_ramp
    ramp.interpolation='LINEAR'
    ramp.elements.remove(ramp.elements[1])
    for i,(at,tone) in enumerate([(0,.027),(.245,.064),(.286,.12),(.327,.43),(.359,.013),(.39,.005),
                    (.46,.034),(.49,.3),(.499,.014),(.518,.005),
                    (.578,.009),(.66,.032),(.703,.121),(.738,.55),(.744,.06),
                    (.82,.033),(.888,.065),(.95,.29),(1,.021)]):
        k=ramp.elements.new(at) if i else ramp.elements[0]
        k.color=(tone*.78,tone*.883,tone,1)
    mix=n.new('ShaderNodeMixRGB')
    mix.inputs[1].default_value=(.115,.16,.245,1)
    lightpath=n.new('ShaderNodeLightPath')
    l.new(lightpath.outputs['Is Glossy Ray'],mix.inputs[0])
    l.new(gradient.outputs[0],mix.inputs[2])
    l.new(mix.outputs[0],sky.inputs[0])

def lighting(electric,ink):
    # Dark navy base with a sharply defined, continuous blue studio strip.
    for m,body in [(electric,True),(ink,False)]:
        n=m.node_tree.nodes;l=m.node_tree.links
        shader=n.get('Principled BSDF')
        geo=n.new('ShaderNodeNewGeometry')
        normal=n.new('ShaderNodeSeparateXYZ')
        remap=n.new('ShaderNodeMapRange')
        remap.inputs['From Min'].default_value=-1
        remap.inputs['From Max'].default_value=1
        l.new(geo.outputs['Normal'],normal.inputs[0])
        l.new(normal.outputs[2],remap.inputs[0])
        ramp=n.new('ShaderNodeValToRGB')
        l.new(remap.outputs[0],ramp.inputs[0])
        colors=ramp.color_ramp
        colors.elements.remove(colors.elements[1])
        points=[(0,.001),(.244,.001),(.38,.033),(.428,.055),(.458,.006),
                (.49,.005),(.511,.015),(.533,.034),(.546,.083),(.552,.024),
                (.569,.021),(.661,.059),(.714,.103),(.75,.029),(.812,.008),(.91,.03),(1,.019)]
        for i,(t,s) in enumerate(points):
            e=colors.elements.new(t) if i else colors.elements[0]
            e.color=(s*.137,s*.39,s*1.28,1) if body else (s*.179,s*.215,s*.296,1)
        l.new(ramp.outputs[0],shader.inputs['Emission Color'])
        shader.inputs['Emission Strength'].default_value=.63 if body else .138
        paint_light(m,body)
    # Make the far windows pick up the blue studio cyclorama through
    # the seats, so the cockpit is legible without affecting the near glass.
    n=smoke.node_tree.nodes;l=smoke.node_tree.links
    out=n.get('Material Output')
    near=out.inputs[0].links[0].from_socket
    geo=n.new('ShaderNodeNewGeometry')
    emit=n.new('ShaderNodeEmission')
    emit.inputs[0].default_value=(.183,.331,.417,1)
    emit.inputs[1].default_value=1.2
    mix=n.new('ShaderNodeMixShader')
    l.new(geo.outputs['Backfacing'],mix.inputs[0]);l.new(near,mix.inputs[1])
    l.new(emit.outputs[0],mix.inputs[2]);l.new(mix.outputs[0],out.inputs[0])
    glass_cards(smoke)
