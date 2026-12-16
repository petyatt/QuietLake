"""Run on Entry with -ExecutePythonScript=C:/Fish/Tools/ApplyYardScans.py.
Requires the house scans. Run again after rebuilding the older village materials.
Leaves collision, geometry and the original house materials untouched.
"""
import unreal as u

ROOT = '/Game/Village/Lakeside'
SCAN = ROOT + '/ScannedWood'
LEGACY = ('Fence', 'RailFence', 'LeanTo', 'WoodShed', 'LowShed', 'PlankShed')
YARDS = ('Barn', 'Privy', 'Kennel', 'Stack', 'Woodshed', 'Well')
assets = u.EditorAssetLibrary
lib = u.MaterialEditingLibrary
prop = u.MaterialProperty
sampler = u.MaterialSamplerType


def load(path):
    obj = assets.load_asset(path)
    if not obj:
        raise RuntimeError('Missing ' + path)
    return obj


class Graph:
    def __init__(self, path):
        if assets.does_asset_exist(path):
            self.mat = load(path)
            lib.delete_all_material_expressions(self.mat)
        else:
            folder, name = path.rsplit('/', 1)
            self.mat = u.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, u.Material, u.MaterialFactoryNew())
        self.mat.set_editor_property('used_with_instanced_static_meshes', True)

    def node(self, kind, **props):
        node = lib.create_material_expression(self.mat, getattr(u, 'MaterialExpression' + kind))
        for key, value in props.items():
            node.set_editor_property(key, value)
        return node

    def custom(self, code, dim, **inputs):
        node = self.node('Custom', code=code, output_type=getattr(u.CustomMaterialOutputType, f'CMOT_FLOAT{dim}'))
        sockets = []
        for name in inputs:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', name)
            sockets.append(pin)
        node.set_editor_property('inputs', sockets)
        for name, source in inputs.items():
            assert lib.connect_material_expressions(source, '', node, name)
        return node

    def sample(self, path, kind, uv=None):
        node = self.node('TextureSample', texture=load(path), sampler_type=kind)
        if uv:
            assert lib.connect_material_expressions(uv, '', node, 'UVs')
        return node

    def finish(self, color, normal, rough, metallic=None):
        for source, dst in ((color, prop.MP_BASE_COLOR), (normal, prop.MP_NORMAL),
                            (rough, prop.MP_ROUGHNESS), (metallic, prop.MP_METALLIC)):
            if source:
                assert lib.connect_material_property(source, '', dst)
        lib.layout_material_expressions(self.mat)
        lib.recompile_material(self.mat)
        assert assets.save_loaded_asset(self.mat, only_if_is_dirty=False)
        u.log('YARD_MATERIAL ' + self.mat.get_name())
        return self.mat


def old_boards(name):
    # Old assets have one UV atlas containing roofs, boards and hardware.
    # Lay the scan in instance space across atlas seams. Keep baked wear and
    # occlusion, suppress the extra grain on roof slopes and dark hardware.
    g = Graph(ROOT + '/M_' + name)
    prefix = ROOT + '/Textures/T_' + name + '_'
    color = g.sample(prefix + 'Base', sampler.SAMPLERTYPE_COLOR)
    normal = g.sample(prefix + 'Normal', sampler.SAMPLERTYPE_NORMAL)
    rough = g.sample(prefix + 'Rough', sampler.SAMPLERTYPE_LINEAR_GRAYSCALE)
    p = g.node('LocalPosition')
    uv = g.node('TextureCoordinate', coordinate_index=0)
    horizontal = name in ('RailFence', 'LowShed')
    grain = 'P.x + P.y' if horizontal else 'P.z'
    across = 'P.z' if horizontal else 'P.x + P.y'
    scale = 1.9 if name == 'WoodShed' else 1.
    coord = g.custom(f'return float2({grain}, {across}) / (float2(243.,112.) * {scale});', 2, P=p)
    scan = SCAN + ('/T_LogScan03_Logs_' if name in ('WoodShed', 'Fence', 'LowShed') else '/T_LogScan02_Logs_')
    surface = g.node('TextureObject', texture=load(scan+'Surface'), sampler_type=sampler.SAMPLERTYPE_COLOR)
    tex = g.custom('return Texture2DSample(S,SSampler,Q);', 4, S=surface, Q=coord)
    n = g.sample(scan + 'N', sampler.SAMPLERTYPE_NORMAL, coord)
    mask = g.custom("""
float3 axis = cross(ddx(P),ddy(P));
float up = abs(axis.z) * rsqrt(max(1e-14,dot(axis,axis)));
return (1-smoothstep(.40,.77,up))*smoothstep(.009,.06,max(C.r,C.g));
""", 1, P=p, C=color)
    base = g.custom("""
float3 wood = T.rgb * float3(1.12,1.32,1.50) * clamp(.38+2.85*C.rgb,.40,1.52);
return lerp(C.rgb, wood, .79*Mask);
""", 3, T=tex, C=color, Mask=mask)
    # Express the projected relief in the existing tangent basis, including mirrored UV islands.
    relief = g.custom("""
float2 u = ddx(UV), v = ddy(UV);
float2 dx = ddx(Q), dy = ddy(Q);
float det = u.x*v.y-u.y*v.x;
float2 du = (dx*v.y-dy*u.y)*sign(det);
float2 dv = (dy*u.x-dx*v.x)*sign(det);
float2 slope = float2(dot(N.xy,du),dot(N.xy,dv))*rsqrt(max(float2(1e-20,1e-20),float2(dot(du,du),dot(dv,dv))));
return normalize(float3(Old.xy + Mask*.82*slope, max(.05,Old.z)));
""", 3, UV=uv, Q=coord, Old=normal, N=n, Mask=mask)
    r = g.custom('return lerp(R.r,T.a,.68*Mask);', 1, R=rough, T=tex, Mask=mask)
    g.finish(base, relief, r)


