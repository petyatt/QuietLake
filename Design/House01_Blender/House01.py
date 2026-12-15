"""Run with Blender 5.2 in background. Metric coordinates, +Z up, -Y front."""
import bpy, math, random, sys, time, os
from math import pi, sin, cos, sqrt, atan2, hypot
from mathutils import Vector as V
from pathlib import Path
from functools import lru_cache
D=Path(__file__).resolve().parent
bpy.ops.wm.read_factory_settings(use_empty=True)
s=bpy.context.scene
s.unit_settings.system='METRIC'
r=random.Random(1812); uf=r.uniform
Z=V((0,0,1));X=V((1,0,0));Y=V((0,1,0))
def collection(title):
    c=bpy.data.collections.new(title)
    s.collection.children.link(c)
    return c
base=collection('01   |   Каменный цоколь')
shell=collection('02   |   Сруб')
openings=collection('03   |   Окна и резьба')
entry=collection('04   |   Вход и крыльцо')
attic=collection('05   |   Фронтоны и стропила')
roof=collection('06   |   Кровля и труба')
studio=collection('07   |   Студия • скрыть для экспорта')
sizes=dict(Pine=(4.8,2.1),Timber=(3.1,1.6),Paint=(3.1,1.6),Ochre=(3.1,1.6),Linen=(3.1,1.6),Rings=(.72,.72),Slate=(2.22,2.22),Granite=(1.32,1.32),Brick=(.86,.86))
M={}
def shader(k,col,rough,metal=0):
    m=M[k]=bpy.data.materials.new(k)
    m.diffuse_color=(*col,1)
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*col,1)
    p.inputs['Roughness'].default_value=rough
    p.inputs['Metallic'].default_value=metal
    if k in ('Timber','Pine','Rings','Brick','Granite','Slate'):p.inputs['Specular IOR Level'].default_value=.29
    return m,p
@lru_cache(None)
def texfile(t):
    im=bpy.data.images.load(str(D/'Textures'/(t+'.png')))
    if 'BaseColor' not in t: im.colorspace_settings.name='Non-Color'
    assert tuple(im.size)==(4096,4096)
    return im
for k in sizes:
    m,p=shader(k,{'Paint':(.05,.1,.11),'Linen':(.8,.69,.5),'Slate':(.22,.21,.2),'Brick':(.39,.11,.06),'Granite':(.22,.18,.14),'Ochre':(.23,.068,.03)}.get(k,(.29,.17,.085)),.6)
    nt=m.node_tree; new=nt.nodes.new; link=nt.links.new
    def tex(kind,y):
        n=new('ShaderNodeTexImage'); n.location=(-1010,y);n.width=245
        n.image=texfile(('Paint' if k in ('Linen','Ochre') and kind!='BaseColor' else k)+'_'+kind)
        return n.outputs[0]
    tint=new('ShaderNodeAttribute');tint.attribute_name='Tint';tint.location=(-710,650)
    mix=new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1;mix.location=(-490,340)
    link(tex('BaseColor',395),mix.inputs[1]);link(tint.outputs[0],mix.inputs[2]);ao=new('ShaderNodeAmbientOcclusion');ao.location=(-280,560);ao.samples=5
    ao.inputs['Distance'].default_value=.208
    link(mix.outputs[0],ao.inputs['Color']);link(ao.outputs[0],p.inputs['Base Color'])
    link(tex('Roughness',60),p.inputs['Roughness'])
    normal=new('ShaderNodeNormalMap');normal.location=(-510,-265);normal.inputs[0].default_value=.68 if k!='Granite' else .88
    link(tex('Normal',-260),normal.inputs[1]);link(normal.outputs[0],p.inputs['Normal'])
    nt.nodes.active=next(n for n in nt.nodes if n.type=='TEX_IMAGE' and 'BaseColor' in n.image.name)
for k,c,rough,metal in [('Iron',(.056,.044,.033),.38,.71),('Zinc',(.142,.145,.153),.44,.69),('Rust',(.21,.094,.034),.65,.42),('Gap',(.018,.009,.005),.93,0),('Soot',(.006,.005,.004),.97,0),('Finish',(.52,.38,.17),.46,.61),('Putty',(.39,.323,.23),.83,0),('Floor',(.79,.78,.765),.91,0),('Thread',(.73,.667,.54),.77,0)]:
    shader(k,c,rough,metal)
m,p=shader('Glass',(.86,.92,.97),.022)
p.inputs['Transmission Weight'].default_value=1
p.inputs['IOR'].default_value=1.47
# Two surfaces are retained for reflections, transparent shadows light the fabric.
nt=m.node_tree
path=nt.nodes.new('ShaderNodeLightPath');path.location=(-540,380)
mx=nt.nodes.new('ShaderNodeMixShader');mx.location=(360,160)
tr=nt.nodes.new('ShaderNodeBsdfTransparent');tr.location=(0,490)
nt.links.new(path.outputs['Is Shadow Ray'],mx.inputs[0])
nt.links.new(p.outputs[0],mx.inputs[1]);nt.links.new(tr.outputs[0],mx.inputs[2])
out=nt.nodes.get('Material Output');out.location=(620,140)
nt.links.new(mx.outputs[0],out.inputs['Surface'])
m,p=shader('Voile',(.66,.609,.51),.91)
p.inputs['Alpha'].default_value=.48
p.inputs['Emission Color'].default_value=(.31,.287,.237,1)
p.inputs['Emission Strength'].default_value=.19
cotton=M['Thread'].node_tree.nodes.get('Principled BSDF')
cotton.inputs['Emission Color'].default_value=(.75,.70,.59,1)
cotton.inputs['Emission Strength'].default_value=.38
def orient(which,L=0):
    global U,N,O
    U,N=[(X,-Y),(-X,Y),(Y,X),(-Y,-X)][which]
    O=N*L
