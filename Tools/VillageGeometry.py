"""Metric Blender mesh builder for the three LogHouse01 atlas slots.
The street is -Y. Exported meshes use three UV channels and simple UCX hulls.
"""
import bpy
import math
import random
from mathutils import Vector as V, Matrix
from pathlib import Path

OUT = Path(__file__).resolve().parents[1] / 'Saved' / 'VillageModels'
OUT.mkdir(parents=True, exist_ok=True)
X, Y, Z = V((1,0,0)), V((0,1,0)), V((0,0,1))
WHITE = (1.,1.,1.)
TILES = {'Pine':(0,0),'Timber':(1,0),'Paint':(1,1),'Roof':(1,2),'Stone':(1,3),
         'Rings':(2,0),'Ochre':(2,1),'Brick':(2,2),'Glass':(2,3),'Dark':(2,4),'Metal':(2,5)}
FACES = [(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)]
SLOTS = [bpy.data.materials.new(k) for k in ('Logs','Cladding','Detail')]

def tint(c,f):
    return tuple(x*f for x in c)

def boxpoints(center, size, basis):
    a,b,c = [v*s*.5 for v,s in zip(basis,size)]
    return [V(center)+a*i+b*j+c*k for k in (-1,1) for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))]

class Model:
    def __init__(self,name,seed):
        self.name='SM_'+name
        self.rand=random.Random(seed)
        self.points,self.faces,self.slots,self.smooth,self.collision=[],[],[],[],[]
        self.streams=[[],[],[]]

    def face(self,ids,uv,mat,c,sm=False):
        slot,tile=TILES[mat]
        self.faces.append(ids)
        self.slots.append(slot)
        self.smooth.append(sm)
        self.streams[0].extend(v for p in uv for v in p)
        self.streams[1].extend((c[0],1-c[1])*len(ids))
        self.streams[2].extend((c[2],1-tile/8)*len(ids))

    def poly(self,points,mat,c=WHITE,uv=None):
        start=len(self.points)
        self.points.extend(points)
        if uv is None:
            a=(V(points[1])-V(points[0])).normalized()
            b=a.cross(V(points[-1])-V(points[0])).normalized().cross(a)
            uv=[(V(p).dot(a)/3.1,V(p).dot(b)/1.6) for p in points]
        self.face(list(range(start,len(self.points))),uv,mat,c)

    def hull(self,center,size,basis=(X,Y,Z)):
        self.collision.append(boxpoints(center,size,basis))

    def box(self,center,size,mat='Timber',c=WHITE,basis=(X,Y,Z),solid=False):
        pts=boxpoints(center,size,basis)
        if solid:self.collision.append(pts)
        start=len(self.points)
        self.points.extend(pts)
        u,v=self.rand.random(),self.rand.random()
        for f in FACES:
            a,b=(pts[f[j]]-pts[f[0]] for j in (1,3))
            if a.length<b.length:a,b=b,a
            a.normalize()
            b.normalize()
            scales=(.86,.86) if mat=='Brick' else (3.1,1.6)
            uv=[(u+pts[i].dot(a)/scales[0],v+pts[i].dot(b)/scales[1]) for i in f]
            self.face([start+i for i in f],uv,mat,c)

    def beam(self,p,q,w,h,mat='Timber',c=WHITE,normal=Z,solid=False):
        a=(V(q)-V(p)).normalized()
        b=normal.cross(a).normalized()
        self.box((V(p)+V(q))/2,((V(p)-V(q)).length,w,h),mat,c,(a,b,a.cross(b)),solid)

    def log(self,p,q,r,c,segments=14):
        a=(V(q)-V(p)).normalized()
        b=Z.cross(a).normalized()
        k=len(self.points)
        u,v=self.rand.random(),self.rand.random()
        length=(V(q)-V(p)).length
        for loc in (V(p),V(q)):
            for j in range(segments):
                t=j*math.tau/segments
                self.points.append(loc+r*(b*math.cos(t)+Z*math.sin(t)))
        for i in range(segments):
            j=(i+1)%segments
            f,g=v+i/segments*.46,v+(i+1)/segments*.46
            self.face([k+i,k+j,k+j+segments,k+i+segments],[(u,f),(u,g),(u+length/4.8,g),(u+length/4.8,f)],'Pine',c,True)
        for end in range(2):
            indices=list(range(segments)) if end else list(reversed(range(segments)))
            self.face([k+end*segments+i for i in indices],
                      [(.5+.48*math.cos(i*math.tau/segments),.5+.48*math.sin(i*math.tau/segments)) for i in indices],
                      'Rings',tint(c,.91))

    def export(self):
        bpy.ops.object.select_all(action='DESELECT')
        def add(name,verts,faces):
            m=bpy.data.meshes.new(name)
            m.from_pydata(verts,[],faces)
            ob=bpy.data.objects.new(name,m)
            bpy.context.scene.collection.objects.link(ob)
            ob.select_set(True)
            return ob
        main=add(self.name,self.points,self.faces)
        bpy.context.view_layer.objects.active=main
        m=main.data
        for slot in SLOTS:m.materials.append(slot)
        m.polygons.foreach_set('material_index',self.slots)
        m.polygons.foreach_set('use_smooth',self.smooth)
        for key,values in zip(('Surface','VariationRG','BlueTile'),self.streams):
            layer=m.uv_layers.new(name=key,do_init=False)
            layer.uv.foreach_set('vector',values)
        m.uv_layers.active_index=0
        m.uv_layers[0].active_render=True
        m.update()
        for i,pts in enumerate(self.collision):
            add('UCX_'+self.name+'_%02d'%i,pts,FACES)
        assert self.collision
        bpy.ops.export_scene.fbx(filepath=str(OUT/(self.name+'.fbx')),use_selection=True,object_types={'MESH'},
            axis_forward='-Y',axis_up='Z',bake_space_transform=True,bake_anim=False,mesh_smooth_type='FACE',path_mode='STRIP')
        print('VILLAGE_EXPORT',self.name,len(m.polygons),len(self.collision),flush=True)
        for ob in list(bpy.context.selected_objects):
            bpy.data.objects.remove(ob,do_unlink=True)
