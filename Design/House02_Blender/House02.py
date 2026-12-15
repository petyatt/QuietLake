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
r=random.Random(2604); uf=r.uniform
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
sizes=dict(Pine=(4.8,2.1),Timber=(3.1,1.6),Paint=(3.1,1.6),Ochre=(3.1,1.6),Linen=(3.1,1.6),Rings=(.72,.72),Patina=(2.22,2.22),Granite=(1.32,1.32),Brick=(.86,.86))
M={}
def shader(k,col,rough,metal=0):
    m=M[k]=bpy.data.materials.new(k)
    m.diffuse_color=(*col,1)
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*col,1)
    p.inputs['Roughness'].default_value=rough
    p.inputs['Metallic'].default_value=metal
    if k in ('Timber','Pine','Rings','Brick','Granite','Patina'):p.inputs['Specular IOR Level'].default_value=.29
    return m,p
@lru_cache(None)
def texfile(t):
    im=bpy.data.images.load(str(D/'Textures'/(t+'.png')))
    if 'BaseColor' not in t: im.colorspace_settings.name='Non-Color'
    assert tuple(im.size)==(4096,4096)
    return im
for k in sizes:
    m,p=shader(k,{'Paint':(.16,.2,.09),'Linen':(.8,.69,.5),'Patina':(.055,.085,.061),'Brick':(.39,.11,.06),'Granite':(.22,.18,.14),'Ochre':(.059,.085,.035)}.get(k,(.29,.17,.085)),.6)
    nt=m.node_tree; new=nt.nodes.new; link=nt.links.new
    def tex(kind,y):
        n=new('ShaderNodeTexImage'); n.location=(-1010,y);n.width=245
        n.image=texfile(('Paint' if k in ('Linen','Ochre') and kind!='BaseColor' else ('Zinc' if k=='Patina' else k))+'_'+kind)
        return n.outputs[0]
    tint=new('ShaderNodeAttribute');tint.attribute_name='Tint';tint.location=(-710,650)
    mix=new('ShaderNodeMixRGB');mix.blend_type='MULTIPLY';mix.inputs[0].default_value=1;mix.location=(-490,340)
    link(tex('BaseColor',395),mix.inputs[1]);link(tint.outputs[0],mix.inputs[2]);ao=new('ShaderNodeAmbientOcclusion');ao.location=(-280,560);ao.samples=4
    ao.inputs['Distance'].default_value=.157
    link(mix.outputs[0],ao.inputs['Color']);link(ao.outputs[0],p.inputs['Base Color'])
    link(tex('Roughness',60),p.inputs['Roughness'])
    normal=new('ShaderNodeNormalMap');normal.location=(-510,-265);normal.inputs[0].default_value=.68 if k!='Granite' else .88
    link(tex('Normal',-260),normal.inputs[1]);link(normal.outputs[0],p.inputs['Normal'])
    if k=='Patina':
        p.inputs['Metallic'].default_value=.14
        p.inputs['Specular IOR Level'].default_value=.16
        dull=new('ShaderNodeMath');dull.operation='ADD';dull.location=(-272,-71)
        link(p.inputs['Roughness'].links[0].from_socket,dull.inputs[0])
        dull.inputs[1].default_value=.175
        link(dull.outputs[0],p.inputs['Roughness'])
    if k in ('Paint','Linen','Ochre','Pine','Timber','Rings','Patina','Granite'):
        # Rest-space coordinates attached to the mesh keep rain marks on moving parts.
        loc=new('ShaderNodeAttribute');loc.attribute_name='Site';loc.location=(-2080,1200)
        def calc(op,a,b,x,y):
            n=new('ShaderNodeMath');n.operation=op;n.location=(x,y)
            for idx,q in enumerate((a,b)):
                if isinstance(q,(int,float)):n.inputs[idx].default_value=q
                else:link(q,n.inputs[idx])
            return n.outputs[0]
        sc=new('ShaderNodeVectorMath');sc.operation='MULTIPLY';sc.location=(-1860,940)
        sc.inputs[1].default_value=(4,4,.65) if k!='Patina' else (.65,5,.65)
        link(loc.outputs['Vector'],sc.inputs[0])
        ns=new('ShaderNodeTexNoise');ns.location=(-1650,985);link(sc.outputs[0],ns.inputs['Vector'])
        ns.inputs['Scale'].default_value=3.2;ns.inputs['Detail'].default_value=6;ns.inputs['Roughness'].default_value=.69
        sep=new('ShaderNodeSeparateXYZ');sep.location=(-1630,1240);link(loc.outputs['Vector'],sep.inputs[0])
        f=calc('MULTIPLY',ns.outputs[0],1.48,-1410,1010)
        d=calc('SUBTRACT',sep.outputs['Z'],f,-1190,1130)
        levels={'Granite':(-.68,-.44),'Pine':(.03,.71),'Rings':(.03,.71),'Timber':(-.17,.39),'Patina':(2.33,3.13)}
        ramp=new('ShaderNodeMapRange');ramp.location=(-990,1090);ramp.interpolation_type='SMOOTHSTEP'
        ramp.inputs[1].default_value,ramp.inputs[2].default_value=levels.get(k,(-.13,.28))
        ramp.inputs[3].default_value=1;ramp.inputs[4].default_value=0
        link(d,ramp.inputs[0])
        age=new('ShaderNodeMixRGB');age.location=(-430,1050)
        link(ramp.outputs[0],age.inputs[0]);link(mix.outputs[0],age.inputs[1])
        age.inputs[2].default_value=(.085,.076,.044,1)
        if k in ('Paint','Linen','Ochre'):
            flake=new('ShaderNodeTexImage');flake.location=(-1040,1460);flake.image=texfile('Timber_BaseColor')
            link(flake.outputs[0],age.inputs[2])
        else:
            age.blend_type='MULTIPLY'
            age.inputs[2].default_value={'Pine':(.64,.82,1.12,1),'Timber':(.68,.79,.94,1),'Rings':(.48,.59,.71,1),'Patina':(1.66,1.36,1.04,1)}.get(k,(.45,.54,.32,1))
        link(age.outputs[0],ao.inputs['Color'])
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
        me.attributes.new(name='Site',type='FLOAT_VECTOR',domain='POINT').data.foreach_set('vector',[v for pt in self.v for v in pt])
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
    if side<2: O.x=mid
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
A=2.60;B=3.04;R=4.94
mid=(R-A-.18)/2; half=mid+A+.21
b=Mesh('Известковый раствор',base,.014)
box(b,mid,0,.274,2*half,2*B+.32,.548,'Granite',1.24)
b.finish()
walls=[(A,B,[-1.56,0,1.56]),(A,B,[-1.26,1.26]),(B,A,[-1.92]),(B,A,[-1.54,1.54])]
for i in (0,1):stones(i,half,B+.163)
stones(2,B+.16,R+.032)
stones(3,B+.16,A+.21)
def log(b,x0,x1,z,radius,offset,end0,end1,seed):
    seg=48;step=max(5,round((x1-x0)*11));shift=uf(0,5)
    # Cut the tenons inside the veranda post, maintaining continuous grain at the return.
    if side==0 and end1:x1=A+.111
    if side==1 and end0:x0=-A-.111
    def addCap(ids,sign,x):
        ang=uf(0,6.28);cx=r.choice([.25,.75]);cy=r.choice([.25,.75])
        def ringUV(p):
            y=p.dot(N);v=p.z-z
            y-=O.dot(N)
            return (cx+(y*cos(ang)-v*sin(ang))/.72,cy+(y*sin(ang)+v*cos(ang))/.72)
        # cos(theta) outward, sin(theta) up -> normal -U
        ii=ids if sign<0 else ids[::-1]
        b.face(ii,'Rings',uf(.60,.86),[ringUV(b.v[q]) for q in ii])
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
    tintVal=uf(.79,1.17)
    for i in range(step+1):
        x=x0+(x1-x0)*i/step
        def point(a):
            rr=radius+.0018*sin(4*a+seed+x*.7)+.0008*cos(7*a-seed+x*2)+.0017*cos(x*3+seed)
            cap=min(1,(x-x0)/.129 if end0 else 1,(x1-x)/.129 if end1 else 1)
            return pos(x,cos(a)*rr,sin(a)*rr*(.806+.147*cap)+z+sin(x*2+seed)*.002)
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
            door=side==2
            if (.717 if door else 1.262)<z+.114 and z-.115<(2.559 if door else 2.563):
                gaps.append((q-.483,q+.483))
        b=Mesh(['Фасад','Задняя стена','Правый торец','Левый торец'][side]+' • венец %02d'%(row+1),shell,.003)
        left=-l-uf(.285,.316)
        rad=uf(.154,.158)
        for a,h in gaps+[(l+uf(.286,.317),0)]:
            log(b,left,a,z,rad,uf(0,.99),left<-l,a>l,r.random()*10)
            if row<10:box(b,(left+a)/2,0,z+.127,a-left-.051,.119,.031,'Timber',.38)
            left=h
        b.finish()