def pos(x,y,z): return O+U*x+N*y+Z*z
orient(0)
def tint(t):return (t,t,t,1) if isinstance(t,(int,float)) else (*t,1)
class Mesh:
    def __init__(self,name,group,bv=0):
        self.name,self.group,self.bv=name,group,bv
        self.v=[];self.faces=[];self.uv=[];self.col=[];self.mat=[];self.keys=[];self.smooth=[]
    def verts(self,pts):
        n=len(self.v)
        self.v.extend(pts)
        return list(range(n,len(self.v)))
    def face(self,ids,k,t=1,uv=None,sm=False):
        if k not in self.keys:self.keys.append(k)
        self.faces.append(ids);self.mat.append(self.keys.index(k));self.col.extend(tint(t))
        self.smooth.append(sm)
        if uv is None:
            a,b,c=[self.v[i] for i in ids[:3]]
            n=(b-a).cross(c-a).normalized()
            dv=min([X,Y,Z],key=lambda x:abs(x.dot(n)))
            du=n.cross(dv);w,h=sizes.get(k,(1,1))
            uv=[(self.v[i].dot(du)/w,self.v[i].dot(dv)/h) for i in ids]
        self.uv.extend(q for pair in uv for q in pair)
    def finish(self,pivot=None):
        if not self.v:return
        me=bpy.data.meshes.new(self.name)
        if pivot is None: pivot=sum(self.v,V())/len(self.v)
        me.from_pydata([q-pivot for q in self.v],[],self.faces)
        for k in self.keys:me.materials.append(M[k])
        me.polygons.foreach_set('material_index',self.mat)
        me.polygons.foreach_set('use_smooth',self.smooth)
        me.uv_layers.new(name='UV_Metric').data.foreach_set('uv',self.uv)
        me.color_attributes.new(name='Tint',type='FLOAT_COLOR',domain='FACE').data.foreach_set('color',self.col)
        me.update()
        ob=bpy.data.objects.new(self.name,me)
        ob.location=pivot;self.group.objects.link(ob)
        if self.bv:
            mod=ob.modifiers.new('Мягкая кромка','BEVEL');mod.width=self.bv;mod.segments=3
            mod.limit_method='ANGLE';mod.angle_limit=.54;mod.harden_normals=True;mod.use_clamp_overlap=True
            mod=ob.modifiers.new('Нормали','WEIGHTED_NORMAL');mod.keep_sharp=True
        return ob
def block(b,center,axes,dim,k,t=1,grain=None):
    # Local orthogonal frame; longest dimension follows the timber grain
    e,f,g=axes
    if e.cross(f).dot(g)<0:f=-f
    u,v,w=dim
    a=b.verts([center+e*(i*u/2)+f*(j*v/2)+g*(l*w/2) for l in (-1,1) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]])
    gr=dim.index(max(dim)) if grain is None else grain
    scale=sizes.get(k,(1,1));s0=r.random();s1=r.random()
    for ids,abc in [([3,2,1,0],[0,1]),([4,5,6,7],[0,1]),([0,1,5,4],[0,2]),([1,2,6,5],[1,2]),([2,3,7,6],[0,2]),([3,0,4,7],[1,2])]:
        if abc[1]==gr:abc.reverse()
        ax,ay=[(e,f,g)[i] for i in abc]
        ix=[a[i] for i in ids]
        b.face(ix,k,t,[(s0+(b.v[i]-center).dot(ax)/scale[0],s1+(b.v[i]-center).dot(ay)/scale[1]) for i in ix])
def box(b,x,y,z,w,d,h,k='Timber',t=1,grain=None):block(b,pos(x,y,z),(U,N,Z),(w,d,h),k,t,grain)
def rail(b,x,y,z,x2,y2,z2,d,h,k='Timber',t=1):
    a=pos(x,y,z);c=pos(x2,y2,z2)
    e=(c-a).normalized();f=e.cross(Z if abs(e.z)<.995 else N).normalized()
    block(b,(a+c)/2,(e,f,e.cross(f)),((a-c).length,d,h),k,t,0)
def rod(b,a,c,radius,k='Iron',n=12,t=1,rad2=None):
    e=(c-a).normalized();f=e.cross(Z if abs(e.z)<.9 else Y).normalized();g=e.cross(f)
    dirs=[f*cos(i*2*pi/n)+g*sin(i*2*pi/n) for i in range(n)]
    st=b.verts(a+radius*q for q in dirs);en=b.verts(c+(radius if rad2==None else rad2)*q for q in dirs)
    b.face(st[::-1],k,t);b.face(en,k,t)
    for j in range(n):b.face([st[j-1],st[j],en[j],en[j-1]],k,t,sm=True)
def nail(b,x,y,z,sz=.006,k='Iron'):
    rod(b,pos(x,y-.003,z),pos(x,y+.004,z),sz,k,9,rad2=sz*.8)
def outline(b,xz,y0,y1,k,t=1):
    if sum(u*v1-u1*v for (u,v),(u1,v1) in zip(xz,xz[1:]+xz[:1]))<0:xz=xz[::-1]
    a=b.verts(pos(x,y0,z) for x,z in xz);c=b.verts(pos(x,y1,z) for x,z in xz)
    w,h=sizes.get(k,(1,1))
    uv=[(x/w,z/h) for x,z in xz]
    b.face(a[::-1],k,t,uv[::-1]);b.face(c,k,t,uv)
    for j in range(len(a)):b.face([a[j-1],a[j],c[j],c[j-1]],k,t)
