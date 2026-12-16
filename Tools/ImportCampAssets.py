"""Import PrepareCampAssets.py output in the full editor with an empty Entry map.
Use -ExecutePythonScript=.../ImportCampAssets.py and
-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False.
"""
import json
from pathlib import Path

import unreal as u

src = Path(__file__).resolve().parents[1] / 'Saved/Camp01/Prepared'
dst = '/Game/Camp'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
lib = u.MaterialEditingLibrary
prop = u.MaterialProperty


def save(obj):
    if not assets.save_loaded_asset(obj, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + obj.get_path_name())


def load(filename, folder, options=None):
    task = u.AssetImportTask()
    task.filename = str(src / filename)
    task.destination_name = Path(filename).stem
    task.destination_path = folder
    task.automated = task.replace_existing = task.replace_existing_settings = True
    if options:
        task.options = options
    tools.import_asset_tasks([task])
    obj = assets.load_asset(folder + '/' + task.destination_name)
    if not obj or not task.imported_object_paths:
        raise RuntimeError('Cannot load ' + filename)
    return obj


# Reflectance in full daylight. The pale bark, dry boards and stones from
# the scan would otherwise clip in the sun or in the fire's point light.
ALBEDO = {
    'Bench': .46, 'Landing': .33, 'SeatLog': .34, 'Table': .32, 'Block': .27,
    'Kettle': .34, 'FireRing': .28, 'Firewood': .245,
}


def material(item, reuse=False):
    name = 'M_Camp_' + item['name']
    path = dst + '/' + name
    mat = (assets.load_asset(path) if assets.does_asset_exist(path)
           else tools.create_asset(name, dst, u.Material, u.MaterialFactoryNew()))
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    lib.delete_all_material_expressions(mat)
    for key, filename in item['maps'].items():
        tex = (assets.load_asset(dst + '/Textures/' + Path(filename).stem)
               if reuse else load(filename, dst + '/Textures'))
        assert tex, filename
        if key == 'Base':
            compression, sample = u.TextureCompressionSettings.TC_BC7, u.MaterialSamplerType.SAMPLERTYPE_COLOR
            outputs = [('RGB', prop.MP_BASE_COLOR)]
        elif key == 'Normal':
            compression, sample = u.TextureCompressionSettings.TC_NORMALMAP, u.MaterialSamplerType.SAMPLERTYPE_NORMAL
            if not reuse:
                tex.set_editor_property('flip_green_channel', True)
            outputs = [('RGB', prop.MP_NORMAL)]
        else:
            compression, sample = u.TextureCompressionSettings.TC_MASKS, u.MaterialSamplerType.SAMPLERTYPE_MASKS
            outputs = [('R', prop.MP_AMBIENT_OCCLUSION), ('G', prop.MP_ROUGHNESS), ('B', prop.MP_METALLIC)]
        if not reuse:
            tex.set_editor_property('compression_settings', compression)
            tex.set_editor_property('srgb', key == 'Base')
            save(tex)
        node = lib.create_material_expression(mat, u.MaterialExpressionTextureSample)
        node.set_editor_property('texture', tex)
        node.set_editor_property('sampler_type', sample)
        if key == 'Base' and item['name'] in ALBEDO:
            tint = lib.create_material_expression(mat, u.MaterialExpressionMultiply)
            tint.set_editor_property('const_b', ALBEDO[item['name']])
            assert lib.connect_material_expressions(node, 'RGB', tint, 'A')
            assert lib.connect_material_property(tint, '', prop.MP_BASE_COLOR)
            continue
        for pin, target in outputs:
            assert lib.connect_material_property(node, pin, target), (filename, pin)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    save(mat)
    return mat


def import_mesh(item):
    name = 'SM_Camp_' + item['name']
    mat = material(item)
    opt = u.FbxImportUI()
    opt.import_mesh = True
    opt.import_materials = opt.import_textures = opt.import_as_skeletal = False
    settings = opt.static_mesh_import_data
    settings.combine_meshes = True
    for k in ('auto_generate_collision', 'generate_lightmap_u_vs', 'build_nanite'):
        settings.set_editor_property(k, False)
    settings.set_editor_property('one_convex_hull_per_ucx', True)
    settings.set_editor_property('normal_import_method', u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    mesh = load(name + '.fbx', dst, opt)
    assert len(mesh.get_editor_property('static_materials')) == 1
    mesh.set_material(0, mat)
    body = mesh.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag', u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    hulls = editor.get_convex_collision_count(mesh)
    assert hulls == item['hulls'], (name, hulls)
    lod = u.StaticMeshReductionOptions()
    lod.set_editor_property('auto_compute_lod_screen_size', False)
    lod.set_editor_property('reduction_settings', [
        u.StaticMeshReductionSettings(percent_triangles=fraction, screen_size=screen)
        for fraction, screen in [(1., 1.), (.29, .29), (.075, .125), (.019, .046)]])
    assert editor.set_lods(mesh, lod) == 4
    assert editor.get_num_uv_channels(mesh, 0) == 1
    verts = [mesh.get_num_vertices(i) for i in range(4)]
    assert all(a > b > 0 for a, b in zip(verts, verts[1:])), (name, verts)
    b = mesh.get_bounds()
    dims = [v * 2 for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)]
    u.log(f'CAMP_IMPORT {name} size={dims} base={b.origin.z - b.box_extent.z} hulls={hulls} verts={verts}')
    assert max(abs(x - y) for x, y in zip(item['size'], dims)) < .15, (name, dims)
    assert abs(b.origin.z - b.box_extent.z) < .1
    save(mesh)


def main():
    assert editor, 'Run this in the full editor'
    items = json.loads((src / 'assets.json').read_text(encoding='utf-8'))
    if '-CampMaterialsOnly' in u.SystemLibrary.get_command_line():
        for item in items:
            if item['name'] in ALBEDO:
                material(item, reuse=True)
                u.log('CAMP_TONE ' + item['name'])
        return
    for item in items:
        import_mesh(item)
    u.log(f'CAMP_IMPORT_READY {len(items)}')


try:
    main()
finally:
    u.SystemLibrary.quit_editor()