print('LOGS',flush=True)
# Hand-shaped window trims, glass, and individually gathered half curtains
def thread(b,points,sz):
    for j,point in enumerate(points):
        d=(points[min(len(points)-1,j+1)]-points[max(0,j-1)]).normalized()
        h=N.cross(d).normalized()
        ids=b.verts([point+sz*(N*cos(n*pi*.5)+h*sin(n*pi*.5)) for n in range(4)])
        if j:
            for n in range(4):b.face([last[n-1],last[n],ids[n],ids[n-1]],'Thread',sm=True)
        last=ids
def fabric(c,name,span=.85,bottom=1.558,drop=.48):
    b=Mesh(name+' • Тюль',openings)
    rod(b,pos(c-span*.5,-.01,bottom+drop),pos(c+span*.5,-.01,bottom+drop),.004,'Zinc')
    for side in [-1,1]:
        phase=uf(0,6)
        def curtain(f,a,extra=0):
            y=.019*sin(2*pi*6*f+.53*a+phase)+.004*cos(f*24*pi+.9*a+phase)-.011
            return pos(c+side*span*(.018+.458*f+.014*a*cos(f*pi)),y+extra,bottom+drop*a+.006*sin(8*pi*f)+.004*sin(22*pi*f))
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
def flower(b,c,y,z,r,n=8,stretch=1):
    for j in range(n):
        a=j*2*pi/n
        outline(b,[(c+r*(u*cos(a)-v*sin(a)),z+r*stretch*(u*sin(a)+v*cos(a))) for u,v in [(.10,0),(.63,-.19),(.88,-.16),(1,0),(.88,.16),(.63,.19)]],y,y+.013,'Linen',uf(.88,1.12))
    nail(b,c,y+.015,z,r*.187,'Finish')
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
    b=Mesh(name+' • Наличники',openings,.0023)
    box(b,c,.166,1.43,1.08,.082,.118,'Paint')
    box(b,c,.21,1.51,1.216,.184,.042,'Linen',.93)
    box(b,c,.291,1.53,1.238,.043,.012,'Timber',1.25)
    outline(b,[(c+x,z) for x,z in [(-.576,2.814),(.576,2.814),(.576,3.062),(.335,3.062),(0,3.25),(-.335,3.062),(-.576,3.062)]],.12,.216,'Paint',.98)
    box(b,c,.218,2.828,.968,.036,.028,'Linen',.85)
    flower(b,c,.217,2.988,.102)
    flower(b,c,.21,1.395,.068)
    for i in (-1,1):
        x=c+.534*i
        box(b,x,.174,2.174,.122,.101,1.736,'Paint',uf(.91,1.04))
        for j in [-1,1]:box(b,x+j*.051,.227,2.19,.009,.013,1.603,'Paint',1.28)
        for z in (1.417,1.614,2.657,2.965):
            box(b,x,.227,z,.128,.025,.024,'Linen',.88)
        for z,h in [(1.346,.11),(1.619,.108),(2.135,.156),(2.716,.132),(2.931,.057)]:
            outline(b,[(x+i*a,.0+z+t*h) for a,t in [(0,-1),(.032,-.42),(.02,-.26),(.049,0),(.022,.27),(.027,.46),(0,1),(-.027,.46),(-.022,.27),(-.049,0),(-.02,-.26),(-.032,-.42)]],.226,.247,'Linen')
            nail(b,x,.248,z,.011,'Finish')
        for off,lift in [(0,0),(.044,.018)]:
            rail(b,c,.235,3.245+lift,c+i*.343,.235,3.06+lift,.131+off,.034 if not off else .015,'Linen',.94 if off else .72)
            box(b,c+i*.49,.235,3.06+lift,.322,.131+off,.034 if not off else .015,'Linen')
        for j in range(13):
            a=.024+.048*j
            z=3.04+max(.0,.342-a)*.535
            outline(b,[(c+(a+w)*i,z+t) for w,t in [(-.025,.016),(.025,.016),(.024,-.013),(0,-.045),(-.024,-.013)]],.216,.247,'Linen')
            nail(b,c+a*i,.247,z-.012,.007,'Ochre')
        for offset in [.41,.492,.57]:
            flower(b,c+i*offset,.219,3.103,.039,6)
        for j in range(3):
            a=.117+.076*j;z=2.941+.036*(2-j)
            outline(b,[(c+(a+u)*i,z+v) for u,v in [(0,0),(.025,.052),(.062,.064),(.045,.02),(.104,-.028),(.045,-.023),(.04,-.046),(.021,-.025)]],.216,.235,'Linen')
        for j in range(15):
            p=j/15;q=p+1/15
            rail(b,c+i*(.047+p*.39),.222,1.39+.035*sin(p*pi*3),c+i*(.047+q*.39),.222,1.39+.035*sin(q*pi*3),.026,.023,'Linen')
        for z in [1.685,2.19,2.636]:
            box(b,c+i*.408,.174,z,.034,.009,.042,'Zinc')
            rod(b,pos(c+i*.398,.18,z-.027),pos(c+i*.398,.18,z+.027),.0065,'Iron')
    b.finish()
    fabric(c,name)
