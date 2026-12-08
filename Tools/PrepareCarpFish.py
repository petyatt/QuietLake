"""Prepare the bought Tripo carp as the game's crucian: one texture atlas plan, three LODs, wave coordinate.

    "F:\\Programm Files\\blender.exe" --background --factory-startup --python C:/Fish/Tools/PrepareCarpFish.py

The source is the Tripo FBX in Saved/AssetReview/CarpTripo: ten parts, ten PBR material sets. The script
joins them, puts the snout at the origin (body along +X, up +Z), assigns every part its own rectangle of
one 4096 atlas (uniform scale per part, no rotation, so the tangent-space normal maps stay valid), writes
the atlas plan to Tools/GeneratedFish/Meshy/CrucianAtlasPlan.json and the three LOD FBX files. The atlas
images themselves are built from the plan by Tools/BuildCarpAtlas.py (a plain Pillow script), which pastes
the original textures into their rectangles instead of re-baking them - the mapping is an exact copy of
"texture x UV", so the normal maps and the colour detail survive untouched. The vertex colour Swim carries
the wave coordinate (red), as in PrepareMeshyLODs.py; Tools/ImportMeshyLODs.py then builds the asset in the
editor. mouthPoint and length are written to Saved/CarpPrepare.json for the species passport.
"""
import json
import os

import bpy
from mathutils import Matrix

