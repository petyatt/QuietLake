"""Unreal Python commandlet. Builds only materials for the fishing clearings and imports the camp."""
import os
import unreal as ue
DEST = '/Game/Plants/Banks'
lib = ue.MaterialEditingLibrary
assets = ue.EditorAssetLibrary
sampler = ue.MaterialSamplerType
prop = ue.MaterialProperty


class Finish:
    def __init__(self, name):
        path = DEST + '/' + name
        if assets.does_asset_exist(path):
            self.mat = assets.load_asset(path)
            lib.delete_all_material_expressions(self.mat)
        else:
            self.mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(
                name, DEST, ue.Material, ue.MaterialFactoryNew())

    def node(self, kind, **values):
        node = lib.create_material_expression(self.mat, getattr(ue, 'MaterialExpression' + kind))
        for key, value in values.items():
            node.set_editor_property(key, value)
        return node

    def code(self, expr, size=3, **values):
        node = self.node('Custom', code=expr, output_type=getattr(ue.CustomMaterialOutputType, f'CMOT_FLOAT{size}'))
        pins = []
        for key in values:
            pin = ue.CustomInput()
            pin.set_editor_property('input_name', key)
            pins.append(pin)
        node.set_editor_property('inputs', pins)
        for key, source in values.items():
            src, out = source if isinstance(source, tuple) else (source, '')
            assert lib.connect_material_expressions(src, out, node, key)
        return node

    def sample(self, path, kind=sampler.SAMPLERTYPE_COLOR, uv=None):
        texture = assets.load_asset('/Game/' + path)
        assert texture, path
        node = self.node('TextureSample', texture=texture, sampler_type=kind)
        if uv:
            assert lib.connect_material_expressions(uv, '', node, 'UVs')
        return node

    def save(self, color, normal, rough, mask=None):
        if mask:
            self.mat.set_editor_property('blend_mode', ue.BlendMode.BLEND_MASKED)
            assert lib.connect_material_property(mask, '', prop.MP_OPACITY_MASK)
        for node, dest in ((color, prop.MP_BASE_COLOR), (normal, prop.MP_NORMAL), (rough, prop.MP_ROUGHNESS)):
            assert lib.connect_material_property(node, '', dest)
        lib.layout_material_expressions(self.mat)
        lib.recompile_material(self.mat)
        assert assets.save_loaded_asset(self.mat, only_if_is_dirty=False)
        ue.log('BANK_FINISH saved ' + self.mat.get_path_name())



def floor(camp=False):
    g = Finish('M_CampSoil' if camp else 'M_BankSoil')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    v = g.node('VertexColor')
    road = 'Village/Lakeside/RoadScans/T_'
    base = g.sample(road+'dry_ground_rocks_Base',uv=uv)
    sand = g.sample('Materials/Bed/Textures/T_BedSand_Base',uv=uv)
    q = g.code('return float2(U.x*.82+U.y*.35,U.y*.82-U.x*.35);',2,U=uv)
    grit = g.sample(road+'gravel_road_Base',uv=q)
    mud = g.sample(road+'muddy_tracks_Base',uv=q)
    # R = worn area, G = wetness, B = sand, A = forest duff / clay tint.
    c = g.code("""
float3 earth = pow(max(lerp(E.rgb,G.rgb,.35),.001),1.54)*float3(.43,.368,.256);
float3 cover = lerp(earth,M.rgb*float3(.209,.183,.108),saturate(T*2.0));
cover = lerp(cover,earth*float3(1.56,.71,.34),smoothstep(.62,.96,T));
float3 sand = S.rgb*float3(.69,.565,.375);
float3 ground = lerp(cover,sand,Profile.b);
float stain = saturate(Profile.g*1.19+.38*(G.g-.5));
float grain = saturate(.47 + (G.r-M.r)*1.27 + (S.r-.56)*.71);
return max(ground,.008)*lerp(.53,1.,Profile.r)*lerp(1.,.34,stain)*lerp(.59,1.16,grain);
""",E=base,G=grit,M=mud,S=sand,Profile=v,T=(v,'A'))
    mask = g.code("""
float edge = clamp(.66*(G.r-E.g)+.08*sin(U.x*52+U.y*23)*cos(U.y*33),-.28,.28);
return W.r + edge - .102;
""",1,G=grit,E=base,U=uv,W=v)
    if camp:
        # Dark loam, with short grass breaking up the worn shoulders of the path.
        c = g.code("""
float3 soil = C.rgb * float3(.81,.93,.89);
float tufts = saturate((1.-W.r)*1.3 + (G.r-E.g)*1.45 + (M.r-.36)*.75);
float moss = tufts * (1.-W.g);
return lerp(soil, soil * float3(.58,.92,.43), moss);
""",C=c,W=v,G=grit,E=base,M=mud)
        mask = g.code("""
float breakup = (G.r-E.g)*1.1 + (M.g-.35)*.32;
breakup += .13*sin(U.x*71.+U.y*27.)*cos(U.y*61.-U.x*49.);
return W.r + clamp(breakup,-.42,.23) - .158;
""",1,G=grit,E=base,M=mud,U=uv,W=v)
    g.save(c,g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,uv),
           g.code('return .92-.30*P.g;',1,P=v),mask)


