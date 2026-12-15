"""Rebuild the pre-TSR lake reflection filter with the UE Python commandlet."""
import unreal

code = r"""
// Single Layer Water traces a mirror ray even on rough water. Filter the
// resulting subpixel foliage before temporal upsampling amplifies the noise.
if (Model.r != SHADINGMODELID_SINGLELAYERWATER || Strength <= 0)
    return Color.rgb;
float amount = Strength * smoothstep(260.0, 620.0, Depth.r);
if (amount <= 0) return Color.rgb;

// A compact, slightly horizontal kernel follows the reflection along the crests.
// Reject depth discontinuities at the float, reeds and shoreline.
float3 sum = Color.rgb * 4.0;
float total = 4.0;
[unroll] for (int y = -1; y <= 1; ++y)
{
    [unroll] for (int x = -2; x <= 2; ++x)
    {
        if (x == 0 && y == 0) continue;
        float2 offset = float2(x, y);
        float z = SceneTextureFetch(PPI_SceneDepth, offset).r;
        float weight = (x == 0 ? 2.0 : (abs(x) == 1 ? 1.5 : .6)) * (y == 0 ? 2.0 : 1.2);
        weight *= 1 - smoothstep(.015, .045, abs(z - Depth.r) / max(1.0, Depth.r));
        sum += SceneTextureFetch(PPI_PostProcessInput0, offset).rgb * weight;
        total += weight;
    }
}
return lerp(Color.rgb, sum / total, amount);
"""

lib = unreal.MaterialEditingLibrary
path = '/Game/Water/M_LakeReflectionFilter'
mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
if mat:
    lib.delete_all_material_expressions(mat)
else:
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_LakeReflectionFilter', '/Game/Water', unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_POST_PROCESS)
mat.set_editor_property('blendable_location', unreal.BlendableLocation.BL_SCENE_COLOR_BEFORE_DOF)

node = lib.create_material_expression(mat, unreal.MaterialExpressionCustom)
node.set_editor_property('code', code)
node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
sources = {}
for i, (name, texture) in enumerate([
        ('Color', 'PPI_POST_PROCESS_INPUT0'), ('Model', 'PPI_SHADING_MODEL_ID'), ('Depth', 'PPI_SCENE_DEPTH')]):
    tex = lib.create_material_expression(mat, unreal.MaterialExpressionSceneTexture, -500, i * 200)
    index = next(key for key in dir(unreal.SceneTextureId) if key.replace('_', '') == texture.replace('_', ''))
    tex.set_editor_property('scene_texture_id', getattr(unreal.SceneTextureId, index))
    sources[name] = tex
strength = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -500, 600)
strength.set_editor_property('parameter_name', 'Strength')
strength.set_editor_property('default_value', 0.0)
sources['Strength'] = strength
inputs = []
for name in sources:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    inputs.append(pin)
node.set_editor_property('inputs', inputs)
for name, source in sources.items():
    assert lib.connect_material_expressions(source, '', node, name), name
assert lib.connect_material_property(node, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
lib.recompile_material(mat)
assert unreal.EditorAssetLibrary.save_loaded_asset(mat, False)
unreal.log('LAKE_FILTER_READY')
