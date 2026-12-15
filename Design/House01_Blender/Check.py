import bpy,os
s=bpy.context.scene
ims=[i for i in bpy.data.images if i.source=='FILE' and i.filepath]
print('textures:',len(ims),flush=True)
assert len(ims)==23
for i in ims:
    assert i.filepath.replace(chr(92),'/').startswith('//Textures/') and os.path.isfile(bpy.path.abspath(i.filepath)),i.filepath
    assert tuple(i.size)==(4096,4096),i.name
assert len([ob for ob in s.objects if ob.type=='CAMERA'])==6
stats=[o for o in s.objects if o.type=='MESH' and not o.users_collection[0].name.startswith('07')]
dg=bpy.context.evaluated_depsgraph_get()
tot=0
for ob in stats:
    ob=ob.evaluated_get(dg)
    assert len(ob.data.uv_layers)>0 and len(ob.data.polygons)>0,ob.name
    tot+=len(ob.data.loop_triangles)
print('VALID',len(stats),'model parts,',tot,'triangles after modifiers',flush=True)
print('cam',s.camera.name,flush=True)
