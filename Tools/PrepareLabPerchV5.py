"""Blender --background --factory-startup --python Tools/PrepareLabPerchV5.py
Build the close-up SwimLab rig. Coordinates are percentages of fish length, snout at X=0.
"""
import bpy, bmesh, sys, json, struct
from pathlib import Path
from mathutils import Vector
from math import sqrt
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from PerchAnatomy import orient_shells
out = root/'Saved'/'LabPerchV5'
if '--output' in sys.argv:
    out=Path(sys.argv[sys.argv.index('--output')+1])
out.mkdir(parents=True,exist_ok=True)
src = root/'Design/MeshyFishReferences/V5/Model/Perch-Detailed.glb'
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.unit_settings.system='METRIC'
scene.unit_settings.scale_length=.01
bpy.ops.import_scene.gltf(filepath=str(src))
obj=next(o for o in scene.objects if o.type=='MESH')
obj.name='PerchSkin'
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
        (out/('T_LabPerch_'+name+'.jpg')).write_bytes(f.read(v['byteLength']))

def edit_mesh():
    bm=bmesh.new()
    bm.from_mesh(mesh)
    return bm

def finish(bm):
    bm.normal_update()
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()

# Keep the source's lining and teeth. Encode their linear colours per loop
# before welding the shared lip boundary. UV1 and UV2 survive legacy FBX.
assert len(mesh.polygons)==247368 and len(mesh.uv_layers)==1
mesh.uv_layers.new(name='Masks',do_init=False)
mesh.uv_layers.new(name='Tissue',do_init=False)
uv1,uv2=mesh.uv_layers[1],mesh.uv_layers[2]
colour=mesh.color_attributes[0]
print('COLOUR',colour.name,colour.domain,colour.data_type)
for f in mesh.polygons:
    if not f.material_index:continue
    for j in f.loop_indices:
        c=colour.data[j if colour.domain=='CORNER' else mesh.loops[j].vertex_index].color
        uv1.uv[j].vector=(c[0],1-c[1])
        uv2.uv[j].vector=(c[2],0)
    f.material_index=1
mesh.materials[0].name='Scales'
mesh.materials[1].name='Inside'
mesh.materials[2]=mesh.materials[0].copy()
mesh.materials[2].name='Fin'
mesh.materials.append(mesh.materials[0].copy())
mesh.materials[3].name='Eye'
bm=edit_mesh()
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.00001)
# Split each operculum along the rear ridge and close it with a recessed membrane.
for side in [-1,1]:
    def select(p,pad):
        return p.y*side>(4.85 if pad else 5.75) and (-12.8 if pad else -10.4)<p.z<(2.5 if pad else -.2)
    faces=[f for f in bm.faces if f.material_index==0 and select(f.calc_center_median(),True)]
    edges={e for f in faces for e in f.edges}
    verts={v for e in edges for v in e.verts}
    result=bmesh.ops.bisect_plane(bm,geom=faces+list(edges)+list(verts),
        plane_co=(-26.45,0,0),plane_no=Vector((1,0,.59)).normalized(),dist=.00001)
    seam=[e for e in result['geom_cut'] if isinstance(e,bmesh.types.BMEdge) and e.is_manifold
          and select((e.verts[0].co+e.verts[1].co)*.5,False)]
    ends={v for e in seam for v in e.verts if sum(k in seam for k in v.link_edges)==1}
    print('GILL',side,len(seam),len(ends))
    assert len(ends)==2 and len(seam)>8
    new=bmesh.ops.split_edges(bm,edges=seam)['edges']
    border={e for e in seam+list(new) if e.is_boundary}
    lining={}
    for e in border:
        a,b=e.verts
        for v in (a,b):
            key=tuple(v.co)
            if key not in lining:
                lining[key]=v if v in ends else bm.verts.new((v.co.x+1.15,v.co.y*.84,v.co.z))
        f=bm.faces.new(list(dict.fromkeys([a,b,lining[tuple(b.co)],lining[tuple(a.co)]])))
        f.material_index=1
        for loop in f.loops:
            loop[bm.loops.layers.uv[1]].uv=(.06,.992)
            loop[bm.loops.layers.uv[2]].uv=(.007,0)
    for v in {v for e in border for v in e.verts}-ends:
        near=[f.calc_center_median() for f in v.link_faces if not f.material_index]
        v.co.x+=.015 if sum(q.x+26.45+.59*q.z for q in near)>0 else -.015
bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
assert all(e.is_manifold for e in bm.edges)
orient_shells(bm)
for f in bm.faces:f.smooth=True
finish(bm)
if mesh.has_custom_normals:bpy.ops.mesh.customdata_custom_splitnormals_clear()
rig=bpy.data.objects.new('Armature',bpy.data.armatures.new('PerchRig'))
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active=rig
bpy.ops.object.mode_set(mode='EDIT')
bones=rig.data.edit_bones
def bone(name,t,y,z,parent,tip=(-2,0,0)):
    b=bones.new(name)
    b.head=(-t,y,z)
    b.tail=b.head+Vector(tip)
    if parent: b.parent=bones[parent]
