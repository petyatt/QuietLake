"""Generate /Game/Bottom/M_LakeCaustics for the lake's directional sun.
Run UnrealEditor-Cmd with -run=pythonscript -AllowCommandletRendering -script=.../BedCaustics.py.
"""
from pathlib import Path
import runpy
import unreal

waves = runpy.run_path(str(Path(__file__).with_name('LakeWindPackets.py')))
lib = unreal.MaterialEditingLibrary

# Project along the mean refracted ray to the point where it entered the water.
# A light function attenuates direct sunlight only. White is the neutral value.
PROJECTION = """
float depth = Ray.w - P.z;
float3 ray = refract(Ray.xyz, float3(0,0,1), 1.0/1.333);
float2 pos = (float2)P.xy - ray.xy * (depth / max(.1, -ray.z));
float pixel = max(length(ddx(pos)), length(ddy(pos)));
float strength = saturate(Sun) * smoothstep(.025,.32,-Ray.z)
               * smoothstep(3,24,depth) * (1-smoothstep(76,200,depth))
               * smoothstep(.005,.11,Amount) * (1-smoothstep(1.3,5.5,pixel));
[branch] if (strength <= .001 || ShoreUV.z <= 0) return 1;
float2 waterUV = (pos - ShoreUV.xy) * ShoreUV.zw;
float water = Texture2DSampleLevel(Shore, ShoreSampler, waterUV, 0).r;
[branch] if (water <= .02) return 1;
""" + waves["SHELTER"] + waves["GUST"] + """
// A crest of the surface slope field concentrates light a quarter period
// past a slope maximum. Sum the two quadratures before sharpening the crest:
// at crossings the bright lines bend, briefly split, then lose coherence.
float2 wave = 0;
float energy = 0;
float2 crossRipple = 0;
float spread = 0;
""" + waves["PACKET"] + """
            [branch] if (envelope <= .0001) continue;
            float s, c;
            sincos(phase,s,c);
            wave += envelope * float2(s,c);
            // Short transverse ripples ride the front, with a different phase
            // for every packet. Reuse the packet lifetime so births never pop.
            float2 chop = sin(float2(.54*v + t*5.7 + rnd.z*11 + phase*.33,
                                     .215*v - t*4.2 + phase*.65));
            crossRipple += envelope * chop;
            spread += envelope * sin(.074*v + .93*phase + 2.6*chop.x + 8*rnd.w);
            energy += envelope;
        }
float coherence = length(wave);
float twist = dot(crossRipple,float2(.18,.48)) / max(.55,energy);
float ridge = saturate(dot(wave,float2(cos(twist),sin(twist))) / max(.001,coherence));
float focus = saturate(.5 + .5*spread / max(.1,energy));
float width = lerp(.00085,.0055,focus*focus) + .0015*fresh;
float filtered = width + .002*pixel*pixel;
float crest = exp2((ridge-1) / filtered) * sqrt(width / filtered);
float contrast = smoothstep(.015,.37,energy) * smoothstep(.025,.25,coherence);
float weight = strength * smoothstep(.02,.57,water) * lerp(.64,1,shelter) * lerp(.82,1,patch);
// Keep the average stable as crests disperse. The lit fraction peaks
// at the wave front and gently decays on either side.
float band = saturate((.66+.52*focus)*crest + .18*ridge*ridge*ridge*ridge);
return 1 - weight * (.71 - .71*contrast*band);
"""


def build():
    name, folder = 'M_LakeCaustics', '/Game/Bottom'
    path = folder + '/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mat = unreal.load_asset(path)
        lib.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_LIGHT_FUNCTION)

    def node(cls, **props):
        expr = lib.create_material_expression(mat, cls)
        for key, value in props.items():
            expr.set_editor_property(key, value)
        return expr

    inputs = {
        'P': node(unreal.MaterialExpressionWorldPosition),
        'Seconds': node(unreal.MaterialExpressionTime),
        'Sun': node(unreal.MaterialExpressionCollectionParameter,
                    collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Sunshine'),
        'Ray': node(unreal.MaterialExpressionVectorParameter, parameter_name='SunRay'),
        'Flow': node(unreal.MaterialExpressionVectorParameter, parameter_name='GustFlow'),
        'Amount': node(unreal.MaterialExpressionScalarParameter, parameter_name='WindRipple'),
        'ShoreUV': node(unreal.MaterialExpressionVectorParameter, parameter_name='WindShoreUV'),
        'Shore': node(unreal.MaterialExpressionTextureObjectParameter, parameter_name='WindShoreMask',
                      texture=unreal.load_asset('/Engine/EngineResources/Black')),
    }
    focus = node(unreal.MaterialExpressionCustom, description='Lake sunlight through wind ripples',
                 code=PROJECTION, output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for key in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', key)
        pins.append(pin)
    focus.set_editor_property('inputs', pins)
    for key, expr in inputs.items():
        output = 'RGBA' if isinstance(expr, unreal.MaterialExpressionVectorParameter) else ''
        if not lib.connect_material_expressions(expr, output, focus, key):
            raise RuntimeError('Cannot connect ' + key)
    if not lib.connect_material_property(focus, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Cannot connect sunlight')
    lib.layout_material_expressions(mat)
    errors = lib.recompile_material(mat)
    if errors:
        raise RuntimeError(str(errors))
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
        raise RuntimeError('Cannot save ' + path)
    unreal.log('CAUSTIC_READY ' + path)


build()
