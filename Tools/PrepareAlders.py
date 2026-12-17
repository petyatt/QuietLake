"""Prepare the four Meshy source GLBs for the QuietLake alder landing.
Run in Blender with --background --factory-startup --python-exit-code 1.
"""
import hashlib
import json
import math
from pathlib import Path
import struct

import bpy
import numpy as np
from mathutils import Matrix

project = Path(__file__).resolve().parents[1]
root = project / 'Design/ShoreAlbum/03_Alders'
out = project / 'Saved/Alders03/Meshy/Prepared'
out.mkdir(parents=True, exist_ok=True)


def material_maps(data, name):
    n = struct.unpack_from('<I', data, 12)[0]
    doc = json.loads(data[20:20+n])
    mat = doc['materials'][0]
    pbr = mat['pbrMetallicRoughness']
    paths = {}
    for key, slot in (('Base', pbr['baseColorTexture']), ('Normal', mat.get('normalTexture')),
                      ('ORM', pbr.get('metallicRoughnessTexture'))):
        if not slot:
            continue
        image = doc['images'][doc['textures'][slot['index']]['source']]
        view = doc['bufferViews'][image['bufferView']]
        start = 28+n+view.get('byteOffset', 0)
        ext = {'image/jpeg': 'jpg', 'image/png': 'png'}[image['mimeType']]
        filename = f'T_Alders_{name}_{key}.{ext}'
        (out / filename).write_bytes(data[start:start+view['byteLength']])
        paths[key] = filename
    return paths


def prepare(spec):
    name = spec['name']
    glb = root / 'Models' / (name + '.glb')
    data = glb.read_bytes()
    assert hashlib.sha256(data).hexdigest() == spec['sha256'], name
    maps = material_maps(data, name)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(glb))
    meshes = [m for m in bpy.context.scene.objects if m.type == 'MESH']
    for m in meshes:
        m.select_set(True)
    bpy.context.view_layer.objects.active = obj = meshes[0]
    if len(meshes) > 1:
        bpy.ops.object.join()
    obj.name = 'SM_Alders_' + name
    mesh = obj.data
    mesh.transform(Matrix.Rotation(math.radians(spec['yaw']),4,'Z') @ obj.matrix_world)
    if name == 'Spray':
        # Meshy's cut end points up. Rotate the stalk back to its attachment point.
        mesh.transform(Matrix.Rotation(math.pi, 4, 'Y'))
    obj.matrix_world = Matrix.Identity(4)
    assert len(mesh.uv_layers) == 1
    xyz = np.array([v.co for v in mesh.vertices])
    lo, hi = xyz.min(axis=0), xyz.max(axis=0)
    # Position the local origin at the foot of the plant, not the canopy centre.
    foot = xyz[(xyz[:,2]-lo[2]) / (hi[2]-lo[2]) < spec['foot_band']]
    pivot = np.median(foot,axis=0)
    pivot[2] = lo[2]
    dims = hi-lo
    factor = spec['height_cm']/100./dims[2]
    xyz = (xyz - pivot) * factor
    x,y,z = xyz.T
    t = z / (dims[2]*factor)
    if name == 'Alder':
        # +X inland. Unreal's legacy FBX importer reverses Blender Y.
        # Flare the stool across the shore, splay the leaders, fit the local bank slope.
        roots = 1.-np.clip(t/.21,0.,1.)
        right = np.clip((-y-.05)/.65,0.,1.)
        height = np.clip((t-.12)/.46,0.,1.)
        y[:] = y*(.91+.78*roots+.62*height) - right*height*1.05
        x[:] = x*(.84+.34*roots)
        z[:] += (.36*x+.15*y)*roots**2 - right*height*.26
        z[:] += .17*np.exp(-((t-.089)/.066)**2) - .33*np.sin(t*np.pi)
    elif name == 'Sedge':
        # Narrow the base and let the outside leaves bend under their own weight.
        radius = np.clip(np.hypot(x,y)/.44,0.,1.)
        width = .61 + .81*np.sin(t*1.74)
        x[:] *= width
        y[:] *= width
        z[:] *= 1.-.52*radius**2
    elif name == 'Burdock':
        z[:] += .034*np.sin(19*x+14*y)*np.sin(13*y)*t
    # Keep the collar as the placement datum even when downhill roots extend below it.
    offset = round(float(-100*xyz[:,2].min()),2)
    xyz[:,2] -= z.min()
    mesh.vertices.foreach_set('co',np.ascontiguousarray(xyz,dtype=np.float32).ravel())
    if mesh.has_custom_normals:
        bpy.ops.mesh.customdata_custom_splitnormals_clear()
    mesh.materials.clear()
    mesh.materials.append(bpy.data.materials.new('Alders'))
    mesh.update()
    bpy.context.view_layer.update()
    mesh.calc_loop_triangles()
    dims_cm = [round(100.*x,3) for x in obj.dimensions]
    tris = len(mesh.loop_triangles)
    assert min(dims_cm)>0 and tris>0
    bpy.ops.export_scene.fbx(filepath=str(out/(obj.name + '.fbx')), use_selection=True,
        object_types={'MESH'}, axis_forward='-Y', axis_up='Z', bake_space_transform=True,
        bake_anim=False, mesh_smooth_type='FACE', use_tspace=True, path_mode='STRIP')
    print('ALDERS_MODEL', obj.name, tris, dims_cm, maps, flush=True)
    return dict(name=name, size=dims_cm, base_offset=offset, triangles=tris, maps=maps, hulls=0)


manifest = json.loads((root/'Manifest.json').read_text(encoding='utf-8'))
items = [prepare(row) for row in manifest['assets']]
(out/'assets.json').write_text(json.dumps(items, indent=2), encoding='utf-8')
