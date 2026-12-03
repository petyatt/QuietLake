"""Build M_TerrainScanned and M_LakeLandscape: the lake terrain materials from Quixel Megascans surfaces.

Layers (world-aligned, no UV seams on the procedural terrain):
  meadow -> Uncut Grass, forest and shore -> Mossy Forest Floor, patches -> Nordic Moss,
  plus darker, damp ground right above the waterline.
Terrain vertex colour carries the layer masks: R = meadow, G = forest, B = bare clay (set in LakeEnvironment.cpp).
M_LakeLandscape is the same material for the landscape of /Game/Maps/Lake: the masks come from its
layers Meadow, Forest and Clay instead (painted by ULakeLevelLibrary::BuildLandscape).
"""
import os
import unreal

lib = unreal.MaterialEditingLibrary
assets = unreal.AssetToolsHelpers.get_asset_tools()
SURF = '/Game/Fab/Megascans/Surfaces/'
LAYERS = {
    # name: (texture folder, texture id, tile size in cm)
    'G': (SURF + 'Uncut_Grass_oilpt20/High/oilpt20_tier_1/Textures/', 'oilpt20', 220.0),
    'F': (SURF + 'Mossy_Forest_Floor_vfylbge/High/vfylbge_tier_1/Textures/', 'vfylbge', 160.0),
    'M': (SURF + 'Nordic_Moss_se4rwei/High/se4rwei_tier_1/Textures/', 'se4rwei', 200.0),
    # The lake bed: light silt in the shallows, pebbles where the noise puts them, darker and
    # greener with depth (docs/superpowers/plans/2026-11-29-lake-bottom.md, Task 2).
    'S': (SURF + 'Silty_Soil_pjDrX0/High/pjDrX0_tier_1/Textures/', 'pjDrX0', 180.0),
    'Q': (SURF + 'Beach_Pebbles_udsicdffw/High/udsicdffw_tier_1/Textures/', 'udsicdffw', 140.0),
}
RAIN_RETURN = 'return c * lerp(1.0, 0.62, Wt);'
LAWN_MARKER = '// Village lawn pilot. Keep the footprint aligned with LakeBiomes.cpp.'
LAWN_COLOUR = """
  %s
  float lawnCover = LawnMask.r * V.r * (1 - V.g) * (1 - V.b);
  float3 shortGrass = G * float3(0.56, 0.92, 0.41) * macro;
  c = lerp(c, shortGrass, saturate(lawnCover));
  """ % LAWN_MARKER


def with_lawn_colour(code):
    end = code.find(RAIN_RETURN)
    if end < 0:
        raise RuntimeError('Unexpected landscape colour expression')
    start = code.find(LAWN_MARKER, 0, end)
    return code[:start if start >= 0 else end].rstrip() + LAWN_COLOUR + code[end:]


def node(mat, cls, **props):
    n = lib.create_material_expression(mat, cls)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def connect(src, out, dst, inp):
    # The engine silently ignores wrong pin names, so fail loudly instead.
    if not lib.connect_material_expressions(src, out, dst, inp):
        raise RuntimeError('Material link failed: %s.%s -> %s.%s' % (src.get_name(), out, dst.get_name(), inp))


def custom(mat, code, inputs, output=unreal.CustomMaterialOutputType.CMOT_FLOAT3):
    n = node(mat, unreal.MaterialExpressionCustom, code=code, output_type=output)
    items = []
    for name, _ in inputs:
        item = unreal.CustomInput()
        item.set_editor_property('input_name', name)
        items.append(item)
    n.set_editor_property('inputs', items)
    for name, src in inputs:
        connect(src, '', n, name)
    return n


