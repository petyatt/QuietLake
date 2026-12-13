"""Blender --background --factory-startup --python Tools/PrepareLabRoach.py
Append -- --fry to build the silver fry. Coordinates are percentages of length, snout at X=0.
"""
import bpy, bmesh, sys, json, struct
from pathlib import Path
from mathutils import Vector
from math import sqrt
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from PerchAnatomy import orient_shells
fry = '--fry' in sys.argv
species = 'Fry' if fry else 'Roach'
out = root/'Saved'/('Lab'+species)
if '--output' in sys.argv:
    out=Path(sys.argv[sys.argv.index('--output')+1])
out.mkdir(parents=True,exist_ok=True)
src = root/f'Design/MeshyFishReferences/{species}8K/{species}.glb'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
bpy.ops.import_scene.gltf(filepath=str(src))
obj=next(o for o in scene.objects if o.type=='MESH')
obj.name=species+'Skin'
bpy.context.view_layer.objects.active=obj
obj.select_set(True)
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
mesh=obj.data
coords=np.empty((len(mesh.vertices),3),'f')
mesh.vertices.foreach_get('co',coords.ravel())
coords-=(coords.max(0)+coords.min(0))/2
coords*=100/np.ptp(coords[:,1])
x,y,z=coords.T.copy()
if np.ptp(x[y < -40]) < np.ptp(x[y > 40]):
    x,y=-x,-y
mesh.vertices.foreach_set('co',np.stack((-50-y,x,z),axis=1).astype('f').ravel())
mesh.update()
# Copy the embedded maps losslessly. GLB packs roughness into G and metal into B.
with src.open('rb') as f:
    doc=json.loads(f.read(struct.unpack('<I',f.read(20)[12:16])[0]))
    offset=f.tell()+8
    mat=doc['materials'][0]
    pbr=mat['pbrMetallicRoughness']
    for name,m in [('Color',pbr['baseColorTexture']),('Normal',mat['normalTexture']),('ORM',pbr['metallicRoughnessTexture'])]:
        img=doc['images'][doc['textures'][m['index']]['source']]
        assert img['mimeType']=='image/jpeg'
        v=doc['bufferViews'][img['bufferView']]
        f.seek(offset+v.get('byteOffset',0))
        (out/(f'T_Lab{species}_'+name+'.jpg')).write_bytes(f.read(v['byteLength']))

def edit_mesh():
    bm=bmesh.new()
    bm.from_mesh(mesh)
    return bm

def finish(bm):
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()


assert len(mesh.polygons)==(494310 if fry else 481036)
for name in ['Masks','Tissue']:
    mesh.uv_layers.new(name=name,do_init=False)
mesh.materials[0].name='Scales'
for name in ['Inside','Fin','Eye']:
    m=mesh.materials[0].copy()
    m.name=name
    mesh.materials.append(m)

bm=edit_mesh()
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.0001)

def pocket(label, point, axis, select, lining, colour):
    # Separate the two lips of a crease and join them inside the fish.
    # Shared endpoints keep the corners of the opening watertight.
    normal=Vector(axis).normalized()
    faces=[f for f in bm.faces if select(f.calc_center_median(),True)]
    edges={e for f in faces for e in f.edges}
    verts={v for e in edges for v in e.verts}
    cuts=bmesh.ops.bisect_plane(bm,geom=faces+list(edges)+list(verts),
        plane_co=point,plane_no=normal,dist=.00001)['geom_cut']
    seam={e for e in cuts if isinstance(e,bmesh.types.BMEdge) and e.is_manifold
          and select((e.verts[0].co+e.verts[1].co)*.5,False)}
    ends={v for e in seam for v in e.verts if sum(k in seam for k in v.link_edges)==1}
    print(label,len(seam),len(ends),[tuple(v.co) for v in ends][:4],flush=True)
    assert len(ends)==2 and len(seam)>8
    new=bmesh.ops.split_edges(bm,edges=list(seam))['edges']
    border={e for e in list(seam)+list(new) if e.is_boundary}
    inner={}
    for e in border:
        a,b=e.verts
        for v in (a,b):
            key=tuple(v.co)
            if key not in inner:
                inner[key]=v if v in ends else bm.verts.new(lining(v.co))
        f=bm.faces.new(list(dict.fromkeys([a,b,inner[tuple(b.co)],inner[tuple(a.co)]])))
        f.material_index=1
        for loop in f.loops:
            light=1 if loop.vert in (a,b) else .13
            r,g,bval=[x*light for x in colour]
            loop[bm.loops.layers.uv[1]].uv=(r,1-g)
            loop[bm.loops.layers.uv[2]].uv=(bval,0)
    for v in {v for e in border for v in e.verts}-ends:
        d=sum(normal.dot(f.calc_center_median()-Vector(point)) for f in v.link_faces if not f.material_index)
        v.co+=normal*(.022 if d>0 else -.022)