def cut_ends():
    # The polygonal logs use the full UV square on each end. Select one
    # of four existing ring centres, with a stable rotation per log, then
    # layer in scanned saw marks. Preserve the constant metal and dark slots.
    g = Graph(SCAN + '/M_YardCut')
    uv, rg, tag = (g.node('TextureCoordinate', coordinate_index=i) for i in range(3))
    frame = g.custom("""
float seed = frac(Tint.r*17.193 + Tint.g*53.791);
float a = seed * 6.2831853;
float2 d = float2(cos(a),sin(a));
float2 v = UV-.5;
float2 center = .25 + .5*float2(step(.5,seed),step(.5,frac(seed*2)));
return float4(center+.43*float2(dot(v,d),dot(v,float2(-d.y,d.x))), d);
""", 4, UV=uv,Tint=rg)
    loc = g.custom('return .0078125 + F.xy*.484375;', 2, F=frame)
    grain = g.custom('return UV*.14+F.zw;', 2, UV=uv,F=frame)
    prefix = ROOT + '/LogHouse01/T_LogHouse01_Detail_'
    rings = g.sample(prefix+'Surface',sampler.SAMPLERTYPE_COLOR,loc)
    relief = g.sample(prefix+'N',sampler.SAMPLERTYPE_NORMAL,loc)
    scan = g.sample(SCAN+'/T_LogScan02_Logs_Surface',sampler.SAMPLERTYPE_COLOR,grain)
    base = g.custom("""
float3 tint=float3(RG,Tag.x);
float3 saw=clamp(.58+S.rgb*float3(3.4,4.4,5.7),.55,1.45);
return Tag.y>.43 ? tint : tint*C.rgb*saw*(1.-.46*smoothstep(.35,.51,length(UV-.5)));
""",3,RG=rg,Tag=tag,C=rings,S=scan,UV=uv)
    normal = g.custom("""
float2 slope = F.zw*N.x + float2(-F.w,F.z)*N.y;
return Tag.y>.43 ? float3(0,0,1) : normalize(float3(slope*.82,N.z));
""",3,F=frame,N=relief,Tag=tag)
    return g.finish(base,normal,g.custom('return Tag.y>.56 ? .49 : .81;',1,Tag=tag),
                    g.custom('return Tag.y>.56 ? .65 : 0.;',1,Tag=tag))


def main():
    for name in LEGACY:
        old_boards(name)
    end = cut_ends()
    timber = load(SCAN+'/M_LogScan01_Cladding')
    for name in YARDS:
        mesh = load(ROOT+'/SM_Yard'+name)
        replacements = {'Cladding': timber}
        if name in ('Stack','Woodshed','Well'):
            replacements['Logs'] = load(SCAN+'/M_LogScan03_Logs')
            replacements['Detail'] = end
        slots = [str(slot.get_editor_property('material_slot_name')) for slot in mesh.get_editor_property('static_materials')]
        for slot, material in replacements.items():
            idx = slots.index(slot)
            if mesh.get_material(idx) != material:
                mesh.set_material(idx,material)
            assert mesh.get_material(idx) == material
        assert assets.save_loaded_asset(mesh, only_if_is_dirty=False)
        u.log('YARD_SCANNED ' + name)
    u.log('YARD_SCANS_READY')


try:
    main()
finally:
    u.SystemLibrary.quit_editor()
