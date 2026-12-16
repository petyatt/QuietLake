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


if '-CampSoilOnly' in ue.SystemLibrary.get_command_line():
    floor(camp=True)
elif '-BankInspectOnly' not in ue.SystemLibrary.get_command_line():
    floor()
    floor(camp=True)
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
