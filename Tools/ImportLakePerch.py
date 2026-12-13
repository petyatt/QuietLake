"""Run with UnrealEditor-Cmd -ExecutePythonScript after PrepareLakePerch.py.
Use -RenderOffscreen -ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=False
"""
import sys
from pathlib import Path
from string import Template
import unreal as u
sys.path.insert(0, str(Path(__file__).resolve().parent))
import FishLook
from FishSpine import BEND

roach = '-LabRoach' in u.SystemLibrary.get_command_line()
fry = '-LabFry' in u.SystemLibrary.get_command_line()
species = 'Fry' if fry else 'Roach' if roach else 'Perch'
package = 'PerchV5' if species=='Perch' else species
src = Path(__file__).resolve().parents[1] / 'Saved' / ('Lake'+species)
dst = '/Game/Fish/' + package
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
prop = u.MaterialProperty

# Roach was scanned with closed lips. Perch starts with a fully open mouth.
# The hinge coordinates are fractions of length relative to the lip.
rig = dict(jaw='.053,-.0178', shoulder='.20,.0765', sweep='-.07+.15*FS+.20*FP*sin(beat)',
           closure='-lerp((3.2+3*Hook)*pump+1.6*Hook,17.,Take)') if roach else dict(
           jaw='.0885,-.0085', shoulder='.2535,.0845', sweep='-.38+.16*FS+.22*FP*sin(beat)',
           closure='(34.5 - (3.8+5*Hook)*pump - 2.3*Hook)*(1-Take)')
if fry:
    rig = dict(jaw='.053,-.0133', shoulder='.20,.0545', sweep='-.21+.12*FS+.14*FP*sin(beat)',
               closure='-(3.0*pump)')
# Keep respiratory and fin phases independent of changes in tail beat frequency.
SWIM = Template("""
float uSpine = saturate(LP.x / Len);
float side = Len * (A * pow(uSpine,1.7) * sin(uSpine*5.5-T*R+Ph)
                    + C * uSpine * (uSpine-.8));
float3 fin = 0;
float signY = LP.y < 0 ? -1 : 1;
float breath = T*(5.3 + Tone*.45) + 9*Tone;
float beat = T*FR + Tone*13 + signY*.28;
if (Lips.x + Lips.y > .0001) {
    float pump = .5-.5*cos(breath);
    float close = radians($closure);
    float2 arm = LP.xz - float2($jaw)*Len;
    float2 tangent = float2(arm.y,-arm.x);
    fin.xz += Lips.x*((cos(close)-1)*arm + sin(close)*tangent);
    fin.xz += Lips.y*((cos(-.22*close)-1)*arm + sin(-.22*close)*tangent);
}
fin.y += GP.x * signY * Len * (.005+.004*Hook) * (.5-.5*cos(breath-1.85));
if (GP.y > .0001) {
    float2 arm = LP.xy - float2($shoulder*signY)*Len;
    float angle = signY * ($sweep);
    fin.xy += GP.y*((cos(angle)-1)*arm + sin(angle)*float2(-arm.y,arm.x));
    fin.z += GP.y*Len*.018*FP*cos(beat);
}
float fold = saturate((1-FS)*.6);
fin += Fins.x*Len*float3(.043*fold, .004*sin(beat-uSpine*9), -.026*fold);
fin += Fins.y*Len*(uSpine>.81 ? float3(0,.028*FP*sin(beat*1.3),0)
                               : float3(.02*fold,.009*FP*cos(beat),.02*fold));
if (FD>.5) fin.yz += (GP.y+Fins.x+Fins.y)*LP.yz;
""").substitute(rig) + ('return fin + float3(0,side,0);' if fry else BEND)