# Foundation. Jittered fieldstone courses, individually rounded along Voronoi boundaries.
def cut(poly,dx,dz,d):
    out=[]
    for i,(x,z) in enumerate(poly):
        a,h=poly[i-1];u=a*dx+h*dz-d;v=x*dx+z*dz-d
        if (u<0)!=(v<0):out.append((a+(x-a)*u/(u-v),h+(z-h)*u/(u-v)))
        if v<=0:out.append((x,z))
    return out
def stones(side,l,t):
    orient(side,t)
    b=Mesh('Бут • '+str(side+1),base)
    coords=[]
    for row in range(3):
        count=round(l*2/uf(.215,.31))
        for i in range(count):
            coords.append((-l+2*l*(i+uf(.2,.8))/count,(row+uf(.23,.77))*.18))
    for x,z in coords:
        p=[(-l,.002),(l,.002),(l,.542),(-l,.542)]
        for a,h in coords:
            if a==x and h==z:continue
            if abs(x-a)<.91:p=cut(p,a-x,h-z,(a*a+h*h-x*x-z*z)/2)
        def soften(p):
            return [(a+(c-a)*f,h+(d-h)*f) for (a,h),(c,d) in zip(p,p[1:]+p[:1]) for f in (.22,.78)]
        p=soften(soften(p))
        c=uf(.62,1.46)
        tintc=r.choice([(c*.87,c*.949,c*1.03),(c*1.09,c,.9*c),(c,c,c),(1.08*c,.85*c,.74*c)])
        press=uf(.018,.053);run=r.random()
        for i,(sz,dy) in enumerate(((.83,-.06),(.977,-.009),(.95,.008),(.81,.018),(.55,.022+press*.29),(.24,press))):
            ring=b.verts(pos(x+(a-x)*sz,dy+uf(-.003,.003),z+(d-z)*sz) for a,d in p)
            def add(ids):b.face(ids,'Granite',tintc,[(b.v[j].dot(U)/1.32+run,b.v[j].z/1.32) for j in ids],True)
            if not i:add(ring[::-1])
            else:
                for j in range(len(p)):add([prev[j-1],prev[j],ring[j],ring[j-1]])
            prev=ring
        add(ring)
    b.finish()
A=3.70;B=2.36
b=Mesh('Известковый раствор',base,.018)
box(b,0,0,.274,2*A+.438,2*B+.438,.548,'Granite',1.23)
b.finish()
walls=[(A,B,[-2.26,.115,2.225]),(A,B,[-1.42,1.42]),(B,A,[-1.01,1.01]),(B,A,[0])]
for i,(l,t,_) in enumerate(walls):stones(i,l+.24,t+.226)
def log(b,x0,x1,z,radius,offset,end0,end1,seed):
    seg=48;step=max(5,round((x1-x0)*11));shift=uf(0,5)
    def addCap(ids,sign,x):
        ang=uf(0,6.28);cx=r.choice([.25,.75]);cy=r.choice([.25,.75])
        def ringUV(p):
            y=p.dot(N);v=p.z-z
            y-=O.dot(N)
            return (cx+(y*cos(ang)-v*sin(ang))/.72,cy+(y*sin(ang)+v*cos(ang))/.72)
        # cos(theta) outward, sin(theta) up -> normal -U
        ii=ids if sign<0 else ids[::-1]
        b.face(ii,'Rings',uf(.81,1.13),[ringUV(b.v[q]) for q in ii])
        if not (end0 if sign<0 else end1):return
        for m in range(r.randint(2,4)):
            theta=uf(-.35,.35)+(1.57 if m==0 else uf(0,6.28))
            start=uf(.03,.11) if m else uf(.002,.026)
            for j in range(9):
                a=start+(.123-start)*j/8
                dy=cos(theta)*a+uf(-.0015,.0015);dz=sin(theta)*a+uf(-.0015,.0015)
                w=uf(.0011,.0035)*(1.35-j/10)
                edge=b.verts(pos(x+sign*.00065,dy+v*sin(theta)*w,z+dz-v*cos(theta)*w) for v in (-1,1))
                if j:b.face(prev+edge[::-1],'Gap')
                prev=edge
    tintVal=uf(.71,1.09)
    for i in range(step+1):
        x=x0+(x1-x0)*i/step
        def point(a):
            rr=radius+.0018*sin(4*a+seed+x*.7)+.0008*cos(7*a-seed+x*2)+.0017*cos(x*3+seed)
            return pos(x,cos(a)*rr,sin(a)*rr*.955+z+sin(x*2+seed)*.002)
        ids=b.verts(point(2*pi*j/seg) for j in range(seg))
        if i==0:addCap(ids,-1,x)
        else:
            for j in range(seg):
                uv=[(a/4.8+shift,offset+j1*(2*pi*radius/seg)/2.1) for a,j1 in [(lastX,j-1),(x,j-1),(x,j),(lastX,j)]]
                b.face([last[j-1],ids[j-1],ids[j],last[j]],'Pine',tintVal,uv,True)
        last=ids;lastX=x
    addCap(ids,1,x)
