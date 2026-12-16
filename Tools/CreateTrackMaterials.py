"""Materials for the dirt roads and footpaths (run as a UE Python commandlet after CreateWeatherAssets.py).

The paths use strip UVs. Village streets carry signed lateral distance and half the wheel gauge in cm.
M_VillageRoadSample - east lane photoscans only. Rebuild with -RoadScanSample.
M_VillageRoad - variable camber and wheel tracks on village streets. Rebuild with -VillageRoadOnly.
M_Road - a forest dirt road: two muddy wheel ruts, a strip of grass between them, trodden earth at
         the sides, ragged grassy edges. Ruts darken and shine when wet (MPC_Weather.Wetness).
M_Path - a footpath: bare trodden earth fading into the grass at its ragged edges.
Textures: the Megascans surfaces already used by the terrain (forest floor, uncut grass).
"""
import os
import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
SURF = '/Game/Fab/Megascans/Surfaces/'
LAYERS = {
    'G': (SURF + 'Uncut_Grass_oilpt20/High/oilpt20_tier_1/Textures/', 'oilpt20', 220.0),
    'F': (SURF + 'Mossy_Forest_Floor_vfylbge/High/vfylbge_tier_1/Textures/', 'vfylbge', 160.0),
}
F1, F3 = unreal.CustomMaterialOutputType.CMOT_FLOAT1, unreal.CustomMaterialOutputType.CMOT_FLOAT3


def node(mat, cls, **props):
    n = lib.create_material_expression(mat, cls)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def connect(src, out, dst, inp):
    if not lib.connect_material_expressions(src, out, dst, inp):
        raise RuntimeError('Material link failed: %s.%s -> %s.%s' % (src.get_name(), out, dst.get_name(), inp))


def custom(mat, code, inputs, output=F3):
    n = node(mat, unreal.MaterialExpressionCustom, code=code, output_type=output)
    items = []
    for name, _ in inputs:
        it = unreal.CustomInput()
        it.set_editor_property('input_name', name)
        items.append(it)
    n.set_editor_property('inputs', items)
    for name, src in inputs:
        connect(src, '', n, name)
    return n


def sampler_for(tex):
    c = tex.get_editor_property('compression_settings')
    if c == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if c == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    if tex.get_editor_property('srgb'):
        return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    return unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR


