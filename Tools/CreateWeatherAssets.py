"""Weather assets (run as a UE Python commandlet, before CreateWorldAssets.py, CreateTerrainMaterial.py
and ImportPlants.py, which read MPC_Weather).

MPC_Weather - parameters the game sets every frame (ALakeWeather): Rain 0..1, Wind 0..1, WindDirX/Y
              (unit vector the wind blows towards), Wetness 0..1 (ground and wood after rain),
              Daylight 0..1 (for unlit effects such as rain at night), Sunshine 0..1 (direct sun: day, no
              cloud, fog or rain; the caustics on the lake bed).
M_Rain      - translucent streaks; falls, slants with the wind and thins out with the rain intensity.
SM_RainTile - the 12 m rain tile from GenerateWeatherModels.py.
"""
import os
import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FOLDER = '/Game/Weather'
PARAMS = [('Rain', 0.0), ('Wind', 0.2), ('WindDirX', 1.0), ('WindDirY', 0.0), ('Wetness', 0.0), ('Daylight', 1.0), ('Sunshine', 1.0)]

path = FOLDER + '/MPC_Weather'
mpc = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if not mpc:
    mpc = assets.create_asset('MPC_Weather', FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
existing = [str(p.get_editor_property('parameter_name')) for p in mpc.get_editor_property('scalar_parameters')]
if existing != [n for n, _ in PARAMS]:
    params = []
    for name, default in PARAMS:
        p = unreal.CollectionScalarParameter()
        p.set_editor_property('parameter_name', name)
        p.set_editor_property('default_value', default)
        params.append(p)
    mpc.set_editor_property('scalar_parameters', params)
if os.environ.get('QUIET_LAKE_RAIN_MATERIAL_ONLY') != '1':
    unreal.EditorAssetLibrary.save_asset(path)


def node(mat, cls, **props):
    n = lib.create_material_expression(mat, cls)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def custom(mat, code, inputs, output):
    n = node(mat, unreal.MaterialExpressionCustom, code=code, output_type=output)
    items = []
    for name, _, _ in inputs:
        it = unreal.CustomInput()
        it.set_editor_property('input_name', name)
        items.append(it)
    n.set_editor_property('inputs', items)
    for name, src, pin in inputs:
        if not lib.connect_material_expressions(src, pin, n, name):
            raise RuntimeError('link failed ' + name)
    return n


def prop(src, p):
    if not lib.connect_material_property(src, '', p):
        raise RuntimeError('Cannot connect %s' % p)


def weather(mat, name):
    return node(mat, unreal.MaterialExpressionCollectionParameter, collection=mpc, parameter_name=name)


path = FOLDER + '/M_Rain'
if unreal.EditorAssetLibrary.does_asset_exist(path):
    mat = unreal.load_asset(path)
    lib.delete_all_material_expressions(mat)
else:
    mat = assets.create_asset('M_Rain', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('used_with_instanced_static_meshes', True)
# The falling quads are subpixel and move too quickly for a long temporal history.
# Keep depth tests and the contact fade; After Motion Blur would disable depth tests.
mat.set_editor_property('enable_responsive_aa', True)
vc = node(mat, unreal.MaterialExpressionVertexColor)
tm = node(mat, unreal.MaterialExpressionTime)
wp = node(mat, unreal.MaterialExpressionWorldPosition)
cam = node(mat, unreal.MaterialExpressionCameraPositionWS)
uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
rain, wind, wx, wy, day = (weather(mat, n) for n in ('Rain', 'Wind', 'WindDirX', 'WindDirY', 'Daylight'))
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3
wpo = custom(mat, """
// Recover the same top-centre for all four vertices of the source quad (cm).
float side = 2.0 * UV.x - 1.0;
float3 anchor = P + float3(-0.4 * side, 0, 20.0 * A);
float2 tile = floor(anchor.xy / 1200.0 + 0.5);
float seed = frac(dot(tile, float2(0.381966, 0.61871)) + C.r);
float speed = lerp(425.0, 870.0, C.r);
float phase = frac(C.b + seed - T * speed / 1400.0);
float2 windRun = float2(X,Y) * W * 520.0;
float3 centre = anchor + float3((0.5 - phase) * windRun, (phase - C.b) * 1400.0);
float3 flight = normalize(float3(windRun / 1400.0, -1.0));
float3 eye = Cam - centre;
float3 right = cross(flight, eye);
right *= rsqrt(max(dot(right,right), 0.0001));
float width = max(lerp(0.10, 0.24, C.r), length(eye) * 0.00057);
float trail = lerp(3.0, 15.0, C.r * C.r) * lerp(0.65, 1.0, R);
return centre - P + right * (side * width) + flight * ((A - 0.5) * trail);
""", [('C', vc, ''), ('A', vc, 'A'), ('UV', uv, ''), ('P', wp, ''), ('Cam', cam, ''), ('T', tm, ''),
      ('X', wx, ''), ('Y', wy, ''), ('W', wind, ''), ('R', rain, '')], F3)
prop(wpo, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
opacity = custom(mat, """
float d = distance(P, Cam);
float fade = smoothstep(30, 95, d) * (1 - smoothstep(850, 1550, d));
// Keep the drizzle gate unchanged; use more of the existing drop pool in a downpour.
float density = saturate(R + 0.28 * smoothstep(0.35, 0.82, R));
float coverage = saturate((density - C.g) * 25) * saturate(0.34 / max(0.13, d * 0.00057));
float edge = saturate(1 - abs(2 * UV.x - 1));
float tail = smoothstep(0.0, 0.55, A) * (1 - smoothstep(0.78, 1.0, A));
return coverage * fade * edge * tail * lerp(0.32, 0.58, C.r) * smoothstep(-25, -21, P.z);
""", [('C', vc, ''), ('A', vc, 'A'), ('UV', uv, ''), ('R', rain, ''), ('P', wp, ''), ('Cam', cam, '')], F1)
contact = node(mat, unreal.MaterialExpressionDepthFade, fade_distance_default=12.0)
if not lib.connect_material_expressions(opacity, '', contact, str(lib.get_material_expression_input_names(contact)[0])):
    raise RuntimeError('Cannot connect rain contact fade')
prop(contact, unreal.MaterialProperty.MP_OPACITY)
colour = custom(mat, 'return float3(0.5, 0.53, 0.56) * (0.06 + 0.94 * D);', [('D', day, '')], F3)
prop(colour, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(path)

if os.environ.get('QUIET_LAKE_RAIN_MATERIAL_ONLY') == '1':
    unreal.log('QUIET_LAKE_RAIN_MATERIAL_READY')
else:
    # Normal world builds still import the original rain mesh.
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', os.path.join(ROOT, 'Tools', 'GeneratedWeather', 'SM_RainTile.fbx'))
    task.set_editor_property('destination_path', FOLDER)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    options = unreal.FbxImportUI()
    options.set_editor_property('import_mesh', True)
    options.set_editor_property('import_materials', False)
    options.set_editor_property('import_textures', False)
    options.set_editor_property('import_as_skeletal', False)
    sm = options.get_editor_property('static_mesh_import_data')
    sm.set_editor_property('combine_meshes', True)
    sm.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
    sm.set_editor_property('auto_generate_collision', False)
    task.set_editor_property('options', options)
    assets.import_asset_tasks([task])
    mesh = unreal.load_asset(FOLDER + '/SM_RainTile')
    if not mesh:
        raise RuntimeError('Rain tile import failed')
    mesh.set_material(0, mat)
    mesh.set_editor_property('positive_bounds_extension', unreal.Vector(270, 270, 25))
    mesh.set_editor_property('negative_bounds_extension', unreal.Vector(270, 270, 25))
    unreal.EditorAssetLibrary.save_asset(FOLDER + '/SM_RainTile')
    unreal.log('QUIET_LAKE_WEATHER_ASSETS_READY')
