"""Render the prepared carp LOD0 with the built atlas, to judge it before the editor import.

    "F:\\Programm Files\\blender.exe" --background --factory-startup --python C:/Fish/Tools/CheckCarpAtlas.py

Writes Saved/CarpAtlas_side.png and Saved/CarpAtlas_head.png. The mesh comes from the exported LOD0 FBX
(the same file Tools/ImportMeshyLODs.py takes), so it checks the atlas UVs exactly as the game will see
them. Textures are loaded with the colour spaces the editor import gives them.
"""
import math
import os

import bpy
from mathutils import Vector

ROOT = 'C:/Fish'
LOD0 = os.path.join(ROOT, 'Tools', 'GeneratedFish', 'Meshy', 'SM_Fish_Meshy_Crucian_LOD0.fbx')
TEX = os.path.join(ROOT, 'Tools', 'GeneratedFish', 'Meshy', 'CrucianTextures')

bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=LOD0)
mesh_objects = [o for o in bpy.context.scene.objects if o.type == 'MESH']
assert mesh_objects, 'no mesh in ' + LOD0
bpy.ops.object.select_all(action='DESELECT')
for ob in mesh_objects:
    ob.select_set(True)
bpy.context.view_layer.objects.active = mesh_objects[0]
bpy.ops.object.join()
obj = bpy.context.view_layer.objects.active
bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)

corners = [obj.matrix_world @ Vector(c) for c in obj.bound_box]
lo = Vector((min(c.x for c in corners), min(c.y for c in corners), min(c.z for c in corners)))
hi = Vector((max(c.x for c in corners), max(c.y for c in corners), max(c.z for c in corners)))
size = hi - lo
centre = (lo + hi) * 0.5
length = max(size.x, size.y)
print('CARP_CHECK bounds', tuple(round(v, 3) for v in lo), tuple(round(v, 3) for v in hi), 'length', round(length, 3))

# One material with the atlas.
mat = bpy.data.materials.new('M_CarpCheck')
mat.use_nodes = True
nodes = mat.node_tree.nodes
nodes.clear()
out = nodes.new('ShaderNodeOutputMaterial')
principled = nodes.new('ShaderNodeBsdfPrincipled')
tex_base = nodes.new('ShaderNodeTexImage')
tex_base.image = bpy.data.images.load(os.path.join(TEX, 'Crucian-texture.png'), check_existing=False)
tex_normal = nodes.new('ShaderNodeTexImage')
tex_normal.image = bpy.data.images.load(os.path.join(TEX, 'Crucian_normal.png'), check_existing=False)
tex_normal.image.colorspace_settings.name = 'Non-Color'
tex_rough = nodes.new('ShaderNodeTexImage')
tex_rough.image = bpy.data.images.load(os.path.join(TEX, 'Crucian_roughness.png'), check_existing=False)
tex_rough.image.colorspace_settings.name = 'Non-Color'
normal_map = nodes.new('ShaderNodeNormalMap')
links = mat.node_tree.links
links.new(tex_base.outputs['Color'], principled.inputs['Base Color'])
links.new(tex_rough.outputs['Color'], principled.inputs['Roughness'])
links.new(tex_normal.outputs['Color'], normal_map.inputs['Color'])
links.new(normal_map.outputs['Normal'], principled.inputs['Normal'])
links.new(principled.outputs['BSDF'], out.inputs['Surface'])
obj.data.materials.clear()
obj.data.materials.append(mat)
for poly in obj.data.polygons:
    poly.material_index = 0

scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.device = 'CPU'
scene.cycles.samples = 32
scene.render.resolution_x = 960
scene.render.resolution_y = 640
scene.render.image_settings.file_format = 'PNG'

cam_data = bpy.data.cameras.new('Cam')
cam = bpy.data.objects.new('Cam', cam_data)
scene.collection.objects.link(cam)
scene.camera = cam
cam_data.lens = 55
cam_data.clip_end = 5000

sun_data = bpy.data.lights.new('Sun', 'SUN')
sun_data.energy = 3.0
sun = bpy.data.objects.new('Sun', sun_data)
sun.rotation_euler = (math.radians(50), 0.0, math.radians(35))
scene.collection.objects.link(sun)
fill_data = bpy.data.lights.new('Fill', 'AREA')
fill_data.energy = 120
fill_data.size = 4.0
fill = bpy.data.objects.new('Fill', fill_data)
fill.rotation_euler = (math.radians(55), 0.0, math.radians(-40))
scene.collection.objects.link(fill)
world = bpy.data.worlds.new('W')
world.use_nodes = True
world.node_tree.nodes['Background'].inputs[0].default_value = (0.30, 0.34, 0.38, 1.0)
scene.world = world


def shot(name, offset):
    eye = centre + Vector(offset) * length
    cam.location = eye
    cam.rotation_euler = (centre - eye).to_track_quat('-Z', 'Y').to_euler()
    fill.location = centre + Vector((0.0, -length * 1.2, length * 0.8))
    scene.render.filepath = os.path.join(ROOT, 'Saved', 'CarpAtlas_%s.png' % name)
    bpy.ops.render.render(write_still=True)
    print('CARP_CHECK shot', name, scene.render.filepath)


# Side view: the fish lies along X or Y depending on the FBX axes; try the largest horizontal axis.
if size.x >= size.y:
    shot('side', (0.0, -2.2, 0.15))
    shot('head', (2.0, -0.5, 0.2))
else:
    shot('side', (-2.2, 0.0, 0.15))
    shot('head', (-0.5, 2.0, 0.2))
print('CARP_CHECK_READY')
