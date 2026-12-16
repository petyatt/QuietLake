"""Blender 5.2 -b Design/House01_Blender/House01.blend --python Tools/PrepareLogHouse.py
Rebuild one static exterior, retaining the authored metre UVs and per-face variations.
"""
from pathlib import Path
from collections import Counter
from math import atan
import bpy
import sys
from mathutils import Vector,Matrix

house=Path(bpy.data.filepath).stem
assert house in ('House01','House02','House03')
garden='--garden-house' in sys.argv
if garden:
    assert house=='House01'
    house='House14'
veranda=house=='House02'
hipped=house=='House03'
out=Path(__file__).resolve().parents[1]/'Saved'/house
out.mkdir(parents=True,exist_ok=True)
name='SM_Log'+house
if garden:
    # Keep the House01 atlases. The face tint survives export in UV1 and UV2.
    finish={'Pine':(.68,.77,.86), 'Rings':(.79,.86,.94),
            'Slate':(.76,.81,.86), 'Paint':(1.28,1.51,.63),
            'Ochre':(1.20,2.11,1.14), 'Timber':(.78,.84,.91)}
    for mesh in bpy.data.meshes:
        tint=mesh.attributes.get('Tint')
        if not tint:continue
        for f in mesh.polygons:
            factor=finish.get(mesh.materials[f.material_index].name)
            if factor:
                c=tint.data[f.index].color
                c[:3]=[x*y for x,y in zip(c,factor)]
verts=[];faces=[];smooth=[];slots=[];uv0=[];rg=[];bt=[]
surfaces=['Logs','Cladding','Detail']
tiles={'Pine':(0,0),'Timber':(1,0),'Paint':(1,1),'Slate':(1,2),'Granite':(1,3),
       'Rings':(2,0),'Ochre':(2,1),'Brick':(2,2),'Glass':(2,3)}
stats=Counter()
if veranda or hipped:tiles['Patina']=(1,2)
def push(ids,uv,mat,col,sm):
    slot,tile=tiles.get(mat,(2,4))
    if mat=='Linen':
        # Worn, pale painted wood. Share the grain of the boards.
        slot,tile=1,0
        col=(col[0]*3.55,col[1]*3.94,col[2]*4.05)
        if veranda or hipped:
            slot,tile=1,1
            col=(col[0]*1.57,col[1]*.90,col[2]*.50) if hipped else (col[0]*1.34,col[1]*.80,col[2]*1.08)
    elif tile==4:
        col=bpy.data.materials[mat].diffuse_color
        tile=5 if mat in ('Zinc','Iron','Finish','Rust') else 4
    stats[mat]+=len(ids)-2
    faces.append(ids);smooth.append(sm);slots.append(slot)
    uv0.extend(v for q in uv for v in q)
    # Attribute UV streams are constant per face. UE FBX conversion inverts V.
    for i in ids:
        red,green,blue=col[:3]
        if veranda or hipped:
            # Preserve the dark, damp foot of the wall in the game vertex streams.
            z=verts[i].z
            age=max(0,min(1,(1.39-z)/.82))
            if mat in ('Pine','Rings'):
                red*=1-.42*age;green*=1-.23*age;blue*=1+.08*age
            if mat in ('Timber','Paint','Ochre','Linen'):
                red*=1-.39*age;green*=1-.49*age;blue*=1-.4*age
            if mat=='Granite':
                moss=max(0,min(1,(.32-z)/.24))
                red*=1-.55*moss;green*=1-.41*moss;blue*=1-.65*moss
        rg.extend((red,1-green))
        bt.extend((blue,1-tile/8))
def pane(side,x,y,z,width,height,attic=False):
    u,n=[(Vector(a),Vector(b)) for a,b in [
        ((1,0,0),(0,-1,0)),((-1,0,0),(0,1,0)),((0,1,0),(1,0,0))]][side]
    ids=[]
    coords=[]
    for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]:
        ids.append(len(verts))
        verts.append(u*(x+i*width/2)+n*y+Vector((0,0,z+j*height/2)))
        coords.append((.5+i*.324,.82+j*.12 if attic else .5+j*.49))
    push(ids,coords,'Glass',(.8,.8,.8) if attic else (1,1,1),False)
if veranda:
    for side,start,end,count in [(0,2.862,3.724,1),(2,-3.111,3.111,7),(1,-4.94,-2.861,2)]:
        w=(end-start)/count
        for j in range(count):
            pane(side,start+w*(j+.5),5.011 if side==2 else 3.21,2.01,w-.038,1.19)
    for side in (0,1):pane(side,0,3.125,4.47,.54,.56,True)
