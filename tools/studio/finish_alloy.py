"""Studio specular response of a turned aluminium face in the wheel plane."""

def turning(name,origin):
    # The cut follows concentric circles. Set the tangent to the actual
    # wheel spindle so the anisotropic reflection travels over the spokes
    # as either the camera or the wheel is turned. Do not fill the material
    # with constant silver emission: the dark reflection is just as important.
    m=mat(name,(.674,.69,.723),.978,.195,.18)
    tree=m.node_tree
    n=tree.nodes
    link=tree.links.new
    b=n.get('Principled BSDF')
    anisotropy=next((i for i in b.inputs if i.name in
                     ('Anisotropic IOR Level','Anisotropic','Anisotropy','Anisotropy Strength')),None)
    if anisotropy is not None:anisotropy.default_value=.53
    geo=n.new('ShaderNodeNewGeometry')
    def wire(src,dest):
        if hasattr(src,'node'):link(src,dest)
        else:dest.default_value=src
    def comp(op,a,b=0):
        g=n.new('ShaderNodeMath')
        g.operation=op
        wire(a,g.inputs[0]);wire(b,g.inputs[1])
        return g.outputs[0]
    def vmath(op,a,b=None):
        g=n.new('ShaderNodeVectorMath')
        g.operation=op
        wire(a,g.inputs[0])
        if b is not None:wire(b,g.inputs[1])
        return g.outputs[1 if op in ('LENGTH','DOT_PRODUCT') else 0]
    def coords(v):
        g=n.new('ShaderNodeSeparateXYZ')
        link(v,g.inputs[0])
        return g.outputs
    def vector(x,y,z):
        g=n.new('ShaderNodeCombineXYZ')
        for a,d in zip([x,y,z],g.inputs):wire(a,d)
        return g.outputs[0]
    hub=vmath('SUBTRACT',geo.outputs['Position'],origin)
    radial=vmath('MULTIPLY',hub,(1,0,1))
    tangent=vmath('NORMALIZE',vmath('CROSS_PRODUCT',radial,(0.,1.,0.)))
    link(tangent,b.inputs['Tangent'])
    # Fine radial machining modulates the roughness instead of baking
    # high-frequency concentric lines into the low resolution atlas.
    rings=comp('SINE',comp('MULTIPLY',vmath('LENGTH',radial),7900))
    noise=n.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=982
    noise.inputs['Detail'].default_value=1.55
    link(radial,noise.inputs[0])
    micro=comp('ADD',comp('MULTIPLY',.027,rings),comp('MULTIPLY',.039,noise.outputs['Fac']))
    link(comp('ADD',.152,micro),b.inputs['Roughness'])
    # Two elongated cool-white strip boxes and a flag reflected in the
    # lathe finish. Direction varies with the incident and reflected rays.
    vx,vy,vz=coords(geo.outputs['Incoming'])
    rx,ry,rz=coords(n.new('ShaderNodeTexCoord').outputs['Reflection'])
    slope=comp('ADD',-.11,comp('MULTIPLY',-.94,vx))
    slope=comp('ADD',slope,comp('MULTIPLY',.53,rz))
    direction=vmath('NORMALIZE',vector(1,0,slope))
    tangent_light=vmath('DOT_PRODUCT',tangent,direction)
    strip=comp('ABSOLUTE',comp('ADD',tangent_light,comp('MULTIPLY',.126,rz)))
    ramp=n.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements.remove(ramp.color_ramp.elements[1])
    for j,(x,amount) in enumerate([(0,.898),(.069,.77),(.153,.581),(.31,.398),
                                   (.469,.297),(.69,.191),(.83,.133),(.923,.056),
                                   (.975,.079),(1,.198)]):
        e=ramp.color_ramp.elements.new(x) if j else ramp.color_ramp.elements[0]
        e.position=x
        e.color=(amount*.866,amount*.935,amount*1.04,1)
    link(strip,ramp.inputs[0])
    link(ramp.outputs[0],b.inputs['Emission Color'])
    link(comp('ADD',.97,comp('MULTIPLY',.72,micro)),b.inputs['Emission Strength'])
    return m
