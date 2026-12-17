"""Import PrepareAlders.py output in the full editor with an empty Entry map.
Use -ExecutePythonScript=.../ImportAlders.py and
-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False.
"""
import json
from pathlib import Path

import unreal as u

src = Path(__file__).resolve().parents[1] / 'Saved/Alders03/Meshy/Prepared'
dst = '/Game/Plants/Banks/Alders'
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


# Keep the damp root bark darker than the fresh shoots in the morning sun.
ALBEDO = {'Alder': .58, 'Burdock': .48, 'Spray': .34, 'Sedge': .59}


def node(mat, kind, **properties):
    expr = lib.create_material_expression(mat, kind)
    for k, v in properties.items():
        expr.set_editor_property(k, v)
    return expr


def shader(mat, code, width=3, **sources):
    pins = []
    for name in sources:
        pin = u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    custom = node(mat, u.MaterialExpressionCustom, code=code, inputs=pins,
                  output_type=getattr(u.CustomMaterialOutputType, f'CMOT_FLOAT{width}'))
    for name, src_node in sources.items():
        assert lib.connect_material_expressions(src_node, '', custom, name)
    return custom


def world_position(mat):
    return node(mat, u.MaterialExpressionWorldPosition,
                world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)


def wind(mat):
    # Each plant bends around its own attachment point, driven by the lake's wind.
    world = world_position(mat)
    local = node(mat, u.MaterialExpressionTransformPosition,
                 transform_source_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    assert lib.connect_material_expressions(world,'',local,'')
    mpc = assets.load_asset('/Game/Weather/MPC_Weather')
    params = {name: node(mat,u.MaterialExpressionCollectionParameter,collection=mpc,parameter_name=name)
              for name in ('Wind','WindDirX','WindDirY')}
    sway = shader(mat, """
float2 dir = float2(WindDirX,WindDirY);
float phase = dot((float2)P.xy,float2(.0031,.0042));
float flex = smoothstep(1.,82.,H.z);
float bend = 4.+2.3*sin(2.17*T-phase)+1.6*sin(3.56*T+phase*2.1);
return float3(dir*bend*flex*saturate(Wind),0.);
""",P=world,H=local,T=node(mat,u.MaterialExpressionTime),**params)
    assert lib.connect_material_property(sway,'',prop.MP_WORLD_POSITION_OFFSET)


def bark(mat, tint, normal):
    # The same scanned Alnus bark as the existing bank willow. Blend two
    # vertical projections over the Meshy atlas to preserve small fissures.
    pos = world_position(mat)
    path = '/Game/Megaplant_Library/Tree_Black_Alder/Textures/T_Black_Alder_Bark_'
    def project(axis, suffix, sampler):
        # Sample only mature bark. Mirror within that strip so neither the
        # black atlas gutter nor the small twig strips run up the trunk.
        uv = shader(mat, """
float u = abs(frac((float)P."""+axis+"""*.0081)*2.-1.);
return float2(.018+.454*u,-P.z*.0051);
""",2,P=pos)
        grain = node(mat,u.MaterialExpressionTextureSample,
                     texture=assets.load_asset(path+suffix),sampler_type=sampler)
        assert lib.connect_material_expressions(uv,'',grain,'UVs')
        return grain
    def projected(suffix,sampler):
        return shader(mat, """
float w = smoothstep(.32,.85,abs(N.x));
return lerp(X.rgb,Y.rgb,w);
""",N=node(mat,u.MaterialExpressionVertexNormalWS),
                      X=project('x',suffix,sampler),Y=project('y',suffix,sampler))
    detail = projected('NAH',u.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_MASKS)
    relief = shader(mat,"""
float2 n = (D.xy-.5)*2.5+M.xy*.44;
return normalize(float3(n,max(.29,sqrt(saturate(1.-dot(n,n))))));
""",M=normal,D=detail)
    assert lib.connect_material_property(relief,'',prop.MP_NORMAL)
    colour = projected('C',u.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_COLOR)
    return shader(mat, """
float dry = smoothstep(-12.,109.,P.z+28.*(D.z-.56));
float3 patina = lerp(float3(.051,.045,.041),float3(.131,.148,.155),dry);
float3 bark = G.rgb*patina*clamp(C.rgb*26.+.53,.56,1.32)*lerp(.40,1.14,D.z);
float moss = smoothstep(.49,.85,.35*sin(P.y*.072+P.x*.04)+.16*sin(P.z*.1)+G.g*1.25+.32*(1.-dry));
return lerp(bark,bark*float3(.64,1.16,.36)+float3(.003,.006,.001),moss);
""",P=pos,G=colour,C=tint,D=detail)


def material(item, reuse=False):
    name = 'M_Alders_' + item['name']
    path = dst + '/' + name
    mat = (assets.load_asset(path) if assets.does_asset_exist(path)
           else tools.create_asset(name, dst, u.Material, u.MaterialFactoryNew()))
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    mat.set_editor_property('two_sided', item['name'] != 'Alder')
    if item['name']!='Alder':
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        mat.set_editor_property('max_world_position_offset_displacement',9.)
    lib.delete_all_material_expressions(mat)
    trunk = item['name']=='Alder'
    assert set(item['maps']) == {'Base', 'Normal', 'ORM'}
    for key, filename in item['maps'].items():
        tex = (assets.load_asset(dst + '/Textures/' + Path(filename).stem)
               if reuse else load(filename, dst + '/Textures'))
        assert tex, filename
        if key == 'Base':
            compression, sample = u.TextureCompressionSettings.TC_BC7, u.MaterialSamplerType.SAMPLERTYPE_COLOR
        elif key == 'Normal':
            compression, sample = u.TextureCompressionSettings.TC_NORMALMAP, u.MaterialSamplerType.SAMPLERTYPE_NORMAL
            if not reuse:
                tex.set_editor_property('flip_green_channel', True)
        else:
            compression, sample = u.TextureCompressionSettings.TC_MASKS, u.MaterialSamplerType.SAMPLERTYPE_MASKS
        if not reuse:
            tex.set_editor_property('compression_settings', compression)
            tex.set_editor_property('srgb', key == 'Base')
            save(tex)
        node = lib.create_material_expression(mat, u.MaterialExpressionTextureSample)
        node.set_editor_property('texture', tex)
        node.set_editor_property('sampler_type', sample)
        if key == 'Base':
            tint = lib.create_material_expression(mat, u.MaterialExpressionMultiply)
            tint.set_editor_property('const_b', ALBEDO[item['name']])
            assert lib.connect_material_expressions(node, 'RGB', tint, 'A')
            if not trunk:
                base = tint
                if item['name']=='Spray':
                    base = shader(mat,"""
float woody = smoothstep(0.,.03,C.r-C.g);
return lerp(C*float3(.73,.85,.82),float3(.021,.012,.005),woody);
""",C=tint)
                assert lib.connect_material_property(base, '', prop.MP_BASE_COLOR)
                assert lib.connect_material_property(shader(mat,'return C*.31;',C=base),'',prop.MP_SUBSURFACE_COLOR)
            continue
        if key == 'Normal':
            if trunk:
                normal = node
            else:
                assert lib.connect_material_property(node, 'RGB', prop.MP_NORMAL)
        elif key == 'ORM':
            surface = shader(mat,'return max(.65,D.g);',1,D=node)
            assert lib.connect_material_property(surface,'',prop.MP_ROUGHNESS)
    if trunk:
        assert lib.connect_material_property(bark(mat,tint,normal),'',prop.MP_BASE_COLOR)
    else:
        wind(mat)
    spec = lib.create_material_expression(mat,u.MaterialExpressionConstant)
    spec.set_editor_property('r',.095 if trunk else .21)
    assert lib.connect_material_property(spec,'',prop.MP_SPECULAR)
    lib.layout_material_expressions(mat)
    errors=lib.recompile_material(mat)
    assert not errors, errors
    save(mat)
    return mat


def import_mesh(item):
    name = 'SM_Alders_' + item['name']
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
    steps = [(1., 1.), (.52, .45), (.23, .19), (.09, .08)] if item['name']=='Alder' else [
        (1., 1.), (.53, .20), (.26, .081), (.14, .032)]
    lod.set_editor_property('reduction_settings', [
        u.StaticMeshReductionSettings(percent_triangles=fraction, screen_size=screen)
        for fraction, screen in steps])
    assert editor.set_lods(mesh, lod) == 4
    assert editor.get_num_uv_channels(mesh, 0) == 1
    verts = [mesh.get_num_vertices(i) for i in range(4)]
    assert all(a > b > 0 for a, b in zip(verts, verts[1:])), (name, verts)
    b = mesh.get_bounds()
    dims = [v * 2 for v in (b.box_extent.x, b.box_extent.y, b.box_extent.z)]
    u.log(f'ALDERS_IMPORT {name} size={dims} base={b.origin.z - b.box_extent.z} hulls={hulls} verts={verts}')
    assert max(abs(x - y) for x, y in zip(item['size'], dims)) < .15, (name, dims)
    assert abs(b.origin.z - b.box_extent.z) < .1
    save(mesh)


def main():
    assert editor, 'Run this in the full editor'
    items = json.loads((src / 'assets.json').read_text(encoding='utf-8'))
    if '-AldersMaterialsOnly' in u.SystemLibrary.get_command_line():
        for item in items:
            if item['name'] in ALBEDO:
                material(item, reuse=True)
                u.log('ALDERS_TONE ' + item['name'])
        return
    for item in items:
        import_mesh(item)
    u.log(f'ALDERS_IMPORT_READY {len(items)}')


try:
    main()
finally:
    u.SystemLibrary.quit_editor()
