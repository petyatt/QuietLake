"""Export the six reference structures, in metres. Front is -Y."""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from VillageGeometry import Model, V, X, Y, Z, WHITE, tint, math

WOOD=(.91,1.07,1.25)
IRON=(.066,.047,.034)
BLACK=(.009,.006,.004)

def aged(m):
    return tint(WOOD,m.rand.uniform(.68,1.18))

def post(m,x,y,h,w=.105):
    m.box((x,y,(h-.29)/2),(w,w,h+.29),'Timber',aged(m))

def gable(m,w,d,h,rise,colour,waves=False):
    slope=math.hypot(w,rise)
    for side in (-1,1):
        u=side*Y
        v=(-side*X*w+Z*rise)/slope
        n=u.cross(v)
        base=X*w*side+Z*h
        m.box(base+v*slope/2-n*.061,(2*d,slope,.074),'Timber',aged(m),(u,v,n))
        count=round(d*2/(.155 if waves else .19))
        for j in range(count):
            o=base+u*(2*d*((j+.5)/count-.5))
            c=tint(colour,m.rand.uniform(.84,1.15))
            if waves:
                for k in range(8):
                    pts=[o+u*(2*d/count*(a/8-.5))+n*(.022*math.cos(a*math.pi/4))+v*b*slope
                         for a,b in [(k,0),(k+1,0),(k+1,1),(k,1)]]
                    m.poly(pts,'Roof',c,[(p.dot(u)/2,p.dot(v)/2) for p in pts])
                    m.poly([pts[1],pts[0],pts[0]-n*.027,pts[1]-n*.027],'Roof',c)
            else:
                m.box(o+v*slope/2,(2*d/count-.003,slope,.05),'Timber',c,(u,v,n))
        for sign in (-1,1):
            a=base+Y*d*sign
            m.beam(a-Z*.052,a+v*slope-Z*.052,.07,.123,'Timber',aged(m))
    m.box(Z*(h+rise+.02),(.126,2*d+.06,.075),'Timber',colour)

def lean(m,w,d,h):
    for j in range(13):
        x=(2*(j+.5)/13-1)*w
        m.beam((x,-d,h+.11),(x,d,h-.12),w*2/13-.004,.057,'Timber',aged(m))
    for x in (-w*.86,0,w*.86):
        m.beam((x,-d,h+.04),(x,d,h-.19),.083,.101,'Timber',aged(m))

def planks(m,origin,u,width,height,count):
    for j in range(count):
        p=V(origin)+u*(width*((j+.5)/count-.5))
        m.box(p+Z*(height-.19)/2,(width/count-.005,.047,height+.19),
              'Timber',aged(m),(u,Z.cross(u),Z))

def doors(m,x,y,h,w,sign):
    planks(m,(x,y,0),X,w,h,7)
    for z in (.32,h-.28):
        m.box((x+sign*(w*.5-.15),y-.061,z),(.26,.024,.059),'Metal',IRON)
        m.box((x+sign*w*.49,y-.051,z),(.046,.068,.196),'Metal',IRON)
        for dx in (-.071,.065):
            m.box((x+sign*(w*.5-.15)+dx,y-.077,z),(.022,.014,.022),'Metal',(.17,.14,.11))
    m.box((x-sign*w*.39,y-.088,1.06),(.028,.041,.169),'Metal',IRON)

