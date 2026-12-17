"""Run after BankWillow.py using UnrealEditor-Cmd /Engine/Maps/Entry
-ExecutePythonScript=.../ImportBankWillow.py -RenderOffscreen
-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
"""
from pathlib import Path
import unreal as u

dest = '/Game/Plants/PV/Willow'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
name = 'SM_BankWillow'
source = Path(__file__).resolve().parents[1]/'Saved'/'Willow'/(name+'.fbx')


def material(slot, camp=False):
    title = ('M_CampWillow' if camp else 'M_BankWillow')+slot
    path = dest+'/'+title
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        title,dest,u.Material,u.MaterialFactoryNew())
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('used_with_nanite', True)

    def node(cls, **opts):
        n = lib.create_material_expression(mat,getattr(u,'MaterialExpression'+cls))
        for k,v in opts.items():
            n.set_editor_property(k,v)
        return n

    def output(prop, code, **inputs):
        # Separate colour for the bright, open camp exposure. Keep the same
        # UV convention and wind deformation as the willows at other sites.
        if camp and prop == 'BASE_COLOR':
            code = """
float shade = smoothstep(.06,.94,saturate(UV.x));
return UV.x < 0 ? float3(.073,.045,.015) :
    lerp(float3(.009,.019,.006),float3(.091,.128,.030),shade);
"""
        if camp and prop == 'SUBSURFACE_COLOR':
            code = """
return UV.x<0 ? float3(0,0,0) :
    lerp(float3(.008,.014,.004),float3(.054,.078,.016),saturate(UV.x));
"""
        pins = []
        for key in inputs:
            pin = u.CustomInput()
            pin.set_editor_property('input_name',key)
            pins.append(pin)
        expr = node('Custom',inputs=pins,code=code,description=slot+' '+prop,
                    output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key, value in inputs.items():
            assert lib.connect_material_expressions(value,'',expr,key)
        assert lib.connect_material_property(expr,'',getattr(u.MaterialProperty,'MP_'+prop))

    world = node('WorldPosition',world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    if slot == 'Bark':
        folder = '/Game/Megaplant_Library/Tree_Black_Alder/Textures/T_Black_Alder_Bark_'
        colour = node('TextureSample',texture=u.load_asset(folder+'C'),
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_COLOR)
        normal = node('TextureSample',texture=u.load_asset(folder+'NAH'),
                      sampler_type=u.MaterialSamplerType.SAMPLERTYPE_VIRTUAL_MASKS)
        output('NORMAL','float2 n=(Tex.xy-.5)*1.65; return float3(n,sqrt(saturate(1-dot(n,n))));',Tex=normal)
        output('BASE_COLOR',"""
float3 p = (float3)Pos;
float variation = sin(.041*p.x+.024*p.z+sin(.066*p.y))*sin(.053*p.y+.014*p.z);
float damp = 1-smoothstep(18,124,p.z);
float moss = saturate(damp*.7 + N.z*.59 + variation*.56 - .34 + .15*sin(p.x*.33+p.y*.47));
float3 grey = Tex*float3(.79,.75,.72)*(.96+.16*variation-.25*damp);
return lerp(grey, grey*float3(.61,.94,.26)+float3(.017,.025,.003),moss);
""",Tex=colour,Pos=node('LocalPosition'),N=node('VertexNormalWS'))
    else:
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
        mat.set_editor_property('max_world_position_offset_displacement',42.)
        mat.set_editor_property('has_pixel_animation',True)
        uv = node('TextureCoordinate')
        output('BASE_COLOR',"""
return UV.x<0 ? float3(.138,.085,.025) :
    lerp(float3(.031,.059,.013),float3(.211,.29,.078),saturate(UV.x));
""",UV=uv)
        output('SUBSURFACE_COLOR',"""
return UV.x<0 ? float3(0,0,0) : lerp(float3(.062,.105,.021),float3(.28,.35,.088),UV.x);
""",UV=uv)
        mpc = u.load_asset('/Game/Weather/MPC_Weather')
        weather = {k:node('CollectionParameter',collection=mpc,parameter_name=k)
                   for k in ('Wind','WindDirX','WindDirY')}
        output('WORLD_POSITION_OFFSET',"""
float2 p = (float2)Pos.xy;
float phase = dot(p,float2(.012,.016));
float sway = .54+.33*sin(Seconds*1.65+phase)+.12*sin(Seconds*2.85+phase*.61);
float2 dir = float2(WindDirX,WindDirY);
float bend = saturate(UV.y)*sqrt(saturate(Wind))*39;
float cross = .21*sin(Seconds*2.4+phase+Pos.z*.006);
return float3((dir*sway+float2(-dir.y,dir.x)*cross)*bend, .083*sway*bend);
""",UV=uv,Pos=world,Seconds=node('Time'),**weather)
    # Keep sunlight on the edges of the willow without a white sheen across the crown.
    if camp and slot == 'Shoots':
        lib.connect_material_property(node('Constant',r=.24),'',u.MaterialProperty.MP_SPECULAR)
    rough = node('Constant',r=.79 if slot=='Bark' else (.73 if camp else .62))
    lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.layout_material_expressions(mat)
    errors = lib.recompile_material(mat)
    assert not errors, errors
    assert assets.save_loaded_asset(mat,False)
    return mat


camp_only = '-CampWillowOnly' in u.SystemLibrary.get_command_line()
if camp_only:
    material('Shoots', camp=True)
else:
    mats = {key:material(key) for key in ('Bark','Shoots')}
if not camp_only and '-WillowMaterialsOnly' not in u.SystemLibrary.get_command_line():
    opts = u.FbxImportUI()
    opts.import_mesh = True
    opts.import_materials = opts.import_textures = opts.import_as_skeletal = False
    data = opts.static_mesh_import_data
    data.combine_meshes = True
    data.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    for flag in ('auto_generate_collision','generate_lightmap_u_vs','build_nanite'):
        data.set_editor_property(flag,False)
    task = u.AssetImportTask()
    task.filename = str(source)
    task.destination_path = dest
    task.destination_name = name
    task.automated = task.replace_existing = task.replace_existing_settings = True
    task.options = opts
    tools.import_asset_tasks([task])
    assert task.imported_object_paths
    tree = assets.load_asset(dest+'/'+name)
    slots = tree.get_editor_property('static_materials')
    assert len(slots)==2
    for i,slot in enumerate(slots):
        tree.set_material(i,mats[str(slot.get_editor_property('material_slot_name'))])
    nanite = tree.get_editor_property('nanite_settings')
    nanite.set_editor_property('enabled',True)
    nanite.set_editor_property('shape_preservation',u.NaniteShapePreservation.PRESERVE_AREA)
    tree.set_editor_property('nanite_settings',nanite)
    bounds = tree.get_bounds()
    u.log(f'BANK_WILLOW {bounds.origin} +/- {bounds.box_extent}')
    assert 320 < bounds.box_extent.z < 475
    assert assets.save_loaded_asset(tree,False)
u.log('BANK_WILLOW_READY')
