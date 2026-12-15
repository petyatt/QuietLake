"""The engine Water surface with the game's live ripples: /Game/Water/M_VillageWater.

A copy of /Water/Materials/WaterSurface/Water_Material (engine assets stay read only) with one
addition at the very end of its attribute chain, where these slopes are added to the Water normal:
- the slope of the ALakeRipples height field (circles from the float and fish); Ripples /
  RippleWindow are set at run time by ALakeRipples;
- the wind's fine ripple: the engine's tiling water normal map in three sizes, all drifting
  downwind. The engine's own fine ripple pans that map four ways at once and knows no wind, so the
  lake's instance turns it off (TuneVillageWater.py) and ULakeWaves drives this one: WindRipple
  (0 a mirror .. 1 a fresh wind) and RippleDrift (how far the two fine layers have drifted, cm;
  summed on the CPU so that a change of wind never makes the pattern jump). GustFlow carries
  the wind direction and gust travel. WindShoreMask and WindShoreUV locate upwind banks.
- raindrop impacts in world space, including water outside the interactive height field.
With the defaults (black texture, zero window, no wind ripple) the water is the engine's. Then
TuneVillageWater.py parents the MI_Village* instances to it.

Run with UnrealEditor-Cmd -run=pythonscript -script=C:/Fish/Tools/CreateVillageWater.py
"""
import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
SOURCE = '/Water/Materials/WaterSurface/Water_Material'
FOLDER, NAME = '/Game/Water', 'M_VillageWater'

