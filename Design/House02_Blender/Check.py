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


# Verify that front/rear cross logs finish behind the corner post of the veranda.
for prefix in ['Фасад','Задняя стена']:
    courses=[o for o in stats if o.name.startswith(prefix+' • венец')]
    assert len(courses)==11
    for ob in courses:
        # The flat chinking strips between courses are recessed behind the siding.
        assert all(abs((ob.matrix_world @ v.co).y)<3.102 for v in ob.data.vertices if (ob.matrix_world @ v.co).x>2.73),ob.name
        pine=ob.data.materials.find('Pine')
        assert pine>=0
        assert max((ob.matrix_world @ ob.data.vertices[i].co).x for p in ob.data.polygons if p.material_index==pine for i in p.vertices)<2.73,ob.name
print('Verified 22 veranda joints',flush=True)