for side,(l,t,holes) in enumerate(walls):
    orient(side,t)
    for row in range(11):
        z=.671+.254*row+(.022 if side>=2 else 0)
        gaps=[]
        for q in holes:
            door=side==0 and q<0
            if (.717 if door else 1.516)<z+.114 and z-.115<(2.796 if door else 2.817):
                gaps.append((q-.483,q+.483))
        b=Mesh(['Фасад','Задняя стена','Правый торец','Левый торец'][side]+' • венец %02d'%(row+1),shell,.003)
        left=-l-uf(.285,.316)
        rad=uf(.145,.152)
        for a,h in gaps+[(l+uf(.286,.317),0)]:
            log(b,left,a,z,rad,uf(0,.99),left<-l,a>l,r.random()*10)
            if row<10:box(b,(left+a)/2,0,z+.127,a-left-.051,.119,.031,'Timber',.38)
            left=h
        b.finish()
print('LOGS',flush=True)
# Hand-shaped window trims, glass, and individually gathered half curtains
def diamond(b,x,y,z,w,h):
    outline(b,[(x,z+h),(x+w,z),(x,z-h),(x-w,z)],y,y+.017,'Paint',.79)
    ids=b.verts([pos(x+dx,y+.016,z+dz) for dx,dz in [(0,h),(w,0),(0,-h),(-w,0)]])
    apex=b.verts([pos(x,y+.041,z)])[0]
    for i in range(4):b.face([ids[i],ids[i-1],apex],'Paint',1.36)
def thread(b,points,sz):
    for j,point in enumerate(points):
        d=(points[min(len(points)-1,j+1)]-points[max(0,j-1)]).normalized()
        h=N.cross(d).normalized()
        ids=b.verts([point+sz*(N*cos(n*pi*.5)+h*sin(n*pi*.5)) for n in range(4)])
        if j:
            for n in range(4):b.face([last[n-1],last[n],ids[n],ids[n-1]],'Thread',sm=True)
        last=ids
def fabric(c,name):
    b=Mesh(name+' • Тюль',openings)
    rod(b,pos(c-.425,-.01,1.95),pos(c+.425,-.01,1.95),.004,'Zinc')
    for side in [-1,1]:
        phase=uf(0,6)
        def curtain(f,a,extra=0):
            y=.019*sin(2*pi*6*f+.53*a+phase)+.004*cos(f*24*pi+.9*a+phase)-.011
            return pos(c+side*(.018+.39*f+.012*a*cos(f*pi)),y+extra,1.558+.39*a+.006*sin(8*pi*f)+.004*sin(22*pi*f))
        for i in range(121):
            pts=b.verts(curtain(i/120,a/8) for a in range(9))
            if i:
                for j in range(8):b.face([prev[j],pts[j],pts[j+1],prev[j+1]],'Voile',sm=True)
            prev=pts
        for v in (.03,.08,.98,1):
            thread(b,[curtain(i/120,v,.001) for i in range(121)],.0022)
        for i in range(10):
            f=(i+.5)/10
            thread(b,[curtain(f+.04*cos(j*pi/8),1+.027*sin(j*pi/8),.0015) for j in range(17)],.002)
        for i in range(4):
            f=(i+.5)/4
            for j in range(2):
                thread(b,[curtain(f+(k/20-.5)*.246,.23+(.065+.026*j)*cos(k*pi/10)+.04*j,.0025) for k in range(21)],.00175)
            for j in range(6):
                theta=j*pi/3
                thread(b,[curtain(f+.039*(cos(theta)+cos(theta+k*pi/7)),.404+.061*(sin(theta)+sin(theta+k*pi/7)),.0032) for k in range(15)],.00245)
            thread(b,[curtain(f+.02*sin(k*pi/9),.165+k*.011,.002) for k in range(22)],.002)
    b.finish()
def window(c,name):
    b=Mesh(name+' • Косяки и переплёт',openings,.003)
    box(b,c,-.057,1.412,.975,.193,.229,'Pine',.87)
    box(b,c,0,1.463,.99,.297,.113,'Timber',.83)
    box(b,c,0,2.839,1.03,.304,.089,'Timber')
    for i in (-1,1):
        x=c+.438*i
        box(b,x,-.003,2.155,.095,.282,1.354,'Timber',.73)
        box(b,x,.123,2.168,.073,.099,1.33,'Linen',uf(.85,1.11))
        box(b,x+i*.03,.169,2.155,.016,.034,1.304,'Linen',.84)
    for z in [1.534,2.791]:
        box(b,c,.12,z,.842,.108,.062,'Linen')
    box(b,c,.12,2.326,.827,.102,.052,'Linen',.89)
    box(b,c,.135,2.168,.049,.101,1.24,'Linen')
    for i in (-1,1):
        for a,h in [(1.561,2.3),(2.352,2.767)]:
            x=c+.214*i
            for j in (-1,1):
                box(b,x+.183*j,.147,(a+h)*.5,.012,.022,h-a,'Putty')
            for z in [a,h]:
                box(b,x,.148,z,.374,.024,.013,'Linen',.76)
            box(b,x,.132,(a+h)*.5,.38,.004,h-a,'Glass')
    b.finish()
    b=Mesh(name+' • Наличники',openings,.0035)
    for i in (-1,1):
        x=c+.536*i
        outline(b,[(x-.06,2.974),(x-.06,1.333),(x+.035,1.333),(x+.06,1.375),(x+.06,2.974)],.116,.215,'Paint',uf(.9,1.13))
        box(b,x,.212,2.18,.101,.017,1.621,'Paint',.89)
        for j in [-1,1]:box(b,x+j*.045,.222,2.19,.008,.009,1.622,'Paint',1.48)
        diamond(b,x,.224,2.852,.031,.104)
        for z in (1.426,1.59,2.72,2.961):nail(b,x,.222,z,.005)
    outline(b,[(c-.565,2.823),(c+.565,2.823),(c+.565,2.964),(c+.33,2.964),(c,3.092),(c-.33,2.964),(c-.565,2.964)],.127,.216,'Paint',1.09)
    box(b,c,.201,2.834,.964,.071,.022,'Paint',.67)
    box(b,c,.179,1.451,1.07,.066,.071,'Paint',.84)
    box(b,c,.209,1.513,1.277,.19,.045,'Paint',1.1)
    box(b,c,.293,1.529,1.283,.024,.013,'Paint',1.69)
    for i in (-1,1):
        box(b,c+i*.485,.218,2.982,.343,.159,.044,'Paint',1.12)
        box(b,c+i*.485,.243,2.954,.31,.078,.019,'Paint',.65)
        rail(b,c,.215,3.102,c+i*.33,.215,2.98,.155,.047,'Paint',1.07)
        rail(b,c,.25,3.075,c+i*.326,.25,2.951,.071,.014,'Paint',.54)
        rail(b,c,.285,3.12,c+i*.33,.285,2.998,.024,.009,'Paint',1.54)
    diamond(b,c,.218,2.954,.043,.094)
    diamond(b,c,.181,1.395,.045,.082)
    for i in (-1,1):
        for z in [1.685,2.19,2.636]:
            box(b,c+i*.408,.174,z,.034,.009,.042,'Zinc',.61)
            rod(b,pos(c+i*.398,.18,z-.027),pos(c+i*.398,.18,z+.027),.0065,'Iron')
    b.finish()
    fabric(c,name)
