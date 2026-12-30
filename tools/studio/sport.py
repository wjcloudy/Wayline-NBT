"""Visual i3s option. All dimensions in m. No change to the vehicle feed."""
def arch_extensions():
    # Stations follow the imported wheel openings, sampled from both
    # wings. The painted body turns in at each end, particularly at the rear.
    front=[(-21,.427,.825),(-10,.409,.840),(0,.399,.854),(20,.393,.868),
           (35,.391,.875),(57,.389,.886),(78,.388,.889),(94,.389,.889),
           (110,.392,.887),(130,.397,.879),(150,.398,.859),(165,.400,.849),
           (180,.405,.836),(190,.414,.826),(201,.432,.807)]
    rear=[(-11,.435,.737),(0,.424,.79),(20,.423,.815),(29,.415,.838),
          (44,.409,.862),(60,.406,.869),(90,.399,.876),(120,.398,.875),
          (144,.394,.868),(155,.397,.855),(170,.400,.842),(180,.4,.833),
          (190,.407,.835),(201,.430,.828)]
    finish=mat('Sport / gloss black arches',(.004,.005,.009),.49,.185,.38,.061)
    for ax,stations in enumerate([front,rear]):
        for sign in (-1,1):
            def lip(u,v):
                a=stations[0][0]+u*(stations[-1][0]-stations[0][0])
                # Short flat return under the sill and a radiused leading
                # lip. A rolled section gives a highlight at the tangent.
                theta=radians(a)
                r=curve(a,[(q,b) for q,b,c in stations])
                y=curve(a,[(q,c) for q,b,c in stations])
                taper=.26+.74*smoothstep(u*8)*smoothstep((1-u)*9)
                offset=curve(v,[(0,-.033),(.08,.012),(.15,.019),(.25,.020),
                                (.42,.018),(.68,.014),(.84,.008),(.93,.001),(1,-.022)])
                r+=taper*curve(v,[(0,-.003),(.13,-.004),(.24,-.002),(.44,.011),
                                  (.77,.038),(.91,.046),(1,.048)])
                z=(.3566 if ax else .3526)+sin(theta)*r
                return (AX[ax]+cos(theta)*r,sign*(y+offset*taper),z)
            grid('Sport / flared arch',lip,164,20,finish,flip=sign>0)
            path('Sport / arch seal',[lip(i/149,.9) for i in range(150)],.0024,graphite)
    # The i3s front apron carries black outer inlays and blue blades.
    for sign in (-1,1):
        def insert(u,v):
            y=.326+.404*u
            lo=curve(u,[(0,.353),(.056,.315),(.25,.266),(.37,.255),(.92,.259),(1,.275)])
            hi=curve(u,[(0,.354),(.194,.416),(.434,.488),(.66,.494),(.969,.474),(1,.45)])
            z=lo+(hi-lo)*v
            return (apron(y,z)-.007,sign*y,z)
        grid('Sport / air curtain',insert,80,32,piano,flip=sign>0)
        def blade(u,v):
            y=.405+.318*u
            z=curve(u,[(0,.343),(.34,.357),(.72,.371),(1,.38)])+v*.017*min(1.,5.5*u)
            return (apron(y,z)-.009-.0027*sin(pi*v),sign*y,z)
        grid('Sport / accent blade',blade,67,9,blue,flip=sign>0)

