"""Run after WillowSprays.py with UnrealEditor -ExecCmds="py .../BuildWillow.py".
Build only the willow prototype. The source alder and all other wind assets are untouched.
"""
from pathlib import Path
import traceback
import unreal as u

ROOT = Path(__file__).resolve().parents[1]
PV = '/Game/Plants/PV/'
FOLDER = PV+'Willow'
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary


def material():
    name = 'M_WillowSpray'
    if assets.does_asset_exist(FOLDER+'/'+name):
        m = u.load_asset(FOLDER+'/'+name)
        lib.delete_all_material_expressions(m)
    else:
        m = tools.create_asset(name, FOLDER, u.Material, u.MaterialFactoryNew())
    for flag in ['two_sided','used_with_nanite','used_with_voxels','used_with_nanite_assemblies',
                 'used_with_skeletal_mesh','used_with_instanced_static_meshes']:
        m.set_editor_property(flag, True)
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    uv = lib.create_material_expression(m, u.MaterialExpressionTextureCoordinate)
    for prop, code in [
        ('BASE_COLOR', 'float vein=1.0+0.14*smoothstep(.4,.49,.5-abs(UV.y-.5)); return UV.x<.1 ? float3(.107,.068,.023) : vein*lerp(float3(.037,.082,.018),float3(.185,.26,.088),UV.x);'),
        ('SUBSURFACE_COLOR','return UV.x<.1 ? float3(0,0,0) : float3(.16,.235,.07);')]:
        node = lib.create_material_expression(m, u.MaterialExpressionCustom)
        arg=u.CustomInput()
        arg.set_editor_property('input_name','UV')
        node.set_editor_property('inputs',[arg])
        node.set_editor_property('code',code)
        node.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
        assert lib.connect_material_expressions(uv,'',node,'UV')
        assert lib.connect_material_property(node,'',getattr(u.MaterialProperty,'MP_'+prop))
    rough=lib.create_material_expression(m,u.MaterialExpressionConstant)
    rough.set_editor_property('r',.67)
    lib.connect_material_property(rough,'',u.MaterialProperty.MP_ROUGHNESS)
    lib.layout_material_expressions(m)
    if lib.recompile_material(m):
        raise RuntimeError('Willow material did not compile')
    assert assets.save_loaded_asset(m,False)
    return m


def spray(i, mat):
    name = 'SM_WillowSpray'+str(i)
    path = FOLDER+'/'+name
    if not assets.does_asset_exist(path):
        task=u.AssetImportTask()
        task.filename=str(ROOT/'Saved'/'Willow'/(name+'.fbx'))
        task.destination_path=FOLDER
        task.destination_name=name
        task.automated=True
        opts=u.FbxImportUI()
        opts.import_mesh=True
        opts.import_materials=opts.import_textures=opts.import_as_skeletal=False
        data=opts.get_editor_property('static_mesh_import_data')
        data.set_editor_property('combine_meshes',True)
        data.set_editor_property('auto_generate_collision',False)
        data.set_editor_property('generate_lightmap_u_vs',False)
        task.options=opts
        tools.import_asset_tasks([task])
    mesh=u.load_asset(path)
    mesh.set_material(0,mat)
    assert assets.save_loaded_asset(mesh,False)
    u.log('WILLOW spray '+str(mesh.get_bounds()))
    return mesh


def tune(settings, key, **values):
    obj=settings.get_editor_property(key)
    for field,value in values.items():
        obj.set_editor_property(field,value)
    settings.set_editor_property(key,obj)


def configure():
    mat=material()
    twigs=[spray(i,mat) for i in (1,2,3)]
    path=PV+'PV_Willow_A'
    asset=u.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(PV+'PV_Alder_A',path)
    graph=u.get_editor_subsystem(u.ProceduralVegetationEditorSubsystem).get_graph(asset)
    changed=set()
    for n in graph.get_editor_property('nodes'):
        s=n.get_settings()
        cls=s.get_class().get_name()
        if n.get_name()=='ProceduralVegetationGrower_0':
            p=s.get_editor_property('grower_params')
            tune(p,'trunk_growth',incremental_radius=.0047, branch_scale=1.25)
            tune(p,'phyllotaxy',axil_angle=53.)
            p.set_editor_property('random_seed',6743)
            s.set_editor_property('grower_params',p)
        elif cls=='PVGravitySettings':
            tune(s,'gravity_settings',gravity=.68,angle_correction=.22)
        elif cls=='PVFoliagePaletteSettings':
            items=list(s.get_editor_property('foliage_infos'))[:3]
            for item,mesh in zip(items,twigs):
                item.set_editor_property('mesh',mesh)
            s.set_editor_property('foliage_infos',items)
        elif cls=='PVFoliageDistributorSettings':
            p=s.get_editor_property('hormone_based_settings')
            tune(p,'distribution_settings',instance_spacing=.36,ethylene_threshold=.94)
            tune(p,'scale_settings',base_scale=1.57,random_scale_min=.74,random_scale_max=1.22)
            s.set_editor_property('hormone_based_settings',p)
            v=s.get_editor_property('vector_settings')
            v.import_text('(AimVectorSettings=(bAutoAlignEnd=False,AimVectors=((bAffectTip=True,Vector2=AxisAim,Vector2Axis=(X=0,Y=0,Z=-1),Vector2Strength=0.84))),FaceVectorSettings=(bAutoAlignEnd=False,FaceVectors=((bAffectTip=True,Vector2=Branch))))')
            s.set_editor_property('vector_settings',v)
            u.log('WILLOW aim '+v.export_text())
        else:
            continue
        changed.add(cls)
    assert len(changed)==4,changed
    assert assets.save_loaded_asset(asset,False)
    u.log('WILLOW configured '+str(changed))


try:
    configure()
    # Use the same async PVE exporter as the forest; select only this tree before its first tick.
    import runpy
    export=runpy.run_path(str(ROOT/'Tools'/'ExportWindTrees.py'))
    export['SPECIES'][:]=[('Willow_A','SK_PV_Willow_A_Wind','DA_Wind_Willow')]
except Exception:
    u.log_error('WILLOW '+traceback.format_exc())
    u.SystemLibrary.quit_editor()