for i,(l,t,holes) in enumerate(walls):
    orient(i,t)
    for j,x in enumerate(holes):
        if i!=0 or x>0:window(x,'Окно %d.%d'%(i+1,j+1))
# Porch, hinges and leaf, with origin precisely on the hinge pin
orient(0,B)
c=-2.26
b=Mesh('Крыльцо • доски и проступи',entry,.005)
for j in range(8):
    y=.168+j*.143
    box(b,c,y,.653,2.147,.141,.063,'Timber',uf(.88,1.39))
    for i in (-1,1):
        for d in (-.041,.041):nailPos=pos(c+i*.98,y+d,.684);rod(b,nailPos,nailPos+Z*.002,.0048)
for j in range(3):
    y=1.28+.276*j
    z=.678-.1695*(j+1)
    box(b,c,y,z-.024,2.02,.305,.048,'Timber',uf(1,1.41))
    box(b,c,y+.106,z-.121,1.96,.046,.147,'Timber',.86)
    for i in (-1,1):
        box(b,c+i*.944,y,(z-.045)/2,.068,.285,z-.045,'Timber')
        for d in (-.086,.086):
            a=pos(c+i*.94,y+d,z)
            rod(b,a,a+Z*.002,.006)
for i in (-1,1):
    for j in range(7):
        box(b,c+i*1.016,.23+j*.141,.32,.06,.138,.64,'Timber',uf(.62,1.19))
    x=c+i*.98
    for lo,hi,w in [(0,.638,.15),(.684,1.527,.166),(1.526,1.56,.194),(1.56,1.593,.177),(1.59,2.85,.151)]:
        box(b,x,1.074,(lo+hi)/2,w,w,hi-lo,'Timber',1.33)
    rail(b,x,1.074,2.345,x-i*.46,1.074,2.803,.105,.117,'Timber',1.14)
    rail(b,x,1.074,2.402,x,.648,2.93,.11,.115,'Timber',1.12)
    for z in [.78,1.46,2.48,2.77]:nail(b,x,1.157 if z<1.5 else 1.15,z,.009,'Rust')
    for j in range(6):box(b,c+i*(1.032-j*.132),1.154,.313,.129,.041,.618,'Timber',.79)
box(b,c,1.157,.553,1.92,.062,.145,'Timber',.8)
box(b,c,1.073,2.832,2.307,.164,.128,'Timber',.82)
for x in [c-1.12,c+1.12,c-.56,c,c+.56]:
    rail(b,x,.092,3.103,x,1.32,2.881,.083,.112,'Timber',.86)
for i in range(8):
    y=.181+.151*i
    box(b,c,y,3.152-.181*(y-.092),2.33,.149,.047,'Timber',.88)
for i in (-1,1):
    x=c+i*.501
    box(b,x,-.024,1.751,.126,.27,2.14,'Timber',.76)
    box(b,x,.159,1.737,.131,.11,2.102,'Ochre',.73)
    box(b,x+i*.049,.215,1.735,.024,.029,2.10,'Timber',.72)
    box(b,x-i*.055,.206,1.735,.021,.015,2.09,'Ochre',.92)
box(b,c,.019,2.773,1.135,.399,.14,'Ochre',.73)
box(b,c,.119,.716,1.04,.26,.054,'Timber',1.19)
b.finish()
b=Mesh('Дверь • ось на петлях',entry,.0027)
box(b,c,.072,1.72,.902,.053,1.978,'Timber',.52)
for i in range(6):
    x=c+(i-2.5)*.1475
    box(b,x,.127,1.727,.145,.059,1.961,'Ochre',uf(.8,1.17))
    for z in (.88,1.78,2.58):nail(b,x,.157,z,.0055)
for z in (.938,2.506):
    x=c-.446
    outline(b,[(x,z-.028),(x+.208,z-.019),(x+.241,z),(x+.208,z+.019),(x,z+.028)],.157,.166,'Iron')
    rod(b,pos(x,.174,z-.052),pos(x,.174,z+.055),.012,'Iron')
    for dx in (.028,.145,.203):nail(b,x+dx,.167,z,.006,'Rust')