def finish(name,path,factor,roughness,normal=None,canvas=False):
    g = Finish(name)
    v = g.node('VertexColor')
    if canvas:
        g.mat.set_editor_property('two_sided',True)
        g.mat.set_editor_property('used_with_nanite',True)
        g.mat.set_editor_property('used_with_instanced_static_meshes',True)
    c = g.code('return C.rgb * ('+factor+');',C=v,T=g.sample(path, sampler.SAMPLERTYPE_VIRTUAL_COLOR if path.startswith('Plants/PV/') else sampler.SAMPLERTYPE_COLOR))
    n = g.sample(normal,sampler.SAMPLERTYPE_NORMAL) if normal else g.code('return float3(0.,0.,1.);')
    g.save(c,n,g.node('Constant',r=roughness))


def camp():
    meshname = 'SM_BankTent'
    t = ue.AssetImportTask()
    t.set_editor_property('filename',os.path.join(os.path.dirname(os.path.abspath(__file__)),'GeneratedPlants',meshname+'.fbx'))
    t.set_editor_property('destination_path',DEST)
    t.set_editor_property('automated',True)
    t.set_editor_property('replace_existing',True)
    t.set_editor_property('save',True)
    ui = ue.FbxImportUI()
    for k,value in dict(import_mesh=True,import_materials=False,import_textures=False,import_as_skeletal=False).items():
        ui.set_editor_property(k,value)
    data = ui.get_editor_property('static_mesh_import_data')
    data.set_editor_property('combine_meshes',True)
    data.set_editor_property('vertex_color_import_option',ue.VertexColorImportOption.REPLACE)
    data.set_editor_property('auto_generate_collision',False)
    t.set_editor_property('options',ui)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    assert t.imported_object_paths
    sm = assets.load_asset(DEST+'/'+meshname)
    sm.set_material(0,assets.load_asset(DEST+'/M_BankCanvas'))
    ns = sm.get_editor_property('nanite_settings')
    ns.set_editor_property('enabled',True)
    sm.set_editor_property('nanite_settings',ns)
    assert assets.save_loaded_asset(sm,False)


