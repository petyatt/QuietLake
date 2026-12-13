"""Import the Blender output only into the opt-in SwimLab package."""
import unreal as u
from pathlib import Path
cmd=u.SystemLibrary.get_command_line()
species='Fry' if '-LabFry' in cmd else 'Roach' if '-LabRoach' in cmd else 'Perch'
v5=species!='Perch' or '-LabPerchV5' in cmd
package='PerchV5' if species=='Perch' and v5 else species
src=Path(__file__).resolve().parents[1]/'Saved'/('Lab'+package)
dst='/Game/SwimLab/'+package
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary

def load(filename,options=None):
    task=u.AssetImportTask()
    task.filename=str(src/filename)
    task.destination_path=dst
    task.automated=True
    task.replace_existing=True
    task.save=True
    if options: task.options=options
    tools.import_asset_tasks([task])
    asset=assets.load_asset(dst+'/'+Path(filename).stem)
    if not asset: raise RuntimeError(filename)
    return asset

def texture(kind):
    tex=load('T_Lab'+species+'_'+kind+'.jpg')
    if kind!='Color':
        tex.set_editor_property('srgb',False)
        is_normal=kind=='Normal'
        tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if is_normal else u.TextureCompressionSettings.TC_MASKS)
        if is_normal:tex.set_editor_property('flip_green_channel',True)
    assets.save_loaded_asset(tex)
    return tex