x=c+.325
box(b,x,.166,1.742,.062,.019,.245,'Iron')
for z in (1.622,1.861):
    nail(b,x,.167,z,.031);nail(b,x,.175,z,.006,'Zinc')
nail(b,x,.183,1.702,.01,'Soot')
box(b,x,.18,1.688,.008,.009,.029,'Soot')
rod(b,pos(x,.175,1.779),pos(x,.246,1.779),.016)
rod(b,pos(x,.242,1.779),pos(x-.144,.242,1.779),.016,'Iron',24,rad2=.011)
for j in (0,.122):rod(b,pos(x-j,.242,1.779),pos(x-j-.007,.242,1.779),.0175,'Finish')
door=b.finish(pos(c-.446,.174,1.72))
door['hinge']='Local Z'
# Interior floor and ceiling prevent light leaking through the openings.
orient(0)
b=Mesh('Пол и подшивка потолка',shell,.002)
for j in range(29):box(b,0,-2.24+j*.16,.66,7.33,.159,.087,'Timber',uf(.51,.86))
box(b,0,0,3.325,7.5,4.827,.098,'Timber',.68)
b.finish()
print('JOINERY',flush=True)
ridge=5.19;run=2.817;pitch=.608
def rz(y):return ridge-abs(y)*pitch
for side in (2,3):
    orient(side,A)
    b=Mesh('Доски фронтона '+str(side),attic,.003)
    n=39
    for j in range(n):
        a=(j-n*.5)*5.14/n+.0015;h=a+5.14/n-.003
        z0=rz(a)-.103;z1=rz(h)-.103
        e=b.verts([pos(x,d,z) for d in [-.018,.073] for x,z in [(a,3.318),(h,3.318),(h,z1),(a,z0)]])
        lev=uf(.75,1.38);dx=r.random();dy=r.random()
        for ids in ([3,2,1,0],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]):
            v=[e[q] for q in ids]
            b.face(v,'Timber',lev,[(dy+b.v[i].z/3.1,dx+b.v[i].dot(U+N)/1.6) for i in v])
        for z in (3.454,min(z0,z1)-.043):
            if z>3.4:nail(b,(a+h)/2,.074,z,.0055)
    box(b,0,.151,3.364,5.25,.129,.131,'Timber',.84)
    for i in (-1,1):
        rail(b,0,.395,ridge-.146,i*2.773,.395,rz(2.773)-.146,.076,.155,'Timber',.9)
        rail(b,0,.439,ridge-.085,i*2.789,.439,rz(2.789)-.085,.041,.059,'Timber',1.24)
        for j in range(6):nail(b,i*(.16+.49*j),.436,rz(.16+.49*j)-.157,.007)
    b.finish()
orient(0)
b=Mesh('Стропильные пары и нижний настил',attic,.004)
for i in (-1,1):
    box(b,0,i*2.428,3.372,8.04,.195,.109,'Pine',.79)
    for j in range(13):
        x=-3.924+j*.654
        rail(b,x,0,ridge-.187,x,i*2.689,rz(2.689)-.187,.092,.134,'Timber',uf(.74,1.05))
        box(b,x,i*2.535,3.30,.103,.397,.093,'Timber',1.03)
    box(b,0,i*2.713,3.404,8.213,.081,.151,'Timber',.69)
    box(b,0,i*2.751,3.461,8.233,.048,.039,'Timber',1.15)
    for j in range(18):
        d=(j+.5)*2.759/18
        block(b,pos(0,i*d,rz(d)-.09),(X,(N*i-Z*pitch).normalized(),(Z+N*i*pitch).normalized()),(8.15,.177,.049),'Timber',uf(.71,1.09))
    for j in range(13):nail(b,-3.924+j*.654,2.755,3.39,.007)
box(b,0,0,ridge-.234,8.25,.123,.183,'Timber',.96)
b.finish()
def sheet(title,sgn,a,width,y0,y1,waves,top,slope,tone):
    b=Mesh(title,roof)
    offset=uf(.02,.93);vo=uf(.03,.53);length=hypot(1,slope)
    w=width/waves;cnt=waves*18
    for j in range(7):
        y=y0+(y1-y0)*j/6
        def vertex(x):
            return pos(x,sgn*y,top-slope*y+.028*cos(2*pi*(x-a)/w)+.0012*sin(x*5+5*y))
        ids=b.verts(vertex(a+width*h/cnt) for h in range(cnt+1))
        if j:
            for h in range(cnt):
                face=[prev[h],prev[h+1],ids[h+1],ids[h]]
                if sgn==1:face.reverse()
                b.face(face,'Slate',tone,[(b.v[m].x/2.22+offset,b.v[m].y*length/2.22+vo) for m in face],True)
        prev=ids
    ob=b.finish()
    m=ob.modifiers.new('Толщина листа 9 мм','SOLIDIFY');m.thickness=.009;m.offset=-1
    m=ob.modifiers.new('Край листа','BEVEL');m.width=.0018;m.segments=2;m.angle_limit=.73
    b=Mesh(title+' • Крепёж',roof)
    for h in range(1,waves,3):
        x=a+h*w
        for d in [y1-.097,y0+.188]:
            p=pos(x,sgn*d,top-slope*d+.026);v=(Z+sgn*N*slope).normalized()
            rod(b,p,p+v*.006,.016,'Iron');rod(b,p+v*.006,p+v*.014,.009,'Zinc',6)
    b.finish()