lip, slope, centre = (-2.25,.465,-2.37) if fry else (-1.51,.645,-1.92)
gill, tilt, low, high, width = (19.45,.41,-6.1,-.9,4.0) if fry else (19.7,.39,-7.2,.2,5.2)
pocket('MOUTH',(0,0,lip),(-slope,0,1),
       lambda p,pad:p.x>(-6 if pad else -4.25) and -6<p.z<0,
       lambda p:(-5.2+.18*p.x,p.y*.8,-3.36+.15*p.x),(.29,.082,.058))
for side in [-1,1]:
    pocket('GILL',(-gill,0,0),(1,0,tilt),
        lambda p,pad: p.y*side>(width-1.4 if pad else width) and (-10 if pad else low)<p.z<(3 if pad else high),
        lambda p:(p.x+1,p.y*.86,p.z),(.082,.013,.009))
bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
assert all(e.is_manifold for e in bm.edges)
# Fry are narrower and shallower even at the same normalised length.
volume=orient_shells(bm, 6500 if fry else 15000)
print('Volume at 6 cm in cubic centimetres:',volume*.06**3)
for f in bm.faces:f.smooth=True
finish(bm)
if mesh.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()

rig=bpy.data.objects.new('Armature',bpy.data.armatures.new(species+'Rig'))
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
bpy.ops.object.mode_set(mode='EDIT')
bones=rig.data.edit_bones
def bone(name,t,y,z,parent,tip=(-2,0,0)):
    b=bones.new(name)
    b.head=(-t,y,z)
    b.tail=b.head+Vector(tip)
    if parent: b.parent=bones[parent]
bone('Root',0,0,centre,None,(0,0,3))
bone('Head',0,0,centre,'Root',(-19,0,0))
spine=[20,30,40,50,60,70,80,90]
def seg(i): return 'Head' if i<0 else 'Spine'+str(i)
for i,t in enumerate(spine): bone(seg(i),t,0,centre,seg(i-1),(-10,0,0))

bone('Jaw',5.3,0,-3.7,'Head',(5,0,1))
bone('Upper',5.3,0,-3.7,'Head',(5,0,2.5))
eye_t,eye_z=(8.24,-.14) if fry else (7.45,-.05)
for s,l in [(-1,'L'),(1,'R')]:
    bone('Gill'+l,11,s*(4.4 if fry else 5),-2,'Head',(-7,s,0))
    bone('Eye'+l,eye_t,s*4.48,eye_z,'Head',(0,s*1.4,0))
    if fry:
        bone('Pec'+l,20,s*5.45,-5,seg(0),(-7,s*4.65,-.45))
        bone('PecTip'+l,27,s*10.1,-5.45,'Pec'+l,(-7,s*2.2,-.4))
        bone('Pelvic'+l,39,s*2,-9.7,seg(2),(-8,s*3,-6))
    else:
        bone('Pec'+l,20,s*7.65,-5.65,seg(0),(-7,s*3.65,-1.9))
        bone('PecTip'+l,27,s*11.3,-7.55,'Pec'+l,(-6.6,s*1.7,-1.9))
        bone('Pelvic'+l,39,s*2,-13.7,seg(2),(-8,s,-9))
rays=[43,46,49,52,55,58]
heights=[9,8.9,8.55,8,7.2,6] if fry else [14,14,13.8,13.4,12.4,11.7]
for i,(t,h) in enumerate(zip(rays,heights)):
    bone('Dorsal'+str(i),t,0,h,seg(round(t/10)-2),(-5,0,8))
bone('Anal',56 if fry else 58,0,-9 if fry else -12.2,seg(4),(-9,0,-7))
for s,l in [(1,'Top'),(-1,'Bottom')]: bone('Fan'+l,83,0,-1,seg(6),(-15,0,10*s))
bpy.ops.object.mode_set(mode='OBJECT')
def ramp(x):
    x=min(1,max(0,x))
    return x*x*(3-2*x)
def blend(t,stations,names):
    for i,x in enumerate(stations):
        if t<=x:
            if i==0:return {names[0]:1}
            k=(t-stations[i-1])/(x-stations[i-1])
            return {names[i-1]:1-k,names[i]:k}
    return {names[-1]:1}
