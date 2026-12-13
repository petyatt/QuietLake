"""Blender --background --factory-startup --python Tools/PrepareLabPerch.py -- path/to/Perch.glb
Build the close-up SwimLab rig. Coordinates are percentages of fish length, snout at X=0.
"""
import bpy, bmesh, sys, json, struct
from pathlib import Path
from mathutils import Vector
from math import sqrt
import numpy as np

root = Path(__file__).resolve().parents[1]
sys.path.insert(0,str(root/'Tools'))
from PerchAnatomy import cut_fin, mouth_lining, orient_shells, flank_uv
out = root/'Saved'/'LabPerch'
if '--output' in sys.argv:
    out=Path(sys.argv[sys.argv.index('--output')+1])
out.mkdir(parents=True,exist_ok=True)
src = Path(sys.argv[sys.argv.index('--')+1]).resolve()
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

bm=edit_mesh()
bmesh.ops.remove_doubles(bm,verts=list(bm.verts),dist=.00012)
finish(bm)
mod=obj.modifiers.new('CloseUp','DECIMATE')
mod.ratio=53600/len(mesh.polygons)
mod.use_collapse_triangulate=True
bpy.ops.object.modifier_apply(modifier=mod.name)
if mesh.has_custom_normals:
    bpy.ops.mesh.customdata_custom_splitnormals_clear()
mesh.materials[0].name='Scales'
for name in ('Eye','Fin','Inside'):
    mat=mesh.materials[0].copy() if name!='Inside' else bpy.data.materials.new(name)
    mat.name=name
    if name=='Inside': mat.diffuse_color=(.07,.008,.008,1)
    mesh.materials.append(mat)

# Cut the surface along a lip line and two gill margins. Connect the moving
# and fixed rims to the same recessed lining so no background shows through.
bm=edit_mesh()
part=bm.verts.layers.int.new('Anatomy')
bm.verts.layers.float.new('ScaleBlend')
for s in (-1,1):
    cut_fin(bm,s,part)
lip_center = -3.62
lip_slope = .33
# The generated closed mouth contains a folded strip between the two lips.
# Relax only this fold before cutting it, otherwise an extra lip opens with the jaw.
fold=[v for v in bm.verts if v.co.x > -5 and abs(v.co.z-lip_slope*v.co.x-lip_center)<.44]
for _ in range(5):
    bmesh.ops.smooth_vert(bm,verts=fold,factor=.52,use_axis_x=True,use_axis_y=True,use_axis_z=True)
def slit(point,normal,select,recess,mouth=False):
    faces=[f for f in bm.faces if select(f.calc_center_median(),True) and f.material_index!=3]
    edges={e for f in faces for e in f.edges}
    verts={v for e in edges for v in e.verts}
    cut=bmesh.ops.bisect_plane(bm,geom=faces+list(edges)+list(verts),
        plane_co=point,plane_no=Vector(normal).normalized(),dist=.00001)
    seam=[e for e in cut['geom_cut'] if isinstance(e,bmesh.types.BMEdge)
          and e.is_manifold and select((e.verts[0].co+e.verts[1].co)*.5,False)]
    # A folded lip can also intersect the plane in tiny isolated loops.
    # Only the longest continuous cut belongs to the opening.
    pending=set(seam)
    chains=[]
    while pending:
        chain=[pending.pop()]
        for edge in chain:
            for v in edge.verts:
                for neighbor in v.link_edges:
                    if neighbor in pending:
                        pending.remove(neighbor)
                        chain.append(neighbor)
        chains.append(chain)
    seam=max(chains,key=len)
    if len(seam)<5: raise RuntimeError('missing seam')
    # Keep the rims as distinct vertices even at rest. Inner faces close the pocket.
    ends={v for e in seam for v in e.verts if sum(link in seam for link in v.link_edges)==1}
    new=bmesh.ops.split_edges(bm,edges=seam)['edges']
    border=list({e for e in seam+list(new) if e.is_boundary})
    inners={}
    for e in border:
        a,b=e.verts
        pair=[]
        for v in (a,b):
            if v in ends:
                pair.append(v)
                continue
            key=tuple(v.co)
            if key not in inners: inners[key]=bm.verts.new(recess(v.co))
            pair.append(inners[key])
        if not mouth and pair[0]!=pair[1]:
            f=bm.faces.new(list(dict.fromkeys([a,b,pair[1],pair[0]])))
            f.material_index=3
    if mouth:
        mouth_lining(bm,border,ends,inners,part,lip_center,lip_slope)
    print('RIM',len(seam),len(border))