def glazing(ob):
    # Match the orthographic bake on the four panes behind the physical crossbars.
    centre=Vector()
    glass=[]
    for f in ob.data.polygons:
        if ob.data.materials[f.material_index].name=='Glass':
            glass.extend(ob.matrix_world@ob.data.vertices[i].co for i in f.vertices)
    if not glass:return
    centre=sum(glass,Vector())/len(glass)
    centre.z=1.909 if veranda or hipped else 2.163
    side=int(ob.name.split(' ')[1][0])-1
    u=Vector([(1,0,0),(-1,0,0),(0,1,0),(0,-1,0)][side])
    z=Vector((0,0,1))
    corners=[(-.414,-.62),(.414,-.62),(.414,.62),(-.414,.62)]
    ix=len(verts)
    verts.extend(centre+x*u+h*z for x,h in corners)
    push(list(range(ix,ix+4)),[(.5+x/1.26,.5+h/1.26) for x,h in corners],'Glass',(1,1,1),False)
bpy.ops.object.select_all(action='DESELECT')
work=[]
for o in list(bpy.context.scene.objects):
    if o.type!='MESH' or o.users_collection[0].name.startswith('07') or 'Тюль' in o.name:continue
    if 'Косяки' in o.name:glazing(o)
    sheet=o.name.startswith(('Шифер','Козырёк')) and 'Крепёж' not in o.name
    for m in list(o.modifiers):
        if m.type!='SOLIDIFY':o.modifiers.remove(m)
    ratio=(.102 if 'венец' in o.name else .14 if o.name.startswith('Бут') else
           .22 if sheet else .24 if 'Крепёж' in o.name else .48 if 'Наличники' in o.name else
           .62 if veranda and o.name.startswith('Фронтон') else
           .58 if hipped and o.name.startswith('Крыльцо') else 1.)
    if ratio<1:
        m=o.modifiers.new('Game','DECIMATE')
        m.ratio=ratio
        if sheet:o.modifiers.move(len(o.modifiers)-1,0)
    work.append(o)
bpy.context.view_layer.update()
graph=bpy.context.evaluated_depsgraph_get()
for ob in work:
    o=ob.evaluated_get(graph)
    me=o.data
    start=len(verts)
    verts.extend(o.matrix_world@v.co for v in me.vertices)
    if (veranda or hipped) and ob.users_collection[0].name.startswith('01'):
        # Keep the sill fixed. Only a short buried skirt is needed on the graded lot.
        for v in verts[start:]:
            v.z-=(.12 if hipped else .34)*max(0,1-v.z/.548)
    if hipped and ob.name.startswith('Крыльцо'):
        for v in verts[start:]:
            if v.z<.025:v.z-=.145
    tint=me.attributes.get('Tint')
    assert tint and tint.domain=='FACE',ob.name
    uv=me.uv_layers[0].uv
    for f in me.polygons:
        mat=me.materials[f.material_index].name
        if mat=='Glass':continue
        ids=[i+start for i in f.vertices]
        if 'венец' in ob.name and mat=='Gap':continue
        # Avoid averaging the sheet edges into the upper face across long, decimated triangles.
        smooth_face=f.use_smooth and not (garden and mat=='Slate')
        push(ids,[tuple(uv[i].vector) for i in f.loop_indices],mat,tint.data[f.index].color,smooth_face)
print('LOG_HOUSE_TRIANGLES',sum(stats.values()),stats,flush=True)
if veranda:
    assert stats['Glass']==38
    for v in verts:v.x-=1.08
if hipped:assert stats['Glass']==20
me=bpy.data.meshes.new(name)
me.from_pydata(verts,[],faces)
for slot in surfaces:me.materials.append(bpy.data.materials.new(slot))
me.polygons.foreach_set('material_index',slots)
me.polygons.foreach_set('use_smooth',smooth)
for key,values in [('Surface',uv0),('VariationRG',rg),('BlueTile',bt)]:
    layer=me.uv_layers.new(name=key,do_init=False)
    layer.uv.foreach_set('vector',values)