def roundel(s,pt,machined):
    """Turned cap seat, domed face and inset quadrants. Keep it legible end-on."""
    ctr=pt(0,0,0)
    enamel=mat('431 / vitreous black',(.002,.003,.005),.08,.235,.36,spec=.24)
    china=mat('431 / porcelain',(.905,.925,.946),.22,.24,.17,.54)
    sky=mat('431 / blue enamel',(.008,.187,.562),.19,.2,.27,.37)
    ring('431 / centre seat',ctr,s,[(.029,-.019),(.0321,-.0087),(.0329,-.0076),
           (.0338,-.0072),(.03465,-.0078),(.0350,-.0096),(.034,-.021)],machined)
    cyl('431 / cap seal',pt(0,0,-.013),.03265,.009,black,bevel=.0007,vertices=96)
    # A thin reveal separates the detachable cap from the machined face.
    ring('431 / cap edge',ctr,s,[(.028,-.012),(.0302,-.0082),(.0307,-.0077),
           (.03115,-.00765),(.0316,-.0081),(.03175,-.0096),(.0312,-.011)],machined)
    def dome(r):return -.0057-.00215*(r/.0305)**2
    ring('431 / hub roundel',ctr,s,[(.0307*i/22,dome(.0307*i/22)) for i in range(23)],enamel)
    loop('431 / enamel border',pt(0,0,dome(.0192)),.0192,.00066,china)
    # Mirror the face into the viewer's coordinate system on the opposite side.
    for i in range(4):
        def quad(u,v):
            a=(i+u)*pi/2
            r=.0189*v
            return pt(a if s<0 else pi-a,r,dome(r)+.00018)
        grid('431 / enamel quadrant',quad,22,9,china if i%2==0 else sky,flip=s>0)
    for a in [0,pi/2]:
        path('431 / cross inlay',[pt(a,.019*i/16,dome(.019*i/16)+.00022)
                                    for i in range(-16,17)],.00037,china)
    # Three separate small raised letters around the crown. These remain
    # correct in the macro view and require no external fonts or UV decals.
    lettering=[[[(0,0),(0,1),(.62,1),(.89,.93),(1,.8),(.96,.63),(.74,.53),
                 (0,.53)],[(.7,.53),(.94,.44),(1,.25),(.92,.09),(.68,0),(0,0)]],
               [[(0,0),(0,1),(.12,1),(.50,.29),(.88,1),(1,1),(1,0)]],
               [[(0,1),(.205,0),(.29,0),(.5,.71),(.71,0),(.795,0),(1,1)]]]
    for i,glyph in enumerate(lettering):
        a=pi/2+(1-i)*.697
        for outline in glyph:
            def stamp(x,y):
                r=.0218+.0057*y
                u=a+(.5-x)*(.193,.244,.294)[i]
                return pt(u if s<0 else pi-u,r,dome(r)+.00026)
            path('431 / crown '+('BMW'[i]),[stamp(x,y) for x,y in outline],.000622,china)