slit((0,0,lip_center),(-lip_slope,0,1),lambda p,pad:-p.x<(13 if pad else 8.7),
    lambda p:Vector((p.x-6.6*(1+p.x/10),p.y*.44,p.z-1.45*(1+p.x/10))),mouth=True)
for sign in (-1,1):
    slit((-26.3,0,0),(1,0,.68),lambda p,pad:sign*p.y>(4 if pad else 5.8) and
         (-13 if pad else -10.8)<p.z<(3 if pad else -.4),
         lambda p:Vector((p.x+1.6,p.y*.82,p.z)))
bmesh.ops.triangulate(bm,faces=list(bm.faces))
# Remove the twisted strip around the source lip hole before filling it.
# Closing its inner rim directly leaves a non-orientable surface.
boundary=[e for e in bm.edges if e.is_boundary]
if boundary and len(boundary)<=6:
    rim={v for e in boundary for v in e.verts}
    center=sum((v.co for v in rim),Vector())/len(rim)
    if all((v.co-center).length<.1 for v in rim):
        fold=[v for v in bm.verts if (v.co-Vector((-2.86,3,-4.36))).length<.053]
        bmesh.ops.delete(bm,geom=fold,context='VERTS')
        border=[e for e in bm.edges if e.is_boundary]
        patch=bmesh.ops.holes_fill(bm,edges=border,sides=15)['faces']
        bmesh.ops.triangulate(bm,faces=patch)
print('LAB SEAMS',sum(not e.is_manifold for e in bm.edges),'non-manifold edges')
if any(not e.is_manifold for e in bm.edges):
    print([(e.is_boundary,len(e.link_faces),tuple(e.verts[0].co)) for e in bm.edges if not e.is_manifold][:10])
    raise RuntimeError('Open boundary or non-manifold edge in perch skin')
for f in bm.faces: f.smooth=True
# Identify lower rim by adjacent skin triangles, before applying weights.
for v in bm.verts:
    if v[part]:continue
    if -v.co.x<10 and abs(v.co.z-lip_slope*v.co.x-lip_center)<.001:
        skin=[f.calc_center_median() for f in v.link_faces if f.material_index!=3]
        if skin: v.co.z+=.02 if sum(p.z-lip_slope*p.x-lip_center for p in skin)>0 else -.02
    if abs(v.co.x+26.3+.68*v.co.z)<.001 and v.co.z<0:
        skin=[f.calc_center_median() for f in v.link_faces if f.material_index!=3]
        if skin: v.co.x+=.025 if sum(p.x+26.3+.68*p.z for p in skin)>0 else -.025
orient_shells(bm)
for face in bm.faces:
    c=face.calc_center_median()
    if 26<-c.x<40 and -11.7<c.z<-3.6 and abs(c.y)>5 and not face.verts[0][part]:
        assert c.y*face.normal.y>0, 'Overlapping fold under a pectoral fin'
