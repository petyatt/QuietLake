"""The engine Water surface with the game's live ripples: /Game/Water/M_VillageWater.

A copy of /Water/Materials/WaterSurface/Water_Material (engine assets stay read only) with one
addition at the very end of its attribute chain, where these slopes are added to the Water normal:
- the slope of the ALakeRipples height field (circles from the float and fish); Ripples /
  RippleWindow are set at run time by ALakeRipples;
- the wind's fine ripple: continuous, footprint-filtered slopes in world space. The lake's
  instance turns off the stock panning normals (TuneVillageWater.py). ULakeWaves drives WindRipple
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
float2 dx = ddx(P.xy), dy = ddy(P.xy);
// Read progressively farther upwind. Once a bank blocks the wind, open water beyond
// it contributes little. The shore mask is fixed in world space, including in coves.
if (Amount > 0.001)
{
    float2 pos = (float2)P.xy;
    float2 dir = Flow.xy;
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
    float gust = lerp(.46,1.18,patch) * lerp(.14,1.0,exposure);
    // Local shelter affects reflections. Keep Water's physical height and all
    // near-field disturbances (added below) on the same surface as the float.
    slope *= lerp(.62,1.0,exposure) * lerp(.91,1.04,patch);
    // At water level even individual compressed normal-map blocks were visible.
    // Short crests have no UV grid. Fixed bearings keep the phases continuous
    // when the wind turns, and the longer ripples bend the smaller ones.
    float2 swell = pos - Drift.zw;
    float2 bend = float2(sin(dot(swell,float2(.037,.021)) + .8*b),
                         sin(dot(swell,float2(-.018,.049)) + .9*a));
    float2 chop = 0, fine = 0;
    [unroll] for (int j=0; j<12; ++j)
    {
        // Interleave wavelengths across a half-circle of fixed bearings.
        float theta = j * (3.14159265/12) + .073;
        float2 axis = float2(cos(theta), sin(theta));
        float footprint = max(abs(dot(axis,dx)),abs(dot(axis,dy)));
        float along = dot(axis,dir);
        float w4 = along*along*along*along;
        float band = frac(.618034*j + .13);
        float k = 6.2831853 / (21 + 51*band);
        float phase = dot(pos - Drift.zw*(.76+.48*band) + 7*bend, axis)*k + j*2.17;
        float spread = lerp(w4,along*along,.45);
        chop += axis * (cos(phase) * spread * (1 - smoothstep(.65,2.6,footprint*k)));

        // Narrow, nearly parallel trains of 7–16 cm ripples. Suppress each
        // train as soon as its projected spacing gets too small to resolve.
        float shortBand = frac(.414214*j + .32);
        float shortK = 6.2831853 / (7 + 9*shortBand);
        float shortPhase = dot(pos - Drift.xy*(.86+.33*shortBand) + 2.2*bend, axis)*shortK + j*4.78;
        float w8 = w4*w4;
        fine += axis * (cos(shortPhase) * w8*w8*w8 * (1 - smoothstep(.57,2.35,footprint*shortK)));
    }
    // Fine ripples show first in a light breeze and collect on windward slopes.
    float face = smoothstep(-.055,.065,dot(slope,dir));
    float fineStrength = .027 * smoothstep(.015,.29,Amount) + .003 * Amount;
    slope += gust * (.054*Amount*chop + fineStrength*lerp(.40,1.20,face)*fine);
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
float footprint = max(length(dx), length(dy));
float visible = (1 - smoothstep(0.8, 3.5, footprint)) * (1 - smoothstep(1600, 3000, distance(C, P)));
if (Rain > 0.003 && visible > 0)
{
    // Larger drops leave an expanding wave train. Small, quicker impacts
    // break up their reflections, especially when a shower turns to rain.
    [unroll] for (int layer = 0; layer < 2; ++layer)
    {
        bool small = layer == 1;
        float spacing = small ? 10.5 : 28.0;
        float strength = small ? 1 - smoothstep(.35,1.45,footprint) : 1;
        float density = small ? Rain*(.43+.57*Rain) : smoothstep(.01,.89,Rain);
        float2 grid = P.xy / spacing;
        // Keep the whole wake inside half a cell so four neighbours suffice.
        float2 base = floor(grid - 0.5);
        [unroll] for (int y = 0; y < 2; ++y)
        [unroll] for (int x = 0; x < 2; ++x)
        {
            float2 cell = base + float2(x,y);
            uint key = asuint(int(cell.x)) * 1597334677u ^ asuint(int(cell.y)) * 3812015801u;
            key ^= small ? 0xabc98389u : 0x27d4eb2fu;
            key ^= key >> 16; key *= 2246822519u; key ^= key >> 13;
            float rate = (small ? 2.65 : 1.28) * (.86+.28*((key & 255u)/255.0));
            float cycle = Seconds*rate + ((key >> 8) & 65535u) / 65536.0;
            uint event = key + uint(floor(cycle)) * 747796405u;
            event ^= event >> 16; event *= 2246822519u; event ^= event >> 13;
            float gate = (event & 255u) / 256.0;
            float size = ((event >> 8) & 255u) / 255.0;
            float age = frac(cycle);
            float envelope = saturate((density-gate)*32) * smoothstep(0,.04,age) * (1-smoothstep(.20,.94,age));
            float2 centre = (float2((event >> 16) & 255u, event >> 24) + 0.5) / 256.0;
            float2 delta = (grid - cell - centre) * spacing;
            float dist = length(delta);
            float scale = spacing / 30.0;
            float radius = scale * lerp(12.8,17.5,size) * age;
            float width = scale*(.53+.48*age) + footprint*.42;
            float crest = (dist - radius) / width;
            // Brief central rebound, followed by increasingly separated crests.
            float rebound = exp2(-dist*dist/(scale*scale*1.4)) * (1-smoothstep(.04,.21,age));
            float wake = crest + 3.75;
            float wave = crest*exp2(-crest*crest) + smoothstep(.14,.38,age)*.54*wake*exp2(-wake*wake);
            wave += rebound * (.84 - 1.85*smoothstep(.04,.12,age));
            float amplitude = lerp(.16,.41,size) * (small ? .74 : 1) * lerp(.62,1,Rain);
            float fade = visible * strength * (1-smoothstep(.41,.5,dist/spacing));
            slope += (delta/max(.24,dist)) * wave * envelope * amplitude * fade;
        }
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
    drift = node(mat, unreal.MaterialExpressionVectorParameter, parameter_name='RippleDrift',
                 default_value=unreal.LinearColor(0, 0, 0, 0))
    amount = node(mat, unreal.MaterialExpressionScalarParameter, parameter_name='WindRipple', default_value=0.0)
    custom = node(mat, unreal.MaterialExpressionCustom, code=RIPPLES, description='LakeRipples',
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = [('N', normal, normal_out), ('P', position, ''), ('Rip', ripple, ''), ('RW', window, 'RGBA'), ('Strength', strength, ''),
              ('C', camera, ''), ('Drift', drift, 'RGBA'), ('Amount', amount, '')]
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
pins = list(rings.get_editor_property('inputs'))
if any(str(pin.get_editor_property('input_name')) == 'Wind' for pin in pins):
    # Upgrade just the custom ripple node. Preserve the stock river graph.
    rings.set_editor_property('inputs', [pin for pin in pins if str(pin.get_editor_property('input_name')) != 'Wind'])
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