for i,(l,t,holes) in enumerate(walls):
    if i==2:continue
    orient(i,t);O.z=-.254
    for j,x in enumerate(holes):window(x,'Окно %d.%d'%(i+1,j+1))
orient(0)
b=Mesh('Пол и подшивка потолка',shell,.002)
for j in range(38):box(b,mid,-B+.08+j*.16,.573,2*half-.16,.159,.061,'Timber',uf(.57,.94))
box(b,0,-.026,1.921,A*2-.024,.094,2.674,'Timber',.63)
box(b,0,0,3.325,2*A+.13,2*B+.14,.098,'Timber',.68)
for i in (-1,1):
    box(b,mid,i*(B+.167),.554,2*half+.12,.19,.077,'Timber',.95)
    box(b,(-A-.181 if i<0 else R+.061),0,.554,.184,2*B+.395,.078,'Timber',.88)
b.finish()
orient(2,A)
b=Mesh('Дверь в сени',entry,.005)
box(b,-1.92,0,1.576,1,.114,2.02,'Timber',.55)
for i in [-1,1]:box(b,-1.92+i*.487,.112,1.58,.104,.147,2.058,'Timber')
box(b,-1.92,.112,2.575,1.104,.147,.122,'Timber')
b.finish()
# Veranda windows and vertical boards
def panels(b,lo,hi,z0,z1):
    count=round((hi-lo)/.135);w=(hi-lo)/count
    box(b,(lo+hi)/2,-.015,(z0+z1)/2,hi-lo,.067,z1-z0,'Ochre',.62)
    for j in range(count):
        x=lo+(j+.5)*w
        box(b,x,.035,(z0+z1)/2,w-.003,.049,z1-z0,'Paint',uf(.81,1.17))
        for z in [z0+.061,z1-.052]:nail(b,x,.059,z,.004)