def alders():
    # Reuse the lake's scanned substrates. Vertex channels describe traffic, wetness
    # and patches of dry mineral soil, in the same order as the other banks.
    g = Finish('M_AlderSoil')
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    q = g.code('return float2(U.x*.65+U.y*.46, U.y*.65-U.x*.46);',2,U=uv)
    road = 'Village/Lakeside/RoadScans/T_'
    dirt = g.sample(road+'dry_ground_rocks_Base',uv=uv)
    mud = g.sample(road+'muddy_tracks_Base',uv=q)
    gravel = g.sample(road+'gravel_road_Base',uv=q)
    color = g.code("""
float3 dry = lerp(E.rgb, G.rgb, .3) * float3(.23,.21,.17);
float3 leafMould = M.rgb * float3(.21,.20,.14);
float3 soil = lerp(leafMould,dry,saturate(P.b+(E.g-M.r)*.57));
float border = saturate(1.28-1.65*P.r+(M.r-G.g)*.74);
float3 moss = lerp(1.,float3(.48,.83,.29),border*(1.-P.g));
float damp = smoothstep(.15,1., P.g+.35*(G.r-.36));
return soil*moss*lerp(.42,1.,P.r)*lerp(1.,.21,damp)*clamp(.83+(G.g-E.b)*1.69,.36,1.54);
""",E=dirt,M=mud,G=gravel,P=p)
    mask = g.code('return P.r+clamp((G.g-E.g)*.93+(M.r-.3)*.47,-.3,.23)-.14;',1,P=p,G=gravel,E=dirt,M=mud)
    g.save(color,g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,uv),
           g.code('return clamp(.91-.58*P.g+.4*(G.g-.26),.29,.94);',1,P=p,G=gravel),mask)

    g = Finish('M_AlderRoots')
    p = g.node('VertexColor')
    bark = g.sample('Plants/PV/Textures/T_Alder_Bark_C',sampler.SAMPLERTYPE_VIRTUAL_COLOR)
    uv = g.node('TextureCoordinate',coordinate_index=0)
    # Stretch the small chips along the grain to break up the smooth cylinders.
    grain = g.code('return U * float2(3.9,.68);',2,U=uv)
    ridges = g.sample(road+'gravel_road_Base',uv=grain)
    color = g.code("""
float grey=dot(T.rgb,float3(.29,.58,.13));
float breaks = smoothstep(.075,.34,D.g + (grey-.047)*1.7);
float3 bark = lerp(T.rgb,grey.xxx,.33)*C.rgb*lerp(.10,1.07,breaks);
float flecks = smoothstep(.44,.59,D.r+.6*grey)*.23;
return lerp(bark,float3(.088,.106,.049),flecks)*lerp(1.,.42,W);
""",C=p,T=bark,W=(p,'A'),D=ridges)
    relief = g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,grain)
    normal = g.code('return normalize(float3(N.x*1.73,N.y*.71,max(.3,N.z)));',N=relief)
    g.save(color,normal,g.code('return lerp(.96,.72,W);',1,W=(p,'A')))

    # U across the midrib, V from stalk to tip. Also used on dry fallen leaves.
    g = Finish('M_AlderLeaves')
    g.mat.set_editor_property('two_sided',True)
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    color = g.code("""
float u=abs(2.*UV.x-1.);
float v=UV.y;
float lateral = abs(frac((v-u*(.13+.085*v))*8.)-.5);
float vein=max(1.-smoothstep(.008,.045,u),.48*(1.-smoothstep(.005,.065,lateral))*(1.-u));
float fleck=sin(134.*v+u*56.)*sin(121.*u-48.*v);
return C.rgb*(.75+v*.31+.14*fleck+vein*.72);
""",C=p,UV=uv)
    g.save(color,g.code('return float3(0.,0.,1.);'),g.node('Constant',r=.67))