def material():
    path = dst + '/M_Lake' + species
    mat = (assets.load_asset(path) if assets.does_asset_exist(path)
           else tools.create_asset('M_Lake'+species, dst, u.Material, u.MaterialFactoryNew()))
    lib.delete_all_material_expressions(mat)
    mat.set_editor_property('two_sided', True)
    if fry:
        mat.set_editor_property('used_with_instanced_static_meshes', True)

    def node(cls, **params):
        n = lib.create_material_expression(mat, getattr(u, 'MaterialExpression' + cls))
        for k, v in params.items():
            n.set_editor_property(k, v)
        return n

    def shader(code, n, **inputs):
        kind = getattr(u.CustomMaterialOutputType, 'CMOT_FLOAT' + str(n))
        return FishLook._custom(mat, code, [(k,v,'') for k,v in inputs.items()], kind)

    def sample(name, kind):
        tex = assets.load_asset(f'/Game/SwimLab/{package}/T_Lab{species}_' + name)
        assert tex
        return node('TextureSample', texture=tex, sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+kind))

    uv = [node('TextureCoordinate', coordinate_index=i) for i in range(1,6)]
    keys = 'R A Ph Len C Y1 P1 Y2 P2 Y3 P3 Y4 P4 FP FS FR FD Tone Hook Take'.split()
    params = {key: node('ScalarParameter', parameter_name='Fish_'+key, use_custom_primitive_data=True,
                        primitive_data_index=i, default_value=30. if key == 'Len' else 0.)
              for i,key in enumerate(keys)}
    if fry:
        # One draw per shoal, with a distinct phase and glint per instance.
        seed = node('PerInstanceRandom')
        params['Tone'] = shader('return 2*Seed-1;', 1, Seed=seed)
        params['Ph'] = shader('return Phase + 6.283185*Seed;', 1, Seed=seed, Phase=params['Ph'])
    wave = shader(SWIM, 3, LP=node('LocalPosition'), T=node('Time'), Lips=uv[2], GP=uv[3], Fins=uv[4], **params)
    space = u.MaterialVectorCoordTransformSource
    world = node('Transform', transform_source_type=space.TRANSFORMSOURCE_INSTANCE if fry else space.TRANSFORMSOURCE_LOCAL,
                 transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert lib.connect_material_expressions(wave, '', world, '')
    assert lib.connect_material_property(world, '', prop.MP_WORLD_POSITION_OFFSET)
    tint = '.055,.018,-.06' if fry else '.068,.025,-.046' if roach else '.135,.045,-.09'
    colour = shader(f"""
        int part = (int)round(B.y*4);
        if (part == 1) return float3(RG.xy,B.x);
        float3 tint = 1+Tone*float3({tint});
        return Base.rgb*(part==3 ? float3(1,1,1) : tint);
    """, 3, RG=uv[0], B=uv[1], Base=sample('Color','COLOR'), Tone=params['Tone'])
    orm = sample('ORM','MASKS')
    eyes = 'int part=(int)round(B.y*4); float eye=part==3 ? RG.x : 0; '
    rough = shader(eyes+'return part==1 ? .43 : lerp(ORM.g*.48+.17,.14,eye);', 1, RG=uv[0], B=uv[1], ORM=orm)
    metal = shader(eyes+'return part==1 ? 0 : lerp(ORM.b*.34+.05,0,eye);', 1, RG=uv[0], B=uv[1], ORM=orm)
    normal = shader(eyes+'return lerp(Map.rgb,float3(0,0,1),part==1 ? 1 : eye);', 3,
                    RG=uv[0], B=uv[1], Map=sample('Normal','NORMAL'))
    assert lib.connect_material_property(normal, '', prop.MP_NORMAL)
    assert lib.connect_material_property(metal, '', prop.MP_METALLIC)
    FishLook.apply(mat, colour, '', rough, '')
    lib.layout_material_expressions(mat)
    lib.recompile_material(mat)
    assets.save_loaded_asset(mat)
    return mat


mat = material()
task = u.AssetImportTask()
task.filename = str(src / f'SM_Lake{species}_LOD0.fbx')
task.destination_path = dst
task.destination_name = 'SM_Lake'+species
task.automated = task.replace_existing = task.save = True
options = u.FbxImportUI()
options.import_mesh = True
options.import_materials = options.import_textures = options.import_as_skeletal = False
sm = options.static_mesh_import_data
sm.combine_meshes = True
sm.auto_generate_collision = False
sm.set_editor_property('generate_lightmap_u_vs', False)
task.options = options
tools.import_asset_tasks([task])
mesh = assets.load_asset(dst + '/SM_Lake'+species)
assert mesh and task.imported_object_paths
sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
mesh.set_material(0, mat)
for i in range(1,4):
    assert sub.import_lod(mesh, i, str(src / f'SM_Lake{species}_LOD{i}.fbx')) == i
assert sub.get_lod_count(mesh) == 4
assert sub.set_lod_screen_sizes(mesh, [1., .32, .11, .04] if fry else [1., .52, .15, .045])
mesh.set_material(0, mat)
assets.save_loaded_asset(mesh)
b = mesh.get_bounds()
u.log(f'{species.upper()}_BOUNDS {b.origin} {b.box_extent}')
for i in range(4):
    u.log(f'{species.upper()}_LOD {i}: {mesh.get_num_vertices(i)} vertices {sub.get_num_uv_channels(mesh,i)} UV sets')
    assert sub.get_num_uv_channels(mesh,i) >= 6
assert abs(b.box_extent.x - 15.) < .02 and abs(b.origin.x - 15.) < .02
assert len(mesh.get_editor_property('static_materials')) == 1
u.log(species.upper()+'_READY')