def gallery(side,dist,lo,hi,count):
    orient(side,dist)
    b=Mesh('Веранда • рамы '+str(side),entry,.0026)
    panels(b,lo,hi,.575,1.374)
    for z,h,d in [(1.353,.045,.168),(1.40,.058,.114),(2.63,.084,.12),(2.717,.102,.137)]:
        box(b,(lo+hi)/2,.074,z,hi-lo+.034,d,h,'Linen',uf(.8,1.04))
    step=(hi-lo)/count
    for j in range(count+1):
        x=lo+j*step
        box(b,x,.057,1.664 if j in (0,count) else 2.0,.085 if j in (0,count) else .067,.145,2.204 if j in (0,count) else 1.198,'Linen',uf(.85,1.09))
        if j==count:break
        c=x+step/2
        box(b,c,.089,2.001,.032,.064,1.18,'Linen')
        box(b,c,.081,2.25,step-.059,.063,.039,'Linen')
        for i in [-1,1]:
            for a,h in [(1.426,2.237),(2.262,2.608)]:
                box(b,c+i*(step/4-.012),.071,(a+h)/2,step*.5-.04,.004,h-a,'Glass')
        fabric(c,'Веранда %d.%d'%(side,j+1),step-.046,1.437,.488)
    b.finish()
gallery(0,B+.099,A+.262,A+1.124,1)
gallery(2,R,-B-.071,B+.071,7)
gallery(1,B+.099,-R,-A-.261,2)
c=A+1.687
orient(0,B+.099)
b=Mesh('Ступени и перила',entry,.005)
for j in range(3):
    y=.876-j*.282;z=(j+1)*.201
    box(b,c,y,z-.025,1.408,.326,.05,'Timber',uf(1.04,1.36))
    box(b,c,y+.097,z-.127,1.32,.061,.154,'Timber',.86)
    for i in [-1,1]:
        box(b,c+i*.627,y,(z-.05)*.5,.065,.283,z-.05,'Paint',.72)
        for off in [-.076,.073]:
            a=pos(c+i*.628,y+off,z)
            rod(b,a,a+Z*.002,.006)