# N: the Water normal in world space; RW = (origin x, origin y, size, one texel in UV) of the
# ripple window in cm; the height field fades out towards the window edge.
RIPPLES = """
float2 slope = -N.xy / max(N.z, 0.05);
// Read progressively farther upwind. Once a bank blocks the wind, open water beyond
// it contributes little. The shore mask is fixed in world space, including in coves.
if (Amount > 0.001)
{
    float2 pos = (float2)P.xy;
    float2 dir = Flow.xy;
    float2 side = float2(-dir.y, dir.x);
    float exposure = 1;
    if (ShoreUV.z > 0)
    {
        float2 uv = (pos - ShoreUV.xy) * ShoreUV.zw;
        float2 stepUV = dir * ShoreUV.zw;
        float open = 1;
        exposure = 0;
        const float reach[7] = {180, 430, 850, 1550, 2700, 4600, 7900};
        [unroll] for (int i=0; i<7; ++i)
        {
            open *= Texture2DSampleLevel(Shore, ShoreSampler, uv-stepUV*reach[i], 0).r;
            exposure += open / 7.0;
        }
    }
    // Two scales of travelling wind patches. Integrating travel rather than multiplying
    // time by the instantaneous wind keeps the patches continuous through a turn.
    float2 p = (pos - Flow.zw) * .001;
    float a = sin(dot(p,float2(1.9,.81)) + 1.3*sin(dot(p,float2(-.62,1.23))));
    float b = sin(dot(p,float2(-1.22,2.8)) + .9*sin(dot(p,float2(2.4,1.62))));
    float patch = smoothstep(-.74,.81, .60*a + .40*b + .23*Amount);
    float gust = lerp(.32,1.18,patch) * lerp(.14,1.0,exposure);
    // Local shelter affects reflections. Keep Water's physical height and all
    // near-field disturbances (added below) on the same surface as the float.
    slope *= lerp(.62,1.0,exposure) * lerp(.91,1.04,patch);
    float d = distance(P,C);
    float nearFade = 1 - smoothstep(950, 3600, d);
    float midFade = 1 - smoothstep(3100, 9600, d);
    float2 fineUV = (pos - Drift.xy) / 128.0;
    float2 midUV = (pos - Drift.zw) / 390.0;
    float2 fine = Texture2DSample(Wind, WindSampler, fineUV).rg * 2 - 1;
    // Rotate both sample coordinates and slopes to break up the shared texture.
    float2 mid = Texture2DSample(Wind, WindSampler, float2(-midUV.y,midUV.x)+.37).rg * 2 - 1;
    mid = float2(mid.y,-mid.x);
    float2 broad = Texture2DSample(Wind, WindSampler, (pos-Drift.zw*1.47)/1130.0+.71).rg * 2 - 1;
    float2 chop = fine * (.115*nearFade) + mid * (.10*midFade) + broad * .043;
    slope += (dir*dot(chop,dir) + side*dot(chop,side)*.68) * gust * Amount;
}
if (RW.z > 0 && RW.w > 0)
{
    float2 uv = (P.xy - RW.xy) / RW.z;
    float edge = saturate(min(min(uv.x, uv.y), min(1 - uv.x, 1 - uv.y)) * 14);
    if (edge > 0)
    {
        float e = RW.w;
        float l = Texture2DSampleLevel(Rip, RipSampler, uv - float2(e, 0), 0).r;
        float r = Texture2DSampleLevel(Rip, RipSampler, uv + float2(e, 0), 0).r;
        float b = Texture2DSampleLevel(Rip, RipSampler, uv - float2(0, e), 0).r;
        float t = Texture2DSampleLevel(Rip, RipSampler, uv + float2(0, e), 0).r;
        slope += float2(r - l, t - b) / (2 * e * RW.z) * edge * Strength;
    }
}
// Each patch of water has its own impact times. A camera turn only changes which
// patches are visible. Reject subpixel rings before their normals start to shimmer.
float footprint = max(length(ddx(P.xy)), length(ddy(P.xy)));
float visible = (1 - smoothstep(0.8, 3.5, footprint)) * (1 - smoothstep(1600, 3000, distance(C, P)));
if (Rain > 0.003 && visible > 0)
{
    float2 grid = P.xy / 32.0;
    // Radius is at most half a cell, so these four cells contain every contributing centre.
    float2 base = floor(grid - 0.5);
    [unroll] for (int y = 0; y < 2; ++y)
    [unroll] for (int x = 0; x < 2; ++x)
    {
        float2 cell = base + float2(x,y);
        uint key = asuint(int(cell.x)) * 1597334677u ^ asuint(int(cell.y)) * 3812015801u;
        key ^= key >> 16; key *= 2246822519u; key ^= key >> 13;
        float cycle = Seconds * (0.80 + 0.50 * ((key & 255u) / 255.0)) + ((key >> 8) & 65535u) / 65536.0;
        uint event = key + uint(floor(cycle)) * 747796405u;
        event ^= event >> 16; event *= 2246822519u; event ^= event >> 13;
        float gate = (event & 255u) / 256.0;
        float size = ((event >> 8) & 255u) / 255.0;
        float age = frac(cycle);
        float envelope = saturate((Rain - gate) * 16) * smoothstep(0, 0.035, age) * (1 - smoothstep(0.14, 0.72, age));
        float2 centre = (float2((event >> 16) & 255u, event >> 24) + 0.5) / 256.0;
        float2 delta = (grid - cell - centre) * 32.0;
        float dist = length(delta);
        float radius = lerp(11.0, 19.0, size) * lerp(0.75, 1.0, Rain) * age;
        float width = 0.68 + age * 0.75 + footprint * 0.42;
        float crest = (dist - radius) / width;
        float wake = crest + 3.4;
        float wave = crest * exp2(-crest * crest) + smoothstep(3, 7, radius) * 0.5 * wake * exp2(-wake * wake);
        slope += (delta / max(0.25, dist)) * wave * envelope * lerp(0.21, 0.46, size) * lerp(0.56, 1, Rain) * visible;
    }
}
return normalize(float3(-slope, 1));
"""


def node(mat, cls, **props):
    result = lib.create_material_expression(mat, cls)
    for key, value in props.items():
        result.set_editor_property(key, value)
    return result


def link(src, output, dst, input_name):
    if not lib.connect_material_expressions(src, output, dst, input_name):
        raise RuntimeError('Cannot connect %s.%s -> %s.%s' % (src.get_name(), output, dst.get_name(), input_name))


path = FOLDER + '/' + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    mat = unreal.load_asset(path)
else:
    mat = assets.duplicate_asset(NAME, FOLDER, unreal.load_asset(SOURCE))
assert isinstance(mat, unreal.Material), 'Cannot create ' + path

if 'WindRipple' in [str(n) for n in lib.get_scalar_parameter_names(mat)]:
    unreal.log('QUIET_LAKE_WATER_RIPPLES %s already has the ripple inputs' % path)
