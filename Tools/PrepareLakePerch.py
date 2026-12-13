"""Run on the saved SwimLab rig for perch, roach or fry."""
from pathlib import Path
import bmesh
import bpy
from mathutils import Matrix
import numpy as np

roach = 'RoachSkin' in bpy.data.objects
fry = 'FrySkin' in bpy.data.objects
species = 'Fry' if fry else 'Roach' if roach else 'Perch'
out = Path(__file__).resolve().parents[1] / 'Saved' / ('Lake'+species)
out.mkdir(exist_ok=True)
source = bpy.data.objects[species+'Skin']
bpy.ops.object.select_all(action='DESELECT')


def remove_teeth(mesh):
    # Small separate islands would consume most of the distant triangle budget.
    bm = bmesh.new()
    bm.from_mesh(mesh)
    seen, remove = set(), []
    for v in bm.verts:
        if v in seen:
            continue
        island = [v]
        seen.add(v)
        for a in island:
            for e in a.link_edges:
                b = e.other_vert(a)
                if b not in seen:
                    seen.add(b)
                    island.append(b)
        if len(island) < 100 and all(f.material_index == 1 for a in island for f in a.link_faces):
            remove.extend(island)
    print('Tooth vertices removed:', len(remove))
    bmesh.ops.delete(bm, geom=remove, context='VERTS')
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()


def encode(obj):
    # One material section. Preserve tissue RGB and eye mask, pack part index
    # into UV2.y and six continuous skin weights into UV3..5. FBX inverts V.
    mesh = obj.data
    count = len(mesh.loops)
    parts = np.empty(len(mesh.polygons), np.int32)
    mesh.polygons.foreach_get('material_index', parts)
    assert count == len(parts) * 3
    data = np.empty((count, 2), np.float32)
    mesh.uv_layers[2].uv.foreach_get('vector', data.ravel())
    data[:, 1] = 1 - np.repeat(parts, 3) * .25
    mesh.uv_layers[2].uv.foreach_set('vector', data.ravel())
    groups = ['Jaw', 'Upper', 'Gill', 'Pec', 'Dorsal', ('Pelvic', 'Anal', 'Fan')]
    channels = {g.index: i for g in obj.vertex_groups for i, prefix in enumerate(groups)
                if g.name.startswith(prefix)}
    weights = np.zeros((len(mesh.vertices), 6), np.float32)
    for v in mesh.vertices:
        for g in v.groups:
            if g.group in channels:
                weights[v.index, channels[g.group]] += g.weight
    if fry and lod==3:
        # At a few pixels the jaw can collapse. The tail still has to flex.
        assert weights[:,5].max() > .25
    else:
        assert np.all(weights.max(axis=0) > .45), weights.max(axis=0)
    weights[:, 1::2] = 1 - weights[:, 1::2]
    indices = np.empty(count, np.int32)
    mesh.loops.foreach_get('vertex_index', indices)
    for i, name in enumerate(('Lips', 'GillPec', 'Fins')):
        uv = mesh.uv_layers.new(name=name, do_init=False)
        uv.uv.foreach_set('vector', weights[indices, 2*i:2*i+2].ravel())
    mesh.uv_layers.active_index = 0
    mesh.uv_layers[0].active_render = True
    mat = mesh.materials[0]
    mesh.materials.clear()
    mesh.materials.append(mat)
    obj.vertex_groups.clear()
    # Centimetres, +X towards the tail, origin at the lip in the breathing pose.
    mesh.transform(Matrix.Diagonal((-.3, -.3, .3, 1)) @ Matrix.Translation((0, 0, 2.37 if fry else 1.92 if roach else 5.75)))
    mesh.update()


targets = (42000, 8000, 2200, 480) if fry else (None, 24000, 4200, 2000 if roach else 900)
for lod, target in enumerate(targets):
    obj = source.copy()
    obj.data = source.data.copy()
    bpy.context.scene.collection.objects.link(obj)
    obj.parent = None
    obj.modifiers.clear()
    bpy.context.view_layer.objects.active = obj
    obj.select_set(True)
    if target:
        if species == 'Perch':
            remove_teeth(obj.data)
        mod = obj.modifiers.new('Reduce', 'DECIMATE')
        mod.ratio = target / len(obj.data.polygons)
        mod.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier=mod.name)
    encode(obj)
    print('LAKE_'+species.upper(), lod, len(obj.data.polygons))
    bpy.ops.export_scene.fbx(filepath=str(out / f'SM_Lake{species}_LOD{lod}.fbx'),
        use_selection=True, object_types={'MESH'}, axis_forward='-Y', axis_up='Z',
        bake_anim=False, mesh_smooth_type='FACE', path_mode='STRIP')
    obj.select_set(False)