x=c+.661
for y,h in [(.968,1.028),(.197,1.475)]:box(b,x,y,h/2,.081,.085,h,'Timber',1.03)
rail(b,x,1.041,.998,x,.125,1.535,.101,.066,'Timber',1.26)
for i in [-1,1]:
    box(b,c+i*.49,.059,1.638,.092,.148,2.074,'Ochre')
    box(b,c+i*.554,.066,1.658,.065,.152,2.19,'Linen')
    for z in [.951,2.322]:rod(b,pos(c+.44,.16,z-.057),pos(c+.44,.16,z+.057),.012,'Iron')
box(b,c,.072,2.625,1.01,.136,.087,'Ochre')
box(b,c,.07,2.715,1.208,.152,.103,'Linen')
box(b,c,.088,.626,.941,.164,.047,'Timber')
b.finish()
b=Mesh('Дверь • ось на петлях',entry,.003)
box(b,c,.068,1.612,.888,.069,1.926,'Ochre',.79)
for dx in [-.39,.39,0]:box(b,c+dx,.122,1.606,.104,.05,1.916,'Ochre',1.05)
for z in [.727,1.406,1.715,2.504]:box(b,c,.135,z,.698,.045,.114,'Ochre',1.08)
for z,h in [(1.062,.49),(1.56,.14),(2.104,.61)]:
    for i in [-1,1]:
        box(b,c+i*.195,.109,z,.248,.023,h,'Ochre',1.19)
        for sign in [-1,1]:
            box(b,c+i*.195+sign*.128,.121,z,.015,.011,h+.018,'Ochre',1.36)
            box(b,c+i*.195,.121,z+sign*(h+.01)/2,.26,.011,.013,'Ochre',1.29)
x=c-.39
box(b,x,.154,1.606,.049,.016,.223,'Iron')
for z in (1.498,1.717):
    nail(b,x,.159,z,.024,'Finish');nail(b,x,.168,z,.005,'Iron')