else:
    assert mat.get_editor_property('use_material_attributes'), 'Water must use material attributes'
    prop = unreal.MaterialProperty.MP_MATERIAL_ATTRIBUTES
    root = lib.get_material_property_input_node(mat, prop)
    root_output = lib.get_material_property_input_node_output_name(mat, prop)
    assert root, 'Water material has nothing in its attributes'

    split = node(mat, unreal.MaterialExpressionBreakMaterialAttributes)
    link(root, root_output, split, str(lib.get_material_expression_input_names(split)[0]))
    normal_output = next(str(n) for n in lib.get_material_expression_output_names(split) if str(n).lower() == 'normal')
    normal, normal_out = split, normal_output
    tangent = mat.get_editor_property('tangent_space_normal')
    if tangent:
        normal = node(mat, unreal.MaterialExpressionTransform)  # tangent -> world
        link(split, normal_output, normal, '')
        normal_out = ''

    ripple = node(mat, unreal.MaterialExpressionTextureObjectParameter, parameter_name='Ripples',
                  texture=unreal.load_asset('/Engine/EngineResources/Black'))
    window = node(mat, unreal.MaterialExpressionVectorParameter, parameter_name='RippleWindow',
                  default_value=unreal.LinearColor(0, 0, 0, 0))
    strength = node(mat, unreal.MaterialExpressionScalarParameter, parameter_name='LakeRippleStrength', default_value=1.0)
    position = node(mat, unreal.MaterialExpressionWorldPosition)
    camera = node(mat, unreal.MaterialExpressionCameraPositionWS)
    wind = node(mat, unreal.MaterialExpressionTextureObject,
                texture=unreal.load_asset('/Water/Textures/Normals/T_Water_TilingNormal_With_Height_02_Softened'))
    drift = node(mat, unreal.MaterialExpressionVectorParameter, parameter_name='RippleDrift',
                 default_value=unreal.LinearColor(0, 0, 0, 0))
    amount = node(mat, unreal.MaterialExpressionScalarParameter, parameter_name='WindRipple', default_value=0.0)
    custom = node(mat, unreal.MaterialExpressionCustom, code=RIPPLES, description='LakeRipples',
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = [('N', normal, normal_out), ('P', position, ''), ('Rip', ripple, ''), ('RW', window, 'RGBA'), ('Strength', strength, ''),
              ('C', camera, ''), ('Wind', wind, ''), ('Drift', drift, 'RGBA'), ('Amount', amount, '')]
    pins = []
    for n, _, _ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', n)
        pins.append(pin)
    custom.set_editor_property('inputs', pins)
    for n, src, out in inputs:
        link(src, out, custom, n)
    result = custom
    if tangent:
        result = node(mat, unreal.MaterialExpressionTransform,
                      transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                      transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
        link(custom, '', result, '')

    joined = node(mat, unreal.MaterialExpressionSetMaterialAttributes)
    assert unreal.LakeLevelLibrary.add_set_attribute_inputs(joined, [unreal.MaterialProperty.MP_NORMAL.value])
    names = [str(n) for n in lib.get_material_expression_input_names(joined)]
    assert len(names) == 2, names
    link(root, root_output, joined, names[0])
    link(result, '', joined, names[1])
    assert lib.connect_material_property(joined, '', prop), 'Cannot connect the attributes output'
    unreal.log('QUIET_LAKE_WATER_RIPPLES %s: live rings and wind ripple added to the Water normal (tangent space %s)' % (path, tangent))

rings = next(e for e in lib.get_material_expressions(mat) if isinstance(e, unreal.MaterialExpressionCustom)
             and e.get_editor_property('description') == 'LakeRipples')
for name in ('Rain', 'Seconds', 'Flow', 'ShoreUV', 'Shore'):
    pins = list(rings.get_editor_property('inputs'))
    names = [str(pin.get_editor_property('input_name')) for pin in pins]
    if name in names:
        continue
    pin = unreal.CustomInput()
    pin.set_editor_property('input_name', name)
    pins.append(pin)
    rings.set_editor_property('inputs', pins)
    output = ''
    if name == 'Seconds':
        source = node(mat, unreal.MaterialExpressionTime)
    elif name == 'Rain':
        source = node(mat, unreal.MaterialExpressionCollectionParameter,
                      collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Rain')
    elif name == 'Shore':
        source = node(mat, unreal.MaterialExpressionTextureObjectParameter, parameter_name='WindShoreMask',
                      texture=unreal.load_asset('/Engine/EngineResources/Black'))
    else:
        source = node(mat, unreal.MaterialExpressionVectorParameter,
                      parameter_name='GustFlow' if name == 'Flow' else 'WindShoreUV',
                      default_value=unreal.LinearColor(1 if name == 'Flow' else 0, 0, 0, 0))
        output = 'RGBA'
    link(source, output, rings, name)
rings.set_editor_property('code', RIPPLES)
errors = lib.recompile_material(mat)
assert not errors, errors
assert unreal.EditorAssetLibrary.save_loaded_asset(mat), 'Cannot save ' + path
unreal.log('QUIET_LAKE_WIND_SURFACE_READY')
