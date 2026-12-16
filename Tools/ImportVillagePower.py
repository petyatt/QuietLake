"""Import BuildVillagePower.py outputs in an empty UE editor with
-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False.
The window and lantern materials belong to BuildVillageLights.py.
"""
from pathlib import Path
import unreal as u

src = Path(__file__).resolve().parents[1]/'Saved/VillagePower'
dst = '/Game/Village/Power'
scans = '/Game/Village/Lakeside/'
tools = u.AssetToolsHelpers.get_asset_tools()
assets = u.EditorAssetLibrary
lib = u.MaterialEditingLibrary
prop = u.MaterialProperty
editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)

def save(obj):
    assert assets.save_loaded_asset(obj,only_if_is_dirty=False),obj

def load(name,ext='.fbx',options=None):
    task=u.AssetImportTask()
    task.filename=str(src/(name+ext))
    task.destination_path=dst
    task.destination_name=name
    task.automated=task.replace_existing=task.replace_existing_settings=True
    if options:task.options=options
    tools.import_asset_tasks([task])
    item=assets.load_asset(dst+'/'+name)
    assert item and task.imported_object_paths,(name,task.imported_object_paths)
    return item

def build_material(name):
    path=dst+'/'+name
    m=assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(name,dst,u.Material,u.MaterialFactoryNew())
    m.set_editor_property('used_with_instanced_static_meshes',True)
    lib.delete_all_material_expressions(m)
    def node(cls,**properties):
        obj=lib.create_material_expression(m,getattr(u,'MaterialExpression'+cls))
        for k,v in properties.items():obj.set_editor_property(k,v)
        return obj
    def custom(code,n,**inputs):
        out=node('Custom',code=code,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(n)))
        params=[]
        for key in inputs:
            a=u.CustomInput()
            a.set_editor_property('input_name',key)
            params.append(a)
        out.set_editor_property('inputs',params)
        for k,v in inputs.items():assert lib.connect_material_expressions(v,'',out,k)
        return out
    def link(n,p):
        assert lib.connect_material_property(n,'',p)
    def sample(kind):
        tex=assets.load_asset(scans+'RoofScans/T_'+kind+'_Base')
        assert tex
        return node('TextureSample',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    uv=node('TextureCoordinate',coordinate_index=0)
    if name=='M_PoleHardware':
        rg=node('TextureCoordinate',coordinate_index=1)
        bt=node('TextureCoordinate',coordinate_index=2)
        link(custom("""
float3 c=float3(RG,Tag.x);
float k=round(Tag.y*8);
float3 zinc=clamp(.37+(Zn.rgb-.52)*1.36,.085,.88);
float oxidation=saturate((Rust.r-Rust.b)*4.5);
float3 oxide=Rust.rgb*float3(.82,.51,.31);
if(k==0) return c*(.53+Rust.rgb*2.9);
if(k==1) return lerp(c*zinc,oxide,smoothstep(.52,.93,oxidation)*.31);
if(k==4) return c*clamp(.235+dot(Stone.rgb,float3(.8,1.7,.4)),.27,1.12);
if(k==5) {
    float3 paint=c*(.51+.17*zinc)*clamp(.98+(Rust.g-.16)*1.8-.22*oxidation,.5,1.27);
    return lerp(paint,oxide,smoothstep(.52,.98,oxidation)*.78);
}
return c;""",3,RG=rg,Tag=bt,Zn=sample('galvanized_sheet_metal'),
            Rust=sample('rusty_metal_sheet'),Stone=sample('concrete_moss')),prop.MP_BASE_COLOR)
        link(custom('float k=round(Tag.y*8);return (k<2)?.64:((k==5)?.23:0);',1,Tag=bt),prop.MP_METALLIC)
        link(custom('float k=round(Tag.y*8);return (k==2||k==6)?.23:((k==4)?.88:.54);',1,Tag=bt),prop.MP_ROUGHNESS)
    elif name=='M_KioskFence':
        m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
        m.set_editor_property('two_sided',True)
        link(node('Constant3Vector',constant=u.LinearColor(.086,.082,.074,1)),prop.MP_BASE_COLOR)
        link(custom("""
float2 d=abs(frac(UV+.5)-.5);
float2 w=fwidth(UV);
return (min(d.x,d.y)<.031 && max(w.x,w.y)<.46)?1:0;""",1,UV=uv),prop.MP_OPACITY_MASK)
    else:
        link(node('Constant3Vector',constant=u.LinearColor(.009,.007,.006,1)),prop.MP_BASE_COLOR)
        # UV.x is zero at both attachments. All conductors in one span share phase.
        wind=node('VectorParameter',parameter_name='Breeze',default_value=u.LinearColor(0,0,0,0))
        link(custom("""
float a=TimeSec*1.77+UV.y;
float sway=2.6*sin(a)+.83*sin(a*1.63+.72);
return UV.x * float3(Breeze.xy*sway,.37*length(Breeze.xy)*sin(a*.82));""",
                 3,UV=uv,Breeze=wind,TimeSec=node('Time')),prop.MP_WORLD_POSITION_OFFSET)
    lib.layout_material_expressions(m)
    lib.recompile_material(m)
    save(m)
    return m

def import_mesh(name,materials,hulls):
    opt=u.FbxImportUI()
    opt.import_mesh=True
    opt.import_materials=opt.import_textures=opt.import_as_skeletal=False
    settings=opt.static_mesh_import_data
    settings.combine_meshes=True
    for k in ('auto_generate_collision','generate_lightmap_u_vs','build_nanite'):
        settings.set_editor_property(k,False)
    settings.set_editor_property('one_convex_hull_per_ucx',True)
    settings.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh=load('SM_'+name,options=opt)
    slots=mesh.get_editor_property('static_materials')
    for i,slot in enumerate(slots):
        key=str(slot.get_editor_property('material_slot_name'))
        mesh.set_material(i,materials[key])
    mesh.get_editor_property('body_setup').set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    count=editor.get_convex_collision_count(mesh)
    assert count==hulls,(name,count)
    lod=u.StaticMeshReductionOptions()
    lod.set_editor_property('auto_compute_lod_screen_size',False)
    lod.set_editor_property('reduction_settings',[u.StaticMeshReductionSettings(percent_triangles=f,screen_size=z)
        for f,z in [(1.,1.),(.57,.163),(.29,.061)]])
    assert editor.set_lods(mesh,lod)==3
    assert editor.get_num_uv_channels(mesh,0)==3
    save(mesh)
    u.log(f'GRID_MESH {name} {count} hulls {mesh.get_bounds().box_extent}')

def main():
    materials={'Hardware':build_material('M_PoleHardware'), 'MeshFence':build_material('M_KioskFence'),
               'Timber':assets.load_asset(scans+'ScannedWood/M_LogScan01_Logs'),
               'Globe':assets.load_asset(dst+'/M_Porcelain')}
    assert all(materials.values())
    build_material('M_OverheadLine')
    if '-GridMaterialsOnly' in u.SystemLibrary.get_command_line():
        u.log('GRID_MATERIALS_READY')
        return
    for name in ('LinePole','FeederPole','BranchArm','VergeLamp','ServiceTap','Gooseneck','GableStand','RoofSeal','TransformerKiosk'):
        import_mesh(name,materials,{'LinePole':2,'FeederPole':2,'TransformerKiosk':13}.get(name,0))
    hum=load('A_KioskHum','.wav')
    hum.set_editor_property('looping',True)
    save(hum)
    u.log('GRID_IMPORT_READY')

main()