nail(b,x,.161,1.582,.011,'Soot')
box(b,x,.162,1.565,.008,.01,.028,'Soot')
rod(b,pos(x,.162,1.646),pos(x,.235,1.646),.016,'Finish')
rod(b,pos(x,.234,1.646),pos(x+.132,.234,1.646),.014,'Finish',20,rad2=.009)
door=b.finish(pos(c+.44,.16,1.61));door['hinge']='Local Z'
print('JOINERY',flush=True)
ridge=6.04;run=3.05;pitch=.839
def rz(x):return ridge-abs(x)*pitch
def vz(x):return 3.446-(x-A)*.211
def plank(b,a,h,lo,z0,z1,k='Pine',depth=.07):
    if a>h:a,h,z0,z1=h,a,z1,z0
    if min(z0,z1)<=lo:return
    e=b.verts([pos(x,d,z) for d in [-.018,depth] for x,z in [(a,lo),(h,lo),(h,z1),(a,z0)]])
    lev=uf(.76,1.22);dx=r.random();dy=r.random()
    for ids in ([3,2,1,0],[4,5,6,7],[0,1,5,4],[1,2,6,5],[2,3,7,6],[3,0,4,7]):
        v=[e[q] for q in ids]
        b.face(v,k,lev,[(dy+b.v[i].z/sizes[k][0],dx+b.v[i].dot(U+N)/sizes[k][1]) for i in v])
for side in (0,1):
    orient(side,B)
    b=Mesh('Фронтон '+str(side),attic,.003)
    for j in range(-19,19):
        a=j*.145+.001;h=a+.143
        z0=rz(a)-.071;z1=rz(h)-.071
        if -2<=j<2:
            plank(b,a,h,3.318,4.172,4.172)
            plank(b,a,h,4.773,z0,z1)
        else:plank(b,a,h,3.318,z0,z1)
        for z in (3.454,min(z0,z1)-.043):
            if z>3.4:nail(b,(a+h)/2,.071,z,.0055)
    box(b,0,.118,3.371,5.538,.173,.125,'Timber',.93)
    for i in (-1,1):
        box(b,i*.294,.101,4.47,.078,.113,.682,'Linen',.91)
        box(b,i*.322,.152,4.47,.018,.036,.695,'Linen')
        box(b,0,.105,4.47+i*.301,.555,.106,.069,'Linen',.94)
        box(b,i*.279,.139,4.087,.052,.091,.093,'Timber')
        for j in [-1,1]:box(b,i*.135,.085,4.47+j*.138,.25,.005,.265,'Glass')
    box(b,0,.113,4.47,.029,.038,.542,'Linen')
    box(b,0,.113,4.47,.53,.038,.027,'Linen')
    box(b,0,.134,4.119,.747,.208,.039,'Linen',.78)
    box(b,0,.113,4.808,.701,.156,.028,'Timber')
    for i in (-1,1):
        rail(b,0,.394,ridge-.177,i*3.01,.394,rz(3.01)-.177,.124,.204,'Timber',.88)
        rail(b,0,.457,ridge-.115,i*3.014,.457,rz(3.014)-.115,.047,.105,'Linen',.89)
        rail(b,0,.478,ridge-.083,i*3.01,.478,rz(3.01)-.083,.039,.021,'Timber')
        rail(b,0,.457,ridge-.264,i*3.01,.457,rz(3.01)-.264,.04,.033,'Linen')
        # Saw-tooth bridges leave open diamond slots between the two mouldings.
        for j in range(28):
            def edge(q,d):
                x=(j+q)*3.01/28
                return (i*x,rz(x)-d)
            outline(b,[edge(u,v) for u,v in [(0,.16),(.5,.16),(.95,.211),(.5,.264),(.0,.264),(-.35,.21)]],.439,.477,'Linen',.96)
            outline(b,[edge(u,v) for u,v in [(0,.26),(1,.26),(.85,.304),(.5,.332),(.15,.304)]],.439,.477,'Linen',uf(.87,1.08))
            if j%3==0:nail(b,*[edge(.22,.22)[0],.478,edge(.22,.22)[1]],.005)
    outline(b,[(x,ridge-d) for x,d in [(-.08,.142),(0,.032),(.08,.142),(.08,.472),(.05,.49),(.07,.54),(0,.668),(-.07,.54),(-.05,.49),(-.08,.472)]],.444,.519,'Linen',.94)
    for d in [.222,.375,.529]:
        outline(b,[(-.021,ridge-d),(0,ridge-d-.059),(.021,ridge-d),(0,ridge-d+.059)],.519,.521,'Timber',.32)
    O.y+=N.y*.099
    box(b,(1 if side==0 else -1)*(A+.165),.054,1.911,.132,.089,2.685,'Paint',.86)
    for j in range(16):
        a=A+.183+j*.137
        sg=1 if side==0 else -1
        plank(b,sg*a,sg*(a+.135),2.756,vz(a)-.058,vz(a+.135)-.058,'Paint',.057)
    rail(b,sg*(A+.182),.091,vz(A+.182)-.102,sg*(R+.044),.091,vz(R+.044)-.102,.112,.09,'Linen',.86)
    box(b,sg*(R-.021),.062,1.677,.103,.138,2.205,'Linen')
    b.finish()