for i in (-1,1):
    for j in range(7):
        for q,(start,end) in enumerate(((1.225,run),(.004,1.357))):
            sheet('Шифер %s • %d.%d'%('Юг' if i==1 else 'Север',q+1,j+1),i,-4.17+1.19*j,1.19, start,end,8,ridge+.019*q+.0017*j,pitch,uf(.79,1.05))
orient(0,B)
for j in range(2):sheet('Козырёк '+str(j+1),1,c-1.239+1.239*j,1.239,.039,1.397,8,3.26+.003*j,.195,uf(.87,1.06))
orient(0)
b=Mesh('Конёк • фасонные элементы',roof,.003)
for j in range(10):
    x=-3.775+.836*j
    for i in (-1,1):
        block(b,pos(x,.072*i,ridge+.061+.002*j),(X,(N*i-Z*.71).normalized(),(Z+N*i*.71).normalized()),(.852,.211,.026),'Slate',uf(.95,1.19))
        a=pos(x-.31,.11*i,ridge+.054+.002*j);rod(b,a,a+Z*.009,.012,'Zinc')
b.finish()
# Chimney and metal apron
x=1.43;y=.474
b=Mesh('Печная труба • швы',roof,.003)
for sign in (-1,1):
    box(b,x+sign*.2,y,5.134,.079,.385,1.02,'Granite',1.04)
    box(b,x,y+sign*.151,5.134,.334,.079,1.02,'Granite',1.04)
box(b,x,y,5.19,.421,.317,.024,'Soot')
b.finish()
b=Mesh('Печная труба • перевязка',roof,.006)
for j in range(10):
    extra=.04 if j in [7,8] else 0
    w=.514+extra*2;d=.419+extra*2
    z=4.754+j*.098
    for i in (-1,1):
        for u,v,side in [(w,d,0),(d,w,1)]:
            full=(j%2==side)
            a=u if full else u-.204
            n=2 if full or a>.274 else 1
            for h in range(n):
                cen=(h+.5-n/2)*a/n
                dep=i*(v-.101)*.5
                box(b,x+(dep if side else cen),y+(cen if side else dep),z,.094 if side else a/n-.009,a/n-.009 if side else .094,.088,'Brick',uf(.63,1.28)*( .32 if j==9 else (.61 if j==8 else .85)))
b.finish()
b=Mesh('Оклад трубы',roof,.002)
block(b,pos(x,y,rz(y)+.063),(X,(N-pitch*Z).normalized(),(Z+N*pitch).normalized()),(.726,.821,.014),'Zinc',.86)
for i in (-1,1):
    d=y+i*.221
    box(b,x,d,rz(d)+.122,.551,.017,.144,'Zinc',.8)
    block(b,pos(x+i*.27,y,rz(y)+.148),((N-pitch*Z).normalized(),X,(Z+N*pitch).normalized()),(.534,.013,.114),'Zinc',.91)
    for m in range(4):
        rod(b,pos(x-.236+m*.153,d,rz(d)+.15),pos(x-.236+m*.153,d+i*.013,rz(d)+.15),.0065,'Iron')
b.finish()
print('ROOF',flush=True)
def device():
    pref=bpy.context.preferences.addons['cycles'].preferences
    for engine in ['OPTIX','CUDA']:
        try:
            pref.compute_device_type=engine;pref.refresh_devices()
            if not any(d.type==engine for d in pref.devices):continue
            for d in pref.devices:d.use=d.type==engine
            s.cycles.device='GPU'
            print('Device',engine,flush=True)
            return
        except Exception as err: print(err)
    s.cycles.device='CPU'
s.render.engine='CYCLES'
device()
s.cycles.samples=12;s.cycles.use_denoising=True;s.cycles.max_bounces=7;s.cycles.transparent_max_bounces=7
s.cycles.diffuse_bounces=3;s.cycles.glossy_bounces=3;s.cycles.transmission_bounces=6
s.cycles.sample_clamp_indirect=4
s.render.resolution_percentage=100
s.render.image_settings.file_format='PNG'
s.render.image_settings.color_mode='RGB'
s.view_settings.view_transform='AgX'
s.view_settings.look='AgX - Medium High Contrast'
s.view_settings.exposure=.14
s.world=bpy.data.worlds.new('Северный свет')
s.world.use_nodes=True
nt=s.world.node_tree
bg=nt.nodes.get('Background')
bg.inputs[0].default_value=(.74,.836,1,1);bg.inputs[1].default_value=.61
def point(ob,p):ob.rotation_euler=(V(p)-ob.location).to_track_quat('-Z','Y').to_euler()
def light(name,p,energy,size,col,at=(0,0,1.7)):
    data=bpy.data.lights.new(name,'AREA')
    ob=bpy.data.objects.new(name,data);studio.objects.link(ob);ob.location=p
    data.energy=energy;data.shape='DISK';data.size=size;data.color=col;point(ob,at)
    ob.hide_set(True)