def outflow():
    # The landing is mostly trodden grass. Only the narrow splash line
    # has an unbroken strip of gravel. Reuse the lake's scanned surfaces.
    g = Finish('M_OutflowSoil')
    road = 'Village/Lakeside/RoadScans/T_'
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    grit_uv = g.code('return float2(U.x*.88+U.y*.62,U.y*.88-U.x*.62);',2,U=uv)
    stones = g.sample(road+'gravel_road_Base',uv=grit_uv)
    earth = g.sample(road+'dry_ground_rocks_Base',uv=uv)
    turf = g.sample(road+'muddy_tracks_Base',uv=uv)
    color = g.code("""
float worn = smoothstep(.37,1.06,P.r+.56*(E.r-T.g)+.61*(G.b-.51));
float3 grass = T.rgb*float3(.30,.37,.074);
float3 loam = E.rgb * float3(.43,.39,.216);
float3 soil = lerp(grass,loam,worn*.85);
soil *= lerp(float3(.85,1.21,.68),1.,P.b);
float3 shingle = G.rgb*float3(.343,.321,.238);
float wet = smoothstep(.22,.96,P.g+.32*(T.r-.4));
return lerp(soil,shingle,saturate(P.b+.32*(G.r-E.g))) *
       lerp(1.,.49,wet)*clamp(.81+(T.g-E.g)*1.23,.36,1.33);
""",E=earth,G=stones,T=turf,P=p)
    mask = g.code('return P.r+clamp((T.g-G.b)*.94+.08,-.25,.26)-.105;',1,P=p,G=stones,T=turf)
    n = g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,uv)
    gn = g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,grit_uv)
    g.save(color,g.code('return normalize(lerp(N.rgb,Q.rgb,P.b));',N=n,Q=gn,P=p),
           g.code('return clamp(.87-.49*P.g+.28*(G.g-.36),.28,.91);',1,P=p,G=stones),mask)

    # Vertex alpha stores moss coverage on each rock. Position is in cm,
    # so the water stain has the same height on small and large stones.
    g = Finish('M_OutflowStone')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    p = g.node('VertexColor')
    pos = g.node('WorldPosition',world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    base = 'Bottom/Textures/T_Pebble_Asymmetric_'
    rock = g.sample(base+'Base',uv=uv)
    normal = g.sample(base+'Normal',sampler.SAMPLERTYPE_NORMAL,uv)
    micro = g.sample(road+'gravel_road_Base',uv=g.code('return U*3.2;',2,U=uv))
    color = g.code("""
float wet = 1.-smoothstep(-23.,-6.,P.z+9.*(Q.g-.5));
float cover = smoothstep(.345,.56,A*.79+1.24*(Q.g-.37)+.52*(R.g-.44));
float3 stone = C.rgb*(.046+.34*R.rgb)*clamp(.21+Q.r*1.62,.19,1.52);
float3 moss = float3(.081,.127,.014)*clamp((Q.g-.24)*3.74,.19,1.8);
return lerp(stone,moss,cover)*lerp(1.,.68,wet);
""",R=rock,C=p,A=(p,'A'),P=pos,Q=micro)
    grain = g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,uv)
    detail = g.code('return normalize(float3(N.xy*1.5+Q.xy*.77,N.z));',N=normal,Q=grain)
    g.save(color,detail,g.code('return lerp(.54,.88,smoothstep(-24.,-7.,P.z));',1,P=pos))

    # A pale water-worn limb. Only the first half of the atlas contains
    # mature birch bark. Grain should run along the fallen tree.
    g = Finish('M_OutflowBirch')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    birch_uv = g.code('return float2(.012+U.y*1.13,U.x*3.53);',2,U=uv)
    bark = g.sample('Plants/PV/Textures/T_Birch_Bark_C',sampler.SAMPLERTYPE_VIRTUAL_COLOR,birch_uv)
    lichen = g.sample(road+'gravel_road_Base',uv=g.code('return U*float2(4.,1.9);',2,U=uv))
    color = g.code("""
float tone = clamp(.55+1.56*(L.g-.38),.066,.91);
return B.rgb*float3(.74,.71,.63)*tone;
""",B=bark,L=lichen)
    g.save(color,g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,uv),g.node('Constant',r=.83))


def shore():
    # Shared across 05–19. Red is foot traffic, green dampness, blue sand.
    # Alpha runs from short turf to forest litter, then exposed ochre clay.
    road = 'Village/Lakeside/RoadScans/T_'
    g = Finish('M_ShoreTrail')
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    q = g.code('return float2(U.x*.84+U.y*.57,U.y*.84-U.x*.57);',2,U=uv)
    mud = g.sample(road+'muddy_tracks_Base',uv=q)
    grains = g.sample(road+'gravel_road_Base',uv=q)
    earth = g.sample(road+'dry_ground_rocks_Base',uv=uv)
    sand = g.sample('Materials/Bed/Textures/T_BedSand_Base',uv=uv)
    color = g.code("""
float3 dry = lerp(E.rgb,G.rgb,.27)*float3(.37,.315,.18);
float3 humus = M.rgb*float3(.24,.224,.145);
float3 soil = lerp(dry,humus,smoothstep(.1,.55,Type));
soil = lerp(soil,E.rgb*float3(.54,.245,.079),smoothstep(.59,.95,Type));
soil = lerp(soil,S.rgb*float3(.61,.498,.324),saturate(P.b+.22*(E.r-G.g)));
float wet = smoothstep(.08,1.,P.g+.41*(G.r-M.r));
float wear = smoothstep(.27,1.02,P.r+.65*(E.r-M.g)+.37*(G.g-.38));
float3 turf = lerp(M.rgb*float3(.29,.38,.072),humus,smoothstep(.12,.56,Type));
float noise = clamp(.91+1.38*(G.g-E.g)+.46*(M.g-.4),.44,1.62);
return lerp(turf,soil,saturate(wear+.59*wet+.68*P.b))*noise*lerp(1.,.32,wet);
""",G=grains,M=mud,E=earth,S=sand,P=p,Type=(p,'A'))
    mask = g.code('return P.r+clamp((G.g-E.g)*.85+(M.r-.31)*.45,-.29,.28)-.105;',1,
                  P=p,G=grains,E=earth,M=mud)
    normal = g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,uv)
    grit = g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,q)
    g.save(color,g.code('return normalize(float3(N.xy+G.xy*.64,N.z));',N=normal,G=grit),
           g.code('return clamp(.9-.52*P.g+.36*(G.r-.38),.29,.96);',1,P=p,G=grains),mask)

    g = Finish('M_ShoreBark')
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    bark = g.sample('Plants/PV/Textures/T_Alder_Bark_C',sampler.SAMPLERTYPE_VIRTUAL_COLOR)
    pos = g.node('WorldPosition',world_position_shader_offset=ue.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    projected = g.code('return (P.xy+float2(.63,-.73)*P.z)*.019;',2,P=pos)
    moss = g.sample(road+'muddy_tracks_Base',uv=projected)
    grain = g.code('return float2(U.x*1.24,U.y*6.8);',2,U=uv)
    ridges = g.sample(road+'gravel_road_Base',uv=grain)
    color = g.code("""
float furrow = clamp(.02+1.48*G.g+1.34*(B.r-B.g)+.71*(Detail.g-.43),.14,1.4);
float3 wood = C.rgb*(.035+B.rgb*.91)*furrow;
float moss = smoothstep(.013,.08,C.g-C.r)*smoothstep(.24,.44,Detail.g+.31*(G.g-.41)+.7*B.g);
return lerp(wood,float3(.031,.067,.009)*clamp(.34+1.9*Detail.g,.3,1.46),moss);
""",B=bark,G=ridges,C=p,Detail=moss)
    g.save(color,g.sample(road+'gravel_road_N',sampler.SAMPLERTYPE_NORMAL,grain),g.node('Constant',r=.88))

    g = Finish('M_ShoreScarp')
    p = g.node('VertexColor')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    q = g.code('return float2(U.y*.91,U.x*2.3);',2,U=uv)
    stone = g.sample(road+'dry_ground_rocks_Base',uv=uv)
    clay = g.sample(road+'muddy_tracks_Base',uv=q)
    color = g.code("""
float strata = clamp(.37+2.05*(T.r-S.g)+.67*S.g,.18,1.26);
return C.rgb*(S.rgb*.47+T.rgb*.29)*strata;
""",C=p,T=clay,S=stone)
    g.save(color,g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,uv),g.node('Constant',r=.9))