orient(0)
b=Mesh('Прогоны и стропила',attic,.0035)
box(b,0,0,ridge-.205,.146,2*B+.8,.183,'Timber',.96)
for i in [-1,1]:
    box(b,i*A,0,3.52,.227,2*B+.631,.402,'Timber')
    box(b,i*2.973,0,rz(2.973)-.143,.091,2*B+.786,.141,'Timber',.74)
    for j in range(13):
        y=(j-6)*.559
        rail(b,0,y,ridge-.176,i*2.977,y,rz(2.977)-.176,.091,.119,'Timber',.92)
        if i>0:rail(b,A,y*.924,vz(A)-.117,R+.186,y*.924,vz(R+.186)-.117,.071,.091,'Timber',.82)
box(b,R,0,2.789,.118,2*B+.278,.123,'Paint')
box(b,R+.18,0,vz(R+.18)-.091,.078,2*B+.714,.11,'Linen',.84)
b.finish()
def metal(title,sign,start,end,height,slope,deep):
    b=Mesh(title,roof,.0024)
    axis=(X*sign-Z*slope).normalized();normal=(Z+X*sign*slope).normalized()
    m=(start+end)*.5;length=(end-start)*hypot(1,slope);step=deep*2/16
    def strip(x,y,d,w,v,h,k,t):
        block(b,V((sign*x,y,height(x)))+normal*d,(axis,Y,normal),(w,v,h),k,t,0)
    for j in range(16):
        y=(j-7.5)*step
        strip(m,y,-.009,length,step+.0003,.018,'Patina',uf(.84,1.13))
        strip(m-.024,y,-.048,length-.091,step-.003,.061,'Timber',uf(.82,1.25))
    for j in range(17):
        y=(j-8)*step
        strip(m,y,.009,length,.011,.024,'Patina',.92)
        strip(m,y,.022,length+.006,.017,.007,'Patina',1.15)
        for x in (start+.144,end-.143):
            q=V((x*sign,y,height(x)))+normal*.025
            rod(b,q,q+normal*.005,.006,'Iron',8)
    strip(end-.005,0,-.024,.018,deep*2+.022,.054,'Patina',.78)
    b.finish()
for i in [-1,1]:metal('Фальцевая кровля '+str(i),i,0,run,rz,pitch,B+.505)
metal('Веранда • фальцевая кровля',1,A+.08,R+.265,vz,.211,B+.395)
b=Mesh('Конёк',roof,.002)
for j in range(10):
    y=(j-4.5)*(B+.515)/5
    for i in (-1,1):
        block(b,V((i*.055,y,ridge+.019+.001*j)),((X*i-Z*pitch).normalized(),Y,(Z+X*i*pitch).normalized()),(.179,.727,.022),'Patina',uf(.93,1.12))
b.finish()
orient(2)
# Chimney and metal apron
x=-.26;y=.964;delta=rz(y)-5.018
b=Mesh('Печная труба • швы',roof,.003)
for sign in (-1,1):
    box(b,x+sign*.2,y,5.281+delta,.079,.385,1.314,'Granite',1.04)
    box(b,x,y+sign*.151,5.281+delta,.334,.079,1.314,'Granite',1.04)