def doublespoke(s,pt):
    """The owner's i3s wheel, measured from the 1300 px head-on reference.
    The twin narrow stems split around each bolt and flare at the shoulder.
    Both the long slots and the five larger windows are open through the rim.
    """
    centre=pt(0,0,0)
    machined=turning('Sport / turned aluminium',centre)
    gloss=mat('Sport / black inserts',(.003,.0036,.0048),.326,.139,.58,spec=.399)
    nickel=mat('Sport / bolt steel',(.039,.045,.053),.67,.247)
    cut=mat('Sport / tool edge',(.751,.752,.784),.827,.204,.18,.196)
    # Radius, inner and outer edge of one bright face, half-width of
    # its central slot and edge of the adjacent rim window, in degrees.
    profile=[
        (70,0,36,0,36),(85,0,36,0,36),(87,8,36,0,36),(90,14.2,36,0,36),
        (100,20.1,36,0,36),(110,21.5,36,0,36),(118,21.9,36,0,36),
        (121,22,33.5,0,36),(128,21.6,30.8,0,36),(140,21.3,28.2,0,36),
        (153,19.9,25.8,0,36),(175,17.8,23.2,0,36),(201,16.2,21.1,0,36),
        (206,15.9,20.9,0,36),(210,15.7,20.6,0,34.3),(220,15.3,20,0,32.5),
        (242,14.4,18.8,0,30.1),(262,13.6,17.8,0,28.5),
        (267,13.4,17.7,3,28.1),(291,12.7,16.9,5,26.2),
        (320,12.1,15.9,5.45,24.6),(348,11.4,15.2,5.55,23.1),
        (373,10.9,14.6,5.6,22.2),(388,10.7,14.34,5.6,21.9),
        (405,10.4,14.8,5.7,21.8),(431,10,16.2,5.6,21.8),
        (456,9.6,17.3,5.6,21.8),(475,9.4,17.4,5.5,21.6),
        (493,9.2,17.1,5.5,21.4),(519,8.8,16.8,5.4,20.9),
        (538,8.63,16.55,5.34,20.5),(566,8.25,16.02,5.3,20.14),
        (587,8.11,15.81,5.25,19.7),(606,7.96,15.66,5.1,19.2),
        (611,7.80,15.55,4.7,18.9),(614,7.1,16.1,0,36),
        (618,3.5,30,0,36),(621,0,36,0,36),(635,0,36,0,36)]
    stations=[70,76,81,85,85.4,86,87,88]+list(range(89,161,2))+list(range(161,261,4))
    stations+=list(range(261,312,3))+list(range(312,605,6))+[606,610,611,613,614,616,618,621,631,635]
    n=len(stations)-1
    scale=.270/635
    shape=[[(line[0],line[k]) for line in profile] for k in range(1,5)]
    edges=[[curve(r,table) for table in shape] for r in stations]
    depths=[curve(r,[(70,-.011),(140,-.0105),(221,-.0071),(396,.0038),
                     (536,.0067),(603,.0038),(635,.0009)]) for r in stations]
    cyl('Sport / bolt carrier',pt(0,0,-.042),.076,.039,graphite,bevel=.004)
    roundel(s,lambda a,r,t:pt(a,r*.894,t-.00093),machined)
    ring('Sport / cap shoulder',centre,s,[(.028,-.0086),(.0294,-.0077),
         (.0302,-.0088),(.031,-.011),(.034,-.01135)],cut)
    for r in [.098,.117,.137,.16,.175]:
        loop('Sport / brake wear',pt(0,0,-.0594),r,.00036,brake)
    for i in range(5):
        axis=radians(92+i*72)
        # The five studs sit inside the black slot, at 112 mm PCD.
        stud=pt(axis,.056,0)
        ring('Sport / bolt recess',stud,s,[(.0103,-.029),(.011,-.020),
             (.012,-.015),(.0132,-.0124),(.0144,-.0111),(.0173,-.0129),
             (.0187,-.0216),(.019,-.031)],gloss)
        cyl('Sport / bolt seat',pt(axis,.056,-.023),.012,.005,black,bevel=.0007)
        cyl('Sport / cap screw',pt(axis,.056,-.018),.00956,.008,nickel,bevel=.0008,vertices=6)
        cyl('Sport / stamped bolt head',pt(axis,.056,-.0138),.0065,.00059,graphite,bevel=.00019)
        # The secondary holes occur at half pitch, just outboard of the bolts.
        cyl('Sport / insert seat',pt(axis+pi/5,.059,-.013),.0057,.0035,black,bevel=.00062)
        cyl('Sport / recessed insert',pt(axis+pi/5,.059,-.0109),.0042,.0018,nickel,bevel=.00028)
        for hand in [-1,1]:
            def polar(j,a,d=0.):
                return pt(axis+hand*radians(a),stations[j]*scale,depths[j]-d)
            def spoke(u,v):
                j=round(u*n)
                inner,outer=edges[j][:2]
                return polar(j,inner+(outer-inner)*v,.00059*(v-.5)**2)
            grid('Sport / cut shoulder and stem',spoke,n,9,machined,flip=s*hand>0)
            for side in (0,1):
                def lip(u,v):
                    j=round(u*n)
                    r=stations[j]
                    a=edges[j][side]
                    b=edges[j][side+2]
                    relief=clamp((r-83)/19)*clamp((627-r)/25)
                    d=.0007+.006*sin(v*pi*.65)*relief
                    # Offset the underside of the closed part around the
                    # bolt seats. Its shine should not cover the fastener.
                    d+=.021*clamp(1-abs(r-132)/55)*v*relief
                    return polar(j,a+(b-a)*v,d)
                grid('Sport / folded web',lip,n,10,gloss,flip=(s*hand>0)==(side>0))
                def recess(u,v):
                    x,y,z=lip(u,1)
                    return x,y-s*.083*v,z
                grid('Sport / aperture depth',recess,n,3,gloss,flip=(s*hand>0)==(side>0))
                path('Sport / honed edge',[spoke(j/n,side) for j in range(4,n-3)],.00055,cut)
    angle=radians(-86)
    cyl('Sport / valve',pt(angle,.249,-.012),.0047,.025,graphite,bevel=.001)
    cyl('Sport / valve cover',pt(angle,.249,.001),.0039,.006,nickel,vertices=12,bevel=.0005)