ROOT = 'C:/Fish'
SOURCE = os.path.join(ROOT, 'Saved', 'AssetReview', 'CarpTripo')
OUT = os.path.join(ROOT, 'Tools', 'GeneratedFish', 'Meshy')
TEX_OUT = os.path.join(OUT, 'CrucianTextures')
SPECIES = 'Crucian'
BUDGETS = (12500, 3000, 600)
ATLAS = 4096
os.makedirs(TEX_OUT, exist_ok=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
source_fbx = None
for name in os.listdir(SOURCE):
    if name.lower().endswith('.fbx'):
        source_fbx = os.path.join(SOURCE, name)
        break
assert source_fbx, 'no FBX in ' + SOURCE
bpy.ops.import_scene.fbx(filepath=source_fbx)

meshes = [o for o in bpy.context.scene.objects if o.type == 'MESH']
print('CARP parts', len(meshes))
bpy.ops.object.select_all(action='DESELECT')
for ob in meshes:
    ob.select_set(True)
bpy.context.view_layer.objects.active = meshes[0]
bpy.ops.object.join()
obj = bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

lo = [min(v.co[k] for v in obj.data.vertices) for k in range(3)]
hi = [max(v.co[k] for v in obj.data.vertices) for k in range(3)]
length = hi[0] - lo[0]
obj.data.transform(Matrix.Translation((-lo[0], -(lo[1] + hi[1]) * 0.5, -(lo[2] + hi[2]) * 0.5)))
obj.data.calc_loop_triangles()
print('CARP joined tris', len(obj.data.loop_triangles), 'length_cm', length * 100.0)

nose = [v.co for v in obj.data.vertices if v.co.x < 0.03 * length]
mouth_x = sum(v.x for v in nose) / len(nose) / length
mouth_y = sum(v.y for v in nose) / len(nose) / length
mouth_z = sum(v.z for v in nose) / len(nose) / length
low_nose = [v for v in nose if v.z < 0.0]
mouth_z_low = (sum(v.z for v in low_nose) / len(low_nose) / length) if low_nose else mouth_z
print('CARP mouth x %.4f y %.4f z %.4f low_z %.4f' % (mouth_x, mouth_y, mouth_z, mouth_z_low))

# The game object gets the LOD0 budget straight away; the other LODs come from it later.
modifier = obj.modifiers.new('GameBudget', 'DECIMATE')
modifier.ratio = min(1.0, BUDGETS[0] / float(len(obj.data.loop_triangles)))
bpy.ops.object.modifier_apply(modifier=modifier.name)
obj.data.calc_loop_triangles()
print('CARP lod0 tris', len(obj.data.loop_triangles))


def image_of(mat, kind):
    """The part's own texture of the given kind, as a file path and its pixel size."""
    for node in mat.node_tree.nodes:
        if node.type != 'TEX_IMAGE' or not node.image:
            continue
        path = bpy.path.abspath(node.image.filepath)
        if kind not in os.path.basename(path).lower():
            continue
        size = list(node.image.size)
        if size[0] <= 0:
            loaded = bpy.data.images.load(path, check_existing=False)
            size = list(loaded.size)
            bpy.data.images.remove(loaded)
        return path, int(size[0]), int(size[1])
    return '', 0, 0


# --- atlas plan: every part's own layout scaled into a rectangle of its native texture size ----------
source_layer = obj.data.uv_layers[0]
source_name = source_layer.name
bbox = {}
for poly in obj.data.polygons:
    box = bbox.setdefault(poly.material_index, [1e9, 1e9, -1e9, -1e9])
    for li in poly.loop_indices:
        uv = source_layer.data[li].uv
        box[0] = min(box[0], uv.x)
        box[1] = min(box[1], uv.y)
        box[2] = max(box[2], uv.x)
        box[3] = max(box[3], uv.y)

parts = []
for slot, mat in enumerate(obj.data.materials):
    if not mat or not mat.use_nodes:
        continue
    base, bw, bh = image_of(mat, 'basecolor')
    normal, nw, nh = image_of(mat, 'normal')
    rough, rw, rh = image_of(mat, 'roughness')
    if not base:
        raise RuntimeError('no basecolor texture on slot %d (%s)' % (slot, mat.name))
    parts.append({'slot': slot, 'material': mat.name, 'base': base, 'normal': normal, 'rough': rough,
                  'size': [bw, bh], 'normal_size': [nw, nh], 'rough_size': [rw, rh]})
    print('CARP part', slot, mat.name, os.path.basename(base), bw, bh,
          os.path.basename(normal), os.path.basename(rough))

# Shelf packing, biggest part first; a part keeps one texel of source per texel of atlas.
parts.sort(key=lambda p: (-p['size'][0], -p['size'][1], p['slot']))
x = y = row_h = 0
for part in parts:
    w, h = part['size']
    if x + w > ATLAS:
        x = 0
        y += row_h
        row_h = 0
    if y + h > ATLAS:
        raise RuntimeError('atlas too small for the parts')
    part['rect'] = [x, y, w, h]
    x += w
    row_h = max(row_h, h)
print('CARP atlas rows', y + row_h, 'of', ATLAS)

# --- atlas UVs ---------------------------------------------------------------------------------------
atlas_layer = obj.data.uv_layers.new(name='AtlasUV')
for part in parts:
    slot = part['slot']
    w, h = part['size']
    x0, y0, x1, y1 = bbox[slot]
    bw, bh = max(1e-6, x1 - x0), max(1e-6, y1 - y0)
    scale = w / float(ATLAS)
    rect_x, rect_y = part['rect'][0], part['rect'][1]
    du = (rect_x + (w - bw * w) * 0.5) / float(ATLAS) - x0 * scale
    dv = (rect_y + (h - bh * h) * 0.5) / float(ATLAS) - y0 * scale
    part['scale'] = scale
    part['du'] = du
    part['dv'] = dv
    print('CARP tile', slot, part['rect'], 'scale', round(scale, 5), 'du', round(du, 5), 'dv', round(dv, 5))
    for poly in obj.data.polygons:
        if poly.material_index != slot:
            continue
        for li in poly.loop_indices:
            uv = source_layer.data[li].uv
            atlas_layer.data[li].uv = (uv.x * scale + du, uv.y * scale + dv)

plan = {'species': SPECIES, 'atlas': ATLAS, 'length_cm': length * 100.0, 'parts': parts}
plan_path = os.path.join(OUT, 'CrucianAtlasPlan.json')
with open(plan_path, 'w', encoding='utf-8') as handle:
    json.dump(plan, handle, indent=2, ensure_ascii=False)
print('CARP atlas plan', plan_path)

# One material section: the atlas carries every part, so the game mesh needs a single slot.
for poly in obj.data.polygons:
    poly.material_index = 0
atlas_material = bpy.data.materials.new('M_CrucianAtlas')
obj.data.materials.clear()
obj.data.materials.append(atlas_material)

# Drop the source layout: the game mesh carries the atlas UVs only.
obj.data.uv_layers.remove(obj.data.uv_layers[source_name])
if not obj.data.uv_layers:
    raise RuntimeError('no atlas UV left')
obj.data.uv_layers.active_index = 0
for layer in obj.data.uv_layers:
    layer.active_render = True

# Three LODs from the atlas-unwrapped LOD0; each gets the wave coordinate in the red channel.
bpy.ops.object.select_all(action='DESELECT')
obj.select_set(True)
bpy.context.view_layer.objects.active = obj
triangles = []
for lod, budget in enumerate(BUDGETS):
    obj.data = obj.data.copy()
    obj.data.calc_loop_triangles()
    current = len(obj.data.loop_triangles)
    target = min(budget, current)
    if target < current:
        lod_modifier = obj.modifiers.new('Lod', 'DECIMATE')
        lod_modifier.ratio = target / float(current)
        bpy.ops.object.modifier_apply(modifier=lod_modifier.name)
    obj.data.calc_loop_triangles()
    for color in list(obj.data.color_attributes):
        obj.data.color_attributes.remove(color)
    wave = obj.data.color_attributes.new(name='Swim', type='FLOAT_COLOR', domain='CORNER')
    obj.data.color_attributes.active_color_index = 0
    for loop in obj.data.loops:
        u = max(0.0, min(1.0, obj.data.vertices[loop.vertex_index].co.x / length))
        wave.data[loop.index].color = (u, 1.0, 1.0, 1.0)
    for face in obj.data.polygons:
        face.use_smooth = True
    obj.data.calc_loop_triangles()
    count = len(obj.data.loop_triangles)
    triangles.append(count)
    path = os.path.join(OUT, 'SM_Fish_Meshy_%s_LOD%d.fbx' % (SPECIES, lod))
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, object_types={'MESH'},
                             apply_unit_scale=True, mesh_smooth_type='FACE', colors_type='LINEAR',
                             axis_forward='-Y', axis_up='Z', bake_space_transform=True)
    print('CARP lod', lod, 'tris', count, path)

report = {
    'source': source_fbx,
    'length_cm': length * 100.0,
    'triangles': triangles,
    'mouth_point': {'x': round(mouth_x, 6), 'y': round(mouth_y, 6), 'z': round(mouth_z_low, 6)},
    'atlas': ATLAS,
    'plan': plan_path,
    'textures': TEX_OUT,
}
manifest_path = os.path.join(OUT, 'manifest.json')
manifest = {}
if os.path.exists(manifest_path):
    try:
        manifest = json.load(open(manifest_path, encoding='utf-8'))
    except ValueError:
        manifest = {}
manifest[SPECIES] = {'length_cm': report['length_cm'], 'triangles': triangles}
with open(manifest_path, 'w', encoding='utf-8') as handle:
    json.dump(manifest, handle, indent=2)
report_path = os.path.join(ROOT, 'Saved', 'CarpPrepare.json')
with open(report_path, 'w', encoding='utf-8') as handle:
    json.dump(report, handle, indent=2, ensure_ascii=False)
print('CARP_READY', report_path)