def material(part):
    name='M_Lab'+species+'_'+part
    m=assets.load_asset(dst+'/'+name) if assets.does_asset_exist(dst+'/'+name) else tools.create_asset(name,dst,u.Material,u.MaterialFactoryNew())
    lib.delete_all_material_expressions(m)
    m.set_editor_property('used_with_skeletal_mesh',True)
    m.set_editor_property('two_sided',part in ('Fin','Inside'))
    prop=u.MaterialProperty
    def node(cls,x,y,**props):
        n=lib.create_material_expression(m,getattr(u,'MaterialExpression'+cls),x,y)
        for key,value in props.items(): n.set_editor_property(key,value)
        return n
    def output(n,p,port=''):
        assert lib.connect_material_property(n,port,p)
    def link(a,b,slot,channel=''):
        assert lib.connect_material_expressions(a,channel,b,slot)
    def constant(v,p,y):output(node('Constant',-220,y,r=v),p)
    if part=='Inside' and v5:
        # Two UV sets hold the original linear tissue and tooth colours.
        rg=node('TextureCoordinate',-870,0,coordinate_index=1)
        blue=node('TextureCoordinate',-870,230,coordinate_index=2)
        channel=node('ComponentMask',-620,230,r=True,g=False,b=False,a=False)
        link(blue,channel,'')
        colour=node('AppendVector',-350,0)
        link(rg,colour,'A')
        link(channel,colour,'B')
        output(colour,prop.MP_BASE_COLOR)
        constant(.43,prop.MP_ROUGHNESS,260)
        constant(.31,prop.MP_SPECULAR,410)
    elif part=='Inside':
        # FBX converts Blender UV V to 1-V in Unreal.
        coords=node('TextureCoordinate',-880,230,coordinate_index=1)
        tissue=node('ComponentMask',-580,230,r=False,g=True,b=False,a=False)
        link(coords,tissue,'')
        shade=node('LinearInterpolate',-240,0)
        link(node('Constant3Vector',-520,-180,constant=u.LinearColor(.66,.51,.30,1)),shade,'A')
        link(node('Constant3Vector',-520,20,constant=u.LinearColor(.055,.008,.006,1)),shade,'B')
        link(tissue,shade,'Alpha')
        output(shade,prop.MP_BASE_COLOR)
        constant(.44,prop.MP_ROUGHNESS,260)
    else:
        flank=part=='Scales' and not v5
        if flank:
            repair_uv=node('TextureCoordinate',-1850,300,coordinate_index=2)
            masks=node('TextureCoordinate',-1800,-580,coordinate_index=1)
            weight=node('ComponentMask',-1470,-640,r=True,g=False,b=False,a=False)
            occlusion=node('ComponentMask',-1470,-470,r=False,g=True,b=False,a=False)
            link(masks,weight,'')
            link(masks,occlusion,'')
        def sample(kind,sampler,y):
            def texture_node(x,pos):
                return node('TextureSample',x,pos,texture=textures[kind],sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+sampler))
            if not flank:return texture_node(-830,y)
            # Fade all three PBR maps together using the same skin mask.
            src=texture_node(-1450,2*y-200)
            projected=texture_node(-1450,2*y+90)
            link(repair_uv,projected,'UVs')
            blend=node('LinearInterpolate',-1060,y)
            link(src,blend,'A','RGB')
            link(projected,blend,'B','RGB')
            link(weight,blend,'Alpha')
            return blend
        base=sample('Color','COLOR',0)
        if flank:
            shaded=node('Multiply',-580,-190)
            link(base,shaded,'A')
            link(occlusion,shaded,'B')
            output(shaded,prop.MP_BASE_COLOR)
        else:output(base,prop.MP_BASE_COLOR,'RGB')
        eye=part=='Eye'
        if eye:
            uv=node('TextureCoordinate',-830,-310,coordinate_index=1)
            gloss=node('ComponentMask',-560,-310,r=True,g=False,b=False,a=False)
            link(uv,gloss,'')
        def surface(source,target,p,y,channel=''):
            if not eye:
                output(source,p,channel)
                return
            mix=node('LinearInterpolate',-180,y)
            link(source,mix,'A',channel)
            link(target,mix,'B')
            link(gloss,mix,'Alpha')
            output(mix,p)
        surface(node('Constant',-530,760,r=.42),node('Constant',-360,760,r=.62) if eye else None,prop.MP_SPECULAR,760)
        flat=node('Constant3Vector',-460,1110,constant=u.LinearColor(0,0,1,0)) if eye else None
        surface(sample('Normal','NORMAL',940),flat,prop.MP_NORMAL,980,'' if flank else 'RGB')
        orm=sample('ORM','MASKS',330)
        for port,y,scale,bias,p,value in [('G',310,.48,.17,prop.MP_ROUGHNESS,.14),('B',520,.34,.05,prop.MP_METALLIC,0.)]:
            mul=node('Multiply',-600,y,const_b=scale)
            if flank:
                channel=node('ComponentMask',-830,y,r=False,g=port=='G',b=port=='B',a=False)
                link(orm,channel,'')
                link(channel,mul,'A')
            else:link(orm,mul,'A',port)
            add=node('Add',-440,y,const_b=bias)
            link(mul,add,'A')
            surface(add,node('Constant',-440,y+110,r=value) if eye else None,p,y)
        if part=='Fin':
            m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
            subsurface=node('Multiply',-410,-190,const_b=.38)
            link(base,subsurface,'A','RGB')
            output(subsurface,prop.MP_SUBSURFACE_COLOR)
    lib.recompile_material(m)
    assets.save_loaded_asset(m)
    return m

ui=u.FbxImportUI()
ui.set_editor_property('automated_import_should_detect_type',False)
ui.set_editor_property('import_as_skeletal',True)
ui.set_editor_property('mesh_type_to_import',u.FBXImportType.FBXIT_SKELETAL_MESH)
ui.set_editor_property('import_mesh',True)
for key in ('import_materials','import_textures','import_animations','create_physics_asset'):
    ui.set_editor_property(key,False)
mesh=load('SK_Lab'+species+'.fbx',ui)
assert isinstance(mesh,u.SkeletalMesh)
textures={k:texture(k) for k in ['Color','Normal','ORM']}
mesh.modify()
slots=mesh.get_editor_property('materials')
for i in range(len(slots)):
    slot=slots[i]
    part=str(slot.get_editor_property('imported_material_slot_name'))
    u.log(species.upper()+'_SLOT '+part)
    assert part in ('Scales','Eye','Fin','Inside')
    slot.set_editor_property('material_interface',material(part))
    slots[i]=slot
assert len(slots)==4
mesh.set_editor_property('materials',slots)
for slot in mesh.get_editor_property('materials'):
    assert slot.get_editor_property('material_interface')
assert assets.save_loaded_asset(mesh,False)
assets.save_directory(dst)
u.log('LAB_'+species.upper()+'_READY')
