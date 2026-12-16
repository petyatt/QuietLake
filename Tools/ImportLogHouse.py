"""UnrealEditor-Cmd /Engine/Maps/Entry -ExecutePythonScript=... -RenderOffscreen
-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
"""
import unreal as u
from pathlib import Path
veranda='-VerandaHouse' in u.SystemLibrary.get_command_line()
hipped='-HipHouse' in u.SystemLibrary.get_command_line()
garden='-GardenHouse' in u.SystemLibrary.get_command_line()
assert sum((hipped,veranda,garden))<=1
house='House14' if garden else 'House03' if hipped else 'House02' if veranda else 'House01'
src=Path(__file__).resolve().parents[1]/'Saved'/house
dst='/Game/Village/Lakeside'
folder=dst+'/Log'+('House01' if garden else house)
tools=u.AssetToolsHelpers.get_asset_tools()
assets=u.EditorAssetLibrary
lib=u.MaterialEditingLibrary
editor=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
prop=u.MaterialProperty

def load(file,name,directory,options=None):
    task=u.AssetImportTask()
    task.filename=str(src/file)
    task.destination_path=directory
    task.destination_name=name
    task.automated=task.replace_existing=task.replace_existing_settings=True
    if options:task.options=options
    tools.import_asset_tasks([task])
    item=assets.load_asset(directory+'/'+name)
    assert item and task.imported_object_paths,(file,task.imported_object_paths)
    return item