def shed():
    m=Model('YardBarn',531)
    w,d=1.41,1.71
    for side in (-1,1):
        for y in (-d,d):post(m,side*w,y,2.41,.145)
        planks(m,(side*w,0,0),Y,2*d,2.36,23)
        planks(m,(side*1.18,-d,0),X,.44,2.36,3)
        doors(m,side*.484,-d-.035,2.12,.951,side)
        for z in (.32,1.84):
            m.box((side*.484,-d-.077,z),(.915,.04,.128),'Timber',aged(m))
        m.beam((side*.9,-d-.08,.39),(side*.1,-d-.08,1.78),.113,.043,'Timber',aged(m),-Y)
        for i in range(19):
            x=(i-9)*.15
            h=1.03*(1-abs(x)/1.61)
            m.box((x,side*d,2.175+h/2),(.146,.073,h),'Timber',aged(m))
        a=V((side*(w+.045),-.65,1.51))
        m.box(a,(.037,.78,.81),'Dark',(.044,.061,.067))
        for j in (-1,0,1):
            m.box(a+side*X*.043+Z*j*.399,(.068,.864,.068 if j else .034),'Timber',aged(m))
            m.box(a+side*X*.044+Y*j*.38,(.066,.068 if j else .034,.809),'Timber',aged(m))
        m.box((0,d*side,2.185),(w*2,.167,.127),'Timber',aged(m))
    planks(m,(0,d,0),X,2*w,2.31,18)
    m.box((0,-d-.16,1.08),(.39,.046,.045),'Metal',IRON)
    gable(m,1.67,1.95,2.32,1.024,(.68,.71,.74),True)
    m.hull((0,0,1.04),(2*w+.13,2*d+.13,2.82))
    m.export()

def privy():
    m=Model('YardPrivy',71)
    for s in (-1,1):
        for y in (-.658,.658):post(m,s*.52,y,2.26-.15*y)
        for j in range(9):
            y=(j-4)*.146
            h=2.246-.147*y
            m.box((s*.52,y,(h-.132)/2),(.047,.141,h+.132),'Timber',aged(m))
        m.box((0,s*.66,.038),(1.14,.112,.136),'Timber',aged(m))
    planks(m,(0,.667,0),X,1.02,2.14,7)
    doors(m,0,-.671,2.17,.935,1)
    m.box((0,-.67,2.228),(1.15,.144,.118),'Timber',aged(m))
    m.poly([(-.073,-.699,1.73),(0,-.699,1.61),(.073,-.699,1.73),(0,-.699,1.85)],'Dark',BLACK)
    lean(m,.664,.83,2.356)
    m.hull((0,0,1.04),(1.15,1.45,2.58))
    m.export()

def kennel():
    m=Model('YardKennel',72)
    for s in (-1,1):
        for y in (-.581,.581):post(m,s*.513,y,.904,.067)
        for j in range(7):
            z=.058+j*.131
            m.box((s*.516,0,z),(.045,1.183,.128),'Timber',aged(m))
            m.box((0,.583,z),(1.023,.038,.128),'Timber',aged(m))
            opening=.211 if j<5 else .166 if j==5 else 0
            m.box((s*(.507+opening)/2,-.585,z),(.504-opening,.049,.126),'Timber',aged(m))
        for j in range(3):
            m.box((0,s*.585,.965+.104*j),(.914-.30*j,.041,.104),'Timber',aged(m))
    for j in range(14):
        a,b=[math.pi*i/14 for i in (j,j+1)]
        m.poly([(.211*math.cos(t),-.615,z) for t,z in
                [(a,.606+.183*math.sin(a)),(a,.799),(b,.799),(b,.606+.183*math.sin(b))]],'Timber',WOOD)
    m.box((0,0,.028),(1.02,1.22,.076),'Timber',aged(m))
    m.box((0,-.246,.431),(.613,.019,.865),'Dark',BLACK)
    m.box((0,0,-.082),(1.0,1.11,.15),'Timber',aged(m))
    gable(m,.65,.743,.915,.386,(1.45,.477,.31))
    m.hull((0,0,.396),(1.09,1.23,1.06))
    m.export()

def pile(m,rows,count,left,depth):
    for j in range(rows):
        for i in range(count-(j%2)):
            x=left+.075+.15*(i+.5*(j%2))
            if rows>8 and i>count*.52 and j>rows-(i-count*.52)*.98+m.rand.random():continue
            y=m.rand.uniform(-.035,.035)
            z=.218+j*.126+m.rand.uniform(-.012,.012)
            m.log((x,-depth+y,z),(x,depth+y,z),m.rand.uniform(.073,.087),
                  tint((1.22,1.05,.88),m.rand.uniform(.56,1.52)),m.rand.randint(4,8))

