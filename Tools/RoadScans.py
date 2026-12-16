"""East lane trial. Build with CreateTrackMaterials.py -RoadScanSample."""
from pathlib import Path
import unreal as u


def scan(folder, source, channel):
    suffix, compression, sampler = {
        'Diffuse': ('Base', 'TC_BC7', 'SAMPLERTYPE_COLOR'),
        'nor_dx': ('N', 'TC_NORMALMAP', 'SAMPLERTYPE_NORMAL'),
        'Displacement': ('H', 'TC_GRAYSCALE', 'SAMPLERTYPE_LINEAR_GRAYSCALE'),
        'Rough': ('R', 'TC_GRAYSCALE', 'SAMPLERTYPE_LINEAR_GRAYSCALE'),
    }[channel]
    name = f'T_{source}_{suffix}'
    path = folder + '/' + name
    lib = u.EditorAssetLibrary
    if lib.does_asset_exist(path):
        tex = lib.load_asset(path)
    else:
        task = u.AssetImportTask()
        task.filename = str(Path(__file__).resolve().parents[1] / 'Design' / 'RoadScans' / f'{source}_{channel}.jpg')
        task.destination_path = folder
        task.destination_name = name
        task.automated = True
        u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        tex = lib.load_asset(path)
        if not tex:
            raise RuntimeError('Cannot import ' + task.filename)
        tex.set_editor_property('compression_settings', getattr(u.TextureCompressionSettings, compression))
        tex.set_editor_property('srgb', channel == 'Diffuse')
        tex.set_editor_property('flip_green_channel', False)
        # Procedural mesh UVs store distances, so automatic streaming underestimates
        # density on the short test section. Keep its capped maps resident.
        tex.set_editor_property('max_texture_size', 2048 if channel in ('Diffuse', 'nor_dx') else 1024)
        tex.set_editor_property('never_stream', True)
        if not lib.save_loaded_asset(tex, only_if_is_dirty=False):
            raise RuntimeError('Cannot save ' + path)
    return tex, getattr(u.MaterialSamplerType, sampler)


def add_scans(mat, folder, node, custom, connect, wp, uv, vertex, wet, noise, weights, colour, normal, rough):
    f = u.CustomMaterialOutputType
    lane = node(mat, u.MaterialExpressionTextureCoordinate, coordinate_index=1)
    hollow = node(mat, u.MaterialExpressionMultiply, const_b=1.0)
    connect(vertex, 'A', hollow, 'A')
    gravel = custom(mat, 'return P.xy/200.;', [('P', wp)], f.CMOT_FLOAT2)
    earth = custom(mat, 'return P.xy/317.;', [('P', wp)], f.CMOT_FLOAT2)
    # UV0 follows the wandering centres of the two ruts. UV1 measures actual
    # travel in cm, so the tyre marks turn with the road. Sample different
    # parts of the scan with a phase offset on the opposite side.
    tracks = custom(mat, """
float right = smoothstep(-40.,40.,UV.x);
float relative = UV.x - (2.*right-1.)*UV.y + 7.*(N.y-.5);
return float2(lerp(.366,.625,right)+relative/209., L.x/230.+.42*right);""",
                    [('UV', uv), ('L', lane), ('N', noise)], f.CMOT_FLOAT2)

    def texture(source, channel, coords):
        tex, sampler = scan(folder, source, channel)
        t = node(mat, u.MaterialExpressionTextureSample, texture=tex, sampler_type=sampler,
                 sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
        connect(coords, '', t, 'UVs')
        return t

    height = texture('muddy_tracks', 'Displacement', tracks)
    grit = texture('gravel_road', 'Diffuse', gravel)
    cracks = texture('dry_ground_rocks', 'Diffuse', earth)
    mud = texture('muddy_tracks', 'Diffuse', tracks)
    grain = texture('gravel_road', 'Rough', gravel)
    # Worn patches, scattered drier gravel, water retained in local depressions.
    # The waterline recedes as MPC_Weather.Wetness dries after rain.
    masks = custom(mat, """
float rut = saturate(W.x);
float edge = (N.z-.5)*.31 + (N.w-.5)*.19;
float broken = smoothstep(.27,.72,N.y*.48 + N.x*.52 + edge);
float clay = smoothstep(.12,.85,.5*N.x+.42*N.y+.08*N.z+edge);
float tyre = smoothstep(.33,.95,rut)*(.27+.73*broken);
float lip = saturate(1.7*(H.r-.23));
float low = .69*Dip + .22*rut + .22*N.y + .12*N.z - .25*lip;
float pool = smoothstep(1.44-.89*Wet,1.51-.89*Wet,low)*smoothstep(.3,.72,rut);
float cover = L.y*(1.-saturate(W.y))*(1.-smoothstep(.65,.85,V.b+edge*.24));
return float4(cover, (.15+.76*clay)*(1.-.68*rut), tyre, pool);""",
                   [('N', noise), ('W', weights), ('Dip', hollow), ('L', lane), ('Wet', wet),
                    ('V', vertex), ('H', height)], f.CMOT_FLOAT4)
    common = [('M', masks), ('N', noise), ('W', weights), ('Wet', wet)]
    colour = custom(mat, """
float rut = saturate(W.x);
float3 dry = lerp(G*float3(.364,.511,.712),C*float3(.264,.351,.435),M.y);
float3 dirt = lerp(dry, T*float3(.59,.89,1.19), M.z*.85);
dirt *= (.63+.41*N.x+.28*N.z)*(.80+.4*N.w)*lerp(1.,.69,rut);
dirt *= lerp(1.,.51, Wet*(.58+.42*rut));
dirt *= 1.+M.z*clamp((H.r-.26)*2.25,-.44,.64);
return lerp(Old,lerp(dirt,dirt*.30+float3(.009,.006,.003),M.w),M.x);""",
                    common + [('G', grit), ('C', cracks), ('T', mud), ('H', height), ('Old', colour)])
    normal = custom(mat, """
float2 detail = lerp(G.xy*1.08, C.xy*1.07, M.y);
detail = lerp(detail, T.xy*float2(1,-1)*.95, M.z);
float3 floorN = normalize(float3(detail,1.));
float3 waterN = TransformWorldVectorToTangent(Parameters.TangentToWorld, float3(0,0,1));
return normalize(lerp(Old, lerp(floorN,waterN,M.w*.99),M.x));""",
                    [('M', masks), ('Old', normal), ('G', texture('gravel_road','nor_dx',gravel)),
                     ('C', texture('dry_ground_rocks','nor_dx',earth)), ('T', texture('muddy_tracks','nor_dx',tracks))])
    rough = custom(mat, """
float damp = saturate(Wet*(.35+.49*W.x+.32*N.y));
float r = lerp(.53+.43*R.r,.32,damp);
return lerp(Old,lerp(r,.065,M.w),M.x);""", common + [('R', grain), ('Old', rough)], f.CMOT_FLOAT1)
    return colour, normal, rough