bone('Root',0,0,-5.75,None,(0,0,3))
bone('Head',0,0,-5.75,'Root',(-19,0,0))
spine=[20,30,40,50,60,70,80,90]
def seg(i): return 'Head' if i<0 else 'Spine'+str(i)
for i,t in enumerate(spine): bone(seg(i),t,0,-5.75,seg(i-1),(-10,0,0))
bone('Jaw',8.85,0,-6.6,'Head',(8,0,-3))
bone('Upper',8.85,0,-6.6,'Head',(7,0,2))
for s,l in [(-1,'L'),(1,'R')]:
    bone('Gill'+l,14,s*6,-5,'Head',(-10,0,1))
    bone('Eye'+l,9.15,s*5.5,-.95,'Head',(0,s*1.5,0))
    bone('Pec'+l,25.35,s*8.45,-6.05,seg(0),(-5,s*5,-2.2))
    bone('PecTip'+l,30.35,s*13.45,-8.25,'Pec'+l,(-5.7,s*4.65,-2.6))
    bone('Pelvic'+l,29,s*4,-14.3,seg(1),(-8,s,-9))
for i,(t,h) in enumerate([(24,11),(30,12),(37,12),(44,11.5),(57,7),(64,5)]):
    bone('Dorsal'+str(i),t,0,h,seg(round(t/10)-2),(-5,0,9))
bone('Anal',58,0,-12,seg(4),(-11,0,-8))
for s,l in [(1,'Top'),(-1,'Bottom')]: bone('Fan'+l,84,0,-4,seg(6),(-15,0,10*s))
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
    if t<14:
        eye=sqrt((t-9.15)**2+(z+.95)**2)
        if eye<3 and y>4.6:
            return mix('Eye'+side,ramp((3-eye)/1.24)*ramp((y-4.6)/.9),3)
        # Fade through each commissure and into the throat. Shared weights
        # keep tiny tooth roots with the lining when the jaw closes.
        jaw=ramp((-5.8-z)/1.6)
        k=ramp((11.5-t)/4.2)*ramp((.1-z)/2.65)
        return mix({'Jaw':jaw,'Upper':1-jaw},k)
    if t<27 and z<1 and t<26.45+.59*z:
        return mix('Gill'+side,ramp((t-14)/6)*ramp((1-z)/3)*ramp((z+10.5)/2.5)*ramp((y-5)/2))
    if 24<t<39 and y>8.35 and -13<z<-3:
        k=ramp((y-8.42)/1.64)
        bend=ramp((y-11.5)/5.65)
        return mix({'Pec'+side:1-bend,'PecTip'+side:bend},k,2)
    if 21<t<78 and z>2:
        h=np.interp(t,[21,27,36,44,55,61,70,76],[9.4,11.1,12.4,12.2,8.5,7.2,5.3,2.3])
        return mix(blend(t-.45*max(0,z-h),[24,30,37,44,57,64],['Dorsal'+str(i) for i in range(6)]),
                   ramp((z-h+.35)/1.8)*ramp((3-y)/1.8)*ramp((78-t)/4),2)
    if 25<t<40 and z<-13.9:
        return mix('Pelvic'+side,ramp((-14.8-z)/2),2)
    if 54<t<76 and z<-7:
        return mix('Anal',ramp((-z-13.4+.32*(t-56))/2)*ramp((3-y)/1.5),2)
    if t>81:
        k=ramp((z+7)/6)
        return mix({'FanTop':k,'FanBottom':1-k},ramp((t-83)/13)*.55,2)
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
            mask.uv[j].vector=(ramp((2.46-sqrt((x+9.15)**2+(z+.95)**2))/.85),0)
assert set(groups)-used=={'Root'} and len(groups)==31
mesh.uv_layers.active_index=0
mesh.uv_layers[0].active_render=True
print('LAB GEOMETRY',len(mesh.polygons),'joints',len(groups),'unused',groups.keys()-used)
obj.parent=rig
obj.modifiers.new('Skin','ARMATURE').object=rig
rig.show_in_front=True
rig.data.display_type='STICK'
rig.select_set(True)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Perch.blend'))
bpy.ops.export_scene.fbx(filepath=str(out/'SK_LabPerch.fbx'),use_selection=True,
    object_types={'MESH','ARMATURE'},add_leaf_bones=False,axis_forward='-Y',axis_up='Z',
    bake_anim=False,mesh_smooth_type='FACE',use_mesh_modifiers=True,path_mode='STRIP')