if '-ShoreOnly' in ue.SystemLibrary.get_command_line():
    shore()
elif '-OutflowOnly' in ue.SystemLibrary.get_command_line():
    outflow()
elif '-AldersOnly' in ue.SystemLibrary.get_command_line():
    alders()
elif '-CampSoilOnly' in ue.SystemLibrary.get_command_line():
    floor(camp=True)
elif '-BankInspectOnly' not in ue.SystemLibrary.get_command_line():
    floor()
    floor(camp=True)
    alders()
    outflow()
    shore()
    finish('M_BankBark','Plants/PV/Textures/T_Alder_Bark_C','pow(max(T.rgb,.005),1.18)*.82+.006',.92)
    finish('M_BankBirch','Plants/PV/Textures/T_Birch_Bark_C','T.rgb*1.5+.023',.85)
    finish('M_BankStone','Bottom/Textures/T_Pebble_Asymmetric_Base','T.rgb*.55+.006',.84,'Bottom/Textures/T_Pebble_Asymmetric_Normal')
    finish('M_BankCanvas','Village/Lakeside/RoadScans/T_dry_ground_rocks_Base','T.g*.73+.54',.91,canvas=True)
    if '-BankFinishesOnly' not in ue.SystemLibrary.get_command_line():
        camp()
for suffix in ('Plants/PV/SM_PV_Birch_A','Plants/PV/SM_PV_Birch_B','Plants/PV/SM_PV_Alder_A','Plants/PV/SM_PV_Pine_A',
               'Plants/PV/SM_PV_Pine_B','Plants/PV/SM_PV_Spruce_B','Plants/Trees/SM_Oak','Plants/PV/Willow/SM_BankWillow',
               'Plants/Trees/SM_Willow','Bottom/SM_Pebble_Round','Bottom/SM_Pebble_Asymmetric','Plants/Shore/SM_LilyPads',
               'Plants/Banks/SM_BankTent','Village/Lakeside/SM_Boulders','Village/Lakeside/SM_Firewood'):
    mesh = assets.load_asset('/Game/'+suffix)
    if mesh:
        b = mesh.get_bounds()
        ue.log(f'BANK_BOUNDS {suffix} centre={b.origin} extent={b.box_extent}')
