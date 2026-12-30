"""i3 two-tone turbine wheel.

The measured stations are (radius, leading angle, trailing angle), from
the owner's straight-on photograph. The model contains physical windows
through the cast return, a dished centre and a diamond-cut edge. Nothing
from that photo is pasted on the wheel.
"""
def aero_wheel(s,pt):
    scale=.270/220
    face=turning('Turbine / diamond cut',pt(0,0,0))
    blackcoat=mat('Turbine / gloss black',(.003,.0037,.0052),.36,.132,.58,spec=.36)
    clear=mat('Turbine / lip bevel',(.694,.732,.758),.81,.146,.21,.162)
    stud=mat('Turbine / bolts',(.021,.022,.029),.56,.275)
    azure=mat('Turbine / cap blue',(.002,.265,.693),.37,.214,.29,.35)
    o=pt(0,0,0)
    # The visible outside diameter is fixed by the shoulder and lip. The
    # entire centre, including the bolt holes, is inset from the rim plane.
    centre=-.018
    cyl('Turbine / rear carrier',pt(0,0,centre-.029),.076,.032,blackcoat,bevel=.005)
    ring('Turbine / bright centre',o,s,[(.0295,centre-.0038),(.031,centre+.0004),
         (.034,centre+.0008),(.0384,centre+.0005),(.039,centre-.001),
         (.0398,centre-.014)],face)
    roundel(s,lambda a,r,t:pt(a,r*.882,t+centre+.0085),face)
    loop('Turbine / blue lip',pt(0,0,centre+.0004),.0294,.00259,azure)
    loop('Turbine / chrome fillet',pt(0,0,centre+.0017),.0317,.00068,clear)
    # Angles in degrees in the plane of the wheel. Each pair of outer
    # edges has a slightly different sweep at the turn into the hub.
    blade=[(30,99,171),(31,106,168),(32,111,165),(33,115,161),(35,118.7,155.5),
           (38,120.3,150.5),(42,119.1,148.2),(47,115.7,147.7),(51,113.5,143),
           (57,110.7,139.4),(64,107.3,137),(73,103.8,135.4),(82,101.5,133.8),
           (92,99.5,131.8),(105,97.25,128.25),(120,95.3,125.2),(135,93.7,122),
           (150,92.5,119.7),(165,91.5,118),(180,90.5,116.5),(195,89.5,115),
           (208,88.8,114.1),(216,87.8,113.7),(220,86.9,113.7)]
    # Actual opening: a radiused, asymmetric triangle with the broad end
    # turned under the polished face. The brake disc can be seen through it.
    void=[(30,144,144),(76,144,144),(79,142.6,146),(82,141.5,147.3),
          (86,140.4,147.9),(91,139.9,147.9),(104,136.7,146.2),
          (120,132.5,145),(135,128.7,144),(150,125.5,143),
          (165,123.7,142.3),(177,122,141.5),(182,121.7,140.5),
          (185,122.05,139.7),(188,123.7,138),(190,127,134.5),(191,130,130),(220,130,130)]
    def bounds(rows):
        edge=[[(line[0],line[k]) for line in rows] for k in (1,2)]
        return [(curve(r,edge[0]),curve(r,edge[1])) for r in radii]
    radii=[30,30.4,31,31.5,32,32.5]+list(range(33,82))+list(range(82,180,3))+list(range(180,221))
    length=len(radii)-1
    leaf=bounds(blade)
    hole=bounds(void)
    crown=[(30,centre+.0008),(42,centre+.001),(64,-.0156),(92,-.0108),
           (125,-.0021),(157,.0047),(177,.0067),(195,.0062),(209,.0043),
           (216,.0027),(220,.001)]
    height=[curve(r,crown) for r in radii]
    for i in range(5):
        rotation=72*i
        def point(angle,r,z):
            theta=radians(rotation+angle)
            return pt(theta if s<0 else pi-theta,r*scale,z)
        def side(u,v):
            j=round(u*length)
            low,high=leaf[j]
            return point(low+(high-low)*v,radii[j],height[j]-.00055*(v-.5)**2)
        grid('Turbine / polished sweep',side,length,15,face,flip=s>0)
        for k in (0,1):
            def casting(u,v):
                j=round(u*length)
                lip=leaf[j][1] if not k else leaf[j][0]+72
                gap=hole[j][k]
                # Dark web wraps right around the aperture, with a narrow
                # folded return and a wider curved face on the other side.
                r=radii[j]
                depth=(.0028+.0036*sin(v*pi)+(.006 if k else .0041)*v+
                       .0062*sin(pi*clamp((r-52)/162.))*v)
                if r<34:depth*=clamp((r-30)/4)
                return point(lip+(gap-lip)*v,r,height[j]-depth)
            grid('Turbine / lacquered pocket',casting,length,12,blackcoat,flip=(s>0)==(k==0))
            def cut(u,v):
                j=round(u*length)
                r=radii[j]
                angle=leaf[j][1] if k==0 else leaf[j][0]+72
                roll=(1.-cos(v*pi/2))*.008
                return point(angle+(.36 if k==0 else -.36)*sin(pi*v),r,height[j]-.00012-roll)
            grid('Turbine / machined return',cut,length,6,blackcoat,flip=(s>0)==(k==0))
            path('Turbine / turned edge',[side(j/length,k) for j in range(0,length+1,2)],.00072,clear)
            def inner(u,v):
                j=round(u*length)
                r=radii[j]
                a,b,c=casting(u,1)
                return a,b-s*(.04*v+.0025*sin(pi*v)),c
            grid('Turbine / channel wall',inner,length,4,blackcoat,flip=(s>0)==(k==0))
        # Recessed bolts sit in black wells. A five-point pattern of smaller
        # bright fasteners remains flush with the machined surface.
        centreline=point(92,.056/scale,0)
        ring('Turbine / counterbore',centreline,s,[(.0094,centre-.020),(.0109,centre-.012),
             (.0114,centre+.001),(.0133,centre+.0031),(.0152,centre+.0021),
             (.0166,centre-.003),(.0174,centre-.015)],blackcoat)
        cyl('Turbine / nut seat',point(92,.056/scale,centre-.008),.0128,.0046,black,bevel=.001)
        cyl('Turbine / hex bolt',point(92,.056/scale,centre-.005),.009,.006,stud,bevel=.0008,vertices=6)
        pin=point(128,52,curve(52,crown))
        loop('Turbine / pin relief',pin,.0053,.00072,bronze)
        cyl('Turbine / bright pin',pin,.00478,.00134,clear,bevel=.0005,vertices=28)