light('Большой софтбокс',(-5,-7,10),1550,3.3,(1,.858,.716))
light('Заполнение',(7,-3,6),520,5,(1,.916,.837))
light('Контровой',(1,5,9),1240,4.5,(1,.925,.83))
b=Mesh('Фон',studio);box(b,0,0,-.065,1400,1400,.124,'Floor')
floor=b.finish();floor.hide_set(True)
# A seamless studio sweep. Only the camera sees white beyond the contact shadow.
def white_sweep(nt,first,plane):
    new=nt.nodes.new;link=nt.links.new
    path=new('ShaderNodeLightPath');path.location=(-760,690)
    fac=path.outputs['Is Camera Ray']
    if plane:
        geo=new('ShaderNodeNewGeometry');geo.location=(-1230,390)
        length=new('ShaderNodeVectorMath');length.operation='LENGTH';length.location=(-990,300)
        link(geo.outputs[0],length.inputs[0])
        f=new('ShaderNodeMapRange');f.location=(-760,290);f.interpolation_type='SMOOTHSTEP'
        f.inputs[1].default_value=4.25;f.inputs[2].default_value=9
        link(length.outputs['Value'],f.inputs[0])
        mul=new('ShaderNodeMath');mul.operation='MULTIPLY';mul.location=(-480,570)
        link(f.outputs[0],mul.inputs[0]);link(fac,mul.inputs[1]);fac=mul.outputs[0]
    em=new('ShaderNodeEmission');em.inputs[1].default_value=5.6;em.location=(0,550)
    mx=new('ShaderNodeMixShader');mx.location=(360,190)
    link(fac,mx.inputs[0]);link(first.outputs[0],mx.inputs[1]);link(em.outputs[0],mx.inputs[2])
    out=nt.nodes.get('Material Output' if plane else 'World Output')
    out.location=(610,190);link(mx.outputs[0],out.inputs[0])
white_sweep(nt,bg,False)
nt=M['Floor'].node_tree
white_sweep(nt,nt.nodes.get('Principled BSDF'),True)
# Matte tree silhouettes on studio reflection cards for window highlights.
trees=Mesh('Отражения • лес за камерой',studio)
for j in range(145):
    phi=j*2*pi/145+uf(-.018,.018)
    origin=V((sin(phi),cos(phi),0))*uf(13,19)
    side=V((cos(phi),-sin(phi),0))
    high=uf(2.1,8.6)
    def leaf(x,y,w,h):
        ids=trees.verts(origin+side*(x+i*w)+Z*(y+l*h) for i,l in [(-1,0),(0,1),(1,0)])
        trees.face(ids,'Gap')
    leaf(0,-.11,.091,high)
    for n in range(18):
        v=uf(.13,.94);w=high*(1-v)*uf(.17,.39)
        leaf(0,v*high,w*.78,.16*high)
        for m in range(8):
            dx=uf(-1,1)
            leaf(dx*w,(v+.015-.063*abs(dx))*high,.23*w,.116*high)
ob=trees.finish(V())
ob.visible_camera=False;ob.visible_shadow=False;ob.visible_diffuse=False;ob.visible_transmission=False
ob.hide_set(True)
def camera(name,location,target,lens):
    data=bpy.data.cameras.new(name)
    ob=bpy.data.objects.new(name,data);studio.objects.link(ob);ob.location=location
    data.clip_end=1800;data.lens=lens;point(ob,target)
    ob.hide_set(True)
    return ob
cams={}
cams['Main']=camera('01  •  Общий вид',(20.45,-42.55,8.16),(0,-.23,2.49),155)
cams['Front']=camera('02  •  Фасад',(0,-34.4,4.06),(0,-.27,2.65),122)
cams['Back']=camera('03  •  Со двора',(-15,29,7.93),(0,.14,2.47),105)
cams['Window']=camera('04  •  Наличники',(4.28,-6.1,2.68),(2.23,-2.47,2.205),48)
cams['Porch']=camera('05  •  Крыльцо',(-4.51,-9.89,2.43),(-2.21,-2.98,1.52),41)
cams['Roof']=camera('06  •  Конёк',(3.96,-4.12,6.36),(1.48,-.52,5.04),61)
s.camera=cams['Main']
s.render.resolution_x=1600;s.render.resolution_y=1100
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        sp=area.spaces.active;sp.overlay.show_overlays=False
        sp.shading.type='SOLID';sp.shading.color_type='TEXTURE';sp.shading.show_cavity=True
        sp.region_3d.view_location=(0,0,2.5)
        sp.region_3d.view_distance=12.5
        sp.region_3d.view_rotation=s.camera.rotation_euler.to_quaternion()
        sp.region_3d.view_perspective='CAMERA'
        sp.region_3d.view_camera_zoom=10
bpy.context.view_layer.update()
print('STATS',len(s.objects),sum(len(o.data.polygons) for o in s.objects if o.type=='MESH'),flush=True)
args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
if 'save' in args:
    s.render.filepath='//Views/House01_'
    s.cycles.samples=48
    s.render.resolution_x=3072;s.render.resolution_y=2112
    bpy.context.preferences.filepaths.save_version=0
    for im in bpy.data.images:
        if im.source=='FILE' and im.filepath:im.filepath='//Textures/'+Path(im.filepath).name
    bpy.ops.wm.save_as_mainfile(filepath=str(D/'House01.blend'),relative_remap=False)
    print('SAVED',flush=True)
    if not any(q in cams for q in args): print('Ready to reopen',flush=True)
for shot in args:
    if shot not in cams:continue
    s.camera=cams[shot]
    if 'preview' in args:
        s.render.resolution_x=1440;s.render.resolution_y=990;s.cycles.samples=8
    else:
        s.render.resolution_x=3072 if shot=='Main' else 2400
        s.render.resolution_y=int(s.render.resolution_x*11/16);s.cycles.samples=40
    s.render.filepath=str(D/'Views'/((('Test_' if 'preview' in args else '')+shot)+'.png'))
    bpy.ops.render.render(write_still=True)
    print('SHOT',shot,flush=True)