def build(name, masks, ragged):
    """masks(U) code returns float3(mud, grass, earth); `ragged` is the width of the frayed edges (0..0.5)."""
    path = '/Game/Materials/' + name
    if unreal.EditorAssetLibrary.does_asset_exist(path) and not unreal.EditorAssetLibrary.delete_asset(path):
        raise RuntimeError('Cannot delete ' + path)
    mat = assets.create_asset(name, '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    wp = node(mat, unreal.MaterialExpressionWorldPosition)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    wet = node(mat, unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Wetness')
    s = {}
    for key, (folder, tex_id, tile) in LAYERS.items():
        coords = custom(mat, 'return P.xy / %.1f;' % tile, [('P', wp)], unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        for suffix in ('B', 'N', 'ORM'):
            tex = unreal.load_asset('%sT_%s_4K_%s' % (folder, tex_id, suffix))
            if not tex:
                raise RuntimeError('Missing texture %s %s' % (tex_id, suffix))
            t = node(mat, unreal.MaterialExpressionTextureSample, texture=tex, sampler_type=sampler_for(tex))
            connect(coords, '', t, 'UVs')
            s[key + suffix] = t
    weights = custom(mat, masks, [('UV', uv), ('P', wp)])
    colour = custom(mat, """
float3 mud = F * float3(0.55, 0.45, 0.36) * lerp(1.0, 0.55, Wt);
float3 earth = F * float3(0.85, 0.75, 0.62);
float3 c = mud * W.x + G * W.y + earth * W.z;
return c / max(0.001, W.x + W.y + W.z);""", [('W', weights), ('F', s['FB']), ('G', s['GB']), ('Wt', wet)])
    normal = custom(mat, 'float3 n = FN * (W.x * 0.5 + W.z) + GN * W.y; n = n / max(0.001, W.x * 0.5 + W.y + W.z); n.xy *= lerp(1.0, 0.4, W.x); return normalize(n);',
                    [('W', weights), ('FN', s['FN']), ('GN', s['GN'])])
    rough = custom(mat, 'float r = (FR.g * (W.x + W.z) + GR.g * W.y) / max(0.001, W.x + W.y + W.z); return lerp(max(0.88, r), 0.72, saturate(Wt * W.x));',
                   [('W', weights), ('FR', s['FORM']), ('GR', s['GORM']), ('Wt', wet)], F1)
    # Frayed edges: smooth noise makes the edge wander, and a per-pixel dither that temporal
    # anti-aliasing resolves turns the masked edge into a soft blend with the grass.
    opacity = custom(mat, """
float2 q = P.xy / 35.0; float2 c = floor(q); float2 f = frac(q); f = f * f * (3 - 2 * f);
float a = frac(sin(dot(c, float2(12.9898, 78.233))) * 43758.5453);
float b = frac(sin(dot(c + float2(1, 0), float2(12.9898, 78.233))) * 43758.5453);
float d = frac(sin(dot(c + float2(0, 1), float2(12.9898, 78.233))) * 43758.5453);
float g = frac(sin(dot(c + float2(1, 1), float2(12.9898, 78.233))) * 43758.5453);
float n = lerp(lerp(a, b, f.x), lerp(d, g, f.x), f.y);
float alpha = saturate(min(UV.x, 1.0 - UV.x) / %.3f * (0.55 + 0.9 * n) - 0.15);
float2 px = Parameters.SvPosition.xy;
float ign = frac(52.9829189 * frac(dot(px, float2(0.06711056, 0.00583715))));
return alpha > ign ? 1.0 : 0.0;""" % ragged, [('UV', uv), ('P', wp)], F1)
    for src, p in ((colour, unreal.MaterialProperty.MP_BASE_COLOR), (normal, unreal.MaterialProperty.MP_NORMAL),
                   (rough, unreal.MaterialProperty.MP_ROUGHNESS), (node(mat, unreal.MaterialExpressionConstant, r=0.10), unreal.MaterialProperty.MP_SPECULAR),
                   (opacity, unreal.MaterialProperty.MP_OPACITY_MASK)):
        if not lib.connect_material_property(src, '', p):
            raise RuntimeError('Cannot connect %s' % p)
    lib.recompile_material(mat)
    unreal.EditorAssetLibrary.save_asset(path)


def build_street(name, sample=False):
    """Village-only surface. UV0 and RGB are set by ALakeVillage::Build."""
    folder = '/Game/Village/Lakeside/RoadScans' if sample else '/Game/Materials'
    path = folder + '/' + name
    mat = unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if mat:
        lib.delete_all_material_expressions(mat)
    else:
        mat = assets.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
    wp = node(mat, unreal.MaterialExpressionWorldPosition)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    vertex = node(mat, unreal.MaterialExpressionVertexColor)
    wet = node(mat, unreal.MaterialExpressionCollectionParameter,
               collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Wetness')
    samples = {}
    layers = {
        'S': (SURF+'Silty_Soil_pjDrX0/High/pjDrX0_tier_1/Textures/', 'pjDrX0', 153.0),
        'Q': (SURF+'Beach_Pebbles_udsicdffw/High/udsicdffw_tier_1/Textures/', 'udsicdffw', 69.0),
        'G': LAYERS['G'],
        'F': LAYERS['F'],
    }
    for key, (layer_dir, tex_id, tile) in layers.items():
        coords = custom(mat, 'return P.xy / %.1f;' % tile, [('P', wp)], unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        for suffix in ('B', 'N'):
            tex = unreal.load_asset('%sT_%s_4K_%s' % (layer_dir, tex_id, suffix))
            if not tex:
                raise RuntimeError('Missing texture ' + tex_id + suffix)
            t = node(mat, unreal.MaterialExpressionTextureSample, texture=tex, sampler_type=sampler_for(tex))
            connect(coords, '', t, 'UVs')
            samples[key+suffix] = t

    # World-space noise keeps the dirt continuous between streets at a junction.
    noise = custom(mat, """
float2 q = P.xy / 263.0;
float4 value = 0;
float fine = 0;
[unroll] for (int i=0; i<5; ++i) {
    float2 k=floor(q), f=frac(q);
    f=f*f*(3-2*f);
    // Hash integer lattice corners exactly, including across negative world coordinates.
    uint4 x=asuint(int(k.x)+int4(0,1,0,1));
    uint4 y=asuint(int(k.y)+int4(0,0,1,1));
    uint4 hash=(x*0x8da6b343u) ^ (y*0xd8163841u);
    hash=(hash^(hash>>16))*0x7feb352du;
    hash=(hash^(hash>>15))*0x846ca68bu;
    float4 h=float4(hash^(hash>>16))*2.32830643654e-10;
    float sampleValue=lerp(lerp(h.x,h.y,f.x),lerp(h.z,h.w,f.x),f.y);
    if(i==4) fine=sampleValue;
    else value[min(i,3)]=sampleValue;
    q=float2(3.1*q.x-2.2*q.y,2.2*q.x+3.1*q.y)+38.2;
}
float footprint=length(fwidth(P.xy));
value.w=lerp(value.w,.5,saturate(footprint/6)) + (fine-.5)*.91*(1-smoothstep(.45,2.4,footprint));
return value;""", [('P',wp)], unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    # Signed distance across the street in cm, track spacing, turn wear, verge and grass.
    weights = custom(mat, """
float across=abs(UV.x);
float grain=clamp(S.r*.7 + Q.r*.55 - .41,-.32,.32);
float fray=(N.y-.5)*.62+(N.z-.5)*.47+(N.w-.5)*.41+grain*.67;
float spread=abs(across-UV.y) + fray*22;
float run=1-smoothstep(9,42,spread);
// Intermittent pressure marks where the last tyre followed the old rut.
float tread=abs(across-UV.y+9*(N.y-.5)+3*(N.z-.5));
run*=.89+.29*(1-smoothstep(4,10,tread))*smoothstep(.15,.66,N.x);
float middle=(1-smoothstep(11,58,across+fray*59))*smoothstep(.12,.81,V.g+fray);
float verge=smoothstep(.57,.89,V.b+fray*.32);
float grass=middle*(1-V.r)+verge*(1-.79*V.r);
float gravel=smoothstep(.46,.82,N.x*.28+N.y*.36+N.z*.36+grain*.32);
return float3(run*(1-V.r),grass,gravel*(1-.67*run*(1-V.r)));""",
                     [('UV',uv),('V',vertex),('N',noise),('S',samples['SB']),('Q',samples['QB'])])
    colour = custom(mat, """
float sand=dot(S,float3(.3,.55,.15));
float loam=dot(F,float3(.3,.55,.15));
float3 base=float3(.098,.062,.035)*clamp(.22+.77*sand+2.35*loam,.38,1.44);
float3 rock=dot(Q,float3(.33,.46,.21))*float3(.196,.151,.104);
float3 c=lerp(base,rock,.09+.32*W.z);
c*=(.69+.37*N.x+.23*N.z)*(.67+.66*N.w);
c*=lerp(float3(1,1,1),float3(.56,.53,.52),W.x);
float water=saturate(Wt*(.42+.51*W.x+.19*N.y));
c*=1-.54*water;
return lerp(c,G*float3(.65,.69,.43)*(.82+.27*N.x),W.y);""",
                    [('W',weights),('N',noise),('S',samples['SB']),('Q',samples['QB']),('G',samples['GB']),('F',samples['FB']),('Wt',wet)])
    normal = custom(mat, """
float2 detail=lerp(S.xy*.58+F.xy*.56,Q.xy,.11+.28*W.z)*(1-.48*W.x);
return normalize(float3(lerp(detail,G.xy,W.y),1));""",
                    [('W',weights),('S',samples['SN']),('Q',samples['QN']),('G',samples['GN']),('F',samples['FN'])])
    rough = custom(mat, """
float water=saturate(Wt*(.37+.67*W.x+.33*(N.y-.5)))*(1-W.y);
return lerp(.88+.08*N.z,.31,water);""", [('W',weights),('N',noise),('Wt',wet)], F1)
    # Stable, ragged cutout exposing the actual terrain. No screen-space dithering.
    opacity = custom(mat, """
float border=.888+(N.y-.5)*.14+(N.z-.5)*.105+(N.w-.5)*.11+clamp(G.g-.22,-.16,.16)*.36;
return V.b<border ? 1.0 : 0.0;""", [('V',vertex),('N',noise),('G',samples['GB'])], F1)
    if sample:
        import sys
        sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
        from RoadScans import add_scans
        colour, normal, rough = add_scans(mat, folder, node, custom, connect, wp, uv, vertex,
                                          wet, noise, weights, colour, normal, rough)
    for src, prop in ((colour, unreal.MaterialProperty.MP_BASE_COLOR), (normal, unreal.MaterialProperty.MP_NORMAL),
                      (rough, unreal.MaterialProperty.MP_ROUGHNESS), (opacity, unreal.MaterialProperty.MP_OPACITY_MASK),
                      (node(mat, unreal.MaterialExpressionConstant, r=.27), unreal.MaterialProperty.MP_SPECULAR)):
        if not lib.connect_material_property(src, '', prop):
            raise RuntimeError('Cannot connect ' + str(prop))
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + name)


def build_garden():
    folder = '/Game/Village/Lakeside'
    name = 'M_GardenSoil'
    mat = unreal.load_asset(folder + '/' + name) if unreal.EditorAssetLibrary.does_asset_exist(folder + '/' + name) else None
    if mat:
        lib.delete_all_material_expressions(mat)
    else:
        mat = assets.create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew())
    wp = node(mat, unreal.MaterialExpressionWorldPosition)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate)
    tex_dir, tex_id, _ = LAYERS['F']
    coords = custom(mat, 'return P.xy / 76.0;', [('P', wp)], unreal.CustomMaterialOutputType.CMOT_FLOAT2)
    samples = {}
    for suffix in ('B', 'N'):
        tex = unreal.load_asset('%sT_%s_4K_%s' % (tex_dir, tex_id, suffix))
        samples[suffix] = node(mat, unreal.MaterialExpressionTextureSample, texture=tex, sampler_type=sampler_for(tex))
        connect(coords, '', samples[suffix], 'UVs')
    colour = custom(mat, """
float grain = dot(F, float3(0.3, 0.59, 0.11));
float ridge = pow(sin(3.141593 * frac(UV.x)), 2.0);
return float3(0.165, 0.102, 0.057) * (0.48 + 2.0 * grain) * lerp(0.67, 1.15, ridge);
""", [('F', samples['B']), ('UV', uv)])
    roughness = node(mat, unreal.MaterialExpressionConstant, r=0.89)
    for src, prop in ((colour, unreal.MaterialProperty.MP_BASE_COLOR), (samples['N'], unreal.MaterialProperty.MP_NORMAL),
                      (roughness, unreal.MaterialProperty.MP_ROUGHNESS)):
        if not lib.connect_material_property(src, '', prop):
            raise RuntimeError('Cannot connect %s' % prop)
    lib.recompile_material(mat)
    if not unreal.EditorAssetLibrary.save_loaded_asset(mat, only_if_is_dirty=False):
        raise RuntimeError('Cannot save ' + name)


if '-RoadScanSample' in unreal.SystemLibrary.get_command_line():
    build_street('M_VillageRoadSample', sample=True)
elif '-VillageRoadOnly' in unreal.SystemLibrary.get_command_line():
    build_street('M_VillageRoad')
elif os.environ.get('QUIETLAKE_GARDEN_ONLY') == '1':
    build_garden()
else:
    build_street('M_VillageRoad')
    # Road: ruts at a quarter of the width from each side, grass in the middle, earth between.
    build('M_Road', """
float u = UV.x;
float wob = sin(P.x * 0.013 + P.y * 0.011) * 0.025;
float rut = max(1.0 - smoothstep(0.05, 0.11, abs(u - 0.27 - wob)), 1.0 - smoothstep(0.05, 0.11, abs(u - 0.73 - wob)));
float grass = (1.0 - smoothstep(0.06, 0.12, abs(u - 0.5 - wob))) + smoothstep(0.38, 0.47, abs(u - 0.5)) * 0.8;
float earth = saturate(1.0 - rut - grass) + 0.05;
return float3(rut, saturate(grass) * (1.0 - rut), earth);""", 0.16)
    # Path: trodden earth in the middle, thinning grass at the sides.
    build('M_Path', """
float u = abs(UV.x - 0.5) * 2.0;
float grass = smoothstep(0.35, 0.95, u);
return float3(0.15 * (1.0 - u), grass, 1.0 - grass);""", 0.3)
unreal.log('QUIET_LAKE_TRACK_MATERIALS_READY')
