"""Scale drive-module illustration. Executed in the studio render context.

The battery grouping and rear axle drive are representative of the i3 120 Ah.
Hardware outlines, cable paths and spread of parts are illustrative. No module,
wheel or motor colour represents a sensor value. The app adds net pack power.
"""

def pack():
    satin=mat('Brushed steel',(.204,.241,.284),.76,.34)
    casing=mat('Cast aluminium',(.272,.321,.413),.6,.4)
    anodised=mat('Anthracite chassis',(.031,.046,.067),.74,.29,.16)
    oxide=mat('Cell cladding',(.005,.052,.143),.47,.26,.2)
    film=mat('Cell top',(.013,.224,.58),.5,.2,.26,.24)
    teal=mat('Battery edge',(.025,.664,1),.42,.19,.12,.51)
    bus=mat('Copper terminals',(.67,.302,.067),.64,.28)
    jacket=mat('HV jacket',(.974,.167,.009),.11,.34,.17,.165)
    decal=mat('Label',(.58,.71,.8),.24,.26)
    damper=mat('Suspension blue',(.011,.071,.257),.33,.29,.21)
    def stud(x,y,z,r=.012):
        verts=[(x+r*cos(i*pi/3),y+r*sin(i*pi/3),z+t) for t in [0,.009] for i in range(6)]
        return mesh('Hex bolt',verts,[(0,5,4,3,2,1),(6,7,8,9,10,11)]+
                    [(i,(i+1)%6,6+(i+1)%6,6+i) for i in range(6)],satin,smooth=False)

    # Deep enclosure with a stepped reinforcement lip and cooling plate.
    box('Battery case',(.018,0,.217),(1.804,1.328,.157),satin,.046)
    box('Lower reinforcement',(.018,0,.166),(1.828,1.34,.05),anodised,.022)
    box('Gasket',(.018,0,.295),(1.775,1.28,.034),black,.016)
    box('Cooling plate',(.018,0,.311),(1.74,1.252,.018),oxide,.008)
    box('Central backbone',(.018,0,.37),(1.684,.119,.145),anodised,.01)
    box('Signal channel',(.018,0,.446),(1.662,.070,.006),graphite,.001)
    for s in (-1,1):
        box('Crash rail',(.018,s*.673,.232),(1.778,.085,.168),anodised,.012)
        for z in (.174,.213,.265,.301):
            box('Extrusion',(.018,s*.716,z),(1.74,.006,.009),satin,.002)
        box('Rim',(.018,s*.643,.325),(1.81,.068,.039),casing,.009)
        box('Seal',(.018,s*.601,.323),(1.78,.012,.046),black,.005)
        box('Guide',(.018,s*.63,.346),(1.716,.009,.006),edge,.002)
        box('Twin rail',(.018,s*.05,.443),(1.644,.011,.012),alloy,.003)
        for i in range(13):stud(-.81+i*.138,s*.657,.344)
        for xc in (-.862,.898):
            box('End rail',(xc,0,.302),(.069,1.327,.084),satin,.016)
            for i in range(6):stud(xc,.092*s+i*.098*s,.344)

    # Four pairs of modules. Each contains twelve visible, individual
    # prismatic cells, seated in a frame with covers, straps and bus bars.
    for group in range(4):
        x=.018+(group-1.5)*.413
        for side in [-1,1]:
            y=side*.332
            box('Module', (x,y,.354),(.39,.518,.144),graphite,.013)
            box('Anodised frame',(x,y,.39),(.374,.512,.092),oxide,.013)
            for i in range(12):
                k=y+(i-5.5)*.0404
                box('Cell sleeve',(x,k,.433),(.341,.037,.032),film,.006)
                box('Terminal insulator',(x,k,.449),(.201,.029,.006),oxide,.002)
                box('Rib',(x,k,.454),(.142,.011,.004),blue,.001)
                for s in (-1,1):
                    box('Terminal',(x+s*.136,k,.451),(.029,.023,.008),alloy,.003)
                    if i%2==int(s>0) and i<11:
                        box('Busbar',(x+s*.136,k+.02,.457),(.016,.052,.006),bus,.002)
            for s in (-1,1):
                box('Module tie',(x+s*.184,y,.428),(.018,.525,.055),satin,.004)
                box('Anodised lip',(x+s*.159,y,.451),(.009,.48,.014),teal,.004)
                box('Endplate',(x,y+s*.244,.423),(.364,.015,.06),bronze,.006)
                for t in [-1,1]:stud(x+s*.183,y+t*.238,.456,.008)
            # HV cables meet the central channel at either end.
            path('Short loom',[(x-.11,y-side*.207,.466),(x-.104,y-side*.26,.469),
                (x-.078,y-side*.278,.469),(x-.049,y-side*.286,.451)],.0068,jacket)

    # Steering rack, front crash structure and cooling hardware.
    box('Front crossmember',(-1.289,0,.282),(.342,1.04,.163),anodised,.053)
    cyl('Rack',(-1.107,0,.337),.046,1.205,satin)
    for s in (-1,1):
        path('Front horn',[(-.83,s*.606,.221),(-1.01,s*.453,.224),
             (-1.415,s*.446,.242),(-1.592,s*.431,.301)],.049,satin)
        box('Front casting',(-1.246,s*.377,.377),(.385,.097,.156),satin,.03)
        box('Control unit',(-1.316,s*.261,.501),(.276,.179,.19),graphite,.027)
        box('Cover',(-1.316,s*.261,.598),(.25,.161,.024),satin,.009)
        for j in range(6):
            box('Cooling rib',(-1.406+j*.037,s*.261,.613),(.009,.124,.009),edge,.003)
    box('Ancillaries',(-1.264,0,.396),(.499,.324,.286),anodised,.038)
    box('Heat exchanger',(-1.581,0,.394),(.091,.792,.328),carbon,.022,-.122)
    for i in range(14):
        box('Radiator',(-1.605-i*.0024,0,.261+i*.021),(.05,.741,.009),satin,.002)
    box('Front protection',(-1.721,0,.286),(.084,1.014,.091),satin,.022)
    for s in (-1,1):
        path('Bumper return',[(-1.719,.486*s,.286),(-1.697,.537*s,.288),(-1.646,.576*s,.292)],.039,satin)
        path('Coolant hose',[(-1.525,.275*s,.475),(-1.421,.289*s,.437),
            (-1.026,.298*s,.434),(-.963,.383*s,.347),(-.836,.478*s,.33)],.023,rubber)

    # Rear drive unit, finned housing, reduction case and electronics.
    for s in (-1,1):
        path('Cradle',[(.865,s*.558,.229),(1.042,s*.48,.189),(1.601,s*.47,.203),
                        (1.693,s*.398,.306)],.054,anodised)
        path('Upper brace',[(.878,s*.505,.331),(1.171,s*.404,.41),(1.561,s*.416,.439),
                        (1.644,s*.379,.315)],.035,satin)
        cyl('Half shaft',(AX[1],s*.465,.336),.036,.551,satin)
        for j in range(5):cyl('Boot',(AX[1],s*(.497+.022*j),.336),.075-.004*j,.018,graphite)
    cyl('Motor housing',(1.396,-.068,.392),.206,.541,casing,'Y',.021)
    for i in range(12):cyl('Motor fins',(1.396,-.311+i*.042,.392),.213,.018,bronze,'Y',.003)
    cyl('Motor shroud',(1.396,-.341,.392),.191,.061,alloy,'Y',.013)
    cyl('Reduction gear',(1.285,.259,.338),.154,.223,satin,'Y',.019)
    cyl('End cap',(1.284,.375,.337),.117,.036,casing)
    box('Inverter',(1.252,.025,.639),(.465,.585,.207),casing,.05)
    box('Lid seal',(1.252,.025,.746),(.425,.54,.024),rubber,.011)
    box('Lid',(1.252,.025,.764),(.422,.536,.024),satin,.011)
    for i in range(8):
        box('Inverter ridge',(1.108+i*.041,.116,.783),(.015,.246,.019),alloy,.008)
    box('Plate',(1.259,-.117,.779),(.296,.141,.006),anodised,.003)
    box('Inlay',(1.259,-.117,.783),(.149,.014,.005),teal,.002)
    for s in (-1,1):
        for t in (-1,1):stud(1.252+.175*s,.025+.244*t,.776)
        path('Power cable',[(.791,.035*s,.427),(.926,.038*s,.448),(.975,s*.085,.59),
             (.989,s*.144,.65),(1.069,s*.155,.65)],.021,jacket)
        cyl('Power socket',(1.014,s*.155,.65),.034,.049,anodised,'X')
        path('Cable run',[(1.242,.306*s,.661),(1.246,.369*s,.621),(1.326,.395*s,.553),
             (1.507,.394*s,.544),(1.551,.304*s,.47)],.017,jacket)

    # Close the drive cradle. Carry the electrical and coolant paths back
    # into the housing through actual sockets visible from behind.
    path('Rear brace',[(1.69,-.41,.3),(1.703,-.32,.291),(1.705,0,.285),
                       (1.703,.32,.291),(1.69,.41,.3)],.045,satin)
    for s in (-1,1):
        for z in (.234,.282):
            path('Rear cage',[(.878,s*.233,z),(.978,s*.227,z-.015),
                  (1.09,s*.32,z-.013),(1.325,s*.393,z)],.022,bronze)
        cyl('HV plug',(1.249,.303*s,.649),.034,.054,rubber)
        cyl('Inverter connector',(1.551,s*.301,.47),.032,.074,satin)
        cyl('Crash stop',(1.697,s*.388,.302),.055,.086,anodised,'X')
        path('Service harness',[(1.07,.209*s,.684),(.968,.227*s,.673),(.937,.302*s,.57),
              (.94,.346*s,.385),(.891,.359*s,.349)],.016,graphite)
        for i in range(7):
            box('Retainer',(.94,.343*s,.41+i*.021),(.039,.035,.008),satin,.003)
        cyl('Plug',(-.984,s*.16,.426),.059,.094,anodised,'X',.009)
        path('Heater hose',[(-1.31,s*.405,.416),(-1.11,s*.426,.434),(-1.016,s*.409,.49),
            (-1.013,s*.273,.509),(-1.002,s*.161,.451)],.022,graphite)
        for i in range(4):stud(-1.41+.06*i,s*.417,.456,.01)
        for sx in (-1,1):
            stud(1.275+.161*sx,.056+.193*s,.781,.009)
        box('Bearing support',(-1.41,s*.477,.356),(.092,.109,.23),bronze,.026,.161)
        box('Bracket',(-1.506,s*.466,.422),(.094,.117,.053),satin,.016)
        stud(-1.523,s*.466,.449)
    box('Control enclosure',(-1.283,0,.536),(.36,.288,.047),bronze,.014)
    box('Cover',(-1.283,0,.561),(.338,.264,.01),black,.004)
    box('Controller',(-1.287,0,.579),(.327,.25,.03),anodised,.01)
    box('Foil',(-1.296,-.049,.596),(.132,.081,.006),decal,.001)
    box('Safety marking',(-1.362,.048,.596),(.116,.043,.006),jacket,.001)
    for i in range(5):
        box('Notch',(-1.31+i*.018,-.049,.6),(.008,.068,.006),graphite,.001)
    for j in (-1,1):
        for k in (-1,1):
            stud(-1.283+j*.138,k*.101,.595)
    for j in range(18):
        box('Grid',(-1.39+j*.014,.086,.596),(.006,.02,.007),satin,.002)
    for i in range(4):
        for s in (-1,1):
            x=.019+(i-1.5)*.411
            box('Tray bracket',(x,.704*s,.28),(.114,.064,.134),satin,.008)
            box('Retainer',(x,.727*s,.283),(.09,.028,.032),bronze,.004)
            stud(x,.711*s,.348)
    # Independent wishbones, uprights, dampers and helical springs.
    for i,x in enumerate(AX):
        for s in (-1,1):
            for k in (-1,1):
                path('Wishbone',[(x+.248*k,.411*s,.257),(x+.122*k,.574*s,.225),
                      (x+.021*k,.725*s,.243)],.024,satin)
            path('Upper link',[(x-.163,.423*s,.45),(x-.033,.659*s,.453),(x,.692*s,.388)],.023,bronze)
            path('Upright',[(x,.678*s,.227),(x,.673*s,.393),(x,.604*s,.643)],.046,bronze)
            cyl('Strut',(x,.581*s,.614),.037,.311,damper,'Z')
            cyl('Ram',(x,.581*s,.716),.018,.149,edge,'Z')
            for z in [.486,.743]:cyl('Spring seat',(x,.581*s,z),.087,.017,anodised,'Z')
            path('Spring',[(x+.077*cos(a),.581*s+.077*sin(a),.495+.245*j/139)
                          for j in range(140) for a in [j*11*pi/139]],.0104,satin)
            cyl('Strut mount',(x,.581*s,.769),.074,.044,bronze,'Z',.012)
            stud(x,.581*s,.792,.025)
            box('Calliper',(x-.14,.805*s,.363),(.066,.048,.164),damper,.021)
