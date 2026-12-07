"""Build the animated flame and embers used by the campfire at the lake."""
import unreal

folder = '/Game/Campfire'
name = 'M_CampfireFlame'
path = f'{folder}/{name}'
editing = unreal.MaterialEditingLibrary
if unreal.EditorAssetLibrary.does_asset_exist(path):
    material = unreal.load_asset(path)
    editing.delete_all_material_expressions(material)
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
material.set_editor_property('two_sided', True)


def node(expression, **properties):
    result = editing.create_material_expression(material, expression)
    for prop, value in properties.items():
        result.set_editor_property(prop, value)
    return result


flame = node(unreal.MaterialExpressionCustom, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT4, code=r'''
float x = UV.x * 2 - 1;
float y = 1 - UV.y;
float body = 0;
float heat = 0;
[unroll] for (int i = 0; i < 4; ++i)
{
    float phase = i * 1.71;
    float top = 0.44 + 0.15 * sin(T * 8.3 + phase) + 0.12 * sin(T * 13.7 + phase * 2.1);
    float height = saturate(y / top);
    float centre = (i - 1.5) * 0.23 * (1 - 0.55 * height);
    centre += height * (0.19 * sin(T * 6.0 - y * 15 + phase) + 0.075 * sin(T * 13.0 - y * 25 + phase));
    float width = lerp(0.33, 0.035, pow(height, 0.75));
    float shape = 1 - smoothstep(0.18, 1.0, abs(x - centre) / width);
    shape *= smoothstep(0.04, 0.12, y) * (1 - smoothstep(0.55, 1.0, y / top));
    body = 1 - (1 - body) * (1 - shape);
    heat += shape * (1 - height) * (0.58 + 0.42 * sin(T * 12.5 + y * 17 + phase));
}

// Embers cool as they spiral away from the flame.
float sparks = 0;
[unroll] for (int j = 0; j < 11; ++j)
{
    float life = frac(T * (0.65 + j * 0.021) + j * 0.37);
    float2 position = float2(0.35 * sin(j * 5.19) + life * 0.20 * sin(T * 2 + j),
                            0.22 + life * (0.52 + 0.13 * sin(j * 3.87)));
    float2 offset = (float2(x, y) - position) * float2(1.0, 2.5);
    float radius = 0.014 * (1 - 0.55 * life);
    sparks = max(sparks, (1 - smoothstep(radius * 0.32, radius, length(offset))) *
                         smoothstep(0, 0.08, life) * (1 - smoothstep(0.38, 1, life)));
}

float3 colour = lerp(float3(1.45, 0.21, 0.015), float3(5.5, 2.1, 0.46), saturate(heat));
colour = lerp(colour, float3(6.0, 2.1, 0.37), sparks);
return float4(colour, max(body * 0.84, sparks));
''')

connections = [
    ('UV', node(unreal.MaterialExpressionTextureCoordinate)),
    ('T', node(unreal.MaterialExpressionTime)),
]
pins = []
for name, _ in connections:
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    pins.append(pin)
flame.set_editor_property('inputs', pins)
for name, source in connections:
    if not editing.connect_material_expressions(source, '', flame, name):
        raise RuntimeError(f'Cannot connect {name} to flame')

rgb = node(unreal.MaterialExpressionComponentMask, r=True, g=True, b=True, a=False)
alpha = node(unreal.MaterialExpressionComponentMask, r=False, g=False, b=False, a=True)
for mask, prop in [(rgb, unreal.MaterialProperty.MP_EMISSIVE_COLOR), (alpha, unreal.MaterialProperty.MP_OPACITY)]:
    if not editing.connect_material_expressions(flame, '', mask, '') or not editing.connect_material_property(mask, '', prop):
        raise RuntimeError(f'Cannot link campfire material output {prop}')
editing.recompile_material(material)
if not unreal.EditorAssetLibrary.save_loaded_asset(material):
    raise RuntimeError('Cannot save campfire material')
unreal.log('QUIET_LAKE_CAMPFIRE_MATERIAL_READY')
