"""From the approved metric GLBs in Saved/Camp01/Models to legacy FBX and packed PBR.
Run Blender in background with --factory-startup --python Tools/PrepareCampAssets.py.
The Unreal mesh has +X inland and +Y to the right when viewed from the water.
"""
import hashlib
import json
import math
from pathlib import Path
import struct

import bpy
from mathutils import Matrix

root = Path(__file__).resolve().parents[1] / 'Saved/Camp01'
out = root / 'Prepared'
out.mkdir(exist_ok=True)
# Legacy UE FBX maps Blender (x,y,z) to (x,-y,z). Rotate to lake coordinates first.
basis = Matrix.Rotation(-math.pi / 2, 4, 'Z')


def pbr(data, name):
    size = struct.unpack_from('<I', data, 12)[0]
    doc = json.loads(data[20:20 + size])
    material, = doc['materials']
    maps = material['pbrMetallicRoughness']
    files = {}
    for key, slot in (('Base', maps['baseColorTexture']), ('Normal', material['normalTexture']),
                      ('ORM', maps['metallicRoughnessTexture'])):
        image = doc['images'][doc['textures'][slot['index']]['source']]
        view = doc['bufferViews'][image['bufferView']]
        first = 28 + size + view.get('byteOffset', 0)
        ext = {'image/jpeg': 'jpg', 'image/png': 'png'}[image['mimeType']]
        filename = f'T_Camp_{name}_{key}.{ext}'
        (out / filename).write_bytes(data[first:first + view['byteLength']])
        files[key] = filename
    return files


def collision(name):
    # Local box dimensions, centres, Y tilt in the unrotated Blender source.
    if name == 'Landing':
        yield (1.27, .89, .108), (0, 0, .06), 0
    if name == 'Bench':
        yield (1.55, .35, .108), (0, 0, .426), 0
        for side in (-1, 1):
            yield (.155, .40, .385), (side * .574, 0, .197), 0
    if name == 'Tent':
        for side in (-1, 1):
            yield (.092, 2.28, 1.705), (side * .53, 0, .721), -side * 35.4
        yield (1.225, .07, .824), (0, 1.08, .416), 0
    if name == 'Table':
        yield (.988, .56, .046), (0, 0, .749), 0
        for side in (-1, 1):
            yield (.095, .419, .70), (side * .342, 0, .35), 0
    if name == 'SeatLog':
        yield (1.245, .339, .338), (0, 0, .176), 0
    if name == 'Block':
        yield (.273, .268, .468), (0, 0, .239), 0
    # Leave the low pile of firewood, fire ring, bedding and kettle nonblocking.


def prepare(item):
    name = item['name']
    src = root / 'Models' / (name + '.glb')
    data = src.read_bytes()
    assert hashlib.sha256(data).hexdigest() == item['Models/' + src.name]
    maps = pbr(data, name)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(src))
    mesh, = (m for m in bpy.context.scene.objects if m.type == 'MESH')
    mesh.name = 'SM_Camp_' + name
    geo = mesh.data
    assert len(geo.uv_layers) == 1 and len(geo.polygons) == item['triangles']
    assert all(tuple(i.size) == (2048, 2048) for i in bpy.data.images if i.type == 'IMAGE')
    geo.transform(basis @ mesh.matrix_world)
    mesh.matrix_world = Matrix.Identity(4)
    geo.materials.clear()
    geo.materials.append(bpy.data.materials.new('Camp'))
    geo.update()
    boxes = list(collision(name))
    hulls = []
    for i, (dimensions, offset, tilt) in enumerate(boxes):
        bpy.ops.mesh.primitive_cube_add(size=1)
        hull = bpy.context.object
        hull.name = f'UCX_{mesh.name}_{i:02d}'
        hull.data.transform(basis @ Matrix.Translation(offset) @ Matrix.Rotation(math.radians(tilt), 4, 'Y')
                            @ Matrix.Diagonal((*dimensions, 1)))
        hulls.append(hull)
    bpy.ops.object.select_all(action='DESELECT')
    for obj in [mesh] + hulls:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = mesh
    bpy.ops.export_scene.fbx(filepath=str(out / (mesh.name + '.fbx')), use_selection=True,
                             object_types={'MESH'}, axis_forward='-Y', axis_up='Z', bake_space_transform=True,
                             bake_anim=False, mesh_smooth_type='FACE', use_tspace=True, path_mode='STRIP')
    x, y, z = item['dimensions_cm']
    print('CAMP_FBX', mesh.name, len(geo.polygons), len(hulls), flush=True)
    return dict(name=name, size=[y, x, z], maps=maps, hulls=len(hulls))


assets = json.loads((root / 'Manifest.json').read_text(encoding='utf-8'))['assets']
prepared = [prepare(item) for item in assets]
(out / 'assets.json').write_text(json.dumps(prepared, indent=2), encoding='utf-8')