def firewood(rack):
    m=Model('YardWoodshed' if rack else 'YardStack',81+int(rack))
    w,d,h=(1.68,.616,2.17) if rack else (1.17,.356,1.29)
    for s in (-1,1):
        for t in (-1,1):post(m,s*w,t*d,h-t*.094 if rack else h)
        m.box((0,s*d,.09),(2*w,.102,.127),'Timber',aged(m))
        if rack:
            m.beam((s*w,-d,h-.64),(s*(w-.58),-d,h-.07),.093,.091,'Timber',aged(m),Y)
            for j in range(9):
                m.box((s*w,0,.254+j*.197),(.056,d*2,.153),'Timber',aged(m))
    m.box((0,0,.112),(2*w,2*d,.058),'Timber',aged(m))
    if rack:
        for j in range(9):m.box((0,d,.25+j*.2),(2*w,.051,.138),'Timber',aged(m))
        m.box((0,-d,h-.055),(w*2+.125,.132,.129),'Timber',aged(m))
        lean(m,w+.232,d+.228,h+.083)
        pile(m,10,18,-1.58,.477)
    else:
        pile(m,8,15,-1.12,.306)
        for j in range(5):m.box((0,(j-2)*.16,1.2),(2.4,.157,.058),'Timber',aged(m))
    m.hull((0,0,h*.5-.06),(2*w+.083,2*d+.08,h+.21))
    m.export()


def well():
    m=Model('YardWell',15)
    for s in (-1,1):
        post(m,s*.71,0,2.36,.15)
        for j in range(5):
            m.box((0,s*.64,.063+j*.181),(1.61,.195,.174),'Timber',aged(m))
            m.box((s*.64,0,.09+j*.181),(.191,1.6,.174),'Timber',aged(m))
        m.beam((s*.71,0,1.87),(s*.71,.53,2.18),.102,.092,'Timber',WOOD,X)
        m.beam((s*.71,0,1.87),(s*.71,-.53,2.18),.102,.092,'Timber',WOOD,X)
        m.box((s*.71,0,2.207),(.149,1.57,.105))
    m.box((0,0,-.069),(1.43,1.45,.119),'Dark',BLACK)
    m.log((-.69,0,1.565),(.79,0,1.565),.123,WOOD,24)
    for j in range(14):
        a=(j-7)*.027
        m.log((a,0,1.565),(a+.024,0,1.565),.142,(1.41,1.31,.86),20)
    m.box((-.16,-.13,.743),(.022,.022,1.59),'Timber',(1.5,1.29,.79))
    m.box((.86,0,1.56),(.26,.056,.058),'Metal',IRON)
    m.box((.99,0,1.415),(.056,.056,.34),'Metal',IRON)
    m.log((.97,0,1.25),(1.28,0,1.25),.048,WOOD)
    # Tapered pail with rolled rim, bail and visible dark interior.
    c=V((-.24,-.615,.878))
    def radial(j,r,z):
        return c+V((r*math.cos(j*math.pi/12),r*math.sin(j*math.pi/12),z))
    steel=(.37,.363,.354)
    for j in range(24):
        for r,z,r2,z2 in [(.106,0,.148,.253),(.148,.253,.159,.262),(.159,.262,.139,.271),(.139,.271,.102,.024)]:
            m.poly([radial(j,r,z),radial(j+1,r,z),radial(j+1,r2,z2),radial(j,r2,z2)],'Metal',steel)
        def handle(k):
            return c+V((.147*math.cos(k*math.pi/24),0,.231+.174*math.sin(k*math.pi/24)))
        m.beam(handle(j),handle(j+1),.012,.012,'Metal',IRON,Y)
    gable(m,1.012,.942,2.105,.624,WOOD)
    m.hull((0,0,.35),(1.53,1.54,1.14))
    for side in (-1,1):m.hull((side*.71,0,1.52),(.17,.18,1.56))
    m.hull((0,0,2.352),(1.94,1.83,.42))
    m.export()

shed()
privy()
kennel()
firewood(False)
firewood(True)
well()
