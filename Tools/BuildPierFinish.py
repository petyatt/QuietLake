"""Build only the pier finishes. Run with UnrealEditor-Cmd -run=pythonscript -AllowCommandletRendering -script=.../Tools/BuildPierFinish.py."""
import unreal as ue

ROOT = '/Game/Village/Lakeside/'
DEST = ROOT + 'Pier'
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
        texture = assets.load_asset(ROOT + path)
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
        ue.log('PIER_DESIGN saved ' + self.mat.get_path_name())


def deck():
    g = Finish('M_SeasonedPier')
    atlas = 'Textures/T_Pier_'
    # Deck origin is at walking height. Pilings get a tide mark around 85 cm below it.
    local = g.node('LocalPosition')
    damp = g.code('return 1.-smoothstep(-72.,-21.,P.z + (A.r-.3)*23.);', 1,
                  P=local, A=g.sample(atlas+'Base'))
    c = g.code('return pow(max(A.rgb,.001),1.28)*float3(.52,.51,.50)*lerp(1.,float3(.27,.28,.20),Wet);',
               A=g.sample(atlas+'Base'), Wet=damp)
    r = g.code('return clamp(R.r*.8+.16-.3*Wet,.22,.95);', 1,
               R=g.sample(atlas+'Rough',sampler.SAMPLERTYPE_LINEAR_GRAYSCALE), Wet=damp)
    g.save(c, g.sample(atlas+'Normal',sampler.SAMPLERTYPE_NORMAL), r)


def timber():
    g = Finish('M_SkiffTimber')
    scan = 'ScannedWood/T_LogScan03_Logs_'
    s = g.sample(scan+'Surface')
    v = g.node('VertexColor')
    # Mesh colours are linear stains. Vertex alpha tags painted planking only.
    color = g.code("""
float grain = dot(T.rgb,float3(.34,.51,.15));
float3 wood = lerp(T.rgb,grain.xxx,.55)*C.rgb*2.12;
float chipped = smoothstep(.115,.222,grain);
float3 paint = float3(.031,.073,.076)*(.44+grain*4.1);
return lerp(wood,paint,Coat*(1.-chipped)*.92);
""", T=s,C=v,Coat=(v,'A'))
    g.save(color, g.sample(scan+'N',sampler.SAMPLERTYPE_NORMAL),
           g.code('return clamp(.57+S.r*.87,.58,.91);',1,S=s))


def trail():
    g = Finish('M_PierTrail')
    uv = g.node('TextureCoordinate',coordinate_index=0)
    # UV is measured in metres, across and along the lane. The mesh extends to the
    # shore so both wheel ruts can merge into the scuffed ground beside the ramp.
    profile = g.node('VertexColor')
    q = g.code('return float2(UV.x*.45 + UV.y*.088, UV.y*.45 - UV.x*.088);',2,UV=uv)
    road = 'RoadScans/T_'
    earth = g.sample(road+'dry_ground_rocks_Base',uv=q)
    grit = g.sample(road+'gravel_road_Base',uv=q)
    mud = g.sample(road+'muddy_tracks_Base',uv=q)
    wear = g.code("""
float d = UV.y;
float x = abs(UV.x-.072*sin(1.36*d)-.04*sin(2.8*d));
float noise = (G.r-E.g)*.71 + (P.b-.5)*.19 + .054*sin(4.3*d+UV.x*7) + .05*sin(14.3*d-UV.x*11);
float rut = abs(x-.615-.067*sin(d*1.57+UV.x*2));
float tread = 1.-smoothstep(.08,.365,rut+noise);
float scuffs = P.r + noise*1.15 + (G.g-.37)*.32;
return saturate(max(tread*(1.-smoothstep(-4.3,-2.2,d)),scuffs));
""",1,UV=uv,G=grit,E=earth,P=profile)
    color = g.code("""
// Dry stone shows through the sandy ruts. The low spots by the water stay dark.
float3 grit = lerp(E.rgb,G.rgb,smoothstep(.12,.80,P.b));
float luma = dot(grit,float3(.32,.52,.16));
float3 dry = pow(max(.002,lerp(grit,luma.xxx,.55)),1.72)*float3(.71,.66,.55);
float3 wet = lerp(dry,M.rgb*.29,.57)*.51;
return lerp(dry,wet,P.g)*(.55+.45*W)*(.69+.66*P.b);
""", E=earth,G=grit,M=mud,W=wear,P=profile)
    mask = g.code('return W-.08;',1,W=wear)
    g.save(color,g.sample(road+'dry_ground_rocks_N',sampler.SAMPLERTYPE_NORMAL,q),
           g.code('return .9-.24*P.g;',1,P=profile),mask)


if '-PierTrailOnly' not in ue.SystemLibrary.get_command_line():
    deck()
    if '-KeepSkiff' not in ue.SystemLibrary.get_command_line():
        timber()
trail()