def weight(p):
    t,y,z=-p.x,abs(p.y),p.z
    side='L' if p.y<0 else 'R'
    base=blend(t,[13,25,35,45,55,65,75,85,95],[seg(i) for i in range(-1,8)])
    def mix(name,k,mat=0):
        w={n:a*(1-k) for n,a in base.items()}
        for n,a in ({name:1} if type(name)==str else name).items(): w[n]=a*k
        return w,mat if k>.28 else 0

    if t<11:
        eye=sqrt((t-eye_t)**2+(z-eye_z)**2)
        if eye<2.9 and y>3.8:
            return mix('Eye'+side,ramp((2.9-eye)/1.05)*ramp((y-3.8)/.9),3)
        if t<5.1:
            k=ramp((4.3-t)/1.85)*ramp((.5-z)/1.6)
            return mix('Jaw' if z<lip-slope*t else 'Upper',k)
    if 11<t<20 and low-.05<z<high+.04 and t<gill+tilt*z:
        return mix('Gill'+side,ramp((t-11)/4.5)*ramp((high+.03-z)/2)*ramp((z-low+.05)/2)*ramp((y-width+.2)/1.5))
    if fry:
        if 19<t<36 and y>5.3 and -11<z<0:
            flank=min(6.35,5.7+.065*(t-20))+.12*min(z+3,0)
            k=ramp((y-flank)/1.35)
            tip=ramp((t-24)/7)
            return mix({'Pec'+side:1-tip,'PecTip'+side:tip},k,2)
        if 42<t<61 and z>4:
            h=np.interp(t,rays,heights)
            return mix(blend(t-.56*max(0,z-h),rays,['Dorsal'+str(i) for i in range(6)]),
                       ramp((z-h+.16)/1.2)*ramp((2.4-y)/1.3),2)
        if 37<t<50 and z<-9:
            return mix('Pelvic'+side,ramp((-10.25-z+.055*(t-38))/1.25),2)
        if 53<t<71 and z<-5:
            return mix('Anal',ramp((-z-9.25+.22*(t-55))/1.35)*ramp((2.4-y)/1.3),2)
        if t<81:
            return base,0
    if 19<t<35 and y>7.5 and -12.6<z<-4:
        # Follow the flank radius under the blade. Only the free part bends.
        flank=min(9.35,7.65+.14*(t-20))+.13*min(z+5,0)
        k=ramp((y-flank)/1.45)*ramp((-z-4)/1.25)
        tip=ramp((t-24)/7)
        return mix({'Pec'+side:1-tip,'PecTip'+side:tip},k,2)
    if 42<t<63 and z>8:
        h=np.interp(t,[42,46,50,55,60,63],[14.1,14.05,13.65,12.6,11.25,9.9])
        return mix(blend(t-.52*max(0,z-h),[43,46,49,52,55,58],['Dorsal'+str(i) for i in range(6)]),
                   ramp((z-h+.15)/1.6)*ramp((3-y)/1.7),2)
    if 37<t<50 and z<-13:
        return mix('Pelvic'+side,ramp((-14.4-z+.092*(t-38))/1.85),2)
    if 56<t<75 and z<-5:
        return mix('Anal',ramp((-z-12.5+.31*(t-56))/1.75)*ramp((3-y)/1.5),2)
    if t>81:
        k=ramp((z+4)/6)
        return mix({'FanTop':k,'FanBottom':1-k},ramp((t-82)/13)*.55,2)
    return base,0

groups={b.name:obj.vertex_groups.new(name=b.name) for b in rig.data.bones}
used=set()
for v in mesh.vertices:
    weights,_=weight(v.co)
    assert abs(sum(weights.values())-1)<.0001
    for name,w in weights.items():
        if w>.000001:
            groups[name].add([v.index],float(w),'REPLACE')
            used.add(name)
mask=mesh.uv_layers[1]
for f in mesh.polygons:
    if f.material_index==1:continue
    f.material_index=weight(f.center)[1]
    if f.material_index==3:
        for j in f.loop_indices:
            x,y,z=mesh.vertices[mesh.loops[j].vertex_index].co
            mask.uv[j].vector=(ramp((2.35-sqrt((x+eye_t)**2+(z-eye_z)**2))/.85),0)
assert set(groups)-used=={'Root'} and len(groups)==31
mesh.uv_layers.active_index=0
mesh.uv_layers[0].active_render=True
print('LAB GEOMETRY',len(mesh.polygons),'joints',len(groups),'unused',groups.keys()-used)
obj.parent=rig
obj.modifiers.new('Skin','ARMATURE').object=rig
rig.show_in_front=True
rig.data.display_type='STICK'
rig.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/(species+'.blend')))
bpy.ops.export_scene.fbx(filepath=str(out/f'SK_Lab{species}.fbx'),use_selection=True,
    object_types={'MESH','ARMATURE'},add_leaf_bones=False,axis_forward='-Y',axis_up='Z',
    bake_anim=False,mesh_smooth_type='FACE',use_mesh_modifiers=True,path_mode='STRIP')
