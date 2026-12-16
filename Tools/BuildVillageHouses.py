"""Blender 5.2, open House01.blend before running. All dimensions in metres.
Window joinery and hinges use the same authored parts as the first house.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from VillageGeometry import Model, V, X, Y, Z, WHITE, tint, bpy, math, OUT

# Width, depth, door offset, ridge rise, log tint, roof tint, trim tint,
# openings along the street, right side, rear and left side (local left to right).
CREAM=(4.0,3.2,2.25)
GOLD=(4.3,1.55,.40)
BLUE=(1.48,1.73,2.06)
SLATE=(.76,.81,.86)
PLANS={
 4:(7.4,5.5,2.28,1.87,(1.65,2.06,2.50),(.18,.424,.226),(.76,1.00,.49),[[-2.3,-.38],[0],[],[0]]),
 5:(9.2,5.35,1.29,1.89,(.59,.67,.75),SLATE,GOLD,[[-3.26,-1.54,.18],[],[-2.76,2.76],[]]),
 6:(7.8,5.8,0,2.2,(.85,.85,.89),(.70,.29,.22),BLUE,[[-2.54,2.54],[0],[0],[0]]),
 7:(7.5,6.1,2.34,2.03,(.51,.50,.53),(.52,.68,.82),CREAM,[[-2.34,-.34],[0],[-1.53,1.53],[0]]),
 8:(7.72,5.86,-2.46,2.27,(.67,.69,.73),(.89,.76,.73),CREAM,[[.51,2.39],[0],[],[-1.01,1.01]]),
 9:(6.96,5.4,2.18,1.94,(1.07,1.22,1.27),(.76,.75,.37),GOLD,[[-2.20,-.39],[0],[0],[0]]),
10:(6.36,7.5,1.98,2.54,(.47,.48,.53),(.86,.175,.125),(1.05,1.34,1.65),[[-1.99,-.24],[1.61],[-1.19,1.19],[1.6]]),
11:(7.44,6.30,-2.18,1.86,(1.21,1.06,.85),SLATE,(2.78,2.61,1.60),[[.10,2.08],[-1.35,1.35],[0],[0]]),
12:(7.58,5.54,0,2.14,(.62,.67,.69),(.73,.44,.36),(1.71,1.86,.88),[[-2.35,2.35],[],[0],[]]),
13:(7.35,5.51,-2.24,1.89,(.95,1.02,1.07),SLATE,CREAM,[[-.05,2.09],[0],[-1.37,1.37],[0]])}

def part(model,prefix,transform,colours):
    for ob in bpy.context.scene.objects:
        if ob.type!='MESH' or not ob.name.startswith(prefix) or 'Тюль' in ob.name:continue
        me=ob.data
        off=len(model.points)
        model.points.extend(transform(ob.matrix_world@v.co) for v in me.vertices)
        uv=me.uv_layers[0].uv
        t=me.attributes['Tint']
        for f in me.polygons:
            key=me.materials[f.material_index].name
            if key=='Glass':continue
            mat,col=colours.get(key,('Dark',me.materials[f.material_index].diffuse_color[:3]))
            c=tuple(x*y for x,y in zip(col,t.data[f.index].color))
            model.face([i+off for i in f.vertices],[tuple(uv[j].vector) for j in f.loop_indices],mat,c,f.use_smooth)

def window(m,centre,u,n,paint,scale=1):
    def at(p):
        return centre+u*p[0]*scale+n*p[1]+Z*p[2]*scale
    part(m,'Окно 1.2',lambda p:at((p.x-.115,-p.y-2.36,p.z-2.163)),
         {'Paint':('Timber',(3.82,3.67,3.14)) if paint==CREAM else ('Paint',paint),'Linen':('Timber',(3.55,3.94,4.05)),'Timber':('Timber',WHITE)})
    m.poly([at((i*.414,.024,j*.62)) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],
           'Glass',WHITE,[(.17,.01),(.83,.01),(.83,.99),(.17,.99)])

def door(m,x,y,col):
    part(m,'Дверь',lambda p:p+X*(x+2.26)+Y*(y+2.36),
         {'Ochre':('Ochre',col),'Timber':('Timber',col),'Paint':('Paint',col)})
    for side in (-1,1):
        m.box((x+side*.522,y-.132,1.716),(.134,.23,2.08),'Ochre',tint(col,.85))
    m.box((x,y-.128,2.78),(1.2,.23,.14),'Ochre',col)
    m.box((x,y-.044,1.72),(.949,.07,2.03),'Dark',(.024,.015,.009))

def roof_plane(m,o,u,v,width,run,rise,colour,wave=False):
    # o is the lower edge midpoint. u runs along the eave and v ascends towards the ridge.
    length=math.hypot(run,rise)
    slope=(v*run+Z*rise)/length
    normal=u.cross(slope)
    m.box(o+slope*(length/2)-normal*.083,(width-.03,length,.125),'Timber',(.66,.65,.61),(u,slope,normal),True)
    m.beam(o-u*width/2-Z*.082,o+u*width/2-Z*.082,.104,.167,'Timber',(.75,.78,.74))
    if wave:
        sheets=max(1,round(width/1.1))
        rows=max(1,math.ceil(length/1.94))
        for i in range(sheets):
            x0=width*(i/sheets-.5)
            for j in range(rows):
                c=tint(colour,m.rand.uniform(.89,1.12))
                steps=7*8
                for k in range(steps):
                    pts=[]
                    for a,b in ((k,0),(k+1,0),(k+1,1),(k,1)):
                        pos=x0+width/sheets*a/steps
                        pts.append(o+u*pos+slope*((j+b)*length/rows-.046*(1-b))+
                                   normal*(.013+.023*math.cos(a*math.pi/4)+j*.009))
                    m.poly(pts,'Roof',c,[(p.dot(u)/2.22,p.dot(slope)/2.22) for p in pts])
                    if j==0:m.poly([pts[1],pts[0],pts[0]-normal*.024,pts[1]-normal*.024],'Roof',tint(c,.75))
                for f in (1/7,5/7):
                    m.box(o+u*(x0+width/sheets*f)+slope*((j+.13)*length/rows)+normal*(.04+j*.009),
                          (.033,.033,.015),'Metal',(.15,.145,.12),(u,slope,normal))
    else:
        count=round(width/.57)
        for i in range(count):
            a=o+u*width*((i+.5)/count-.5)+slope*length/2
            c=tint(colour,m.rand.uniform(.86,1.12))
            m.box(a,(width/count,length+.044,.035),'Roof',c,(u,slope,normal))
            m.box(a+u*width/(2*count)+normal*.03,(.021,length+.046,.055),'Roof',tint(c,.72),(u,slope,normal))
    for side in (-1,1):
        a=o+side*u*width/2
        m.beam(a,a+slope*length,.087,.135,'Roof',tint(colour,.74))

def roof(m,no,w,d,rise,colour,trim):
    top=3.29+rise
    if no==7:
        corners=[V((x*(w+.52),y*(d+.52),3.29)) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
        peak=Z*top
        for i,a in enumerate(corners):
            b=corners[(i+1)%4]
            m.poly([a,b,peak],'Roof',colour)
            m.beam(a,b,.15,.16,'Timber')
            m.beam(a,peak,.11,.105,'Roof',colour)
            # Clip parallel corrugations to the hips, measured from the eave midpoint.
            slope=peak-(a+b)*.5
            u=(b-a).normalized()
            normal=u.cross(slope).normalized()
            count=8*round((b-a).length/.15)
            def sheet(k):
                base=a.lerp(b,k/count)+normal*(.028+.022*math.cos(k*math.pi/4))
                return base,base+slope*(1-abs(2*k/count-1))
            for j in range(count):
                p,q=sheet(j)
                r,s=sheet(j+1)
                pts=[p,r]+([s] if j+1<count else [])+([q] if j else [])
                m.poly(pts,'Roof',colour,[(v.dot(u)/2.22,v.dot(slope.normalized())/2.22) for v in pts])
                m.poly([r,p,p-normal*.021,r-normal*.021],'Roof',tint(colour,.71))
            m.beam(a+Z*.045,peak+Z*.045,.16,.075,'Roof',colour)
        m.hull((0,0,3.65),(w*1.65,d*1.63,.88))
    else:
        end=no in (10,11)
        u,v,half,run=(Y,-X,d,w) if end else (X,Y,w,d)
        for sign in (-1,1):
            roof_plane(m,-sign*v*(run+.47)+Z*3.29,sign*u,sign*v,(half+.46)*2,run+.47,rise,colour,no in (5,11,13))
            n=sign*u
            # Boards and the pierced vent or attic light on each gable.
            c=(.64,.76,.79) if no==6 else (.40,.40,.40) if no==10 else (.55,.68,.42) if no==12 else (.81,.78,.69)
            count=round((run+.2)*2/.162)
            for i in range(count):
                t=(i-(count-1)*.5)*(run+.2)*2/count
                h=rise*(1-abs(t)/(run+.47))+.07
                m.box(n*(half+.09)+v*t+Z*(3.19+h*.5),((run+.2)*2/count-.004,.088,h),
                      'Timber',tint(c,m.rand.uniform(.82,1.1)),(v,n if sign<0 else -n,Z))
            m.beam(n*(half+.13)-v*(run+.24)+Z*3.29,n*(half+.13)+v*(run+.24)+Z*3.29,.13,.148)
            a=n*(half+.204)+Z*(3.23+rise*.40)
            if no in (5,10,12):
                window(m,a,n.cross(Z)*-1,n,trim,.48)
            else:
                m.box(a,(.35,.047,.44),'Dark',(.014,.012,.009),(v,-u,Z))
                for j in range(5):m.box(a+n*.037+Z*(j-2)*.083,(.37,.071,.033),'Timber',c,(v,-u,Z))
        m.box(Z*(top+.026),(2*half+1,.204,.104),'Roof',tint(colour,.89),(u,v,Z))
    x,y=(.12,.05) if no==7 else (.37 if no in (10,11) else -.92,-.35)
    p=V((x,y,top-5.07))
    part(m,'Печная труба',lambda v:v+V((-1.43,.474,0))+p,{'Brick':('Brick',WHITE if no not in (5,6,11) else (1.95,3.45,4.93))})
    m.box((x,y,top-.44),(.47,.38,1.01),'Brick',WHITE,solid=True)


def porch(m,no,x,d,colour):
    side=no==6
    closed=no==11
    wide=no==5
    w=1.92 if wide else 1.57 if side else 1.02
    p=x+.87 if wide else x
    y=-d-1.31
    ground=(.66,.62,.56)
    m.box((p,y+.54,.097),(2*w,1.08,1.166),'Timber',ground,solid=True)
    for i in range(7):
        m.box((p,y+.085+i*.155,.674),(2*w+.06,.15,.045),'Timber',tint(ground,m.rand.uniform(.9,1.23)))
    finish=(.38,.86,.62) if no in (4,13) else (1.05,1,1.04)
    for sign in (-1,1):
        a=p+sign*(w-.07)
        m.box((a,y+.055,1.8),(.141,.143,2.26),'Timber',finish,solid=True)
        m.beam((a,y+.06,2.38),(a,y+.61,3.04),.09,.11,'Timber',finish,X)
        if no in (4,5,6,9,10,12,13) and not(side and sign<0):
            m.box((a,y+.61,1.45),(.119,1.21,.088),'Timber',finish,solid=True)
            for j in range(7):
                m.box((a,y+.19+.148*j,1.04),(.059,.067,.78),'Timber',tint(finish,m.rand.uniform(.85,1.17)))
    if wide or side:
        start,end=(p-w,p+w) if side else (x+.68,p+w)
        m.box(((start+end)/2,y+.025,1.45),(end-start,.112,.084),'Timber',solid=True)
        m.box((start+.03,y+.025,1.07),(.10,.11,.8))
        for j in range(1,16):
            m.box((start+(end-start)*j/16,y+.025,1.057),(.062,.063,.76),'Timber',tint(WHITE,m.rand.uniform(.71,1.14)))
    if closed:
        for sign in (-1,1):
            for j in range(8):
                m.box((x+sign*w,y+.072+.142*j,1.82),(.082,.137,2.35),'Timber',tint(WHITE,m.rand.uniform(.84,1.24)))
            m.hull((x+sign*w,y+.55,1.82),(.082,1.12,2.38))
            m.box((x+sign*.79,y,1.81),(.48,.16,2.27),'Timber')
        m.hull((x,y,1.8),(2*w,.14,2.3))
        window(m,V((x-w+.07,y+.54,1.97)),-Y,-X,CREAM,.48)
    door(m,x,y if closed else -d,(.36,1.24,.62) if no in (4,13) else (1.1,.76,.67) if no in (5,11) else (.55,1.15,1.36))
    roof_plane(m,V((p,y-.23,2.94)),X,Y,2*w+.43,1.48,.32,colour,no in (5,11,13))
    if closed:
        # The steps meet the outside of the vestibule.
        m.box((x,y-.17,.071),(1.77,.38,1.228),'Timber',solid=True)
        y-=.36
    for j in range(3):
        z=(j+1)*.17
        a=V((p-w-.725+.29*j,y+.535,0)) if side else V((x,y-.725+.29*j,0))
        size=(.306,1.1) if side else (1.49 if wide else 1.81,.306)
        m.box(a+Z*(z/2-.16),(*size,z+.244),'Timber',ground)
        m.box(a+Z*(z-.019),(*size,.038),'Timber',tint(ground,1.31))
        m.hull(a+Z*(z-.13)/2,(*size,z+.13))
    return (d+.775,w+.725) if side else (-y+.725,-x)

def build(no):
    width,depth,x,rise,wood,colour,paint,openings=PLANS[no]
    m=Model('LogHouse%02d'%no,no)
    w,d=width/2,depth/2
    m.hull((0,0,1.43),(width+.32,depth+.32,3.85))
    m.box((0,0,.055),(width+.34,depth+.34,1.012),'Brick' if no in (8,10) else 'Stone',(.71,.7,.69))
    for i,(n,u,a,b) in enumerate([(-Y,X,d,w),(X,Y,w,d),(Y,-X,d,w),(-X,-Y,w,d)]):
        for level in range(11):
            z=.667+.255*level+.032*(i%2)
            cuts=[(t-.437,t+.437) for t in openings[i] if 3<=level<=8]
            if i==0 and no!=11 and level<=8:cuts.append((x-.49,x+.49))
            edge=-b-m.rand.uniform(.28,.32)
            for lo,hi in sorted(cuts)+[(b+m.rand.uniform(.28,.32),0)]:
                loc=n*a+Z*z
                m.log(loc+u*edge,loc+u*lo,m.rand.uniform(.143,.15),tint(wood,m.rand.uniform(.86,1.11)*min(1,.72+.1*level)))
                edge=hi
        for t in openings[i]:
            window(m,n*a+Z*2.163+u*t,u,n,paint if no!=10 or i==0 else CREAM)
        if no==4:
            for j in range(round(b*12)):
                m.box(n*(a+.18)+u*(2*b*((j+.5)/round(b*12)-.5))+Z*.079,
                      (2*b/round(b*12)-.004,.075,.909),'Timber',tint(WHITE,m.rand.uniform(.57,.84)),(u,-n,Z))
        elif no not in (8,10):
            for row in range(3):
                count=round((b+.2)*m.rand.uniform(4.4,5.5))
                for j in range(count):
                    center=n*(a+.153)+u*(2*(b+.155)*((j+.5)/count-.5))+Z*(.406-.281*row)
                    m.box(center,(2*(b+.155)/count-.008,m.rand.uniform(.126,.179),m.rand.uniform(.263,.289)),
                          'Stone',tint(WHITE,m.rand.uniform(.73,1.18)),(u,-n,Z))
    roof(m,no,w,d,rise,colour,paint)
    along,across=porch(m,no,x,d,colour)
    m.export()
    print('PLAN',no,round((d+.2)*100),round((w+.2)*100),round(along*100,2),round(across*100,2))

for number in PLANS:
    build(number)