def make(key):
    title='M_Log'+house+'_'+key
    path=folder+'/'+title
    mat=assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(title,folder,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property('used_with_instanced_static_meshes',True)
    lib.delete_all_material_expressions(mat)
    def node(cls,**props):
        n=lib.create_material_expression(mat,getattr(u,'MaterialExpression'+cls))
        for k,v in props.items():n.set_editor_property(k,v)
        return n
    def custom(code,dim,**inputs):
        n=node('Custom',code=code,description=house+' | '+key,output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
        names=[]
        for label in inputs:
            a=u.CustomInput()
            a.set_editor_property('input_name',label)
            names.append(a)
        n.set_editor_property('inputs',names)
        for label,value in inputs.items():assert lib.connect_material_expressions(value,'',n,label)
        return n
    def texture(suffix,normal):
        tex=load(key+'_'+suffix+'.png','T_Log'+house+'_'+key+'_'+suffix,folder)
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if normal else u.TextureCompressionSettings.TC_BC7)
        tex.set_editor_property('srgb',not normal)
        tex.set_editor_property('flip_green_channel',False)
        tex.set_editor_property('never_stream',False)
        if not normal:tex.set_editor_property('compression_no_alpha',False)
        assert assets.save_loaded_asset(tex,only_if_is_dirty=False)
        return node('TextureObject',texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_COLOR)
    uv,rg,bt=[node('TextureCoordinate',coordinate_index=j) for j in range(3)]
    # Compute derivatives before tile wrap to avoid bright lines at UV seams.
    if key=='Logs':
        address='float2 P = Coord; float scaleUV=1.0;'
    else:
        pad=16/(2048 if key=='Detail' else 4096)
        address=f"""
float quad=min(3.0,round(Tag.y*8.0));
float scaleUV=0.5-2*{pad};
float2 P=frac(Coord)*scaleUV+{pad}+.5*float2(fmod(quad,2.0),floor(.5*quad));
"""
    sample=address+"""
float4 v=Texture2DSampleGrad(Tex,TexSampler,P,ddx(Coord)*scaleUV,ddy(Coord)*scaleUV);
"""
    surface=custom(sample+'return v;',4,Coord=uv,Tag=bt,Tex=texture('Surface',False))
    normal=custom(sample+"""
float2 xy=(v.rg*2-1)*.72;
if (Tag.y>.43) xy=0;
return float3(xy,sqrt(saturate(1-dot(xy,xy))));
""",3,Coord=uv,Tag=bt,Tex=texture('N',True))
    base=custom('return float3(RedGreen,Tag.x)*(Tag.y>.43 ? float3(1,1,1) : Albedo.rgb);',3,Albedo=surface,RedGreen=rg,Tag=bt)
    rough=custom('return Tag.y>.43 ? (Tag.y>.56 ? .49 : .78) : Albedo.a;',1,Albedo=surface,Tag=bt)
    metallic='return Tag.y>.56 ? .65 : 0;'
    if hipped and key=='Cladding':
        metallic='return abs(Tag.y-.25)<.02 ? .38 : 0;'
    metal=custom(metallic,1,Tag=bt)
    for n,p in ((base,prop.MP_BASE_COLOR),(rough,prop.MP_ROUGHNESS),(normal,prop.MP_NORMAL),(metal,prop.MP_METALLIC)):
        assert lib.connect_material_property(n,'',p)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert assets.save_loaded_asset(mat,only_if_is_dirty=False)
    return mat

scans = dst + '/ScannedWood'
# Logs can vary independently. The cladding atlas must match each original roof.
log_styles = (1, 2, 3, 2, 3, 1, 3, 2, 1, 3, 2, 1, 2, 3)


def scanned_materials(name):
    if name.startswith('SM_Yard'):
        # House scans occupy the same UV slots. Keep the sawn ends on yard logs.
        paths = {'Cladding': 'M_LogScan01_Cladding'}
        if name in ('SM_YardWell','SM_YardStack','SM_YardWoodshed'):
            paths.update(Logs='M_LogScan03_Logs', Detail='M_YardCut')
        return {k: assets.load_asset(scans+'/'+mat) for k,mat in paths.items()
                if assets.does_asset_exist(scans+'/'+mat)}
    if not name.startswith('SM_LogHouse'):
        return {}
    n = int(name[-2:])
    styles = {'Logs': log_styles[n-1], 'Cladding': n if n in (2,3) else 1}
    result = {}
    for key, style in styles.items():
        path = f'{scans}/M_LogScan{style:02}_{key}'
        if assets.does_asset_exist(path):
            result[key] = assets.load_asset(path)
            assert result[key], path
    return result


def import_scans():
    global house, hipped, folder, src
    root = src.parent / 'ScannedWood'
    folder = scans
    for i in (1,2,3):
        src = root / f'House{i:02}'
        house = f'Scan{i:02}'
        hipped = i == 3
        for key in ('Logs', 'Cladding'):
            make(key)
    # Validate every target before writing mesh assignments. No geometry reimport.
    assignments = []
    for i in range(1, len(log_styles)+1):
        name = f'SM_LogHouse{i:02}'
        mesh = assets.load_asset(dst+'/'+name)
        mats = scanned_materials(name)
        assert mesh and len(mats) == 2 and editor.get_num_uv_channels(mesh,0) == 3, name
        slots = mesh.get_editor_property('static_materials')
        keys = [str(s.get_editor_property('material_slot_name')) for s in slots]
        assert 'Logs' in keys and 'Cladding' in keys, (name, keys)
        for j, key in enumerate(keys):
            if key in mats:
                current = mesh.get_material(j).get_path_name()
                assert current.startswith((dst+'/LogHouse', scans+'/')), current
        assignments.append((mesh, keys, mats))
    for mesh, keys, mats in assignments:
        changed = False
        for key, mat in mats.items():
            slot = keys.index(key)
            if mesh.get_material(slot) != mat:
                mesh.set_material(slot, mat)
                changed = True
            assert mesh.get_material(slot) == mat
        if changed:
            assert assets.save_loaded_asset(mesh, only_if_is_dirty=False)
        u.log(f'SCANNED_HOUSE {mesh.get_name()} {mats["Logs"].get_name()} {mats["Cladding"].get_name()}')


def import_mesh(name,shared=False):
    geom_only=shared or garden or '-HouseMeshOnly' in u.SystemLibrary.get_command_line()
    base=dst+'/LogHouse01/M_LogHouse01_' if shared or garden else folder+'/M_Log'+house+'_'
    mats={k:assets.load_asset(base+k) if geom_only else make(k)
          for k in ('Logs','Cladding','Detail')}
    mats.update(scanned_materials(name))
    assert all(mats.values())
    opt=u.FbxImportUI()
    opt.import_mesh=True
    opt.import_materials=opt.import_textures=opt.import_as_skeletal=False
    settings=opt.static_mesh_import_data
    settings.combine_meshes=True
    for k in ('auto_generate_collision','generate_lightmap_u_vs','build_nanite'):
        settings.set_editor_property(k,False)
    settings.set_editor_property('one_convex_hull_per_ucx',True)
    settings.set_editor_property('normal_import_method',u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    mesh=load(name+'.fbx',name,dst,opt)
    materials=mesh.get_editor_property('static_materials')
    assert 1<=len(materials)<=3 if shared else len(materials)==3
    for i,slot in enumerate(materials):
        key=str(slot.get_editor_property('material_slot_name'))
        u.log(f'LOG_HOUSE_SLOT {i} {key}')
        mesh.set_material(i,mats[key])
    body=mesh.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag',u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    count=editor.get_convex_collision_count(mesh)
    b=mesh.get_bounds()
    u.log(f'LOG_HOUSE_BOUNDS {b.origin} +/- {b.box_extent}, convex {count}')
    if shared:
        assert count>0 and b.box_extent.z>25
    elif hipped:
        assert 445<b.box_extent.x<465 and 390<b.box_extent.y<411 and 310<b.box_extent.z<324
    elif veranda:
        assert 405<b.box_extent.x<423 and 377<b.box_extent.y<397 and 323<b.box_extent.z<333
    else:
        assert 410<b.box_extent.x<425 and 280<b.box_extent.z<295
    if not shared:assert count==12
    lod=u.StaticMeshReductionOptions()
    lod.set_editor_property('auto_compute_lod_screen_size',False)
    lod.set_editor_property('reduction_settings',[u.StaticMeshReductionSettings(percent_triangles=f,screen_size=z)
        for f,z in [(1.,1.),(.38,.42),(.12,.18),(.035,.069)]])
    assert editor.set_lods(mesh,lod)==4
    # Auto-reduced LODs have render buffers but no source MeshDescription.
    # Check their UV count in the Unreal render data test.
    assert editor.get_num_uv_channels(mesh,0)==3
    for i in range(4):
        assert mesh.get_num_vertices(i)>0
        u.log(f'LOG_HOUSE_LOD {i} vertices {mesh.get_num_vertices(i)}')
    assert assets.save_loaded_asset(mesh,only_if_is_dirty=False)
    u.log('VILLAGE_IMPORTED '+name)

def main():
    global src
    args=u.SystemLibrary.get_command_line()
    if '-ScannedWood' in args:
        import_scans()
    elif '-VillageHouses' in args or '-VillageYards' in args:
        src=src.parent/'VillageModels'
        if '-VillageHouses' in args:
            for n in range(4,14):
                if '-HouseNumber=' not in args or ('-HouseNumber=%d'%n) in args.split():
                    import_mesh('SM_LogHouse%02d'%n,True)
        if '-VillageYards' in args:
            for file in sorted(src.glob('SM_Yard*.fbx')):import_mesh(file.stem,True)
    elif '-LawnOnly' not in args:
        import_mesh('SM_Log'+house)
    if '-RefreshVillageLawn' in u.SystemLibrary.get_command_line():
        path='/Game/Biomes/T_VillageLawnCoverage'
        biomes=u.LakeBiomeLibrary
        u.log(biomes.build_biome_map(path,biomes.village_lawn_map_rect(),1024,640,True))
        assert assets.save_asset(path,only_if_is_dirty=False)
    u.log('LOG_HOUSE_READY')
try: main()
finally: u.SystemLibrary.quit_editor()