me.uv_layers.active_index=0;me.uv_layers[0].active_render=True
me.update()
ob=bpy.data.objects.new(name,me)
bpy.context.scene.collection.objects.link(ob)
bpy.context.view_layer.objects.active=ob
ob.select_set(True)
# Simple player collision independent of render LOD. Ignore fasteners and individual stones.
hulls=[]
def hull(c,d,angle=0,axis='X'):
    label='UCX_'+name+'_%02d'%len(hulls)
    mesh=bpy.data.meshes.new(label)
    rot=Matrix.Rotation(angle,3,axis)
    points=[Vector(c)+rot@Vector((i*d[0]*.5,j*d[1]*.5,k*d[2]*.5))
            for k in (-1,1) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]]
    mesh.from_pydata(points,[],[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])
    mesh.update()
    col=bpy.data.objects.new(label,mesh)
    bpy.context.scene.collection.objects.link(col)
    col.select_set(True);hulls.append(col)
if veranda:
    # Centred foundation, main and lean-to slopes, steps, railing, flue and attic.
    hull((-1.08,0,1.57),(5.53,6.43,3.59))
    hull((2.75,0,1.29),(2.42,6.49,3.04))
    for sign in (-1,1):hull((-1.08+sign*1.525,0,4.72),(3.984,7.09,.156),sign*atan(.839),'Y')
    hull((2.86,0,3.105),(2.58,6.87,.135),atan(.211),'Y')
    for j in range(3):
        top=.201*(j+1)
        hull((3.207,-4.015+j*.282,(top-.1)/2),(1.408,.297,top+.1))
    hull((3.868,-3.72,.516),(.085,.815,1.04))
    hull((3.868,-3.722,1.27),(.10,1.06,.08),atan(.586))
    hull((-.116,-.26,5.76),(.42,.514,1.12))
    hull((-1.08,0,3.985),(2.97,6.24,1.27))
elif hipped:
    hull((0,0,1.52),(8.44,6.04,3.68))
    hull((-2.44,-3.48,.24),(2.04,1.16,.826))
    for j in range(2):
        top=.2175*(j+1)
        hull((-2.44,-4.494+j*.29,(top-.1)/2),(1.83,.30,top+.1))
    for sign in (-1,1):
        hull((-2.44+sign*.928,-3.95,1.73),(.16,.16,2.16))
        hull((-2.44+sign*.928,-3.43,1.06),(.148,1.02,.83))
    hull((-2.44,-3.60,3.04),(2.476,1.472,.168),atan(.213))
    hull((-.823,-.531,5.47),(.516,.42,1.24))
    hull((.83,-1.89,4.45),(.64,.58,.41))
    label='UCX_'+name+'_11'
    m=bpy.data.meshes.new(label)
    m.from_pydata([(x*w,y*d,z) for w,d,z in [(4.49,3.29,3.26),(1.2,.04,5.29)]
                   for x,y in [(-1,-1),(1,-1),(1,1),(-1,1)]],
                  [],[(3,2,1,0),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)])
    o=bpy.data.objects.new(label,m)
    bpy.context.scene.collection.objects.link(o);o.select_set(True)
else:
    hull((0,0,1.555),(7.84,5.128,3.57))
    for sign in (-1,1):
        hull((0,sign*1.407,4.26),(8.30,3.288,.188),-sign*atan(.608))
        hull((-2.26+sign*.98,-3.434,1.765),(.161,.161,2.173))
    hull((-2.26,-3.04,.247),(2.097,.984,.874))
    for i in range(3):
        z=.678-.1695*(i+1)
        hull((-2.26,-3.64-.276*i,(z-.1)/2),(2.02,.295,z+.1))
    hull((-2.26,-3.12,3.045),(2.47,1.35,.15),atan(.195))
    hull((1.43,-.474,5.21),(.508,.42,.94))
    # Fill triangle of attic with an extruded convex hull.
    label='UCX_'+name+'_11'
    m=bpy.data.meshes.new(label)
    m.from_pydata([(x,y,z) for x in (-3.77,3.77) for y,z in [(-2.57,3.26),(2.57,3.26),(0,5.135)]],
                  [],[(2,1,0),(3,4,5),(0,1,4,3),(1,2,5,4),(2,0,3,5)])
    o=bpy.data.objects.new(label,m)
    bpy.context.scene.collection.objects.link(o);o.select_set(True)
if garden:
    # Mirror the baked model and all collision hulls together, keeping positive scale in UE.
    for part in bpy.context.selected_objects:
        part.data.transform(Matrix.Diagonal((-1,1,1,1)))
        part.data.flip_normals()
bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,object_types={'MESH'},
    axis_forward='-Y',axis_up='Z',bake_space_transform=True,bake_anim=False,mesh_smooth_type='FACE',path_mode='STRIP')
print('LOG_HOUSE_READY',flush=True)
