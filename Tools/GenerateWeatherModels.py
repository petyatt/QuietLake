"""Generate the rain streak tile as an FBX file (run with Blender 5.x).

    blender --background --factory-startup --python Tools/GenerateWeatherModels.py

SM_RainTile: a centred 12 x 12 m tile, 14 m tall, of rain streaks (one quad each).
The streaks do not move in the mesh; M_Rain animates them. Vertex colour per streak:
  R = fall phase, G = which rain intensity shows it (a streak is drawn when G < Rain),
  B = its height in the tile (0..1), A = 0 at the top of a streak, 1 at its bottom.
UV.x runs across the streak. The material turns its width towards the camera.
Output: Tools/GeneratedWeather/SM_RainTile.fbx
"""
import os
import random
import bmesh
import bpy

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'GeneratedWeather')
TILE, HEIGHT, COUNT, LENGTH, WIDTH = 12.0, 14.0, 780, 0.20, 0.004


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    rnd = random.Random(2026)
    bm = bmesh.new()
    col = bm.loops.layers.color.new('Col')
    uv = bm.loops.layers.uv.new('UVMap')
    for _ in range(COUNT):
        x, y = rnd.uniform(-TILE / 2, TILE / 2), rnd.uniform(-TILE / 2, TILE / 2)
        b = rnd.random()
        z = b * HEIGHT
        phase, gate = rnd.random(), rnd.random()
        corners = [(0, 0), (1, 0), (1, 1), (0, 1)]
        face = bm.faces.new([bm.verts.new((x + (2 * u - 1) * WIDTH, y, z - a * LENGTH))
                             for u, a in corners])
        for loop, (u, a) in zip(face.loops, corners):
            loop[col] = (phase, gate, b, a)
            loop[uv].uv = (u, 1 - a)
    mesh = bpy.data.meshes.new('SM_RainTile')
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(bpy.data.materials.new('M_Rain'))
    obj = bpy.data.objects.new('SM_RainTile', mesh)
    bpy.context.scene.collection.objects.link(obj)
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(OUT, 'SM_RainTile.fbx')
    bpy.ops.export_scene.fbx(filepath=path, use_selection=True, apply_unit_scale=True, object_types={'MESH'},
                             mesh_smooth_type='FACE', colors_type='LINEAR', axis_forward='-Y', axis_up='Z',
                             bake_space_transform=True)
    print('WEATHER_EXPORTED', len(mesh.vertices), path)


main()