box(b,x,y,5.19+delta,.421,.317,.024,'Soot')
b.finish()
b=Mesh('Печная труба • перевязка',roof,.006)
for j in range(13):
    extra=.04 if j in [10,11] else 0
    w=.514+extra*2;d=.419+extra*2
    z=4.754+delta+j*.098
    for i in (-1,1):
        for u,v,side in [(w,d,0),(d,w,1)]:
            full=(j%2==side)
            a=u if full else u-.204
            n=2 if full or a>.274 else 1
            for h in range(n):
                cen=(h+.5-n/2)*a/n
                dep=i*(v-.101)*.5
                box(b,x+(dep if side else cen),y+(cen if side else dep),z,.094 if side else a/n-.009,a/n-.009 if side else .094,.088,'Brick',uf(.63,1.28)*( .32 if j==12 else (.61 if j==11 else .85)))
b.finish()
b=Mesh('Оклад трубы',roof,.002)
block(b,pos(x,y,rz(y)+.063),(U,(N-pitch*Z).normalized(),(Z+N*pitch).normalized()),(.726,.821,.014),'Zinc',.86)
for i in (-1,1):
    d=y+i*.221
    box(b,x,d,rz(d)+.122,.551,.017,.144,'Zinc',.8)
    block(b,pos(x+i*.27,y,rz(y)+.148),((N-pitch*Z).normalized(),U,(Z+N*pitch).normalized()),(.534,.013,.114),'Zinc',.91)
    for m in range(4):
        rod(b,pos(x-.236+m*.153,d,rz(d)+.15),pos(x-.236+m*.153,d+i*.013,rz(d)+.15),.0065,'Iron')
b.finish()
print('ROOF',flush=True)
orient(0)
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
    if name.startswith('Контр'):ob.visible_glossy=False
    data.energy=energy;data.shape='DISK';data.size=size;data.color=col;point(ob,at)
    ob.hide_set(True)
light('Большой софтбокс',(-5,-7,10),1550,3.3,(1,.858,.716))
light('Заполнение',(8,-5,5),428,5,(1,.916,.837))
light('Контровой',(-4,5,8),820,4.5,(1,.925,.83))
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
cams['Main']=camera('01  •  Общий вид',(20.2,-43.3,5.64),(.97,-.21,2.95),153)
cams['Front']=camera('02  •  Фасад',(1,-35.4,4.08),(1,-.27,3.03),120)
cams['Back']=camera('03  •  Со двора',(-15,29,7.93),(.98,.14,2.79),95)
cams['Window']=camera('04  •  Наличники',(3.16,-7.15,2.54),(1.51,-3.16,1.929),46)
cams['Porch']=camera('05  •  Крыльцо',(6.73,-10.23,2.463),(3.81,-3.23,1.64),47)
cams['Roof']=camera('06  •  Конёк',(5.02,-8.73,7.48),(.74,-1.06,5.15),56)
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
    s.render.filepath='//Views/House02_'
    s.cycles.samples=48
    s.render.resolution_x=3072;s.render.resolution_y=2112
    bpy.context.preferences.filepaths.save_version=0
    for im in bpy.data.images:
        if im.source=='FILE' and im.filepath:im.filepath='//Textures/'+Path(im.filepath).name
    bpy.ops.wm.save_as_mainfile(filepath=str(D/'House02.blend'),relative_remap=False)
    print('SAVED',flush=True)
    if not any(q in cams for q in args): print('Ready to reopen',flush=True)
s.render.use_persistent_data=True
for shot in args:
    if shot not in cams:continue
    s.camera=cams[shot]
    if 'preview' in args:
        s.render.resolution_x=1440;s.render.resolution_y=990;s.cycles.samples=8
    else:
        s.render.resolution_x=3072 if shot=='Main' else 2400
        s.render.resolution_y=int(s.render.resolution_x*11/16);s.cycles.samples=32
    s.render.filepath=str(D/'Views'/((('Test_' if 'preview' in args else '')+shot)+'.png'))
    bpy.ops.render.render(write_still=True)
    print('SHOT',shot,flush=True)
