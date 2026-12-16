"""Build separate night-ready copies without touching the authored daytime house materials.
Run in the QuietLake editor via py Tools/BuildVillageLights.py.
"""
import unreal as u
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
prop = u.MaterialProperty
folder = '/Game/Village/Power'
assets.make_directory(folder)

def node(mat, cls, **props):
    n = lib.create_material_expression(mat, getattr(u,'MaterialExpression'+cls))
    for k,v in props.items():
        n.set_editor_property(k,v)
    return n

def glow(mat, code, **sources):
    sources['Glow'] = node(mat,'VectorParameter',parameter_name='WindowLight',
                           default_value=u.LinearColor(0,0,0,1))
    n = node(mat,'Custom',code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for key in sources:
        i=u.CustomInput()
        i.set_editor_property('input_name',key)
        inputs.append(i)
    n.set_editor_property('inputs', inputs)
    for k,val in sources.items():
        assert lib.connect_material_expressions(val,'',n,k)
    assert lib.connect_material_property(n,'',prop.MP_EMISSIVE_COLOR)
    mat.set_editor_property('used_with_instanced_static_meshes', True)
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assert assets.save_loaded_asset(mat,only_if_is_dirty=False)
    u.log('LIGHT_MATERIAL '+mat.get_path_name())

for i in range(1,4):
    path = folder + '/M_Window%02d'%i
    if assets.does_asset_exist(path):
        continue
    base='/Game/Village/Lakeside/LogHouse%02d/M_LogHouse%02d_Detail'%(i,i)
    m=assets.duplicate_asset(base,path)
    assert m
    # Tag.y = 3/8 only for glazing in the Detail slot of the authored houses.
    glow(m, """
float2 p = saturate(UV);
float edge = smoothstep(0.0,0.065,min(min(p.x,1-p.x),min(p.y,1-p.y)));
float blinds = 0.82+0.08*cos(p.x*39.5)+0.04*cos(p.x*81.0+1.6);
float lamp = 0.4+0.6*saturate(1.0-length((p-float2(0.62,0.63))*1.35));
return Glow.rgb * (abs(Tag.y-0.375)<0.025 ? edge*lamp*blinds : 0);
""", UV=node(m,'TextureCoordinate',coordinate_index=0), Tag=node(m,'TextureCoordinate',coordinate_index=2))
if not assets.does_asset_exist(folder+'/M_Porcelain'):
    m = tools.create_asset('M_Porcelain',folder,u.Material,u.MaterialFactoryNew())
    c = node(m,'Constant3Vector',constant=u.LinearColor(0.58,0.59,0.49,1))
    assert lib.connect_material_property(c,'',prop.MP_BASE_COLOR)
    glow(m,'return Glow.rgb;')
for asset in ('M_Window01', 'M_Window02', 'M_Window03', 'M_Porcelain'):
    m = u.load_asset(folder+'/'+asset)
    if not m.get_editor_property('used_with_instanced_static_meshes'):
        m.set_editor_property('used_with_instanced_static_meshes', True)
        lib.recompile_material(m)
        assert assets.save_loaded_asset(m,only_if_is_dirty=False)
u.log('LIGHT_MATERIALS_READY')