def apply_lawn_colour(mat, colour, position):
    inputs = list(colour.get_editor_property('inputs'))
    if not any(str(item.get_editor_property('input_name')) == 'LawnMask' for item in inputs):
        rect = unreal.LakeBiomeLibrary.village_lawn_map_rect()
        mask = unreal.load_asset('/Game/Biomes/T_VillageLawnCoverage')
        if not mask:
            raise RuntimeError('Bake the village lawn coverage with BuildLakeBiomes.py first')
        uv = custom(mat, 'return (P.xy - float2(%.1f, %.1f)) / float2(%.1f, %.1f);' %
                    (rect.x, rect.y, rect.z - rect.x, rect.w - rect.y), [('P', position)],
                    unreal.CustomMaterialOutputType.CMOT_FLOAT2)
        sample = node(mat, unreal.MaterialExpressionTextureSample, texture=mask,
                      sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
        connect(uv, '', sample, 'UVs')
        item = unreal.CustomInput()
        item.set_editor_property('input_name', 'LawnMask')
        colour.set_editor_property('inputs', inputs + [item])
        connect(sample, '', colour, 'LawnMask')
    colour.set_editor_property('code', with_lawn_colour(colour.get_editor_property('code')))


def sampler_for(tex):
    c = tex.get_editor_property('compression_settings')
    if c == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL
    if c == unreal.TextureCompressionSettings.TC_MASKS:
        return unreal.MaterialSamplerType.SAMPLERTYPE_MASKS
    if tex.get_editor_property('srgb'):
        return unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
    return unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR


def build(PATH, landscape):
  name = PATH.split('/')[-1]
  if unreal.EditorAssetLibrary.does_asset_exist(PATH) and not unreal.EditorAssetLibrary.delete_asset(PATH):
    raise RuntimeError('Cannot delete old ' + PATH)
  mat = assets.create_asset(name, '/Game/Materials', unreal.Material, unreal.MaterialFactoryNew())

  position = node(mat, unreal.MaterialExpressionWorldPosition)
  wetness = node(mat, unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Wetness')
  sun = node(mat, unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Sunshine')
  daylight = node(mat, unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Daylight')
  rain = node(mat, unreal.MaterialExpressionCollectionParameter, collection=unreal.load_asset('/Game/Weather/MPC_Weather'), parameter_name='Rain')
  clock = node(mat, unreal.MaterialExpressionTime)
  if landscape:
    layer = lambda n: node(mat, unreal.MaterialExpressionLandscapeLayerSample, parameter_name=n, preview_weight=0.0)
    vertex = custom(mat, 'return float3(R, G, B);', [('R', layer('Meadow')), ('G', layer('Forest')), ('B', layer('Clay'))])
  else:
    vertex = node(mat, unreal.MaterialExpressionVertexColor)

  samples = {}
  for key, (folder, tex_id, tile) in LAYERS.items():
      uv = custom(mat, 'return P.xy / %.1f;' % tile, [('P', position)], unreal.CustomMaterialOutputType.CMOT_FLOAT2)
      for suffix in ('B', 'N', 'ORM'):
          tex = unreal.load_asset('%sT_%s_4K_%s' % (folder, tex_id, suffix))
          if not tex:
              raise RuntimeError('Missing texture %s %s' % (tex_id, suffix))
          s = node(mat, unreal.MaterialExpressionTextureSample, texture=tex, sampler_type=sampler_for(tex))
          connect(uv, '', s, 'UVs')
          samples[key + suffix] = s

  # Layer weights: x = grass, y = moss, z = damp ground. Forest floor fills the rest.
  weights = custom(mat, """
  float2 p = P.xy * 0.0022; float n = 0; float a = 0.5;
  for (int i = 0; i < 4; i++) {
      float2 c = floor(p); float2 f = frac(p); f = f * f * (3 - 2 * f);
      float h00 = frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453);
      float h10 = frac(sin(dot(c + float2(1, 0), float2(127.1, 311.7))) * 43758.5453);
      float h01 = frac(sin(dot(c + float2(0, 1), float2(127.1, 311.7))) * 43758.5453);
      float h11 = frac(sin(dot(c + float2(1, 1), float2(127.1, 311.7))) * 43758.5453);
      n += a * lerp(lerp(h00, h10, f.x), lerp(h01, h11, f.x), f.y);
      p = p * 2.03 + 11.7; a *= 0.5;
  }
  float meadow = V.r * (1 - V.g);
  float forest = V.g;
  float moss = saturate((n - 0.52) * 5) * (0.35 * meadow + 0.75 * forest);
  float grass = saturate(meadow * (1 - moss) * saturate((n + 0.25) * 1.6));
  float wet = 1 - smoothstep(-23.0, 16.0, P.z + (n - 0.5) * 14.0);          // waterline is at Z = -25
  return float3(grass, moss, wet);
  """, [('P', position), ('V', vertex)])

  # What the water covers: 0 on land, 1 under it; where the pebbles lie and how deep the bed is.
  # The waterline is Z = -25 (LakeMap::SurfaceZ).
  bed = custom(mat, """
  float2 p = P.xy * 0.011; float n = 0; float a = 0.5;
  for (int i = 0; i < 3; i++) {
      float2 c = floor(p); float2 f = frac(p); f = f * f * (3 - 2 * f);
      float h00 = frac(sin(dot(c, float2(127.1, 311.7))) * 43758.5453);
      float h10 = frac(sin(dot(c + float2(1, 0), float2(127.1, 311.7))) * 43758.5453);
      float h01 = frac(sin(dot(c + float2(0, 1), float2(127.1, 311.7))) * 43758.5453);
      float h11 = frac(sin(dot(c + float2(1, 1), float2(127.1, 311.7))) * 43758.5453);
      n += a * lerp(lerp(h00, h10, f.x), lerp(h01, h11, f.x), f.y);
      p = p * 2.03 + 11.7; a *= 0.5;
  }
  float depth = -(P.z + 25.0);                       // cm below the waterline
  float underwater = smoothstep(6.0, 40.0, depth);   // the bed starts just under the surface
  float deep = saturate((depth - 40.0) / 260.0);
  float pebble = smoothstep(0.50, 0.66, n);
  return float3(underwater, pebble, deep);
  """, [('P', position)])

  BLEND = 'float g = W.x, m = W.y; float f = saturate(1 - g - m);\n'
  color_code = BLEND + """
  float3 c = G * (g * 0.78) + F * f + M * m;
  float2 cell = floor(P.xy / 900), blend = frac(P.xy / 900);
  blend = blend * blend * (3 - 2 * blend);
  float4 h = frac(sin(float4(dot(cell, float2(12.9898, 78.233)), dot(cell + float2(1, 0), float2(12.9898, 78.233)), dot(cell + float2(0, 1), float2(12.9898, 78.233)), dot(cell + 1, float2(12.9898, 78.233)))) * 43758.5453);
  float macro = lerp(0.85, 1.12, lerp(lerp(h.x, h.y, blend.x), lerp(h.z, h.w, blend.x), blend.y));
  c *= macro;
  c = lerp(c, c * float3(0.5, 0.48, 0.45), W.z);       // damp soil is darker
  // Bare clay on the faces of bluffs and scarps (vertex blue): ochre, banded by its layers,
  // with the forest floor's detail for texture.
  float lum = dot(F, float3(0.3, 0.5, 0.2));
  float3 clay = float3(0.40, 0.28, 0.17) * saturate(lum * 2.4 + 0.35) * (0.88 + 0.12 * sin(P.z * 0.21 + sin(P.x * 0.01)));
  c = lerp(c, clay, V.b);
  // The lake bed: light silt with pebble patches in the shallows, darker and greener deeper.
  float3 bedCol = lerp(S, Q, B.y * 0.6) * lerp(1.0, 0.70, B.z);
  bedCol *= float3(0.50, 0.52, 0.40);                 // wet lake silt, not a white beach band
  bedCol = lerp(bedCol, bedCol * float3(0.75, 0.82, 0.70), B.z);
  c = lerp(c, bedCol, B.x);
  // Sunlight breaking through the surface: soft moving caustics on the bed in clear weather.
  float2 cuv = P.xy / 110.0;
  float t = Time * 0.35;
  float c1 = 0.5 + 0.5 * sin((cuv.x + sin(cuv.y * 1.7 + t)) * 8.0 + t);
  float c2 = 0.5 + 0.5 * sin((cuv.y + sin(cuv.x * 1.3 - t * 1.2)) * 9.0 - t);
  float caustic = pow(saturate(c1 * c2), 3.0);
  c += float3(0.55, 0.60, 0.42) * caustic * B.x * (1.0 - B.z) * Sun * Day * (1.0 - Rain);
  // After rain the ground darkens (MPC_Weather.Wetness).
  return c * lerp(1.0, 0.62, Wt);
  """
  color = custom(mat, color_code,
                 [('W', weights), ('G', samples['GB']), ('F', samples['FB']), ('M', samples['MB']),
                  ('S', samples['SB']), ('Q', samples['QB']), ('B', bed), ('P', position), ('V', vertex), ('Wt', wetness),
                  ('Time', clock), ('Sun', sun), ('Day', daylight), ('Rain', rain)])
  if landscape and unreal.EditorAssetLibrary.does_asset_exist('/Game/Biomes/T_VillageLawnCoverage'):
      apply_lawn_colour(mat, color, position)
  normal = custom(mat, BLEND + """
  float3 n = G * g + F * f + M * m;
  n = lerp(n, normalize(lerp(S, Q, B.y)), B.x);       // the bed's own relief under the water
  n.xy *= lerp(1.0, 0.6, W.z);                         // wet ground looks smoother
  n.xy *= lerp(1.0, 0.55, V.b);                        // clay is smoother than leaf litter
  return normalize(n);
  """, [('W', weights), ('G', samples['GN']), ('F', samples['FN']), ('M', samples['MN']),
        ('S', samples['SN']), ('Q', samples['QN']), ('B', bed), ('V', vertex)])
  rough = custom(mat, BLEND + """
  float r = G.g * g + F.g * f + M.g * m;
  r = lerp(r, 0.8, V.b);
  float damp = max(saturate(Wt), W.z);
  r = lerp(max(r, 0.88), max(r * 0.88, 0.74), damp);
  r = lerp(r, lerp(S.g, Q.g, B.y) * 0.95, B.x);
  return r;
  """,
                 [('W', weights), ('G', samples['GORM']), ('F', samples['FORM']), ('M', samples['MORM']),
                  ('S', samples['SORM']), ('Q', samples['QORM']), ('B', bed), ('V', vertex), ('Wt', wetness)],
                 unreal.CustomMaterialOutputType.CMOT_FLOAT1)
  specular = custom(mat, 'return lerp(0.10, 0.50, B.x);', [('B', bed)],
                    unreal.CustomMaterialOutputType.CMOT_FLOAT1)
  ao = custom(mat, BLEND + """
  float ao = G.r * g + F.r * f + M.r * m;
  ao = lerp(ao, lerp(S.r, Q.r, B.y), B.x);
  return ao;
  """,
              [('W', weights), ('G', samples['GORM']), ('F', samples['FORM']), ('M', samples['MORM']),
               ('S', samples['SORM']), ('Q', samples['QORM']), ('B', bed)],
              unreal.CustomMaterialOutputType.CMOT_FLOAT1)

  for src, prop in [(color, unreal.MaterialProperty.MP_BASE_COLOR), (normal, unreal.MaterialProperty.MP_NORMAL),
                    (rough, unreal.MaterialProperty.MP_ROUGHNESS), (specular, unreal.MaterialProperty.MP_SPECULAR),
                    (ao, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)]:
      if not lib.connect_material_property(src, '', prop):
          raise RuntimeError('Cannot connect %s' % prop)
  lib.recompile_material(mat)
  unreal.EditorAssetLibrary.save_asset(PATH)
  unreal.log('QUIET_LAKE_TERRAIN_MATERIAL ' + PATH)


if os.environ.get('QUIETLAKE_TERRAIN_LAWN_ONLY') == '1':
    landscape = unreal.load_asset('/Game/Materials/M_LakeLandscape')
    colour = lib.get_material_property_input_node(landscape, unreal.MaterialProperty.MP_BASE_COLOR)
    if not isinstance(colour, unreal.MaterialExpressionCustom):
        raise RuntimeError('Unexpected landscape colour graph')
    apply_lawn_colour(landscape, colour, node(landscape, unreal.MaterialExpressionWorldPosition))
    lib.recompile_material(landscape)
    if not unreal.EditorAssetLibrary.save_loaded_asset(landscape):
        raise RuntimeError('Could not save the landscape material')
else:
    build('/Game/Materials/M_TerrainScanned', False)
    build('/Game/Materials/M_LakeLandscape', True)

    # The bottom litter and pebbles are drawn as HISM instances: their own materials need the
    # instanced usage flag too, or the instances fall back to the default material in game.
    for path in ('/Game/Bottom/M_BottomLog', '/Game/Bottom/M_BottomBranch1', '/Game/Bottom/M_BottomBranch2',
                 '/Game/Bottom/M_BottomBranch3', '/Game/Bottom/M_BottomShell', '/Game/Bottom/M_BottomCrayfish',
                 '/Game/Bottom/M_Pebble_FlatOval', '/Game/Bottom/M_Pebble_Round',
                 '/Game/Bottom/M_Pebble_Asymmetric', '/Game/Bottom/M_Pebble_Teardrop'):
        litter = unreal.load_asset(path)
        if not litter:
            raise RuntimeError('Missing bottom-litter material ' + path + ' (HISM instances would render with the default material)')
        if not litter.get_editor_property('used_with_instanced_static_meshes'):
            litter.set_editor_property('used_with_instanced_static_meshes', True)
            lib.recompile_material(litter)
            unreal.EditorAssetLibrary.save_asset(path)
            if not litter.get_editor_property('used_with_instanced_static_meshes'):
                raise RuntimeError('Could not enable instanced usage on ' + path)
            unreal.log('QUIET_LAKE_INSTANCED ' + path)

    # Fab's Megascans master materials ship without the instanced-mesh usage flag.
    for master in ('/Game/Fab/Materials/Standard/M_MS_Base_Fuzz', '/Game/Fab/Materials/Standard/M_MS_Base'):
        m = unreal.load_asset(master)
        if m and not m.get_editor_property('used_with_instanced_static_meshes'):
            m.set_editor_property('used_with_instanced_static_meshes', True)
            lib.recompile_material(m)
            unreal.EditorAssetLibrary.save_asset(master)
            unreal.log('Enabled instanced usage on ' + master)
unreal.log('QUIET_LAKE_TERRAIN_MATERIAL_READY')
