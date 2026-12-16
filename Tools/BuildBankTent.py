"""Blender -b --factory-startup -P Tools/BuildBankTent.py. Units in metres. Opening towards -X."""
import bpy, math, random, os
from mathutils import Vector as V
from math import sin, cos, tau, pi

bpy.ops.wm.read_factory_settings(use_empty=True)
random.seed(701)
verts, faces, paint = [], [], []
canvas=(.225,.178,.074)
seam=(.10,.074,.031)
rope=(.31,.238,.138)
wood=(.133,.068,.027)
dark=(.018,.013,.008)


def panel(fn,n,m,c):
    offset=len(verts)
    for j in range(m+1):
        for i in range(n+1):
            u,v=i/n,j/m
            verts.append(fn(u,v))
            col=c(u,v) if callable(c) else c
            paint.append((*col,1))
            k=offset+j*(n+1)+i
            if i and j:
                faces.append((k-n-2,k-n-1,k,k-1))


def pipe(a,b,r,c,ends=8):
    a,b=V(a),V(b)
    axis=(b-a).normalized()
    s=axis.orthogonal().normalized()
    t=axis.cross(s)
    panel(lambda u,v:a.lerp(b,v)+r*(s*cos(tau*u)+t*sin(tau*u)),ends,1,c)


def chain(fn,rad,c,n=20):
    for i in range(n):
        pipe(fn(i/n),fn((i+1)/n),rad,c,6)


def fabric(u,v):
    t=.95+.058*cos(u*19+v*9)+.021*sin(61*u-23*v)+.012*cos(209*u+v*28)
    return tuple(x*t*(.48+.52*min(1,(1-v)*7)) for x in canvas)


def fly(u,v):
    x=-1.32+2.64*u
    scallop=.11*sin(u*pi)*(.27+v*.73)
    fold=sin(u*32+v*4)*.009+sin((u-.5)*17*(1.5-v))*.013
    z=1.63-1.37*v-scallop+fold
    return V((x,sign*(1.275*v-.086*sin(v*pi)+fold*.55),z))


for sign in (-1,1):
    panel(fly,62,32,fabric)
    for v in (.032,.976,1.):
        chain(lambda u:fly(u,v),.006,seam)
    for u in (0,.5,1):
        chain(lambda v:fly(u,v),.008,seam)
        peg=V((3.31*(u-.5),sign*1.87,-.08))
        start=fly(u,1)
        pipe(peg,peg+V((0,.066*sign,.31)),.024,wood)
        chain(lambda t:start.lerp(peg+V((0,0,.185)),t)-V((0,0,.07*sin(t*pi))),.005,rope,9)
    panel(lambda u,v:(u*2.48-1.24,sign*(1.15+.018*sin(37*u)),.292-.47*v),33,6,seam)
    # Inner front wall, folded doors either side of a dark opening.
    def door(u,v):
        return (-1.19-.018*sin(34*u+v*6),sign*(1.17*v-u*min(.45,.62*v)),1.56-1.55*v)
    panel(door,15,22,lambda u,v:tuple(t*.79 for t in fabric(u,v)))
    chain(lambda t:door(1,t),.043,canvas)
    pipe((-1.2,sign*1.1,-.2),(-1.2,sign*1.11,.45),.018,wood)
    pipe((sign*1.215,0,-.13),(sign*1.215,0,1.69),.022,wood)
    chain(lambda t:(sign*(1.215+t*1.45),-.65*t,1.61-1.55*t-.065*sin(pi*t)),.005,rope)
    pipe((sign*2.67,-.65,-.11),(sign*2.67,-.65,.155),.019,wood)
for x in (1.16,.05):
    panel(lambda u,v:(x,(u-.5)*2.32*v,1.59-1.65*v),10,12,dark)
panel(lambda u,v:(2.47*u-1.235,2.4*v-1.2,.056),3,3,dark)
pipe((-1.07,-.57,.164),(-.38,-.57,.164),.102,(.076,.064,.04),16)
pipe((-1.285,0,1.62),(1.295,0,1.62),.025,seam)
mesh=bpy.data.meshes.new('SM_BankTent')
mesh.from_pydata(verts,[],faces)
mesh.update()
colors=mesh.color_attributes.new(name='Col',type='FLOAT_COLOR',domain='CORNER')
uv=mesh.uv_layers.new()
for l in mesh.loops:
    i=l.vertex_index
    colors.data[l.index].color=paint[i]
    x,y,z=verts[i]
    uv.data[l.index].uv=(x+y*.34,z-y*.27)
for f in mesh.polygons:
    f.use_smooth=True
mesh.materials.append(bpy.data.materials.new('M_BankCanvas'))
obj=bpy.data.objects.new('SM_BankTent',mesh)
bpy.context.scene.collection.objects.link(obj)
obj.select_set(True)
bpy.context.view_layer.objects.active=obj
out=os.path.join(os.path.dirname(os.path.abspath(__file__)),'GeneratedPlants')
os.makedirs(out,exist_ok=True)
bpy.ops.export_scene.fbx(filepath=os.path.join(out,'SM_BankTent.fbx'),use_selection=True,apply_unit_scale=True,
                         mesh_smooth_type='FACE', colors_type='LINEAR',axis_forward='-Y',axis_up='Z',bake_space_transform=True)
print('BANK_TENT',len(verts),obj.dimensions)