finish(bm)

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
bone('Root',0,0,-3.82,None,(0,0,3))
bone('Head',0,0,-3.82,'Root',(-19,0,0))
spine=[20,30,40,50,60,70,80,90]
def seg(i): return 'Head' if i<0 else 'Spine'+str(i)
for i,t in enumerate(spine): bone(seg(i),t,0,-3.82,seg(i-1),(-10,0,0))
bone('Jaw',9,0,-6.7,'Head',(8,0,2))
bone('Upper',8,0,-5.5,'Head',(7,0,2))
for s,l in [(-1,'L'),(1,'R')]:
    bone('Gill'+l,14,s*6,-5,'Head',(-10,0,1))
    bone('Eye'+l,9.7,s*5.8,-.25,'Head',(0,s*1.5,0))
    bone('Pec'+l,25,s*8,-6,seg(0),(-14,s*2,-1))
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
    base=blend(t,[12,25,35,45,55,65,75,85,95],[seg(i) for i in range(-1,8)])
    def mix(name,k,mat=0):
        w={n:a*(1-k) for n,a in base.items()}
        for n,a in ({name:1} if type(name)==str else name).items(): w[n]=a*k
        return w,mat if k>.28 else 0
    if t<14:
        eye=sqrt((t-9.7)**2+(z+.25)**2)
        if eye<3.1 and y>4:
            return mix('Eye'+side,ramp((3.1-eye)/1.15),1)
        jaw=z<lip_center-lip_slope*t
        return mix('Jaw' if jaw else 'Upper',ramp((12-t)/5)*ramp((.3-z)/3))
    if t<27 and z<1 and t<26.3+.68*z:
        return mix('Gill'+side,ramp((t-14)/6)*ramp((1-z)/3)*ramp((z+11)/2.3)*ramp((y-5)/2))
    if 21<t<76 and z>2:
        h=np.interp(t,[21,27,36,44,55,61,70,76],[10,11.6,12.5,12,8,6,4,2])
        return mix(blend(t-.45*max(0,z-h),[24,30,37,44,57,64],['Dorsal'+str(i) for i in range(6)]),
                   ramp((z-h+.35)/1.8)*ramp((3-y)/1.8)*ramp((76-t)/6),2)
    if 25<t<40 and z<-13.9:
        return mix('Pelvic'+side,ramp((-14.4-z)/2),2)
    if 54<t<76 and z<-7:
        return mix('Anal',ramp((-z-13+.30*(t-56))/2)*ramp((3-y)/1.5),2)
    if t>81:
        k=ramp((z+7)/6)
        return mix({'FanTop':k,'FanBottom':1-k},ramp((t-83)/13)*.55,2)
    return base,0

groups={b.name:obj.vertex_groups.new(name=b.name) for b in rig.data.bones}
used=set()
parts=[a.value for a in mesh.attributes['Anatomy'].data]
for v in mesh.vertices:
    part=parts[v.index]
    if part==1:
        # Only the short, embedded hinge stays on the shoulder. No scale
        # vertex belongs to a pectoral bone, even on the inside of a turn.
        strength=ramp((-v.co.x-25.55)/1.95)
        weights={'PecL' if v.co.y<0 else 'PecR':strength,'Spine0':1-strength}
    elif part>=2:
        weights={'Upper' if part in (2,4) else 'Jaw':1.}
    else:
        weights,_=weight(v.co)
    for name,w in weights.items():
        if w>.000001:
            groups[name].add([v.index],float(w),'REPLACE')
            used.add(name)
for f in mesh.polygons:
    if f.material_index!=3:f.material_index=2 if parts[f.vertices[0]]==1 else weight(f.center)[1]
# UV1.x controls corneal gloss. Match the surrounding skin exactly on shared
# edges, even where large triangles reach across the socket.
assert len(mesh.uv_layers)==1
mesh.uv_layers.new(name='SurfaceMasks',do_init=False)
mesh.uv_layers.new(name='Flank',do_init=False)
mask=mesh.uv_layers[1]
projected=mesh.uv_layers[2]
repair=mesh.attributes['ScaleBlend'].data
flank_data={}
for v in mesh.vertices:
    t,y,z=-v.co.x,abs(v.co.y),v.co.z
    if parts[v.index] or not (18<t<48 and y>3 and -17<z<2):continue
    # UV0 is unchanged outside the new surface. Fade out UV2 over
    # surrounding scale rows rather than switching UVs on a triangle edge.
    distance=(abs((t-32.45)/7.6)**3+abs((z+7.62+.083*(t-32))/4.3)**3)**(1/3)
    amount=max(repair[v.index].value,ramp((1.46-distance)/.46)*ramp((t-23.9)/1.85))
    shoulder=ramp(1-((t-25.6)/3.35)**2-((z+7.05)/3.15)**2)
    flank_data[v.index]=(flank_uv(t,z),amount,.54*shoulder)
skin_vertices={v for f in mesh.polygons if f.material_index!=1 for v in f.vertices}
for loop in mesh.loops:
    i=loop.vertex_index
    x,_,z=mesh.vertices[i].co
    radius=sqrt((x+9.7)**2+(z+.25)**2)
    if i in flank_data:
        coord,alpha,shade=flank_data[i]
        projected.uv[loop.index].vector=coord
        mask.uv[loop.index].vector=(alpha,shade)
    else:
        mask.uv[loop.index].vector=(0 if i in skin_vertices else ramp((2.42-radius)/.63),float(parts[i]>=4))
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
